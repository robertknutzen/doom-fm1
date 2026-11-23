#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Play a Doom song from your WAD on the FM-1 running DOOMed, over USB-MIDI, in real time.

  tools/play_mus.py WAD SONG [--loop] [--port NAME] [--channel N] [--keep-project] [--dry-run]
                    [--clock] [--from-bar N] [--bars N] [--bpm X]
  tools/play_mus.py WAD --list

  tools/play_mus.py ~/Downloads/doom1.wad e1m1          # D_E1M1, "At Doom's Gate"
  tools/play_mus.py ~/doom2.wad runnin --loop            # D_RUNNIN, until Ctrl-C
  tools/play_mus.py ~/Downloads/doom1.wad e1m1 --clock --from-bar 5 --bars 4    # record the riff into DOOMed

SONG is a music lump's name, with or without its D_ (e1m1, D_E1M1, runnin). Doom's songs are in id's MUS format;
this reads the lump out of the WAD and turns its events into MIDI as it plays them (the same conversion as Doom
source ports' mus2mid), timed at MUS's 140 ticks a second. Nothing is written or kept.

DOOMed plays five parts on the five MIDI channels the MENU's MIDI CHANNELS sets (1-5 unless you changed it; give
its first with --channel): the drums on the first, tracks 2-5 on the next four. MUS's percussion channel goes to the
first. Its melodic channels that play notes go, lowest first, to the next four (tracks 2-5). A song with more than
four melodic channels loses the rest: they are listed when it starts. E1M1 has three, so it is complete, on DOOMed's default patches.

The song's program changes and volumes set the tracks' patches and levels, as Doom set the channels': that changes
the project in DOOMed. They are not saved unless you save, and loading the slot again brings the project back.
--keep-project sends only the notes and the pitch bends, so the tracks keep the project's patches and levels.

Recording into DOOMed's sequencer: --clock sends MIDI Start, then clock (24 a quarter note) at the song's tempo,
then Stop, so with the MENU's CLOCK on EXTERNAL the sequencer runs with the song from step 1, and with REC armed the
notes land on its steps. --bars N stops after N bars (4/4), --from-bar N starts there (bar 1 is the top; the patches,
levels and bends set before it are sent first). A pattern holds at most 64 steps: 4 bars of sixteenths, so set the
tracks' LEN (K3) to 64 to take 4 bars. MUS has no tempo of its own, only 140 ticks a second: the tempo is the one
whose sixteenth-note grid the song's notes fit best (E1M1: 110 BPM), or --bpm.

