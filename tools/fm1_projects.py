#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Back up and restore DOOMed's projects over USB-MIDI, and build them into a firmware.

  tools/fm1_projects.py list                          the six slots: used or empty, and the flash chip
  tools/fm1_projects.py backup [SLOT ...] [-o DIR]    used slots (or these) -> DIR/slotN.dmp (DIR: projects/)
  tools/fm1_projects.py restore FILE SLOT [--yes]     FILE into slot SLOT (1-6); asks before replacing a used one
  tools/fm1_projects.py clear SLOT ... [--yes]        empties those slots (1-6); asks first unless --yes
  tools/fm1_projects.py header FILE ... -o OUT.h      the files as a C header for the build (PROJECT=)

A .dmp file is a slot exactly as the FM-1's flash holds it: a 16-byte header (magic "DMPG", the project's length,
its CRC-32, a version), then the project. The host simulator's slot files (HOST_SLOTS) are the same. A restore
writes the slot as SAVE does: the sound stops for about half a second; the project playing stays until you load
the slot. Built in with ./build.sh ... PROJECT=a.dmp[,b.dmp ...], the files go to slots 1, 2, ... at power-on, each
only when its slot is empty, and with no project loaded the first becomes the current one.

The FM-1 must run DOOMed (FM-1_95x). Needs mido with python-rtmidi (as tools/fm1_install.py). --port NAME picks
the MIDI port when there are several.
"""
import argparse
import struct
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fm1_install as fi  # noqa: E402

INFO, READ, WRITE, COMMIT, CLEAR = 0x60, 0x61, 0x62, 0x63, 0x64
MAGIC, HDR, CHUNK = 0x47504D44, 16, 256
STATUS = {1: "bad request", 2: "slot empty", 3: "not a project of this firmware (wrong size or CRC)",
          4: "the flash write failed"}


class ProjectError(Exception):
    pass


# ------------------------------------------------------------ the files ---

def check_image(d, size=None):
    """a slot image -> the project's length; ProjectError if it is not one (of size bytes, when given)"""
    if len(d) < HDR:
        raise ProjectError("too short for a project")
    magic, n, crc, _ = struct.unpack("<IIII", d[:HDR])
    if magic != MAGIC:
        raise ProjectError("not a DOOMed project (no DMPG header)")
    if len(d) < HDR + n:
        raise ProjectError(f"cut off: {len(d) - HDR} of {n} bytes")
    if zlib.crc32(d[HDR:HDR + n]) != crc:
        raise ProjectError("CRC mismatch: the file is damaged")
    if size is not None and n != size:
        raise ProjectError(f"a project of {n} bytes; this firmware's are {size} (made by another version)")
    return n


def zero_rle(d):
    """[literal count u16][literals][zero count u16] ... : a project is mostly zeros"""
    out, i = bytearray(), 0
    while i < len(d):
        j = i
        while j < len(d) and j - i < 0xFFFF and not (d[j] == 0 and d[j + 1:j + 4] == b"\0\0\0"):
            j += 1
        out += struct.pack("<H", j - i) + d[i:j]
        k = j
        while k < len(d) and k - j < 0xFFFF and d[k] == 0:
            k += 1
        out += struct.pack("<H", k - j)
        i = k
    return bytes(out)


def zero_unrle(z):
    out, i = bytearray(), 0
    while i < len(z):
        n = struct.unpack_from("<H", z, i)[0]; i += 2
        out += z[i:i + n]; i += n
        out += bytes(struct.unpack_from("<H", z, i)[0]); i += 2
    return bytes(out)


def c_header(files):
    out = ["/* projects built in (build PROJECT=, tools/fm1_projects.py header): slot 1, 2, ... at power-on when empty."
           " A project's bytes compressed: [literals u16][literals][zeros u16] ... */",
           f"#define SHIPPED_N {len(files)}u"]
    size = None
    for k, f in enumerate(files):
        d = Path(f).read_bytes()
        n = check_image(d)
        if size is not None and n != size:
            raise ProjectError(f"{f}: {n} bytes, the others {size}")
        size = n
        img = d[:HDR + n]
        z = zero_rle(img)
        assert zero_unrle(z) == img
        out.append(f"/* slot {k + 1}: {Path(f).name}, {len(img)} B as {len(z)} */")
        out.append(f"static const uint8_t SHIPPED_{k}[{len(z)}] = {{")
        for i in range(0, len(z), 24):
            out.append("    " + ", ".join(str(b) for b in z[i:i + 24]) + ",")
        out.append("};")
    out.append(f"#define SHIPPED_PRJ_SIZE {size}u")
    out.append("static const uint8_t *const SHIPPED[] = { " + ", ".join(f"SHIPPED_{k}" for k in range(len(files))) + " };")
    out.append("static const uint16_t SHIPPED_ZLEN[] = { " + ", ".join(f"sizeof SHIPPED_{k}" for k in range(len(files))) + " };")
    return "\n".join(out) + "\n"


