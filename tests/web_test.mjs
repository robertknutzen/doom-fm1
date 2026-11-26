// SPDX-License-Identifier: GPL-3.0-only
// The web patcher (web/) without a browser:
//   - web/wad.js makes the same WAD block as tools/wadblob.py, byte for byte, from each WAD given;
//   - web/fwsc.js gives back the very package when it seals the firmware's own block again, and a package patched
//     with each WAD that tools/fm1_install.py accepts, whose app area holds that block (decoded in Python);
//   - a WAD with only a few sounds keeps the firmware's bank, face and other sounds;
//   - web/install.js installs on a fake FM-1 (its update protocol, both steps and the identity check) and every
//     byte the loader read is the package's.
//
//   node tests/web_test.mjs RELEASE.fwsc OUTDIR WAD...
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { basename, join } from "node:path";
import * as W from "../web/wad.js";
import * as F from "../web/fwsc.js";
import { Updater, DELAY, pack7, unpack7, response, FINISH_CHECK, FINISH_WRITE } from "../web/install.js";

const [rel, out, ...wads] = process.argv.slice(2);
if (!rel || !out) { console.error("usage: node tests/web_test.mjs RELEASE.fwsc OUTDIR WAD..."); process.exit(2); }
mkdirSync(out, { recursive: true });
let checks = 0;
const fail = m => { console.error(`FAIL: web: ${m}`); process.exit(1); };
const ok = (c, m) => { if (!c) fail(m); checks++; };
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const py = (code, ...args) => {
  const r = spawnSync("python3", ["-c", code, ...args], { encoding: "utf8" });
  if (r.status) fail(`python: ${r.stderr || r.stdout}`);
  return r.stdout.trim();
};

const raw = new Uint8Array(readFileSync(rel));
const pkg = F.open(raw);
const base = W.parseBlob(F.wadOf(pkg));
ok(same(F.patch(pkg, F.wadOf(pkg)), raw), "sealing the firmware's own block again changes the package");

// the Python side of a patched package: the installer's checks, then its app area decoded with fm1pkg_make
const DECODE = `
import sys; sys.path.insert(0, "tools")
import fm1_install as I, fm1pkg_make as M
raw = open(sys.argv[1], "rb").read()
prod, img = I.load_package(sys.argv[1], False)
hdr = bytearray(img[0:0x40]); M.enc(hdr, 0, 0x40)
e = bytearray(img[0x40:0x90]); M.enc(e, 0, 0x50)
off = int.from_bytes(e[8:12], "little")
area = bytearray(img[off + 0x4000:off + 0x4000 + 0x8E100]); M.sfc(area, 0, len(area), 0, M.KEY)
at = 0x120 + int(sys.argv[3], 0)
n = int.from_bytes(area[at + 8:at + 12], "little")
print(prod, "same" if area[at:at + n] == open(sys.argv[2], "rb").read() else "differs")
`;
for (const wad of wads) {
  const w = new Uint8Array(readFileSync(wad)), name = basename(wad);
  const ref = join(out, `${name}.blob`);
  py(`import subprocess, sys
r = subprocess.run([sys.executable, "tools/wadblob.py", "--genmidi", sys.argv[1], "--face", sys.argv[1], "--sfx", sys.argv[1],
                    "--cap", sys.argv[2], "-o", sys.argv[3]], capture_output=True, text=True)
sys.exit(r.returncode and r.stderr)`, wad, String(pkg.cap), ref);
  const got = W.take(w), { blob, report } = W.build(got, null, name, pkg.cap);
  ok(same(blob, new Uint8Array(readFileSync(ref))), `${name}: web/wad.js's block differs from tools/wadblob.py's`);
  ok(report.bank === "wad" && report.face === "wad", `${name}: bank ${report.bank}, face ${report.face}`);
  const patched = F.patch(pkg, W.build(got, base, name, pkg.cap).blob);
  const pf = join(out, `${name}.fwsc`);
  writeFileSync(pf, patched);
  ok(py(DECODE, pf, ref, "0x" + (pkg.wadAt - 0x120).toString(16)) === `${pkg.product} same`,
     `${name}: the patched package is not accepted, or its app area lacks the block`);
  ok(F.productOf(patched) === pkg.product, `${name}: the identity changed`);
}

