#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Fetch two freely redistributable GENMIDI banks into .cache/genmidi/ (gitignored), for the build and the tests:
#   freedoom.op2   Freedoom's GENMIDI lump (BSD 3-clause), taken out of freedoom1.wad of the 0.13.0 release
#   dmxopl.op2     DMXOPL by sneakernets (MIT), the DMXOPL3 branch's GENMIDI.op2
# and Freedoom's whole WAD into .cache/freedoom/ (freedoom1.wad and its COPYING.txt), for SFX= (its sound effects,
# BSD 3-clause: a release may carry them).
# No GENMIDI data is in the repository. Then: ./build.sh GENMIDI=.cache/genmidi/freedoom.op2
set -e
cd "$(dirname "$0")/.."
D=.cache/genmidi
mkdir -p "$D"
if [ ! -f "$D/dmxopl.op2" ]; then
    curl -sSfL -o "$D/dmxopl.op2.part" https://raw.githubusercontent.com/sneakernets/DMXOPL/DMXOPL3/GENMIDI.op2
    mv "$D/dmxopl.op2.part" "$D/dmxopl.op2"
fi
F=.cache/freedoom
if [ ! -f "$D/freedoom.op2" ] || [ ! -f "$F/freedoom1.wad" ]; then
    T=$(mktemp -d)
    trap 'rm -rf "$T"' EXIT
    curl -sSfL -o "$T/freedoom.zip" https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip
    mkdir -p "$F"
    python3 - "$T" "$F" <<'PY'
import sys, zipfile
from pathlib import Path
t, f = Path(sys.argv[1]), Path(sys.argv[2])
with zipfile.ZipFile(t / "freedoom.zip") as z:
    name = next(n for n in z.namelist() if n.endswith("/freedoom1.wad") or n == "freedoom1.wad")
    (f / "freedoom1.wad").write_bytes(z.read(name))
    lic = next((n for n in z.namelist() if n.upper().endswith("COPYING.TXT")), None)
    if lic:
        (f / "COPYING.txt").write_bytes(z.read(lic))
PY
    python3 tools/genmidi2c.py "$F/freedoom1.wad" --lump "$D/freedoom.op2"
fi
for f in freedoom dmxopl; do python3 tools/genmidi2c.py "$D/$f.op2" --info | head -1; done
