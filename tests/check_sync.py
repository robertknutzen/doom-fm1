# SPDX-License-Identifier: GPL-3.0-only
"""tests/run_host.sh, after tests/script_sync.txt: PO SYNC's pulses in the jack's left channel (build/host/sync-jack.wav).
PLAY at 1.0 s, stop at 3.0 s, PO SYNC off at 3.5 s, then played again 3.6 .. 4.5 s: at 120 BPM a pulse every 250 ms,
4.3 ms high, written negative (the FM-1's output inverts), from the first step; nothing while stopped, nothing once it is off; the USB audio (sync.wav) has none."""
import struct
import sys
import wave

def left(path):
    w = wave.open(path)
    fs, n = w.getframerate(), w.getnframes()
    d = struct.unpack("<%dh" % (2 * n), w.readframes(n))
    return fs, d[0::2], d[1::2]

fs, jl, jr = left("build/host/sync-jack.wav")
_, ul, ur = left("build/host/sync.wav")
bad = []
edges, widths, k = [], [], 0
while k < len(jl):
    if jl[k] < -30000 and (k == 0 or jl[k - 1] >= -30000):
        e = k
        while k < len(jl) and jl[k] < -30000: k += 1
        edges.append(e); widths.append(k - e)
    else:
        k += 1
t = [e / fs for e in edges]
if not t or not 0.99 <= t[0] < 1.05: bad.append("the first pulse at %s s, not with PLAY (1.0 s)" % (t[:1],))
if any(x > 3.05 for x in t): bad.append("pulses after the stop / with PO SYNC off: %s" % [round(x, 3) for x in t if x > 3.05])
gaps = [b - a for a, b in zip(edges, edges[1:])]
if len(edges) != 8: bad.append("%d pulses in 1.0 .. 3.0 s, not 8" % len(edges))
if any(abs(g - fs // 4) > 1 for g in gaps): bad.append("pulse spacing %s frames, not %d" % (sorted(set(gaps)), fs // 4))
if any(abs(wd - 190) > 1 for wd in widths): bad.append("pulse widths %s frames, not 190 (4.3 ms)" % sorted(set(widths)))
if any(x != y for x, y in zip(ul, ur)): bad.append("the USB audio is not the same on both channels")
if jr != ur: bad.append("the jack's right channel is not the mix")
for b in bad: print("FAIL:", b)
if bad: sys.exit(1)
print("check_sync: %d pulses, %d frames apart, %d wide" % (len(edges), gaps[0], widths[0]))
