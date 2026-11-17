#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Fetch two freely redistributable GENMIDI banks into .cache/genmidi/ (gitignored), for the build and the tests:
#   freedoom.op2   Freedoom's GENMIDI lump (BSD 3-clause), taken out of freedoom1.wad of the 0.13.0 release
#   dmxopl.op2     DMXOPL by sneakernets (MIT), the DMXOPL3 branch's GENMIDI.op2
# No GENMIDI data is in the repository. Then: ./build.sh GENMIDI=.cache/genmidi/freedoom.op2
set -e
cd "$(dirname "$0")/.."
D=.cache/genmidi
mkdir -p "$D"
if [ ! -f "$D/dmxopl.op2" ]; then
    curl -sSfL -o "$D/dmxopl.op2.part" https://raw.githubusercontent.com/sneakernets/DMXOPL/DMXOPL3/GENMIDI.op2
    mv "$D/dmxopl.op2.part" "$D/dmxopl.op2"
fi
if [ ! -f "$D/freedoom.op2" ]; then
    T=$(mktemp -d)
    trap 'rm -rf "$T"' EXIT
    curl -sSfL -o "$T/freedoom.zip" https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip
    python3 - "$T" <<'PY'
import sys, zipfile
from pathlib import Path
t = Path(sys.argv[1])
with zipfile.ZipFile(t / "freedoom.zip") as z:
    name = next(n for n in z.namelist() if n.endswith("/freedoom1.wad") or n == "freedoom1.wad")
    (t / "freedoom1.wad").write_bytes(z.read(name))
PY
    python3 tools/genmidi2c.py "$T/freedoom1.wad" --lump "$D/freedoom.op2"
fi
for f in freedoom dmxopl; do python3 tools/genmidi2c.py "$D/$f.op2" --info | head -1; done
