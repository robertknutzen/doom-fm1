#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes tests/phrases/steal.txt: more notes than the chip has voices."""
print("""# more notes than voices: twelve held notes on two channels, then drums under a held chord. The rules here are
# DOOMed's (firmware/src/oplvoice.c), not DMX's, so this phrase is not compared with Chocolate Doom.
# (tests/make_steal_phrase.py wrote this file.)
0    prog 1 81
0    prog 2 89""")
t = 0
for i in range(12):
    print(f"{t:<5d}on  {1 + i % 2} {48 + 2 * i} 100")
    t += 100
for i in range(12):
    print(f"{t:<5d}off {1 + i % 2} {48 + 2 * i}")
t += 200
for i in range(5):
    print(f"{t:<5d}on  1 {60 + 3 * i} 100")
for i in range(8):
    for d in (36, 42, 49, 38, 45):
        print(f"{t:<5d}on  10 {d} 110")
        print(f"{t + 40:<5d}off 10 {d}")
        t += 50
print(f"{t:<5d}alloff 1")
print(f"{t + 1000} end")