# ------------------------------------------------------------- the wire ---

def frame(cmd, body):
    """F0 pack7(00 59 cmd len24 body ~sum(body)) F7: the updater's framing, which DOOMed's own commands use"""
    n = len(body)
    m = bytes([0, 0x59, cmd, n & 0xFF, (n >> 8) & 0xFF, n >> 16]) + bytes(body) + bytes([~sum(body) & 0xFF])
    return b"\xF0" + fi.pack7(m) + b"\xF7"


def parse(pkt, cmd):
    """a reply packet -> its body, or None if it is not cmd's (or damaged)"""
    if len(pkt) < 2 or pkt[0] != 0xF0 or pkt[-1] != 0xF7:
        return None
    u = fi.unpack7(pkt[1:-1])
    if len(u) < 7 or u[:3] != bytes([0, 0x59, cmd]):
        return None
    n = u[3] | u[4] << 8 | u[5] << 16
    if len(u) < 7 + n or ~sum(u[6:6 + n]) & 0xFF != u[6 + n]:
        return None
    return u[6:6 + n]


def read_body(slot, off, n):
    return struct.pack("<BIH", slot, off, n)


def write_body(slot, off, data):
    return struct.pack("<BI", slot, off) + bytes(data)


def parse_info(b):
    """-> (slots, project size, [used])"""
    if len(b) < 7 or b[0] != 1:
        raise ProjectError("the FM-1 answered INFO oddly: is it running DOOMed?")
    return b[1], struct.unpack_from("<I", b, 2)[0], [bool(b[6] >> i & 1) for i in range(b[1])]


FLASH_PARTS = {0x856014: "Puya P25Q80", 0xB36014: "UC25HQ80"}


def flash_of(b):
    """the flash chip an INFO reply names: "UC25HQ80 (0xb36014)", or None from a DOOMed that does not report it"""
    if len(b) < 10:
        return None
    jedec = b[7] | b[8] << 8 | b[9] << 16
    if not jedec:
        return "not reported (host simulator)"
    return f"{FLASH_PARTS.get(jedec, 'unknown part')} ({jedec:#08x})"


class Link:
    def __init__(self, link):
        self.link = link
        self.flash = None

    def ask(self, cmd, body, timeout=2.0, tries=3):
        for _ in range(tries):
            self.link.drain()
            if not self.link.send(frame(cmd, body)):
                raise ProjectError("the FM-1 went away")
            end = time.monotonic() + timeout
            while (left := end - time.monotonic()) > 0:
                p = self.link.read(left)
                if p is None:
                    break
                b = parse(p, cmd)
                if b is not None:
                    return b
        raise ProjectError(f"no answer to command {cmd:#x}: is the FM-1 running a DOOMed with project backup?")

    def info(self):
        b = self.ask(INFO, b"")
        self.flash = flash_of(b)
        return parse_info(b)

    def read_slot(self, slot, size):
        img = bytearray()
        total = HDR + size
        while len(img) < total:
            n = min(CHUNK, total - len(img))
            b = self.ask(READ, read_body(slot, len(img), n))
            if b[0]:
                raise ProjectError(f"slot {slot + 1}: {STATUS.get(b[0], b[0])}")
            if struct.unpack_from("<I", b, 2)[0] != len(img) or len(b) != 6 + n:
                raise ProjectError("a reply for another part of the slot")
            img += b[6:]
        check_image(img, size)
        return bytes(img)

    def write_slot(self, slot, img, progress=None):
        for off in range(0, len(img), CHUNK):
            b = self.ask(WRITE, write_body(slot, off, img[off:off + CHUNK]))
            if b[0]:
                raise ProjectError(f"write: {STATUS.get(b[0], b[0])}")
            if progress:
                progress(off + CHUNK, len(img))
        b = self.ask(COMMIT, bytes([slot]), timeout=5.0, tries=1)
        if b[0]:
            raise ProjectError(f"slot {slot + 1}: {STATUS.get(b[0], b[0])}")

    def clear_slot(self, slot):
        try:
            b = self.ask(CLEAR, bytes([slot]), timeout=5.0, tries=1)
        except ProjectError:
            raise ProjectError("no answer to CLEAR: a DOOMed older than CLEAR SLOT does not know it; install a newer "
                               "one, or use CLEAR SLOT in its menu if it has one") from None
        if b[0]:
            raise ProjectError(f"slot {slot + 1}: {STATUS.get(b[0], b[0])}")


