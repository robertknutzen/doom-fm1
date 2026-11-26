// SPDX-License-Identifier: GPL-3.0-only
// A WAD's instrument bank, status-bar face and 26 sound effects, as DOOMed's WAD block (tools/wadblob.py has the
// layout). The same bytes as tools/wadblob.py from the same WAD (tests/web_test.mjs checks): the bank as
// tools/genmidi2c.py cleans it, the face as tools/doomface.py draws it, the sounds as tools/doomsfx.py resamples them.
// Whatever the WAD lacks (a PWAD with a few sounds, say) is kept from the firmware's own block.
import { GM_NAMES } from "./gmnames.js";

export const MAGIC = 0x44415744;          // "DWAD"
export const VERSION = 2;
export const HDR = 256;
export const BANK_LEN = 11908;            // "#OPL_II#" + 175 x 36 + 175 x 32
export const FACE_W = 24, FACE_H = 31;
export const FRAMES = [];
for (let l = 0; l < 5; l++) for (let d = 0; d < 3; d++) FRAMES.push(`STFST${l}${d}`);
for (let l = 0; l < 5; l++) FRAMES.push(`STFOUCH${l}`);
for (let l = 0; l < 5; l++) FRAMES.push(`STFEVL${l}`);
for (let l = 0; l < 5; l++) FRAMES.push(`STFKILL${l}`);
FRAMES.push("STFDEAD0", "STFGOD0");
export const FACE_LEN = 512 + FRAMES.length * FACE_W * FACE_H;
export const RATE = 11025;
export const F_BANK = 1, F_FACE = 2, F_FREE = 4;
// (lump, the name on the screen), key 82 first: tools/doomsfx.py SOUNDS
export const SOUNDS = [
  ["DSPISTOL", "PISTOL"], ["DSSHOTGN", "SHOTGUN"], ["DSSGCOCK", "SHOTGUN COCK"], ["DSPUNCH", "PUNCH"],
  ["DSSGTATK", "DEMON BITE"],
  ["DSDOROPN", "DOOR OPEN"], ["DSDORCLS", "DOOR CLOSE"], ["DSBDOPN", "FAST DOOR OPEN"], ["DSBDCLS", "FAST DOOR CLS"],
  ["DSSWTCHN", "SWITCH ON"], ["DSSWTCHX", "SWITCH OFF"], ["DSPSTART", "LIFT START"], ["DSTELEPT", "TELEPORT"],
  ["DSITEMUP", "ITEM UP"], ["DSWPNUP", "WEAPON UP"], ["DSGETPOW", "POWER UP"],
  ["DSOOF", "OOF"], ["DSPLPAIN", "PLAYER PAIN"],
  ["DSPOSACT", "ZOMBIE"], ["DSPODTH1", "ZOMBIE DEATH"], ["DSSGTSIT", "DEMON SIGHT"], ["DSBGACT", "IMP"],
  ["DSBGDTH1", "IMP DEATH 1"], ["DSBGDTH2", "IMP DEATH 2"], ["DSDMACT", "DEMON"], ["DSDMPAIN", "DEMON PAIN"],
];
const ORIGIN_X = 148, ORIGIN_Y = 169, FACES_X = 143, FACES_Y = 168;   // tools/doomface.py

const u16 = (b, o) => b[o] | b[o + 1] << 8;
const i16 = (b, o) => (u16(b, o) << 16) >> 16;
const u32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
const put16 = (b, o, v) => { b[o] = v & 255; b[o + 1] = v >>> 8 & 255; };
const put32 = (b, o, v) => { b[o] = v & 255; b[o + 1] = v >>> 8 & 255; b[o + 2] = v >>> 16 & 255; b[o + 3] = v >>> 24 & 255; };

