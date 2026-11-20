#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DOOMed's pixel art, drawn here in code and written out as a C header (firmware/src/doomed.c includes it).

  tools/gen_art.py -o build/gen/art.h [--png DIR]

Everything on the status bar is original work made by this script: nothing is taken from any game's data.

  TINY       a 5 x 7 label font, ASCII 32..90 (upper case), one bit a pixel
  DIGIT      the bar's numerals: 14 x 22, chunky seven-segment shapes with a bevel, 0..9 and '-'
  FACE       the bar's face, 44 x 44: a helmet with a visor, six moods. 0..4 follow the voice load (bored, awake,
             grinning, straining, screaming), 5 is the audio overload (knocked out). The firmware nods it on the beat.

Sprites are one byte a pixel, an index into a palette of RGB565 colours; index 0 is transparent.
--png DIR also writes the sprites as PNG sheets (needs Pillow), for the documentation.
"""
import argparse
from pathlib import Path

# ---- the label font: 5 x 7, '#' set
TINY = {
    " ": [".....", ".....", ".....", ".....", ".....", ".....", "....."],
    "!": ["..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."],
    "%": ["##..#", "##..#", "...#.", "..#..", ".#...", "#..##", "#..##"],
    "+": [".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."],
    "-": [".....", ".....", ".....", "#####", ".....", ".....", "....."],
    ".": [".....", ".....", ".....", ".....", ".....", ".##..", ".##.."],
    "/": ["....#", "....#", "...#.", "..#..", ".#...", "#....", "#...."],
    ":": [".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."],
    "<": ["...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."],
    ">": [".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."],
    "0": [".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."],
    "1": ["..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."],
    "2": [".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"],
    "3": ["####.", "....#", "....#", ".###.", "....#", "....#", "####."],
    "4": ["...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."],
    "5": ["#####", "#....", "####.", "....#", "....#", "#...#", ".###."],
    "6": [".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."],
    "7": ["#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."],
    "8": [".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."],
    "9": [".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."],
    "A": [".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    "B": ["####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."],
    "C": [".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."],
    "D": ["####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."],
    "E": ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
    "F": ["#####", "#....", "#....", "####.", "#....", "#....", "#...."],
    "G": [".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."],
    "H": ["#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    "I": [".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."],
    "J": ["..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."],
    "K": ["#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"],
    "L": ["#....", "#....", "#....", "#....", "#....", "#....", "#####"],
    "M": ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"],
    "N": ["#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"],
    "O": [".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    "P": ["####.", "#...#", "#...#", "####.", "#....", "#....", "#...."],
    "Q": [".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
    "S": [".####", "#....", "#....", ".###.", "....#", "....#", "####."],
    "T": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    "U": ["#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    "V": ["#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    "X": ["#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"],
    "Y": ["#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."],
    "Z": ["#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"],
}


def tiny_rows():
    out = []
    for c in range(32, 91):
        g = TINY.get(chr(c), TINY[" "])
        assert len(g) == 7 and all(len(r) == 5 for r in g), chr(c)
        out.append([sum(1 << (4 - x) for x in range(5) if r[x] == "#") for r in g])
    return out


class Img:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = [[0] * w for _ in range(h)]

    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c

    def rect(self, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w):
                self.set(i, j, c)

    def get(self, x, y):
        return self.px[y][x] if 0 <= x < self.w and 0 <= y < self.h else 0

    def flat(self):
        return [c for row in self.px for c in row]


# ---- the numerals: seven segments, 14 x 22, 4 px thick, outlined and bevelled
DIGIT_W, DIGIT_H = 14, 22
DIGIT_PAL = [(0, 0, 0), (40, 0, 0), (150, 16, 8), (224, 40, 20), (255, 140, 90)]   # -, outline, shade, body, light
SEGMENTS = {"a": (2, 0, 10, 4), "b": (10, 1, 4, 10), "c": (10, 11, 4, 10), "d": (2, 18, 10, 4),
            "e": (0, 11, 4, 10), "f": (0, 1, 4, 10), "g": (2, 9, 10, 4)}
DIGIT_SEGS = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgecd",
              "7": "abc", "8": "abcdefg", "9": "abcdfg", "A": "abcefg", "b": "cdefg", "C": "adef",
              "d": "bcdeg", "E": "adefg", "F": "aefg", "-": "g"}


def digit(ch):
    body = Img(DIGIT_W, DIGIT_H)
    for s in DIGIT_SEGS[ch]:
        x, y, w, h = SEGMENTS[s]
        body.rect(x, y, w, h, 1)
    im = Img(DIGIT_W, DIGIT_H)
    for y in range(DIGIT_H):
        for x in range(DIGIT_W):
            if not body.get(x, y):
                continue
            edge = not (body.get(x - 1, y) and body.get(x + 1, y) and body.get(x, y - 1) and body.get(x, y + 1))
            if edge:
                c = 1
            elif not body.get(x - 2, y) or not body.get(x, y - 2):
                c = 4 if not body.get(x - 2, y - 2) else 3          # lit from the top left
            elif not body.get(x + 2, y) or not body.get(x, y + 2):
                c = 2
            else:
                c = 3
            im.set(x, y, c)
    return im


# ---- the face: 44 x 44
FACE_W, FACE_H = 44, 44
FACE_PAL = [(0, 0, 0),            # 0 transparent
            (16, 16, 20),         # 1 outline
            (70, 76, 84),         # 2 helmet shade
            (120, 128, 138),      # 3 helmet
            (180, 188, 196),      # 4 helmet light
            (20, 40, 28),         # 5 visor, calm
            (60, 255, 120),       # 6 eye green
            (232, 176, 136),      # 7 skin
            (176, 112, 84),       # 8 skin shade
            (250, 250, 240),      # 9 teeth / eye white
            (120, 16, 16),        # 10 mouth
            (255, 60, 40),        # 11 eye red
            (80, 12, 12),         # 12 visor, red
            (110, 200, 255),      # 13 sweat
            (255, 200, 60)]       # 14 eye amber


def face(mood):
    im = Img(FACE_W, FACE_H)
    # the helmet: a rounded dome, x 4..39, y 1..27
    for y in range(1, 28):
        inset = max(0, 7 - y) + (1 if y < 3 else 0)
        for x in range(4 + inset, 40 - inset):
            im.set(x, y, 3)
    for y in range(3, 26):                                  # light on the left, shade on the right
        inset = max(0, 7 - y)
        im.rect(6 + inset, y, 2, 1, 4)
        im.rect(36 - inset, y, 2, 1, 2)
    im.rect(20, 1, 4, 10, 2)                                # the crest
    im.rect(21, 1, 2, 10, 4)
    im.rect(2, 14, 3, 10, 2)                                # the ear pieces
    im.rect(39, 14, 3, 10, 2)
    # the jaw: skin, x 9..34, y 28..40
    for y in range(28, 41):
        inset = max(0, y - 36)
        im.rect(9 + inset, y, 26 - 2 * inset, 1, 7)
    im.rect(9, 28, 2, 9, 8)
    im.rect(33, 28, 2, 9, 8)
    im.rect(10, 39, 24, 1, 8)
    # the visor: x 8..35, y 13..23
    red = mood >= 4
    im.rect(8, 13, 28, 11, 12 if red else 5)
    im.rect(8, 13, 28, 1, 1)
    im.rect(8, 23, 28, 1, 1)
    eye = {0: 6, 1: 6, 2: 6, 3: 14, 4: 11, 5: 9}[mood]
    for ex in (12, 26):                                     # the eyes, each in a 6 x 7 box at y 15
        if mood == 0:                                       # bored: half shut
            im.rect(ex, 19, 6, 2, eye)
        elif mood == 1:                                     # awake
            im.rect(ex, 16, 6, 5, eye)
            im.rect(ex + 2, 17, 2, 3, 1)
        elif mood == 2:                                     # grinning: wide, looking up
            im.rect(ex, 15, 6, 7, eye)
            im.rect(ex + 2, 16, 2, 3, 1)
        elif mood == 3:                                     # straining: narrowed under a slanted brow
            im.rect(ex, 17, 6, 4, eye)
            im.rect(ex + 2, 18, 2, 2, 1)
            for k in range(6):
                im.set(ex + k, 16 + ((5 - k) // 2 if ex == 12 else k // 2) - 1, 1)
        elif mood == 4:                                     # screaming: wide and red
            im.rect(ex - 1, 15, 8, 7, eye)
            im.rect(ex + 2, 17, 2, 3, 9)
        else:                                               # knocked out: crosses
            for k in range(6):
                im.set(ex + k, 15 + k, eye); im.set(ex + k, 16 + k, eye)
                im.set(ex + 5 - k, 15 + k, eye); im.set(ex + 5 - k, 16 + k, eye)
    im.rect(21, 24, 2, 5, 8)                                # the nose
    # the mouth, around x 14..29, y 31..37
    if mood == 0:
        im.rect(16, 34, 12, 1, 10)
    elif mood == 1:
        im.rect(16, 34, 12, 1, 10)
        im.set(15, 33, 10); im.set(28, 33, 10)
    elif mood == 2:
        im.rect(14, 32, 16, 4, 9)
        im.rect(14, 32, 16, 1, 10); im.rect(14, 35, 16, 1, 10)
        for x in range(17, 30, 3):
            im.rect(x, 33, 1, 2, 8)
        im.set(13, 31, 10); im.set(30, 31, 10)
    elif mood == 3:
        im.rect(14, 32, 16, 5, 9)
        im.rect(14, 32, 16, 1, 10); im.rect(14, 36, 16, 1, 10); im.rect(14, 34, 16, 1, 8)
        for x in range(17, 30, 3):
            im.rect(x, 33, 1, 3, 8)
    elif mood == 4:
        im.rect(15, 31, 14, 8, 10)
        im.rect(15, 31, 14, 2, 9)
        im.rect(18, 36, 8, 3, 11)
    else:
        im.rect(16, 33, 12, 2, 10)
        im.rect(23, 35, 4, 4, 11)
    if mood >= 3:                                           # sweat
        im.rect(37, 27, 2, 3, 13); im.set(37, 26, 13)
    if mood >= 4:
        im.rect(5, 29, 2, 3, 13); im.set(6, 28, 13)
    out = Img(FACE_W, FACE_H)                               # an outline round everything
    for y in range(FACE_H):
        for x in range(FACE_W):
            c = im.get(x, y)
            if not c and (im.get(x - 1, y) or im.get(x + 1, y) or im.get(x, y - 1) or im.get(x, y + 1)):
                c = 1
            out.set(x, y, c)
    return out


def rgb565(c):
    return (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3


def c_bytes(name, rows, per):
    o = [f"static const uint8_t {name} = {{"]
    for r in rows:
        o.append("  {")
        for i in range(0, len(r), per):
            o.append("    " + ",".join(str(v) for v in r[i:i + per]) + ",")
        o.append("  },")
    o.append("};")
    return o


def header():
    digits = [digit(c) for c in "0123456789AbCdEF-"]   # 0..F: a pattern is one hex digit
    faces = [face(m) for m in range(6)]
    o = ["/* generated by tools/gen_art.py: do not edit (the art is drawn in that script) */",
         "#ifndef ART_H", "#define ART_H", "#include <stdint.h>",
         "#define TINY_W 5u", "#define TINY_H 7u", "#define TINY_FIRST 32u", "#define TINY_LAST 90u",
         f"#define DIGIT_W {DIGIT_W}u", f"#define DIGIT_H {DIGIT_H}u", "#define DIGIT_MINUS 16u",
         f"#define FACE_W {FACE_W}u", f"#define FACE_H {FACE_H}u", f"#define FACE_MOODS {len(faces)}u", "#define FACE_KO 5u"]
    o += c_bytes("TINY_FONT[59][7]", tiny_rows(), 7)
    o.append("static const uint16_t DIGIT_PAL[%d] = { %s };" % (len(DIGIT_PAL), ", ".join("0x%04x" % rgb565(c) for c in DIGIT_PAL)))
    o += c_bytes(f"DIGIT_PX[{len(digits)}][{DIGIT_W * DIGIT_H}]", [d.flat() for d in digits], DIGIT_W * 2)
    o.append("static const uint16_t FACE_PAL[%d] = { %s };" % (len(FACE_PAL), ", ".join("0x%04x" % rgb565(c) for c in FACE_PAL)))
    o += c_bytes(f"FACE_PX[{len(faces)}][{FACE_W * FACE_H}]", [f.flat() for f in faces], FACE_W)
    o += ["#endif", ""]
    return "\n".join(o), digits, faces


def main():
    ap = argparse.ArgumentParser(description="DOOMed's pixel art as a C header")
    ap.add_argument("-o", "--output", type=Path, required=True)
    ap.add_argument("--png", type=Path, help="also write the sprites as PNG sheets here (needs Pillow)")
    a = ap.parse_args()
    text, digits, faces = header()
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text(text)
    if a.png:
        from PIL import Image
        a.png.mkdir(parents=True, exist_ok=True)
        for name, sprites, pal, w, h in (("faces", faces, FACE_PAL, FACE_W, FACE_H), ("digits", digits, DIGIT_PAL, DIGIT_W, DIGIT_H)):
            sheet = Image.new("RGB", ((w + 2) * len(sprites) + 2, h + 4), (48, 40, 32))
            for k, s in enumerate(sprites):
                for y in range(h):
                    for x in range(w):
                        if s.get(x, y):
                            sheet.putpixel((2 + k * (w + 2) + x, 2 + y), pal[s.get(x, y)])
            sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST).save(a.png / f"{name}.png")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
