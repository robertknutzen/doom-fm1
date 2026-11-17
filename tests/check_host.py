#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What tests/run_host.sh checks of the simulator's default run (build/host/doomed.wav, doomed-<ms>.ppm): the
screen is drawn, the battery icon is where it belongs, the sound is there. The screens become PNGs."""
import array
import sys
import wave
from pathlib import Path

from PIL import Image

bad = []


def check(ok, what):
    if not ok:
        bad.append(what)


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

# the sound: 6.5 s of the default script (tests/host.c end_ms): keys held 0.2-1.5 s and 2.7-3.4 s, a MIDI note
# 1.7-2.3 s, nothing held from 3.4 s on
w = wave.open("build/host/doomed.wav")
check((w.getnchannels(), w.getsampwidth(), w.getframerate()) == (2, 2, 44100), "WAV is not 16-bit stereo 44.1 kHz")
check(w.getnframes() >= 44100 * 6, f"WAV is {w.getnframes()} frames, want 6.5 s")
s = array.array("h", w.readframes(w.getnframes()))
peak = max(map(abs, s), default=0)
check(peak > 1000, f"WAV is silent (peak {peak})")


def apeak(t0, t1):
    return max(map(abs, s[int(t0 * 44100) * 2:int(t1 * 44100) * 2]), default=0)


check(apeak(0.0, 0.19) == 0, f"sound before the first key (peak {apeak(0.0, 0.19)})")
check(apeak(0.3, 1.4) > 1000, f"the held keys are not heard (peak {apeak(0.3, 1.4)})")
check(apeak(1.8, 2.2) > 500, f"the MIDI note is not heard (peak {apeak(1.8, 2.2)})")

for p in sorted([*Path("build/host").glob("doomed-*.ppm"), *Path("build/host").glob("seq-*.ppm"), *Path("build/host").glob("mix-*.ppm")]):
    Image.open(p).resize((480, 480), Image.NEAREST).save(p.with_suffix(".png"))
    p.unlink()
    print("screen ->", p.with_suffix(".png"))
for b in bad:
    print("FAIL:", b, file=sys.stderr)
if bad:
    sys.exit(1)
print("checks passed: screen, battery icon, sound (peak %d)" % peak)
