// SPDX-License-Identifier: GPL-3.0-only
// A DOOMed package (.fwsc) opened and sealed again, its WAD block swapped. The format is tools/fm1pkg_make.py's:
//   .fwsc   the update image with one identity byte after each of its first 20 blocks of 0x2F bytes
//   image   a UFW header (0x40 B) and file list (0x50 B a file), each ENC-ciphered; flash.bin and ota.bin
//   flash   [0, 0x4000) the head; from 0x4000 the app area, SFC-ciphered with the chip key: app_area_head (an entry
//           whose CRC covers the rest of the area), the entries (app.bin first), from 0x120 app.bin (APP_SLOT B)
//   app.bin the code, then the WAD block (firmware/app.ld _wad_blob; tools/wadblob.py)
// Every check in it is a CRC16 (0x1021, init 0): the block's own CRC-32 aside, nothing else to sign.
import { MAGIC, VERSION, crc32 } from "./wad.js";

const BLOCKS = 20, BLK = 0x30, KEEP = 0x2F;
const AREA = 0x4000, APP_AT = 0x120, APP_SLOT = 0x8DFBC;
export const KEY = 0x980F;

const u16 = (b, o) => b[o] | b[o + 1] << 8;
const u32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
const put16 = (b, o, v) => { b[o] = v & 255; b[o + 1] = v >>> 8 & 255; };
const put32 = (b, o, v) => { b[o] = v & 255; b[o + 1] = v >>> 8 & 255; b[o + 2] = v >>> 16 & 255; b[o + 3] = v >>> 24 & 255; };

const T16 = new Uint16Array(256);
for (let i = 0; i < 256; i++) { let c = i << 8; for (let k = 0; k < 8; k++) c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1; T16[i] = c & 0xFFFF; }
export function crc16(b, start = 0, end = b.length) {
  let c = 0;
  for (let i = start; i < end; i++) c = ((c << 8) & 0xFFFF) ^ T16[((c >> 8) ^ b[i]) & 255];
  return c;
}
/** JieLi ENC, in place (its own inverse) */
export function enc(b, off, size, key = 0xFFFF) {
  for (let i = 0; i < size; i++) {
    b[off + i] ^= key & 0xFF;
    key = ((key << 1) ^ (key & 0x8000 ? 0x1021 : 0)) & 0xFFFF;
  }
}
/** SFC: ENC per 32-byte block, the key mixed with the block's address in the area (in place, its own inverse) */
export function sfc(b, off, size, key) {
  for (let i = 0; i < size; i += 32) enc(b, off + i, Math.min(size - i, 32), (key ^ (i >>> 2)) & 0xFFFF);
}

export function productOf(raw) {
  let s = "";
  for (let i = 0; i < BLOCKS; i++) { const m = raw[i * BLK + KEEP]; if (m !== 0x7D) s += String.fromCharCode((m - i - 1) & 255); }
  return s;
}
export function logicalImage(raw) {
  const out = new Uint8Array(raw.length - BLOCKS);
  for (let i = 0; i < BLOCKS; i++) out.set(raw.subarray(i * BLK, i * BLK + KEEP), i * KEEP);
  out.set(raw.subarray(BLOCKS * BLK), BLOCKS * KEEP);
  return out;
}
function rawImage(image, product) {
  const out = new Uint8Array(image.length + BLOCKS);
  for (let i = 0; i < BLOCKS; i++) {
    out.set(image.subarray(i * KEEP, (i + 1) * KEEP), i * BLK);
    out[i * BLK + KEEP] = i < product.length ? (product.charCodeAt(i) + i + 1) & 255 : 0x7D;
  }
  out.set(image.subarray(BLOCKS * KEEP), BLOCKS * BLK);
  return out;
}

/** the image's files: [{name, off, size, crc, at (its list entry's offset)}], checked as tools/fm1_install.py
 * package_damage() checks them; throws what is wrong */
