#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The documentation's screenshots, from the host simulator (tests/host.c) with Freedoom's bank and face:
#   docs/img/start-NAME.png  docs/MANUAL.md's "Getting started": tests/script_start.txt, a screen at each
#                            "# shot NAME at MS" line, at 2x
#   docs/views.png           the README's strip: tests/script_seq.txt at 1200, 3450, 4000 and 8100 ms (EDIT, the
#                            grid, the scope, the menu), side by side at 2x
#
#   tools/manual_shots.sh    (after tests/run_host.sh, which makes build/gen/; needs Pillow, and
#                            tools/get_genmidi.sh for .cache/genmidi/freedoom.op2 and .cache/freedoom/freedoom1.wad)
#
# Only Freedoom's data (BSD-3-Clause) goes into the pictures: Doom's face and patch names from id Software's WADs
# must not end up in the repository.
set -e
cd "$(dirname "$0")/.."
BANK=.cache/genmidi/freedoom.op2
WAD=.cache/freedoom/freedoom1.wad
[ -f build/gen/art.h ] || { echo "manual_shots: run tests/run_host.sh first (it makes build/gen/)" >&2; exit 2; }
[ -f "$BANK" ] && [ -f "$WAD" ] || { echo "manual_shots: run tools/get_genmidi.sh first (Freedoom's bank and WAD)" >&2; exit 2; }
OUT=build/host/manual
rm -rf "$OUT" && mkdir -p "$OUT/gen" "$OUT/slots" "$OUT/seqslots" docs/img
# a simulator of its own: Freedoom's bank and face in the WAD block, the rest of build/gen/ as run_host.sh made it
python3 tools/wadblob.py --genmidi "$BANK" --face "$WAD" -o "$OUT/gen/wadblob.bin" --c "$OUT/gen/wadblob.h" > /dev/null
cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER=\"${APP_VER:-dev}\" -DDBOPL2_SCOPE_N=512 \
   -Ifirmware/src -Ifirmware/gen -I"$OUT/gen" -Ibuild/gen -o "$OUT/doomed" firmware/src/doomed.c firmware/src/dbopl2.c
SHOTS=$(sed -n 's/^# shot \([^ ]*\) at \([0-9]*\)$/\2:\1/p' tests/script_start.txt)
MS=$(echo "$SHOTS" | cut -d: -f1 | paste -sd, -)
HOST_SLOTS="$OUT/slots/slot" HOST_SHOTS="$MS" "$OUT/doomed" "$OUT/s" tests/script_start.txt > "$OUT/run.txt" || {
  grep FAIL "$OUT/run.txt" >&2; echo "manual_shots: tests/script_start.txt failed" >&2; exit 1; }
VIEWS=1200,3450,4000,8100
HOST_SLOTS="$OUT/seqslots/slot" HOST_SHOTS="$VIEWS" "$OUT/doomed" "$OUT/v" tests/script_seq.txt > "$OUT/seq.txt" || {
  grep FAIL "$OUT/seq.txt" >&2; echo "manual_shots: tests/script_seq.txt failed" >&2; exit 1; }
python3 - "$OUT" "$VIEWS" $SHOTS <<'PY'
import sys
from PIL import Image
out, views = sys.argv[1], sys.argv[2].split(",")
for pair in sys.argv[3:]:
    ms, name = pair.split(":")
    Image.open(f"{out}/s-{ms}.ppm").resize((480, 480), Image.NEAREST).save(f"docs/img/start-{name}.png", optimize=True)
    print(f"docs/img/start-{name}.png")
gap = 10
strip = Image.new("RGB", (480 * len(views) + gap * (len(views) - 1), 480), (255, 255, 255))
for i, ms in enumerate(views):
    strip.paste(Image.open(f"{out}/v-{ms}.ppm").resize((480, 480), Image.NEAREST), (i * (480 + gap), 0))
strip.save("docs/views.png", optimize=True)
print("docs/views.png")
PY
