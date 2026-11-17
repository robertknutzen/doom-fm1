#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# References for the host tests, fetched into .cache/ (gitignored); tests/run_host.sh uses them when they are there:
#   .cache/chocolate-doom   Chocolate Doom's source: tests/chocolate_ref.c compiles its src/i_oplmusic.c and
#                           opl/opl.c, unmodified, as the reference DOOMed's voice engine is compared with
#   .cache/dbopl            the original dbopl (DOSBox's OPL emulator as Chocolate Doom 2.2.1 carried it):
#                           tests/dbcmp.c runs the firmware's OPL core in lockstep with it
set -e
cd "$(dirname "$0")/.."
mkdir -p .cache/dbopl
[ -d .cache/chocolate-doom ] || git clone -q --depth 1 https://github.com/chocolate-doom/chocolate-doom.git .cache/chocolate-doom
for f in dbopl.c dbopl.h; do
    if [ ! -f ".cache/dbopl/$f" ]; then
        curl -sSfL -o ".cache/dbopl/$f.part" "https://raw.githubusercontent.com/chocolate-doom/chocolate-doom/chocolate-doom-2.2.1/opl/$f"
        mv ".cache/dbopl/$f.part" ".cache/dbopl/$f"
    fi
done
git -C .cache/chocolate-doom log -1 --format='chocolate-doom %h %cs'