export function files(image) {
  if (image.length < 0x40) throw new Error("too short for a package");
  const hdr = image.slice(0, 0x40);
  enc(hdr, 0, 0x40);
  if (crc16(hdr, 2, 0x40) !== u16(hdr, 0)) throw new Error("not an FM-1 package (header CRC)");
  const n = u16(hdr, 8);
  if (n < 1 || n > 8 || image.length < 0x40 + 0x50 * n) throw new Error("not an FM-1 package (file list)");
  if (crc16(image, 0x40, 0x40 + 0x50 * n) !== u16(hdr, 2)) throw new Error("damaged package (file list CRC)");
  const out = [];
  for (let i = 0; i < n; i++) {
    const at = 0x40 + 0x50 * i, e = image.slice(at, at + 0x50);
    enc(e, 0, 0x50);
    let name = "";
    for (let k = 0x40; k < 0x50 && e[k]; k++) name += String.fromCharCode(e[k]);
    const f = { name, at, crc: u16(e, 4), off: u32(e, 8), size: u32(e, 12) };
    if (f.off + f.size > image.length) throw new Error(`damaged package (${name} cut short)`);
    if (crc16(image, f.off, f.off + f.size) !== f.crc) throw new Error(`damaged package (${name} CRC)`);
    out.push(f);
  }
  return out;
}

/** an opened package: {product, image (a copy), flash (its file entry), blk, wadAt (offset in the image) } */
export function open(raw) {
  const product = productOf(raw);
  if (!/^[^_]+_\d+$/.test(product)) throw new Error("not an FM-1 package");
  const image = logicalImage(raw);
  const flash = files(image).find(f => f.name === "flash.bin");
  if (!flash) throw new Error("no flash.bin in the package");
  const area = flash.off + AREA;
  const head = image.slice(area, area + 32);
  sfc(head, 0, 32, KEY);
  if (crc16(head, 2, 32) !== u16(head, 0)) throw new Error("not a Felucca package for this chip key (app area head)");
  const blk = u32(head, 8);
  if (blk < APP_AT + APP_SLOT || area + blk > flash.off + flash.size) throw new Error("the app area's size is wrong");
  const len = Math.ceil(blk / 32) * 32;
  const plain = image.slice(area, area + len);
  sfc(plain, 0, len, KEY);
  if (crc16(plain, 32, blk) !== u16(plain, 2)) throw new Error("damaged package (app area CRC)");
  let wadAt = -1;
  for (let o = APP_AT; o + 256 <= APP_AT + APP_SLOT; o += 4)
    if (u32(plain, o) === MAGIC && u16(plain, o + 4) === VERSION && u32(plain, o + 32) <= APP_AT + APP_SLOT - o) { wadAt = o; break; }
  if (wadAt < 0) throw new Error("no WAD block in this firmware: it is not a DOOMed build that takes one");
  return { product, image, flash, area, blk, plain, wadAt, cap: u32(plain, wadAt + 32) };
}

/** the firmware's own block (a view into the opened package) */
export function wadOf(pkg) { return pkg.plain.subarray(pkg.wadAt, pkg.wadAt + u32(pkg.plain, pkg.wadAt + 8)); }

/** the package with `blob` as its WAD block: a new .fwsc (Uint8Array) */
export function patch(pkg, blob) {
  if (blob.length > pkg.cap) throw new Error(`the WAD block is ${blob.length} B, the firmware has room for ${pkg.cap}`);
  if (u32(blob, 32) !== pkg.cap) throw new Error("the block was made for another capacity");
  const plain = pkg.plain.slice(), image = pkg.image.slice(), { blk, area, flash } = pkg;
  plain.fill(0xFF, pkg.wadAt, pkg.wadAt + pkg.cap);
  plain.set(blob, pkg.wadAt);
  // app.bin's entry (the first after the head), then the head over all the rest
  put16(plain, 34, crc16(plain, APP_AT, APP_AT + APP_SLOT));
  put16(plain, 32, crc16(plain, 34, 64));
  put16(plain, 2, crc16(plain, 32, blk));
  put16(plain, 0, crc16(plain, 2, 32));
  const ciph = plain.slice();
  sfc(ciph, 0, ciph.length, KEY);
  image.set(ciph, area);
  // flash.bin's CRC in the file list, the list's CRC and the header's
  const e = image.slice(flash.at, flash.at + 0x50);
  enc(e, 0, 0x50);
  put16(e, 4, crc16(image, flash.off, flash.off + flash.size));
  enc(e, 0, 0x50);
  image.set(e, flash.at);
  const hdr = image.slice(0, 0x40);
  enc(hdr, 0, 0x40);
  const n = u16(hdr, 8);
  put16(hdr, 2, crc16(image, 0x40, 0x40 + 0x50 * n));
  put16(hdr, 0, crc16(hdr, 2, 0x40));
  enc(hdr, 0, 0x40);
  image.set(hdr, 0);
  files(image);                                  // as the installer checks it
  return rawImage(image, pkg.product);
}

export { crc32 };
