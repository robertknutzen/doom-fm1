#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run firmware/src/doomed.c on this computer (tests/host.c): build/host/doomed.wav and the screens as PNG.
# Then check them, so a drawing or sound regression fails here (exit 1) instead of passing silently.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/host
rm -f build/host/doomed-*.ppm build/host/doomed-*.png build/host/doomed.wav
HOST_CC="cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER=\"${APP_VER:-dev}\" -DDBOPL2_SCOPE_N=512 -Ifirmware/src -Ifirmware/gen"
$HOST_CC -o build/host/doomed firmware/src/doomed.c firmware/src/dbopl2.c
build/host/doomed build/host/doomed
# the update path from felucca-bsp (ota.c, the update loader) with a package made in the test: the identity, the
# firmware's own frames, an install that keeps the project slots and the settings, refusals before any erase
cc -O2 -Wall -Wno-unused-function -o build/host/loader_test tests/loader_test.c
build/host/loader_test
# the flash parts accepted (flash_id.h), and no bare ID comparison left in the platform or the rescue
cc -O2 -Wall -Ifirmware/src -o build/host/flash_id_test tests/flash_id_test.c
build/host/flash_id_test
if grep -n '== 0x856014' firmware/src/platform.c firmware/src/recovery.c; then echo "bare flash ID comparison"; exit 1; fi
python3 - <<'PY'
import array, sys, wave
from pathlib import Path
from PIL import Image

bad = []
def check(ok, what):
    if not ok: bad.append(what)

def rgb(r, g, b):                       # RGB() in gfx.c, then RGB565 -> 8 bit as host.c writes the PPM
    c = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
    return ((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)
BLACK, MUTE, TXT = (0, 0, 0), rgb(110, 110, 110), rgb(220, 220, 220)   # C_BLACK, C_MUTE, C_TXT

# the screen at 3000 ms (tests/host.c SHOT): something drawn, and the battery icon (doomed.c batt_draw at
# x 225, y 5) with the 2 bars of 3 that host.c's stand-in count, HOST_BATT 575, gives
p = Path("build/host/doomed-3000.ppm")
check(p.exists(), "no screen at 3000 ms")
if p.exists():
    im = Image.open(p).convert("RGB")
    check(len(im.getcolors(240 * 240)) > 2, "screen at 3000 ms is blank")
    for xy, want, what in [((225, 5), MUTE, "icon body"), ((236, 8), MUTE, "icon terminal"),
                           ((227, 8), TXT, "bar 1"), ((230, 8), TXT, "bar 2"), ((233, 8), BLACK, "bar 3 off")]:
        got = im.getpixel(xy)
        check(got == want, f"battery {what} at {xy}: {got}, want {want}")

# the sound: 6.5 s of the default script (tests/host.c end_ms)
w = wave.open("build/host/doomed.wav")
check((w.getnchannels(), w.getsampwidth(), w.getframerate()) == (2, 2, 44100), "WAV is not 16-bit stereo 44.1 kHz")
check(w.getnframes() >= 44100 * 6, f"WAV is {w.getnframes()} frames, want 6.5 s")
s = array.array("h", w.readframes(w.getnframes()))
peak = max(map(abs, s), default=0)

for p in sorted(Path("build/host").glob("doomed-*.ppm")):
    Image.open(p).resize((480, 480), Image.NEAREST).save(p.with_suffix(".png"))
    p.unlink()
    print("screen ->", p.with_suffix(".png"))
for b in bad: print("FAIL:", b, file=sys.stderr)
if bad: sys.exit(1)
print("checks passed: screen, battery icon, sound file (peak %d)" % peak)
PY