const CRC_T = new Uint32Array(256);
for (let i = 0; i < 256; i++) { let c = i; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; CRC_T[i] = c >>> 0; }
export function crc32(b, start = 0, end = b.length) {
  let c = 0xFFFFFFFF;
  for (let i = start; i < end; i++) c = CRC_T[(c ^ b[i]) & 255] ^ (c >>> 8);
  return (c ^ 0xFFFFFFFF) >>> 0;
}

// Python's round(): halves to even
function pyRound(x) {
  const f = Math.floor(x), d = x - f;
  if (d > 0.5) return f + 1;
  if (d < 0.5) return f;
  return f % 2 === 0 ? f : f + 1;
}

/** the directory: lumps by name, as the tools read them (the name with its trailing NULs dropped, upper case) */
export function directory(w) {
  if (w.length < 12) throw new Error("too short for a WAD");
  const id = String.fromCharCode(...w.subarray(0, 4));
  if (id !== "IWAD" && id !== "PWAD") throw new Error("not a WAD (no IWAD or PWAD at its start)");
  const n = u32(w, 4), at = u32(w, 8);
  if (at + 16 * n > w.length) throw new Error("its directory runs past the end of the file");
  const out = [];
  for (let i = 0; i < n; i++) {
    const e = at + 16 * i, pos = u32(w, e), size = u32(w, e + 4);
    let k = 8;
    while (k > 0 && w[e + 8 + k - 1] === 0) k--;
    let name = "";
    for (let j = 0; j < k; j++) { const c = w[e + 8 + j]; name += c < 128 ? String.fromCharCode(c) : "�"; }
    out.push({ name: name.toUpperCase(), pos, size });
  }
  return { id, lumps: out, data: w };
}
function lumpBytes(dir, e) {
  if (e.pos + e.size > dir.data.length) throw new Error(`${e.name} runs past the end of the file`);
  return dir.data.subarray(e.pos, e.pos + e.size);
}
export function first(dir, name) { const e = dir.lumps.find(l => l.name === name); return e ? lumpBytes(dir, e) : null; }
export function last(dir, name) {
  for (let i = dir.lumps.length - 1; i >= 0; i--) if (dir.lumps[i].name === name) return lumpBytes(dir, dir.lumps[i]);
  return null;
}

/** GENMIDI -> the block's 11 908 bytes: names cleaned as tools/genmidi2c.py instruments() */
export function bankBytes(lump) {
  const head = "#OPL_II#";
  for (let i = 0; i < 8; i++) if (lump[i] !== head.charCodeAt(i)) throw new Error('its GENMIDI has no "#OPL_II#" header');
  if (lump.length !== BANK_LEN) throw new Error(`its GENMIDI is ${lump.length} bytes, not ${BANK_LEN}`);
  const out = new Uint8Array(BANK_LEN);
  out.set(lump.subarray(0, 8 + 175 * 36), 0);
  const namesAt = 8 + 175 * 36;
  for (let i = 0; i < 175; i++) {
    const raw = lump.subarray(namesAt + 32 * i, namesAt + 32 * (i + 1));
    let s = "";
    for (const c of raw) { if (c === 0) break; s += c >= 32 && c < 127 && c !== 34 && c !== 92 ? String.fromCharCode(c) : "?"; }
    s = s.replace(/^\s+|\s+$/g, "") || GM_NAMES[i];
    s = s.slice(0, 31);
    for (let j = 0; j < s.length; j++) out[namesAt + 32 * i + j] = s.charCodeAt(j);
  }
  return out;
}

