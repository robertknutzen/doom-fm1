#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""GENMIDI -> a C table for DOOMed (firmware/src/doomed.c, tests/opltrace.c).

  tools/genmidi2c.py SOURCE [-o build/gen/genmidi.h] [--info] [--lump FILE.op2]

SOURCE is a WAD (IWAD or PWAD: its GENMIDI lump; the last one in the directory, as the game takes it) or the
lump as a file of its own (.op2, .lmp: the same bytes). The lump is

  "#OPL_II#"                        8 bytes
  175 instruments x 36 bytes        128 melodic (General MIDI programs 0-127), then 47 percussion (notes 35-81)
      flags u16 (1 fixed pitch, 4 double voice), fine tuning u8, fixed note u8,
      2 voices x 16: modulator (tremolo, attack, sustain, waveform, scale, level), feedback,
                     carrier (the same six), unused, base note offset s16
  175 names x 32 bytes

11908 bytes in all; anything else is refused. No GENMIDI data belongs in the repository: the output goes to
build/ (gitignored) and the build takes the source's path (./build.sh GENMIDI=...).
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

HEADER = b"#OPL_II#"
N_MELODIC, N_PERC = 128, 47
N_INSTR = N_MELODIC + N_PERC
INSTR_LEN, NAME_LEN = 36, 32
LUMP_LEN = len(HEADER) + N_INSTR * (INSTR_LEN + NAME_LEN)   # 11908

# General MIDI's own names, for the instruments a lump leaves unnamed (DMXOPL has 27 such)
GM_NAMES = """Acoustic Grand Piano|Bright Acoustic Piano|Electric Grand Piano|Honky-tonk Piano|Electric Piano 1|Electric Piano 2|
Harpsichord|Clavi|Celesta|Glockenspiel|Music Box|Vibraphone|Marimba|Xylophone|Tubular Bells|Dulcimer|Drawbar Organ|
Percussive Organ|Rock Organ|Church Organ|Reed Organ|Accordion|Harmonica|Tango Accordion|Acoustic Guitar (nylon)|
Acoustic Guitar (steel)|Electric Guitar (jazz)|Electric Guitar (clean)|Electric Guitar (muted)|Overdriven Guitar|
Distortion Guitar|Guitar Harmonics|Acoustic Bass|Electric Bass (finger)|Electric Bass (pick)|Fretless Bass|Slap Bass 1|
Slap Bass 2|Synth Bass 1|Synth Bass 2|Violin|Viola|Cello|Contrabass|Tremolo Strings|Pizzicato Strings|Orchestral Harp|
Timpani|String Ensemble 1|String Ensemble 2|Synth Strings 1|Synth Strings 2|Choir Aahs|Voice Oohs|Synth Voice|
Orchestra Hit|Trumpet|Trombone|Tuba|Muted Trumpet|French Horn|Brass Section|Synth Brass 1|Synth Brass 2|Soprano Sax|
Alto Sax|Tenor Sax|Baritone Sax|Oboe|English Horn|Bassoon|Clarinet|Piccolo|Flute|Recorder|Pan Flute|Blown Bottle|
Shakuhachi|Whistle|Ocarina|Lead 1 (square)|Lead 2 (sawtooth)|Lead 3 (calliope)|Lead 4 (chiff)|Lead 5 (charang)|
Lead 6 (voice)|Lead 7 (fifths)|Lead 8 (bass + lead)|Pad 1 (new age)|Pad 2 (warm)|Pad 3 (polysynth)|Pad 4 (choir)|
Pad 5 (bowed)|Pad 6 (metallic)|Pad 7 (halo)|Pad 8 (sweep)|FX 1 (rain)|FX 2 (soundtrack)|FX 3 (crystal)|
FX 4 (atmosphere)|FX 5 (brightness)|FX 6 (goblins)|FX 7 (echoes)|FX 8 (sci-fi)|Sitar|Banjo|Shamisen|Koto|Kalimba|
Bag Pipe|Fiddle|Shanai|Tinkle Bell|Agogo|Steel Drums|Woodblock|Taiko Drum|Melodic Tom|Synth Drum|Reverse Cymbal|
Guitar Fret Noise|Breath Noise|Seashore|Bird Tweet|Telephone Ring|Helicopter|Applause|Gunshot|
Acoustic Bass Drum|Bass Drum 1|Side Stick|Acoustic Snare|Hand Clap|Electric Snare|Low Floor Tom|Closed Hi-Hat|
High Floor Tom|Pedal Hi-Hat|Low Tom|Open Hi-Hat|Low-Mid Tom|Hi-Mid Tom|Crash Cymbal 1|High Tom|Ride Cymbal 1|
Chinese Cymbal|Ride Bell|Tambourine|Splash Cymbal|Cowbell|Crash Cymbal 2|Vibraslap|Ride Cymbal 2|Hi Bongo|Low Bongo|
Mute Hi Conga|Open Hi Conga|Low Conga|High Timbale|Low Timbale|High Agogo|Low Agogo|Cabasa|Maracas|Short Whistle|
Long Whistle|Short Guiro|Long Guiro|Claves|Hi Wood Block|Low Wood Block|Mute Cuica|Open Cuica|Mute Triangle|
Open Triangle""".replace("\n", "").split("|")
assert len(GM_NAMES) == N_INSTR