// a PWAD with two sounds only: the firmware's bank, face and other 24 sounds stay
{
  const pistol = W.parseBlob(F.wadOf(pkg)).sounds[0];
  const dmx = s => { const b = new Uint8Array(8 + 16 + s.length + 16).fill(128); b.fill(0, 0, 8); b[0] = 3; b[2] = 0x11; b[3] = 0x2B;
    const n = s.length + 32; b[4] = n & 255; b[5] = n >> 8 & 255; b[6] = n >> 16 & 255; s.forEach((v, i) => { b[24 + i] = (v + 128) & 255; }); return b; };
  const lumps = [["DSOOF", dmx(new Int8Array(pistol.buffer, pistol.byteOffset, 2000))], ["DSITEMUP", dmx(new Int8Array(300).fill(40))]];
  const parts = [], dir = [];
  let at = 12;
  for (const [n, d] of lumps) { parts.push(d); dir.push([at, d.length, n]); at += d.length; }
  const p = new Uint8Array(at + 16 * dir.length);
  p.set([..."PWAD"].map(c => c.charCodeAt(0))); p[4] = dir.length; p[8] = at & 255; p[9] = at >> 8 & 255;
  let o = 12;
  for (const d of parts) { p.set(d, o); o += d.length; }
  dir.forEach(([pos, len, n], i) => {
    const e = at + 16 * i; p[e] = pos & 255; p[e + 1] = pos >> 8 & 255; p[e + 4] = len & 255; p[e + 5] = len >> 8 & 255;
    [...n].forEach((c, k) => { p[e + 8 + k] = c.charCodeAt(0); });
  });
  const { blob, report } = W.build(W.take(p), base, "mod.wad", pkg.cap);
  const b = W.parseBlob(blob);
  ok(report.bank === "kept" && report.face === (base.face ? "kept" : "none"), "PWAD: bank or face not kept");
  ok(report.sounds.filter(r => r === "wad").length === 2 && report.sounds[16] === "wad" && report.sounds[13] === "wad", `PWAD: its two sounds: ${report.sounds} ${W.take(p).notes}`);
  ok(same(b.bank, base.bank) && same(b.sounds[1] || [], base.sounds[1] || []), "PWAD: the kept parts differ from the firmware's");
  ok(b.sounds[13].length === 300 && b.sounds[13][0] === 40, "PWAD: ITEM UP is not its own");
  ok(!(b.flags & W.F_FREE), "PWAD: marked Freedoom's");
}