/** the 32 frames and PLAYPAL -> the block's face (512 B palette + frames), as tools/doomface.py draws them */
export function faceBytes(dir) {
  const pp = first(dir, "PLAYPAL");
  if (!pp || pp.length < 768) throw new Error("no PLAYPAL");
  const missing = FRAMES.filter(f => !first(dir, f));
  if (missing.length) throw new Error(`no ${missing.slice(0, 4).join(", ")}${missing.length > 4 ? " ..." : ""}`);
  const frames = FRAMES.map(f => {
    const canvas = new Int16Array(FACE_W * FACE_H).fill(-1);
    const p = first(dir, f);
    if (p.length < 8) throw new Error(`${f}: too short for a picture`);
    const w = i16(p, 0), left = i16(p, 4), top = i16(p, 6);
    const x0 = FACES_X - left - ORIGIN_X, y0 = FACES_Y - top - ORIGIN_Y;
    for (let x = 0; x < w; x++) {
      if (12 + 4 * x > p.length) throw new Error(`${f}: its columns run past its end`);
      let q = u32(p, 8 + 4 * x);
      for (;;) {
        if (q >= p.length) throw new Error(`${f}: a column runs past its end`);
        if (p[q] === 0xFF) break;
        const start = p[q], ln = p[q + 1];
        for (let k = 0; k < ln; k++) {
          const cx = x0 + x, cy = y0 + start + k;
          if (!(cx >= 0 && cx < FACE_W && cy >= 0 && cy < FACE_H)) throw new Error(`${f}: a pixel at (${cx}, ${cy}) falls outside the face`);
          if (q + 3 + k >= p.length) throw new Error(`${f}: a column runs past its end`);
          canvas[cy * FACE_W + cx] = p[q + 3 + k];
        }
        q += ln + 4;
      }
    }
    return canvas;
  });
  const used = [...new Set(frames.flatMap(c => [...c].filter(v => v >= 0)))].sort((a, b) => a - b);
  if (used.length > 255) throw new Error(`the face has ${used.length} colours, more than 255`);
  const idx = new Map(used.map((v, i) => [v, i + 1]));
  const out = new Uint8Array(FACE_LEN);
  used.forEach((v, i) => {
    const r = pp[3 * v], g = pp[3 * v + 1], b = pp[3 * v + 2];
    put16(out, 2 * (i + 1), (r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
  });
  let o = 512;
  for (const c of frames) for (const v of c) out[o++] = v >= 0 ? idx.get(v) : 0;
  return out;
}

/** a DMX sound -> signed 8-bit at 11 025 Hz, stored as bytes (tools/doomsfx.py decode, to_rate) */
export function soundBytes(lump, name) {
  if (lump.length < 8) throw new Error(`${name}: too short for a sound`);
  const fmt = u16(lump, 0), rate = u16(lump, 2), n = u32(lump, 4);
  if (fmt !== 3 || !rate || 8 + n > lump.length || n < 32) throw new Error(`${name}: not a DMX sound`);
  const pcm = lump.subarray(8 + 16, 8 + n - 16);
  let out;
  if (rate === RATE) out = Uint8Array.from(pcm);
  else if (rate === 2 * RATE) {
    out = new Uint8Array(Math.floor(pcm.length / 2));
    for (let i = 0, k = 0; i < pcm.length - 1; i += 2) out[k++] = (pcm[i] + pcm[i + 1] + 1) >> 1;
  } else {
    const m = Math.floor(pcm.length * RATE / rate);
    out = new Uint8Array(m);
    for (let i = 0; i < m; i++) {
      const x = i * rate / RATE, j = Math.floor(x), f = x - j;
      const b = j + 1 < pcm.length ? pcm[j + 1] : pcm[j];
      out[i] = pyRound(pcm[j] * (1 - f) + b * f);
    }
  }
  for (let i = 0; i < out.length; i++) out[i] = (out[i] - 128) & 255;
  return out;
}

/** the parts of a block: {bank, face, sounds[26], name, cap, flags} (views into it), or throws */
export function parseBlob(b) {
  if (b.length < HDR || u32(b, 0) !== MAGIC || u16(b, 4) !== VERSION) throw new Error("not a DOOMed WAD block");
  const len = u32(b, 8), cap = u32(b, 32), bank = u32(b, 36), face = u32(b, 40);
  if (len > b.length || len > cap || crc32(b, 16, len) !== u32(b, 12)) throw new Error("the firmware's WAD block is damaged");
  let name = "";
  for (let i = 16; i < 32 && b[i]; i++) name += String.fromCharCode(b[i]);
  const sounds = SOUNDS.map((_, i) => {
    const o = u32(b, 48 + 8 * i), n = u32(b, 52 + 8 * i);
    return n ? b.subarray(o, o + n) : null;
  });
  return { bank: b.subarray(bank, bank + BANK_LEN), face: face ? b.subarray(face, face + FACE_LEN) : null, sounds, name,
           cap, len, flags: u16(b, 6) };
}

/** what a WAD gives: {bank, face, sounds[26] (null: none), free, notes: [why something is not taken]} */
export function take(w) {
  const dir = directory(w), notes = [];
  let bank = null, face = null;
  const g = last(dir, "GENMIDI");
  if (!g) notes.push("no GENMIDI");
  else try { bank = bankBytes(g); } catch (e) { notes.push(e.message); }
  try { face = faceBytes(dir); } catch (e) { notes.push(`no face: ${e.message}`); }
  const sounds = SOUNDS.map(([lump]) => {
    const l = last(dir, lump);
    if (!l) return null;
    try { const s = soundBytes(l, lump); return s.length ? s : null; } catch (e) { notes.push(e.message); return null; }
  });
  return { bank, face, sounds, free: !!first(dir, "FREEDOOM"), notes };
}

/** the block: the WAD's parts, the base block's where the WAD has none. -> {blob, report} with report.bank / .face
 * 'wad' | 'kept' | 'none' and report.sounds[i] 'wad' | 'kept' | 'none' | 'no room' (tools/wadblob.py build) */
export function build(got, base, name, cap) {
  const report = { bank: "wad", face: "wad", sounds: [] };
  let bank = got.bank, face = got.face;
  if (!bank) { if (!base) throw new Error("the WAD has no GENMIDI bank"); bank = base.bank; report.bank = "kept"; }
  if (!face) { face = base && base.face; report.face = face ? "kept" : "none"; }
  const parts = [], ents = [];
  let len = HDR + BANK_LEN + (face ? FACE_LEN : 0);
  got.sounds.forEach((s, i) => {
    let why = "wad";
    if (!s && base && base.sounds[i]) { s = base.sounds[i]; why = "kept"; }
    if (!s) { ents.push([0, 0]); report.sounds.push("none"); return; }
    if (cap != null && len + s.length > cap) { ents.push([0, 0]); report.sounds.push("no room"); return; }
    ents.push([len, s.length]); report.sounds.push(why); parts.push(s); len += s.length;
  });
  if (cap != null && len > cap && !parts.length) throw new Error(`the bank and face take ${len} B of ${cap}`);
  const b = new Uint8Array(len);
  b.set(bank, HDR);
  let faceAt = 0;
  if (face) { faceAt = HDR + BANK_LEN; b.set(face, faceAt); }
  let o = HDR + BANK_LEN + (face ? FACE_LEN : 0);
  for (const s of parts) { b.set(s, o); o += s.length; }
  const free = got.free && report.bank === "wad" && report.face !== "kept" && !report.sounds.includes("kept");
  put32(b, 0, MAGIC); put16(b, 4, VERSION); put16(b, 6, F_BANK | (face ? F_FACE : 0) | (free ? F_FREE : 0)); put32(b, 8, len);
  const nm = [...name].map(c => c.charCodeAt(0) < 128 ? c.charCodeAt(0) : 63).slice(0, 16);
  b.set(nm, 16);
  put32(b, 32, cap != null ? cap : len); put32(b, 36, HDR); put32(b, 40, faceAt); put16(b, 44, SOUNDS.length); put16(b, 46, RATE);
  ents.forEach(([eo, en], i) => { put32(b, 48 + 8 * i, eo); put32(b, 52 + 8 * i, en); });
  put32(b, 12, crc32(b, 16));
  return { blob: b, report };
}
