// SPDX-License-Identifier: GPL-3.0-only
// Install a package (.fwsc) on an FM-1 over WebMIDI: tools/fm1_install.py's update, step for step. Step 1, the
// running firmware reads parts of the package and starts the update loader; step 2, the loader reads the whole
// package and writes it. In both the device asks (SysEx read requests on the logical image) and we answer. Then
// the FM-1 restarts and its identity is checked.
//
// `access` is a MIDIAccess (navigator.requestMIDIAccess({sysex: true})) or anything with the same inputs/outputs
// maps of ports (tests/web_test.mjs passes a fake FM-1).
const HS_QUERY = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
const UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
export const FINISH_CHECK = 0xE0000000, FINISH_WRITE = 0xF0000000;
const MAXDATA = 512;
const PORT_RE = /fm-1|felucca|ota|composite|sinco|usb-midi/i;   // never probe other gear
// seconds, as tools/fm1_install.py's; the tests shorten them
export const DELAY = { open: 0.3, start: 2.0, reply: 0.01, loader: 3.0, reboot: 3.0, retry: 1.0, poll: 1.0, hs: 1.0,
                       idle_check: 8.0, idle_write: 180.0, wait_loader: 30.0, wait_reboot: 40.0 };

export class InstallError extends Error {
  constructor(code, msg) { super(msg); this.code = code; }
}
const sleep = s => new Promise(r => setTimeout(r, s * 1000));
const now = () => performance.now() / 1000;