// web/install.js on a fake FM-1: the running firmware checks a few reads and goes to its loader, the loader reads
// all of it and restarts with the package's identity
for (const k of Object.keys(DELAY)) DELAY[k] = k.startsWith("wait") ? 2 : k.startsWith("idle") ? 1 : 0.002;
const image = F.logicalImage(raw), product = pkg.product;
class Port {
  constructor(dev, id, name, out) { this.dev = dev; this.id = id; this.name = name; this.state = "connected"; this.out = out; this.onmidimessage = null; }
  send(pkt) { if (this.state !== "connected") throw new Error("gone"); setTimeout(() => this.dev.rx(Array.from(pkt)), 0); }
  emit(pkt) { if (this.state === "connected" && this.onmidimessage) this.onmidimessage({ data: Uint8Array.from(pkt) }); }
}
const access = { inputs: new Map(), outputs: new Map() };
const dev = {
  mode: "app", text: "FM-1_950", wrote: new Uint8Array(image.length), want: null, served: 0, n: 0,
  plug(name) {
    this.n++;
    this.inp = new Port(this, `in${this.n}`, name); this.outp = new Port(this, `out${this.n}`, name);
    access.inputs.set(this.inp.id, this.inp); access.outputs.set(this.outp.id, this.outp);
  },
  unplug() { for (const p of [this.inp, this.outp]) p.state = "disconnected"; access.inputs.clear(); access.outputs.clear(); },
  ask(addr, n) {
    this.want = [addr, n];
    const u = [0, 0x59, 0x30, 0, 0, 0, 0, addr & 255, addr >>> 8 & 255, addr >>> 16 & 255, addr >>> 24 & 255, n & 255, n >> 8 & 255, 0];
    let s = 0; for (let i = 6; i < 14; i++) s += u[i];
    u.push(~s & 255);
    this.inp.emit([0xF0, ...pack7(u), 0xF7]);
  },
  next() {
    if (this.mode === "app") {                                       // the firmware checks the header and a block
      const plan = [[0, 0x40], [0x40, 0xA0], [0x1000, 512], [FINISH_CHECK, 0]];
      const [a, n] = plan[this.served++];
      this.ask(a, n);
    } else {
      const a = this.served++ * 512;
      if (a >= image.length) this.ask(FINISH_WRITE, 0); else this.ask(a, Math.min(512, image.length - a));
    }
  },
  rx(pkt) {
    if (pkt.length === 10 && pkt[7] === 0x40) {                     // the handshake
      const d = [0, 0x59, 0x11, 0, 0, 0, ...[...this.text.padEnd(27, "\0")].map(c => c.charCodeAt(0)), 0];
      this.inp.emit([0xF0, ...pack7(d), 0xF7]); return;
    }
    if (pkt.length === 6 && pkt[1] === 0x22) { this.served = 0; this.next(); return; }   // UPGRADE
    const u = unpack7(pkt.slice(1, -1));
    if (!this.want || u[2] !== 0x30) return;
    const addr = (u[7] | u[8] << 8 | u[9] << 16 | u[10] << 24) >>> 0, n = u[11] | u[12] << 8;
    if (addr !== this.want[0]) fail(`install: answer for 0x${addr.toString(16)}, asked 0x${this.want[0].toString(16)}`);
    const data = u.slice(14, 14 + n);
    if (addr === FINISH_CHECK) { this.want = null; this.unplug(); setTimeout(() => { this.mode = "ota"; this.text = "ota-FM-1_950"; this.plug("Felucca Update MIDI 1"); }, 20); return; }
    if (addr === FINISH_WRITE) { this.want = null; this.unplug(); setTimeout(() => { this.mode = "app"; this.text = product; this.plug("DOOMed FM-1 MIDI 1"); }, 20); return; }
    if (this.mode === "ota") this.wrote.set(data, addr);
    else if (!same(data, Array.from(image.subarray(addr, addr + n)))) fail("install: the check read wrong bytes");
    this.next();
  },
};
dev.plug("DOOMed FM-1 MIDI 1");
access.inputs.set("other", { id: "other", name: "Some Synth", state: "connected", send() { fail("install: probed other gear"); } });
const up = new Updater(access);
const found = await up.find();
ok(found && found.id.text === "FM-1_950", "install: the fake FM-1 not found");
const steps = [];
const back = await up.install(found, image, product, (s, v) => steps.push(s));
ok(back === product, `install: came back as ${back}`);
ok(same(dev.wrote, image), "install: the loader did not get the package byte for byte");
ok(["start", "check", "loader", "write", "reboot", "done"].every(s => steps.includes(s)), `install: steps ${[...new Set(steps)]}`);
// a response the device can read back: the framing round-trips
{
  const r = response(0x1234, [1, 2, 3, 250], 1), u = unpack7(r.slice(1, -1));
  ok(u[6] === 1 && u[7] === 0x34 && u[8] === 0x12 && u[11] === 4 && same(u.slice(14, 18), [1, 2, 3, 250]), "install: response framing");
}
console.log(`web: ${checks} checks passed (${wads.length} WAD${wads.length === 1 ? "" : "s"} byte for byte with tools/wadblob.py, ` +
            `packages patched and accepted, a PWAD over the firmware's, an install on a fake FM-1)`);
process.exit(0);
