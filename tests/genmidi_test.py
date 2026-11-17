#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""tools/genmidi2c.py: a made-up lump (no real GENMIDI data is in the repository) as a bare file, in a PWAD and as the
second GENMIDI of an IWAD, the table it writes, and what it must refuse. Then the two free banks, when
tools/get_genmidi.sh has fetched them (.cache/genmidi/): Freedoom's and DMXOPL.

  tests/genmidi_test.py OUTDIR
"""
import random
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import genmidi2c as G  # noqa: E402

out = Path(sys.argv[1] if len(sys.argv) > 1 else "build/host")
out.mkdir(parents=True, exist_ok=True)
bad = []
n = 0


def ok(cond, what):
    global n
    n += 1
    if not cond:
        bad.append(what)


def lump(seed=1):
    r = random.Random(seed)
    body = bytes(r.randrange(256) for _ in range(G.N_INSTR * G.INSTR_LEN))
    names = b"".join((b"Instr %03d" % i).ljust(G.NAME_LEN, b"\0") for i in range(G.N_INSTR))
    return G.HEADER + body + names


def wad(kind, lumps):
    data, d = b"", b""
    for name, body in lumps:
        d += struct.pack("<II8s", 12 + len(data), len(body), name)
        data += body
    return kind + struct.pack("<II", len(lumps), 12 + len(data)) + data + d


def run(path, *args):
    return subprocess.run([sys.executable, str(ROOT / "tools" / "genmidi2c.py"), str(path), *args], capture_output=True, text=True)


def put(name, data):
    p = out / name
    p.write_bytes(data)
    return p


good = lump()
other = lump(2)
bare = put("gm_good.op2", good)
r = run(bare)
ok(r.returncode == 0 and "static const uint8_t GENMIDI_INSTR[175][36]" in r.stdout, "a bare lump gives the table")
rows = re.findall(r"^    \{((?:0x[0-9a-f]{2},?){36})\},", r.stdout, re.M)
ok(len(rows) == 175, f"175 instrument rows (got {len(rows)})")
if len(rows) == 175:
    got = bytes(int(x, 16) for row in rows for x in row.split(","))
    ok(got == good[8:8 + 175 * 36], "the table's bytes are the lump's")
ok(r.stdout.count('    "Instr ') == 175 and '"Instr 174",' in r.stdout, "175 names")
r = run(put("gm_noname.op2", good[:8 + 175 * 36 + 32 * 9] + bytes(32) + good[8 + 175 * 36 + 32 * 10:]))
ok(r.returncode == 0 and '    "Glockenspiel",' in r.stdout and r.stdout.count('    "Instr ') == 174, "an unnamed instrument gets General MIDI's name")
r = run(put("gm_pwad.wad", wad(b"PWAD", [(b"D_E1M1", b"x" * 33), (b"GENMIDI", good), (b"DMXGUS", b"y" * 7)])))
ok(r.returncode == 0 and len(re.findall(r"^    \{0x", r.stdout, re.M)) == 175, "the lump out of a PWAD")
r1 = run(put("gm_iwad.wad", wad(b"IWAD", [(b"GENMIDI", other), (b"genmidi\0", good)])), "--lump", str(out / "gm_out.op2"))
ok(r1.returncode == 0 and (out / "gm_out.op2").read_bytes() == good, "two GENMIDI lumps: the last one, whatever its case")
h = out / "gm_table.h"
r = run(bare, "-o", str(h))
ok(r.returncode == 0 and h.exists(), "-o writes the header")
if h.exists():
    c = out / "gm_table.c"
    c.write_text('#include "gm_table.h"\n#include <stdio.h>\nint main(void){unsigned s=0,i,j;for(i=0;i<GENMIDI_N;i++)for(j=0;j<GENMIDI_INSTR_LEN;j++)'
                 's+=GENMIDI_INSTR[i][j];printf("%u %s\\n",s,GENMIDI_NAME[174]);return 0;}\n')
    cc = subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-o", str(out / "gm_table"), str(c)], capture_output=True, text=True)
    ok(cc.returncode == 0, "the header compiles without a warning: " + cc.stderr[:200])
    if cc.returncode == 0:
        t = subprocess.run([str(out / "gm_table")], capture_output=True, text=True).stdout.split()
        ok(t == [str(sum(good[8:8 + 175 * 36])), "Instr", "174"], f"the compiled table sums to the lump's bytes ({t})")

for name, data, want in [
    ("gm_badhead.op2", b"#OPL_XX#" + good[8:], '"#OPL_II#" header'),
    ("gm_short.op2", good[:-1], "11907 bytes"),
    ("gm_long.op2", good + b"\0", "11909 bytes"),
    ("gm_174.op2", good[:8 + 174 * 68], "174 instruments"),
    ("gm_empty.op2", b"", "header"),
    ("gm_nolump.wad", wad(b"PWAD", [(b"D_E1M1", b"x" * 40)]), "no GENMIDI lump"),
    ("gm_cutdir.wad", wad(b"PWAD", [(b"GENMIDI", good)])[:-8], "runs past the end"),
    ("gm_cutlump.wad", b"PWAD" + struct.pack("<II", 1, 12) + struct.pack("<II8s", 28, 11908, b"GENMIDI"), "runs past the end"),
    ("gm_wadbad.wad", wad(b"IWAD", [(b"GENMIDI", b"#OPL_II#" + b"\0" * 100)]), "108 bytes"),
]:
    r = run(put(name, data))
    ok(r.returncode == 1 and want in r.stderr and not r.stdout, f"{name} refused with '{want}' (rc {r.returncode}: {r.stderr.strip()[:120]})")
r = run(out / "gm_no_such_file.op2")
ok(r.returncode == 1 and "gm_no_such_file.op2" in r.stderr, "a missing file is refused")

real = 0
for name in ("freedoom.op2", "dmxopl.op2"):
    p = ROOT / ".cache" / "genmidi" / name
    if p.exists():
        real += 1
        r = run(p)
        ok(r.returncode == 0 and len(re.findall(r"^    \{0x", r.stdout, re.M)) == 175, f"{name}: 175 instruments")
        ins = G.instruments(G.load(p))
        ok(all(nm for _, nm in ins), f"{name}: every instrument has a name (General MIDI's where the lump has none)")
for b in bad:
    print("FAIL: genmidi2c:", b, file=sys.stderr)
if bad:
    sys.exit(1)
print(f"genmidi2c: {n} checks passed (a made-up lump bare and in WADs, 10 refusals"
      + (f", {real} real bank{'s' if real > 1 else ''} from .cache/genmidi)" if real else "; no real bank in .cache/genmidi: tools/get_genmidi.sh)"))