class GenmidiError(Exception):
    pass


def lump_from_wad(data, what):
    """the GENMIDI lump of a WAD: the last entry of that name"""
    if len(data) < 12:
        raise GenmidiError(f"{what}: a WAD header is 12 bytes, this file has {len(data)}")
    n, diro = struct.unpack_from("<II", data, 4)
    if diro + 16 * n > len(data):
        raise GenmidiError(f"{what}: the WAD directory ({n} lumps at {diro}) runs past the end of the file")
    found = None
    for i in range(n):
        pos, size, name = struct.unpack_from("<II8s", data, diro + 16 * i)
        if name.rstrip(b"\0").upper() == b"GENMIDI":
            found = (pos, size)
    if not found:
        raise GenmidiError(f"{what}: no GENMIDI lump among its {n} lumps")
    pos, size = found
    if pos + size > len(data):
        raise GenmidiError(f"{what}: the GENMIDI lump ({size} bytes at {pos}) runs past the end of the file")
    return data[pos:pos + size]


def load(path):
    """the validated lump (11908 bytes) from a WAD or a bare lump file"""
    path = Path(path)
    try:
        data = path.read_bytes()
    except OSError as e:
        raise GenmidiError(f"{path}: {e.strerror}")
    lump = lump_from_wad(data, path.name) if data[:4] in (b"IWAD", b"PWAD") else data
    if lump[:len(HEADER)] != HEADER:
        raise GenmidiError(f"{path.name}: no \"#OPL_II#\" header (it starts with {lump[:8]!r}): not a GENMIDI lump")
    if len(lump) != LUMP_LEN:
        whole, rest = divmod(len(lump) - len(HEADER), INSTR_LEN + NAME_LEN)
        raise GenmidiError(f"{path.name}: {len(lump)} bytes, a GENMIDI lump is {LUMP_LEN} "
                           f"(8 + {N_INSTR} x {INSTR_LEN + NAME_LEN}); this holds {whole} instruments"
                           + (f" and {rest} bytes more" if rest else ""))
    return lump


def instruments(lump):
    """[(36 bytes, name)] x 175; an instrument the lump leaves unnamed gets General MIDI's name"""
    names_at = len(HEADER) + N_INSTR * INSTR_LEN
    out = []
    for i in range(N_INSTR):
        rec = lump[len(HEADER) + i * INSTR_LEN:len(HEADER) + (i + 1) * INSTR_LEN]
        raw = lump[names_at + i * NAME_LEN:names_at + (i + 1) * NAME_LEN].split(b"\0")[0]
        name = "".join(chr(c) if 32 <= c < 127 and c not in (34, 92) else "?" for c in raw).strip()
        out.append((rec, name or GM_NAMES[i]))
    return out