export function pack7(data) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of data) {
    acc |= b << nb; nb += 8;
    while (nb >= 7) { out.push(acc & 0x7F); acc >>= 7; nb -= 7; }
  }
  if (nb) out.push(acc & 0x7F);
  return out;
}
export function unpack7(s) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of s) {
    acc |= (b & 0x7F) << nb; nb += 7;
    while (nb >= 8) { out.push(acc & 0xFF); acc >>= 8; nb -= 8; }
  }
  return out;
}
export function response(addr, data, fl = 0) {
  const n = data.length;
  const body = [0x00, 0x59, 0x30, (n + 8) & 0xFF, ((n + 8) >> 8) & 0xFF, 0, fl,
                addr & 0xFF, addr >>> 8 & 0xFF, addr >>> 16 & 0xFF, addr >>> 24 & 0xFF, n & 0xFF, (n >> 8) & 0xFF, 0, ...data];
  let sum = 0;
  for (let i = 6; i < body.length; i++) sum += body[i];
  body.push(~sum & 0xFF);
  return [0xF0, ...pack7(body), 0xF7];
}
/** -> [flags, addr, len] or null */
export function parseRequest(pkt) {
  if (pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const u = unpack7(pkt.slice(1, -1));
  if (u.length !== 15 || u[0] !== 0x00 || u[1] !== 0x59 || u[2] !== 0x30) return null;
  let sum = 0;
  for (let i = 6; i < 14; i++) sum += u[i];
  if ((~sum & 0xFF) !== u[14]) return null;
  return [u[6], (u[7] | u[8] << 8 | u[9] << 16 | u[10] << 24) >>> 0, u[11] | u[12] << 8 | u[13] << 16];
}
/** -> {text, model, version, loader} or null */
export function parseIdentity(pkt) {
  if (pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const d = unpack7(pkt.slice(1, -1));
  if (d.length !== 34 || d[0] !== 0x00 || d[1] !== 0x59 || d[2] !== 0x11) return null;
  let text = "";
  for (let i = 6; i < 33; i++) text += String.fromCharCode(d[i]);
  text = text.replace(/\0+$/, "");
  const m = /^([^_]+)_(\d+)$/.exec(text);
  return m ? { text, model: m[1], version: +m[2], loader: m[1].toLowerCase().startsWith("ota-") } : null;
}
const modelOf = text => text.split("_")[0].replace(/^ota-/, "");

/** one MIDI in/out pair with a SysEx queue */
class Link {
  constructor(access, input, output) {
    this.access = access; this.input = input; this.output = output; this.q = []; this.waiter = null;
    input.onmidimessage = ev => {
      const d = ev.data;
      if (d && d[0] === 0xF0) { this.q.push(Array.from(d)); if (this.waiter) { const w = this.waiter; this.waiter = null; w(); } }
    };
  }
  static async open(access, input, output) {
    if (input.open) await input.open();
    if (output.open) await output.open();
    const l = new Link(access, input, output);
    await sleep(DELAY.open);
    return l;
  }
  get lost() {
    if (this.input.state === "disconnected") return true;
    for (const p of this.access.inputs.values()) if (p.id === this.input.id && p.state !== "disconnected") return false;
    return true;
  }
  send(pkt) { try { this.output.send(pkt); return true; } catch { return false; } }
  async read(timeout) {
    if (!this.q.length && timeout > 0) {
      await new Promise(r => { const t = setTimeout(() => { this.waiter = null; r(); }, timeout * 1000); this.waiter = () => { clearTimeout(t); r(); }; });
    }
    return this.q.length ? this.q.shift() : null;
  }
  drain() { this.q.length = 0; }
  close() {
    this.input.onmidimessage = null;
    for (const p of [this.input, this.output]) try { if (p.close) p.close(); } catch { /* gone */ }
  }
}

function pairOutput(name, outs) {
  const same = outs.filter(o => o.name === name);
  if (same.length) return same[0];
  const base = s => s.replace(/\s+\d+$/, "");
  const like = outs.filter(o => base(o.name) === base(name));
  if (like.length === 1) return like[0];
  return outs.length === 1 ? outs[0] : null;
}

async function handshake(link, tries = 3) {
  link.drain();
  for (let t = 0; t < tries; t++) {
    if (!link.send(HS_QUERY)) return null;
    const end = now() + DELAY.hs;
    let left;
    while ((left = end - now()) > 0) {
      const p = await link.read(left);
      if (!p) break;
      const id = parseIdentity(p);
      if (id) return id;
    }
  }
  return null;
}

export class Updater {
  constructor(access) { this.access = access; }

  inputs() { return [...this.access.inputs.values()].filter(p => p.state !== "disconnected" && PORT_RE.test(p.name || "")); }

  /** the first FM-1 port that answers (and want(identity)): {link, id, name} or null */
  async find(want = null) {
    const outs = [...this.access.outputs.values()].filter(p => p.state !== "disconnected");
    for (const inp of this.inputs()) {
      const out = pairOutput(inp.name, outs);
      if (!out) continue;
      let link;
      try { link = await Link.open(this.access, inp, out); } catch { continue; }
      const id = await handshake(link, 2);
      if (id && (!want || want(id))) return { link, id, name: inp.name };
      link.close();
    }
    return null;
  }

  async waitFor(want, secs) {
    const end = now() + secs;
    while (now() < end) {
      const dev = await this.find(want);
      if (dev) return dev;
      await sleep(DELAY.retry);
    }
    return null;
  }

  /** answer read requests until the device asks for `finish`: {served, finished, lost} */
  async serve(link, image, finish, idle, progress) {
    let served = 0, last = now();
    for (;;) {
      const pkt = await link.read(DELAY.poll);
      if (!pkt) {
        if (link.lost) return { served, finished: false, lost: true };
        if (now() - last > idle) return { served, finished: false, lost: false };
        continue;
      }
      const r = parseRequest(pkt);
      if (!r) continue;
      const [fl, addr, n] = r;
      last = now();
      if (addr === FINISH_CHECK || addr === FINISH_WRITE) {
        link.send(response(addr, [..."success"].map(c => c.charCodeAt(0)).concat(0)));
        if (addr === finish) return { served, finished: true, lost: false };
        continue;
      }
      if (n > MAXDATA || addr + n > image.length)
        throw new InstallError("badreq", `the device asked for 0x${addr.toString(16)}+${n}, outside the package`);
      await sleep(DELAY.reply);
      if (!link.send(response(addr, image.subarray(addr, addr + n), fl))) return { served, finished: false, lost: true };
      served++;
      progress(served, addr + n);
    }
  }

  async check(dev, image, step) {
    step("start", dev.id.text);
    dev.link.send(UPGRADE);
    await sleep(DELAY.start);
    const r = await this.serve(dev.link, image, FINISH_CHECK, DELAY.idle_check, k => step("check", k));
    dev.link.close();
    if (!r.finished)
      throw new InstallError(r.lost ? "lost" : "stopped", `the FM-1 ${r.lost ? "was disconnected" : "stopped answering"} after ` +
                             `${r.served} requests; nothing was written`);
    step("loader");
    await sleep(DELAY.loader);
    const ota = await this.waitFor(i => i.loader, DELAY.wait_loader);
    if (!ota) throw new InstallError("noloader", "the update loader did not appear. Replug the USB cable and install again: " +
                                     "the FM-1 stays in update mode until it is done");
    return ota;
  }

  async write(ota, image, step) {
    step("write", 0);
    ota.link.send(UPGRADE);
    await sleep(DELAY.start);
    const r = await this.serve(ota.link, image, FINISH_WRITE, DELAY.idle_write,
                               (k, end) => step("write", Math.min(99, Math.floor(end * 100 / image.length))));
    ota.link.close();
    if (!r.finished)
      throw new InstallError(r.lost ? "lost" : "stopped", `the loader ${r.lost ? "was disconnected" : "stopped answering"} after ` +
                             `${r.served} requests. Replug the USB cable and install again to finish`);
    step("write", 100);
  }

  async verify(product, step) {
    step("reboot");
    await sleep(DELAY.reboot);
    const back = await this.waitFor(i => !i.loader, DELAY.wait_reboot);
    if (!back) throw new InstallError("noreturn", "the FM-1 did not come back: power-cycle it");
    back.link.close();
    if (back.id.text !== product) throw new InstallError("mismatch", `written, but the FM-1 reports ${back.id.text} (expected ${product})`);
    step("done", back.id.text);
    return back.id.text;
  }

  /** running firmware -> loader -> new firmware. dev from find(); a device already in update mode only needs the
   * write. image: the logical image (fwsc.js logicalImage) */
  async install(dev, image, product, step = () => {}) {
    if (modelOf(dev.id.text) !== modelOf(product)) {
      dev.link.close();
      throw new InstallError("model", `the device is ${dev.id.text}, the package is for ${product}`);
    }
    if (dev.id.loader && !/^ota-FM-1_9\d\d$/i.test(dev.id.text)) {
      dev.link.close();
      throw new InstallError("foreign", `the FM-1 is in the update mode of another firmware (${dev.id.text}): finish that ` +
                             "update with its own updater, then install again");
    }
    const ota = dev.id.loader ? dev : await this.check(dev, image, step);
    await this.write(ota, image, step);
    return this.verify(product, step);
  }
}