Needs mido with python-rtmidi (as tools/fm1_install.py).
"""
import argparse
import re
import struct
import sys
import time
from pathlib import Path

TICKS_PER_S = 140.0
PORT_RE = re.compile(r"doomed|fm-1|felucca", re.I)
MUS_PERC = 15
# MUS controller numbers -> MIDI CC (mus2mid): 1 bank, 2 modulation, 3 volume, 4 pan, 5 expression, 6 reverb,
# 7 chorus, 8 sustain, 9 soft pedal; system events 10..14 -> all sounds off, all notes off, mono, poly, reset all
MUS_CC = {1: 0, 2: 1, 3: 7, 4: 10, 5: 11, 6: 91, 7: 93, 8: 64, 9: 67}
MUS_SYS = {10: 120, 11: 123, 12: 126, 13: 127, 14: 121}


class MusError(Exception):
    pass


def wad_lumps(path):
    d = Path(path).read_bytes()
    if len(d) < 12 or d[:4] not in (b"IWAD", b"PWAD"):
        raise MusError(f"{path}: not a WAD")
    n, off = struct.unpack("<II", d[4:12])
    out = {}
    for i in range(n):
        o, sz, name = struct.unpack("<II8s", d[off + 16 * i:off + 16 * i + 16])
        out.setdefault(name.rstrip(b"\0").decode("ascii", "replace").upper(), d[o:o + sz])
    return out


def mus_events(m):
    """-> [(tick, mus_channel, kind, a, b)]: kind 'on' (key, vel), 'off' (key), 'bend' (0..255), 'cc' (num, value),
    'sys' (num), 'prog' (program). Velocities are filled in (a note without one takes its channel's last)."""
    if m[:4] != b"MUS\x1a":
        raise MusError("not a MUS lump")
    score_len, score_start = struct.unpack("<HH", m[4:8])
    p, t, out = score_start, 0, []
    vel = [127] * 16
    end = min(len(m), score_start + score_len) if score_len else len(m)
    while p < end:
        b = m[p]; p += 1
        last, kind, ch = b & 0x80, (b >> 4) & 7, b & 15
        if kind == 0:
            out.append((t, ch, "off", m[p] & 0x7F, 0)); p += 1
        elif kind == 1:
            k = m[p]; p += 1
            if k & 0x80:
                vel[ch] = m[p] & 0x7F; p += 1
            out.append((t, ch, "on", k & 0x7F, vel[ch]))
        elif kind == 2:
            out.append((t, ch, "bend", m[p], 0)); p += 1
        elif kind == 3:
            out.append((t, ch, "sys", m[p], 0)); p += 1
        elif kind == 4:
            c, v = m[p], m[p + 1] & 0x7F; p += 2
            out.append((t, ch, "prog", v, 0) if c == 0 else (t, ch, "cc", c, v))
        elif kind == 6:
            break
        else:
            raise MusError(f"unknown MUS event type {kind} at byte {p - 1}")
        if last:
            dt = 0
            while True:
                b = m[p]; p += 1
                dt = dt * 128 + (b & 0x7F)
                if not b & 0x80:
                    break
            t += dt
    return out


def channel_map(events, first=0):
    """MUS channel -> MIDI channel (0-based): percussion to `first` (DOOMed's MIDI CHANNELS, 0 for 1-5), the melodic
    ones that play notes, lowest first, to the four after it (E1M1's 0, 1, 2 -> tracks 2, 3, 4: distortion guitar,
    overdriven guitar, bass, DOOMed's default patches)"""
    order = sorted({ch for _, ch, kind, *_ in events if ch != MUS_PERC and kind == "on"})
    cmap = {MUS_PERC: first}
    for i, ch in enumerate(order[:4]):
        cmap[ch] = first + 1 + i
    return cmap, order[4:]


def to_midi(ev, cmap, keep):
    """a MUS event -> a mido message, or None (dropped channel, or a set-up message with --keep-project)"""
    import mido
    t, ch, kind, a, b = ev
    if ch not in cmap:
        return None
    c = cmap[ch]
    drums = cmap.get(MUS_PERC)
    if kind == "on":
        return mido.Message("note_on", channel=c, note=a, velocity=b) if b else mido.Message("note_off", channel=c, note=a)
    if kind == "off":
        return mido.Message("note_off", channel=c, note=a)
    if kind == "bend":                                   # 0..255, 128 centre -> 14 bits, as mus2mid (a * 64)
        return mido.Message("pitchwheel", channel=c, pitch=a * 64 - 8192)
    if kind == "sys":
        return mido.Message("control_change", channel=c, control=MUS_SYS[a], value=0) if a in MUS_SYS else None
    if keep:
        return None
    if kind == "prog":
        return None if c == drums else mido.Message("program_change", channel=c, program=a)
    if kind == "cc" and a in MUS_CC:
        return mido.Message("control_change", channel=c, control=MUS_CC[a], value=b)
    return None


def estimate_quarter(events):
    """MUS ticks a quarter note: the length, 80..180 BPM, whose sixteenth grid from tick 0 the note onsets fit best"""
    onsets = sorted({e[0] for e in events if e[2] == "on"})
    if not onsets:
        return TICKS_PER_S * 60 / 120
    best = None
    q = TICKS_PER_S * 60 / 180
    while q <= TICKS_PER_S * 60 / 80:
        g = q / 4
        err = sum(min(t % g, g - t % g) for t in onsets) / g
        if best is None or err < best[0] - 1e-9:
            best = (err, q)
        q += 0.005
    return best[1]


def timeline(events, cmap, keep, q, clock, from_bar, bars):
    """-> [(seconds from now, mido message)]: the song from bar from_bar, for bars bars (0: to its end), with Start,
    clock and Stop when clock is set. At one moment, the clock comes before the notes, so they fall on its step."""
    import mido
    start = (from_bar - 1) * 4 * q
    end = start + bars * 4 * q if bars else (events[-1][0] if events else 0)
    slack = q / 8                   # half a sixteenth: MUS's whole ticks fall a little either side of a bar line
    lo = start - slack if start > 0 else 0
    out, held = [], set()
    if start > 0:                                       # the set-up the skipped part made: programs, levels, bends
        last = {}
        for ev in events:
            if ev[0] >= lo:
                break
            if ev[2] in ("prog", "cc", "bend"):
                last[(ev[1], ev[2], ev[3] if ev[2] == "cc" else 0)] = ev
        for ev in last.values():
            msg = to_midi((0,) + ev[1:], cmap, keep)
            if msg:
                out.append((-1.0, 0, msg))
    if clock:
        out.append((0.0, 0, mido.Message("start")))
        n = round((end - start) / (q / 24)) if bars else int((end - start) / (q / 24)) + 1
        for i in range(n):
            out.append((i * q / 24, 1, mido.Message("clock")))
    for ev in events:
        if ev[0] < lo:
            continue
        if bars and ev[0] >= end - slack and ev[2] == "on":
            continue                                    # the next bar's downbeat
        if ev[0] >= end and (bars or ev[0] > end):
            break
        msg = to_midi(ev, cmap, keep)
        if msg:
            out.append((ev[0] - start, 2, msg))
            if msg.type == "note_on":
                held.add((msg.channel, msg.note))
            elif msg.type == "note_off":
                held.discard((msg.channel, msg.note))
    tail = end - start
    for c, k in sorted(held):                           # what still sounds at the end ends there
        out.append((tail, 3, mido.Message("note_off", channel=c, note=k)))
    if clock:
        out.append((tail, 4, mido.Message("stop")))
    out.sort(key=lambda x: (x[0], x[1]))
    return [(max(t, 0.0) / TICKS_PER_S, m) for t, _, m in out]


def find_port(want):
    import mido
    names = mido.get_output_names()
    pick = [n for n in names if (want.lower() in n.lower() if want else PORT_RE.search(n))]
    if not pick:
        raise MusError(f"no MIDI output {'matching ' + repr(want) if want else 'for the FM-1'} (outputs: {', '.join(names) or 'none'})")
    return pick[0]


def all_off(out):
    import mido
    for c in list(range(4)) + [9]:
        out.send(mido.Message("control_change", channel=c, control=123, value=0))   # all notes off (DOOMed: CC 123)
        out.send(mido.Message("pitchwheel", channel=c, pitch=0))


def main():
    ap = argparse.ArgumentParser(description="play a Doom song from your WAD on DOOMed over USB-MIDI")
    ap.add_argument("wad")
    ap.add_argument("song", nargs="?", help="e1m1, D_E1M1, runnin ...")
    ap.add_argument("--list", action="store_true", help="the WAD's music lumps")
    ap.add_argument("--loop", action="store_true", help="again from the top, until Ctrl-C (as Doom loops a level's music)")
    ap.add_argument("--port", help="a MIDI output whose name contains this (default: the FM-1's)")
    ap.add_argument("--channel", type=int, default=1, metavar="N",
                    help="the first of DOOMed's five MIDI channels, as its MENU's MIDI CHANNELS (1..12; default 1, for 1-5)")
    ap.add_argument("--keep-project", action="store_true", help="no program or volume changes: the project's patches and levels stay")
    ap.add_argument("--dry-run", action="store_true", help="print what would be sent, at once, without a device")
    ap.add_argument("--clock", action="store_true", help="MIDI Start, clock and Stop with the song (DOOMed: CLOCK EXTERNAL)")
    ap.add_argument("--from-bar", type=int, default=1, metavar="N", help="start at bar N (4/4; default 1)")
    ap.add_argument("--bars", type=int, default=0, metavar="N", help="stop after N bars (default: the whole song)")
    ap.add_argument("--bpm", type=float, help="the song's tempo (default: estimated from its notes)")
    a = ap.parse_args()
    if a.from_bar < 1 or a.bars < 0 or (a.bpm is not None and not 20 <= a.bpm <= 400):
        ap.error("--from-bar is 1 or more, --bars 0 or more, --bpm 20..400")
    if not 1 <= a.channel <= 12:
        ap.error("--channel is 1..12: the first of five channels in a row")
    if a.loop and (a.clock or a.bars):
        ap.error("--loop plays the whole song again and again: not with --clock or --bars")
    try:
        lumps = wad_lumps(a.wad)
        songs = sorted(k for k, v in lumps.items() if v[:4] == b"MUS\x1a")
        if a.list or not a.song:
            print(" ".join(s[2:].lower() if s.startswith("D_") else s.lower() for s in songs))
            return 0
        name = a.song.upper()                            # D_E1M1 first: E1M1 is also the level's marker lump
        name = name if name.startswith("D_") else "D_" + name
        if lumps.get(name, b"")[:4] != b"MUS\x1a":
            raise MusError(f"no {a.song} in {Path(a.wad).name} (--list shows its songs)")
        events = mus_events(lumps[name])
        cmap, dropped = channel_map(events, a.channel - 1)
        length = events[-1][0] / TICKS_PER_S if events else 0
        print(f"{name}: {length:.0f} s, {sum(e[2] == 'on' for e in events)} notes; MUS channels -> MIDI "
              + ", ".join(f"{'drums' if m == MUS_PERC else m}->{c + 1}" for m, c in sorted(cmap.items(), key=lambda x: x[1])))
        if dropped:
            print(f"  DOOMed has four melodic tracks: MUS channels {', '.join(map(str, dropped))} are left out")
        q = TICKS_PER_S * 60 / a.bpm if a.bpm else estimate_quarter(events)
        tl = timeline(events, cmap, a.keep_project, q, a.clock, a.from_bar, a.bars)
        print(f"  {TICKS_PER_S * 60 / q:.1f} BPM{' (estimated)' if not a.bpm else ''}"
              + (f", bars {a.from_bar}-{a.from_bar + a.bars - 1}" if a.bars else f", from bar {a.from_bar}" if a.from_bar > 1 else "")
              + (f", {tl[-1][0]:.1f} s" if tl else "") + (", with MIDI clock" if a.clock else ""))
        if a.dry_run:
            try:
                clocks = 0
                for t, msg in tl:
                    if msg.type == "clock":
                        clocks += 1
                        continue
                    print(f"{t:8.3f}  {msg}")
                if a.clock:
                    print(f"({clocks} clocks)")
            except BrokenPipeError:                      # | head
                sys.stderr.close()
            return 0
        import mido
        port = find_port(a.port)
    except MusError as e:
        print(f"play_mus: {e}", file=sys.stderr)
        return 1
    except ImportError:
        print("play_mus: needs mido and python-rtmidi (pip install mido python-rtmidi)", file=sys.stderr)
        return 1
    print(f"playing on {port}" + ("  (looping: Ctrl-C stops)" if a.loop else "  (Ctrl-C stops)"))
    with mido.open_output(port) as out:
        try:
            while True:
                start = time.perf_counter() + 0.05             # a moment for the set-up messages
                for t, msg in tl:
                    wait = start + t - time.perf_counter()
                    if wait > 0.002:
                        time.sleep(wait - 0.002)
                    while time.perf_counter() < start + t:     # the last 2 ms spun: clock wants an even beat
                        pass
                    out.send(msg)
                if not a.loop:
                    break
                all_off(out)
        except KeyboardInterrupt:
            print()
            if a.clock:
                out.send(mido.Message("stop"))
        finally:
            all_off(out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
