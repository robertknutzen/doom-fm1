#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The screenshots of docs/MANUAL.md's "Getting started": tests/script_start.txt run in the host simulator
# (tests/host.c), a screen taken at each "# shot NAME at MS" line, written as docs/img/start-NAME.png at 2x.
#
#   tools/manual_shots.sh            (after tests/run_host.sh, which builds build/host/doomed; needs Pillow)
#
# The simulator's bank is whichever build/gen/genmidi.h run_host.sh last made: use a free bank
# (.cache/genmidi/freedoom.op2) so the published pictures carry only redistributable patch names.
set -e
cd "$(dirname "$0")/.."
[ -x build/host/doomed ] || { echo "manual_shots: run tests/run_host.sh first (it builds build/host/doomed)" >&2; exit 2; }
SHOTS=$(sed -n 's/^# shot \([^ ]*\) at \([0-9]*\)$/\2:\1/p' tests/script_start.txt)
MS=$(echo "$SHOTS" | cut -d: -f1 | paste -sd, -)
OUT=build/host/manual
rm -rf "$OUT" && mkdir -p "$OUT/slots" docs/img
HOST_SLOTS="$OUT/slots/slot" HOST_SHOTS="$MS" build/host/doomed "$OUT/s" tests/script_start.txt > "$OUT/run.txt" || {
  grep FAIL "$OUT/run.txt" >&2; echo "manual_shots: tests/script_start.txt failed" >&2; exit 1; }
python3 - "$OUT" $SHOTS <<'PY'
import sys
from PIL import Image
out = sys.argv[1]
for pair in sys.argv[2:]:
    ms, name = pair.split(":")
    Image.open(f"{out}/s-{ms}.ppm").resize((480, 480), Image.NEAREST).save(f"docs/img/start-{name}.png", optimize=True)
    print(f"docs/img/start-{name}.png")
PY