def source_name(path):
    """the source's file name, safe inside a C string and a comment"""
    return "".join(c if c.isalnum() or c in "._-" else "_" for c in Path(path).name)


def c_table(lump, source):
    ins = instruments(lump)
    sha = hashlib.sha256(lump).hexdigest()
    two = sum(1 for r, _ in ins if struct.unpack_from("<H", r)[0] & 4)
    fixed = sum(1 for r, _ in ins if struct.unpack_from("<H", r)[0] & 1)
    o = [f"/* generated by tools/genmidi2c.py from {source}: do not edit, do not commit.",
         f" * GENMIDI lump sha256 {sha}",
         f" * {N_MELODIC} melodic + {N_PERC} percussion instruments, {two} double voice, {fixed} fixed pitch */",
         "#ifndef GENMIDI_H", "#define GENMIDI_H", "#include <stdint.h>",
         f"#define GENMIDI_N {N_INSTR}u", f"#define GENMIDI_MELODIC {N_MELODIC}u", f"#define GENMIDI_PERC {N_PERC}u",
         f"#define GENMIDI_INSTR_LEN {INSTR_LEN}u", f"#define GENMIDI_NAME_LEN {NAME_LEN}u",
         f"#define GENMIDI_SOURCE \"{source}\"", f"#define GENMIDI_SHA \"{sha[:8]}\"",
         f"static const uint8_t GENMIDI_INSTR[{N_INSTR}][{INSTR_LEN}] = {{"]
    for i, (rec, name) in enumerate(ins):
        o.append("    {" + ",".join(f"0x{b:02x}" for b in rec) + f"}},   /* {i:3d} {name} */")
    o.append("};")
    o.append(f"static const char GENMIDI_NAME[{N_INSTR}][{NAME_LEN}] = {{")
    for _, name in ins:
        o.append(f"    \"{name[:NAME_LEN - 1]}\",")
    o += ["};", "#endif", ""]
    return "\n".join(o)


def main():
    ap = argparse.ArgumentParser(description="GENMIDI lump (from a WAD or an .op2 file) -> C table")
    ap.add_argument("source", help="a WAD holding a GENMIDI lump, or the lump as a file (.op2, .lmp)")
    ap.add_argument("-o", "--output", type=Path, help="the header to write (default: standard output)")
    ap.add_argument("--info", action="store_true", help="print what the lump holds instead of the table")
    ap.add_argument("--lump", type=Path, help="write the lump itself to this file (an .op2) instead of the table")
    a = ap.parse_args()
    try:
        lump = load(a.source)
    except GenmidiError as e:
        sys.stderr.write(f"genmidi2c: {e}\n")
        return 1
    source = source_name(a.source)
    if a.lump:
        a.lump.parent.mkdir(parents=True, exist_ok=True)
        a.lump.write_bytes(lump)
        print(f"genmidi2c: {a.lump} from {Path(a.source).name} ({LUMP_LEN} bytes)")
        return 0
    if a.info:
        ins = instruments(lump)
        print(f"{Path(a.source).name}: GENMIDI, sha256 {hashlib.sha256(lump).hexdigest()}")
        for i, (rec, name) in enumerate(ins):
            flags, fine, fixed = struct.unpack_from("<HBB", rec)
            kind = f"prog {i:3d}" if i < N_MELODIC else f"perc {i - N_MELODIC + 35:3d}"
            print(f"  {kind}  {name:<31s} {'2V' if flags & 4 else '  '} {'FIXED %3d' % fixed if flags & 1 else '':9s} fine {fine}")
        return 0
    text = c_table(lump, source)
    if a.output:
        a.output.parent.mkdir(parents=True, exist_ok=True)
        a.output.write_text(text)
        print(f"genmidi2c: {a.output} from {Path(a.source).name} ({N_INSTR} instruments)")
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