def connect(port):
    up = fi.Updater(fi.MidoBackend(), port)
    dev = up.find()
    if not dev:
        raise ProjectError("FM-1 not found (USB data cable? another app using it?)")
    if not dev.id.text.startswith("FM-1_95"):
        dev.link.close()
        raise ProjectError(f"the FM-1 runs {dev.id.text}, not DOOMed")
    return dev


# -------------------------------------------------------------- the CLI ---

def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--port", help="the MIDI port (part of its name)")
    sub = ap.add_subparsers(dest="what", required=True)
    sub.add_parser("list")
    b = sub.add_parser("backup")
    b.add_argument("slot", nargs="*", type=int, help="1-6 (default: every used slot)")
    b.add_argument("-o", "--out", default="projects", help="directory (default: projects/)")
    r = sub.add_parser("restore")
    r.add_argument("file")
    r.add_argument("slot", type=int)
    r.add_argument("--yes", action="store_true", help="replace a used slot without asking")
    c = sub.add_parser("clear")
    c.add_argument("slot", nargs="+", type=int)
    c.add_argument("--yes", action="store_true", help="clear used slots without asking")
    h = sub.add_parser("header")
    h.add_argument("file", nargs="+")
    h.add_argument("-o", "--out", required=True)
    a = ap.parse_args()
    try:
        if a.what == "header":
            Path(a.out).write_text(c_header(a.file))
            print(f"fm1_projects: {len(a.file)} project(s) -> {a.out}")
            return 0
        if a.what == "restore":
            img = Path(a.file).read_bytes()
            check_image(img)
            if not 1 <= a.slot <= 6:
                raise ProjectError("SLOT is 1-6")
        if a.what == "clear" and not all(1 <= x <= 6 for x in a.slot):
            raise ProjectError("SLOT is 1-6")
        dev = connect(a.port)
        try:
            link = Link(dev.link)
            slots, size, used = link.info()
            if a.what == "list":
                print(f"flash: {link.flash or 'not reported (a DOOMed before the flash-ID INFO)'}")
                for i in range(slots):
                    print(f"slot {i + 1}: {'used' if used[i] else 'empty'}")
            elif a.what == "backup":
                want = [s - 1 for s in a.slot] or [i for i in range(slots) if used[i]]
                Path(a.out).mkdir(parents=True, exist_ok=True)
                for i in want:
                    if not 0 <= i < slots or not used[i]:
                        print(f"slot {i + 1}: empty, skipped")
                        continue
                    f = Path(a.out) / f"slot{i + 1}.dmp"
                    f.write_bytes(link.read_slot(i, size))
                    print(f"slot {i + 1} -> {f}")
            elif a.what == "clear":
                for x in sorted(set(a.slot)):
                    if not used[x - 1]:
                        print(f"slot {x}: already empty")
                        continue
                    if not a.yes and input(f"slot {x} holds a project: clear it? Back it up first if you want it "
                                           "(backup). [y/N] ").strip().lower() != "y":
                        print(f"slot {x}: kept")
                        continue
                    link.clear_slot(x - 1)
                    print(f"slot {x}: cleared")
            else:
                check_image(img, size)
                if used[a.slot - 1] and not a.yes:
                    if input(f"slot {a.slot} holds a project: replace it? [y/N] ").strip().lower() != "y":
                        print("cancelled")
                        return 1
                link.write_slot(a.slot - 1, img[:HDR + size],
                                lambda done, total: print(f"\rwriting {min(done, total) * 100 // total:3d}%", end=""))
                print(f"\n{a.file} -> slot {a.slot}")
        finally:
            dev.link.close()
    except (ProjectError, OSError) as e:
        print(f"fm1_projects: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
