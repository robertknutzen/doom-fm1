#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run firmware/src/doomed.c on this computer (tests/host.c): build/host/doomed.wav and the screens as PNG.
# Then check them, so a drawing or sound regression fails here (exit 1) instead of passing silently.
#
#   tests/run_host.sh GENMIDI=path [SFX=path]   (or GENMIDI, SFX in the environment)
#
# GENMIDI is a WAD with a GENMIDI lump or the lump as an .op2 file: the instrument bank, which is not in the
# repository (tools/get_genmidi.sh fetches two free ones into .cache/genmidi/). With Chocolate Doom's source and the
# original dbopl in .cache/ (tools/get_chocolate.sh) the voice engine's register writes are compared with Doom's own
# driver's and the OPL core's samples with the original's; without them those two comparisons are skipped, and said so.
set -e
cd "$(dirname "$0")/.."
for a in "$@"; do case "$a" in GENMIDI=*) GENMIDI="${a#GENMIDI=}";; SFX=*) SFX="${a#SFX=}";; *) echo "run_host.sh: unknown argument $a" >&2; exit 2;; esac; done
if [ -z "$GENMIDI" ]; then
  echo "run_host.sh: no GENMIDI. Give a WAD with a GENMIDI lump or an .op2 file: tests/run_host.sh GENMIDI=path" >&2
  echo "(the bank is not in the repository; tools/get_genmidi.sh fetches Freedoom's and DMXOPL's into .cache/genmidi/)" >&2
  exit 2
fi
mkdir -p build/host build/gen
rm -f build/host/doomed-*.ppm build/host/doomed-*.png build/host/doomed.wav
# the GENMIDI tool: a made-up lump bare and in WADs, what it refuses, the free banks when they are in .cache/
python3 tests/genmidi_test.py build/host
# the WAD block (tools/wadblob.py) the app reads: the bank only here, no face, no sounds
python3 tools/wadblob.py --genmidi "$GENMIDI" -o build/host/wadblob.bin --c build/gen/wadblob.h
python3 tools/genmidi2c.py "$GENMIDI" --lump build/host/genmidi.op2
python3 tools/gen_art.py -o build/gen/art.h --png build/host/art
# the sequencer on its own: steps, swing, gates, track lengths, mutes, patterns, live recording
cc -std=c11 -O2 -Wall -Wextra -Werror -o build/host/seq_test tests/seq_test.c firmware/src/seq.c
build/host/seq_test
# the voice engine (firmware/src/oplvoice.c): its own rules on a made-up bank, then phrases through it, the register
# writes printed (tests/opltrace.c), against Chocolate Doom's i_oplmusic.c on the same phrases (tests/chocolate_ref.c)
cc -std=c11 -O2 -Wall -Wextra -Werror -c -o build/host/oplvoice.o firmware/src/oplvoice.c
cc -O2 -Wall -Wno-unused-function -DDBOPL2_SCOPE_N=512 -c -o build/host/dbopl2.o firmware/src/dbopl2.c
cc -std=c11 -O2 -Wall -Wextra -Werror -o build/host/oplvoice_test tests/oplvoice_test.c build/host/oplvoice.o
build/host/oplvoice_test
cc -std=c11 -D_POSIX_C_SOURCE=200809L -O2 -Wall -Wextra -Werror -o build/host/opltrace tests/opltrace.c build/host/oplvoice.o build/host/dbopl2.o
PHRASES="single double drums bend"
for p in $PHRASES steal; do build/host/opltrace build/host/genmidi.op2 tests/phrases/$p.txt > build/host/trace_$p.txt; done
CD=.cache/chocolate-doom
if [ -f $CD/src/i_oplmusic.c ]; then
  cc -std=gnu11 -O1 -w -DDISABLE_SDL2MIXER -Itests/chocolate_stub -I$CD/src -I$CD/opl -Itests -o build/host/chocolate_ref tests/chocolate_ref.c
  for p in $PHRASES; do
    build/host/chocolate_ref build/host/genmidi.op2 tests/phrases/$p.txt > build/host/ref_$p.txt
    grep -v '^#' build/host/trace_$p.txt | cmp -s - build/host/ref_$p.txt || {
      echo "FAIL: phrase $p: the register writes differ from Chocolate Doom's (diff build/host/trace_$p.txt build/host/ref_$p.txt)" >&2; exit 1; }
  done
  echo "opltrace: $(echo $PHRASES | wc -w) phrases, $(cat build/host/ref_*.txt | wc -l) register writes, the same as Chocolate Doom's i_oplmusic.c"
else
  echo "opltrace: SKIPPED the comparison with Chocolate Doom (no $CD: tools/get_chocolate.sh)"
fi
# the phrase that runs out of voices: DOOMed's own rules there, so no comparison; notes must have been cut
grep -q '^# [1-9][0-9]* notes cut' build/host/trace_steal.txt || { echo "FAIL: phrase steal cut no note" >&2; exit 1; }
# the OPL core (firmware/src/dbopl2.c) against the original dbopl on those traces, sample for sample
if [ -f .cache/dbopl/dbopl.c ]; then
  cc -O2 -w -I.cache/dbopl -c -o build/host/dbcmp_orig.o tests/dbcmp_orig.c
  cc -O2 -w -Ifirmware/src -c -o build/host/dbcmp_new.o tests/dbcmp_new.c
  cc -O2 -Wall -o build/host/dbcmp tests/dbcmp.c build/host/dbcmp_orig.o build/host/dbcmp_new.o -lm
  for p in $PHRASES steal; do build/host/dbcmp build/host/trace_$p.txt; done
else
  echo "dbcmp: SKIPPED the comparison with the original dbopl (no .cache/dbopl: tools/get_chocolate.sh)"
fi
HOST_CC="cc -O2 -Wall -Wno-unused-function -DDINGHY_HOST -DAPP_VER=\"${APP_VER:-dev}\" -DDBOPL2_SCOPE_N=512 -Ifirmware/src -Ifirmware/gen -Ibuild/gen"
$HOST_CC -o build/host/doomed firmware/src/doomed.c firmware/src/dbopl2.c
build/host/doomed build/host/doomed
# the groovebox through the panel and MIDI in (tests/script_seq.txt): step entry, playing, a pattern change at the bar,
# MIDI channels and the block setting, program change and volume, save / new / load, the MIDI clock; screens of the
# grid, the scope and the menu on the way. The run exits 1 when a check fails
rm -rf build/host/slots; mkdir -p build/host/slots
HOST_SLOTS=build/host/slots/slot HOST_SHOTS=1200,3450,4000,8100 build/host/doomed build/host/seq tests/script_seq.txt > build/host/seq.txt || {
  grep FAIL build/host/seq.txt >&2; echo "FAIL: tests/script_seq.txt" >&2; exit 1; }
echo "script_seq: $(grep -c ': ok$' build/host/seq.txt) checks passed (step entry, play, patterns, MIDI, save / load, MIDI clock)"
# the mixer (tests/script_mixer.txt): LFO tapped opens it, the knobs set levels, keys mute and solo, a solo silences the rest
HOST_SHOTS=1450 build/host/doomed build/host/mix tests/script_mixer.txt > build/host/mix.txt || {
  grep FAIL build/host/mix.txt >&2; echo "FAIL: tests/script_mixer.txt" >&2; exit 1; }
echo "script_mixer: $(grep -c ': ok$' build/host/mix.txt) checks passed (levels, mutes, solos)"
# REC takes (tests/script_rec.txt): the count-in, waiting for a note or MIDI Start, the take's end, REC while playing;
# and a queued pattern waiting for the longest track
build/host/doomed build/host/rec tests/script_rec.txt > build/host/rec.txt || {
  grep FAIL build/host/rec.txt >&2; echo "FAIL: tests/script_rec.txt" >&2; exit 1; }
echo "script_rec: $(grep -c ': ok$' build/host/rec.txt) checks passed (count-in, wait, take end, pattern change)"
# song mode (tests/script_song.txt): rows edited in the song view, played in order with their mutes, STOP and LOOP,
# K2 leaving it, saved and loaded with the project
HOST_SHOTS=1150,5200 build/host/doomed build/host/song tests/script_song.txt > build/host/song.txt || {
  grep FAIL build/host/song.txt >&2; echo "FAIL: tests/script_song.txt" >&2; exit 1; }
echo "script_song: $(grep -c ': ok$' build/host/song.txt) checks passed (rows, mutes, STOP / LOOP, save / load)"
# sixteen patterns (tests/script_patterns.txt): K2 reaches 15 and wraps, a note on pattern 15 saved to slot 6 (the
# last) and loaded back
rm -rf build/host/pats && mkdir -p build/host/pats
HOST_SLOTS=build/host/pats/slot build/host/doomed build/host/pats/p tests/script_patterns.txt > build/host/pats.txt || {
  grep FAIL build/host/pats.txt >&2; echo "FAIL: tests/script_patterns.txt" >&2; exit 1; }
echo "script_patterns: $(grep -c ': ok$' build/host/pats.txt) checks passed (patterns 0..F, slot 6 saved and loaded)"
# the manual's Getting started (tests/script_start.txt): a beat and a riff entered, played, saved and loaded back.
# tools/manual_shots.sh takes its screenshots from the same script
rm -rf build/host/start && mkdir -p build/host/start
HOST_SLOTS=build/host/start/slot build/host/doomed build/host/start/s tests/script_start.txt > build/host/start.txt || {
  grep FAIL build/host/start.txt >&2; echo "FAIL: tests/script_start.txt" >&2; exit 1; }
echo "script_start: $(grep -c ': ok$' build/host/start.txt) checks passed (the manual's walkthrough)"
# project backup (tools/fm1_projects.py) against the app's USB commands, and a project built in (PROJECT=): the
# fixture is the slot tests/script_seq.txt saved
mkdir -p build/host/shipgen
python3 tools/fm1_projects.py header build/host/slots/slot1.dmp -o build/host/shipgen/shipped.h
cc -Ibuild/host/shipgen ${HOST_CC#cc } -DSHIPPED_PROJECTS=1 -o build/host/doomed_ship firmware/src/doomed.c firmware/src/dbopl2.c
python3 tests/projects_test.py build/host/slots/slot1.dmp build/host/doomed build/host/doomed_ship build/host/projects
# PO SYNC (tests/script_sync.txt): turned on in GLO, a pulse on the jack's left every eighth note while it plays
build/host/doomed build/host/sync tests/script_sync.txt > build/host/sync.txt || {
  grep FAIL build/host/sync.txt >&2; echo "FAIL: tests/script_sync.txt" >&2; exit 1; }
python3 tests/check_sync.py
# KEY TRANSPOSE (tests/script_transpose.txt): set in GLO, held at +-12; the panel keys of tracks 2-5 enter the shifted note
build/host/doomed build/host/transpose tests/script_transpose.txt > build/host/transpose.txt || {
  grep FAIL build/host/transpose.txt >&2; echo "FAIL: tests/script_transpose.txt" >&2; exit 1; }
# BOOST (tests/script_boost.txt): the same chord at 0, +9 (the most) and +6 dB; louder, and never past full scale
build/host/doomed build/host/boost tests/script_boost.txt > build/host/boost.txt || {
  grep FAIL build/host/boost.txt >&2; echo "FAIL: tests/script_boost.txt" >&2; exit 1; }
python3 - build/host/boost.wav <<'EOF' || exit 1
import struct, sys
d = open(sys.argv[1], "rb").read()[44:]
s = struct.unpack("<%dh" % (len(d) // 2), d)[0::2]
def peak(a, b): return max(abs(x) for x in s[int(a * 44.1):int(b * 44.1)])
p0, p12, p6 = peak(150, 850), peak(1150, 1850), peak(2150, 2850)
if not (p12 > 1.8 * p0 and p0 < p6 < p12 and p12 <= 32767):
    sys.exit(f"FAIL: boost.wav: peaks {p0} at 0 dB, {p6} at +6, {p12} at +9")
print(f"boost.wav: peak {p0} at 0 dB, {p6} at +6 dB, {p12} at +9 dB")
EOF
# the sound effects (tests/script_sfx.txt): built again with them, from SFX= or else Freedoom's WAD in .cache/
# (tools/get_genmidi.sh keeps it there). The FX window, the choke, a key with no sound, MIDI channel 10, note-off and
# all notes off, step entry and a mute; then the WAV: sound while they play, silence after
SFX_WAD="${SFX:-.cache/freedoom/freedoom1.wad}"
if [ -f "$SFX_WAD" ]; then
  mkdir -p build/host/sfxgen
  python3 tools/wadblob.py --genmidi "$GENMIDI" --sfx "$SFX_WAD" -o build/host/sfxgen/wadblob.bin --c build/host/sfxgen/wadblob.h
  cc -Ibuild/host/sfxgen ${HOST_CC#cc } -o build/host/doomed_sfx firmware/src/doomed.c firmware/src/dbopl2.c
  build/host/doomed_sfx build/host/sfx tests/script_sfx.txt > build/host/sfx.txt || {
    grep FAIL build/host/sfx.txt >&2; echo "FAIL: tests/script_sfx.txt" >&2; exit 1; }
  python3 - build/host/sfx.wav <<'EOF' || exit 1
import struct, sys
d = open(sys.argv[1], "rb").read()[44:]
s = struct.unpack("<%dh" % (len(d) // 2), d)[0::2]        # the left channel
def peak(a, b): return max(abs(x) for x in s[int(a * 44.1):int(b * 44.1)])
on, off = peak(420, 900), peak(1790, 1890)                # the pistol playing; nothing (the top key had no sound)
if on < 500 or off > 0:
    sys.exit(f"FAIL: sfx.wav: peak {on} while the pistol plays, {off} after the sounds end")
print(f"sfx.wav: peak {on} while a sound plays, silent after")
EOF
  echo "script_sfx: $(grep -c ': ok$' build/host/sfx.txt) checks passed (FX window, choke, MIDI, all notes off, step entry, mute)"
else
  echo "script_sfx: SKIPPED the sound effects (no $SFX_WAD: tools/get_genmidi.sh keeps Freedoom's WAD, or give SFX=)"
fi
# the web patcher (web/: tests/web_test.mjs): its WAD blocks against tools/wadblob.py's, a release package patched and
# accepted by tools/fm1_install.py, an install on a fake FM-1. It needs Node and a release build's web/doomed.fwsc
WEB_WADS=""
for w in "$SFX" .cache/freedoom/freedoom1.wad; do [ -n "$w" ] && [ -f "$w" ] && WEB_WADS="$WEB_WADS $w"; done
if ! command -v node >/dev/null; then
  echo "web: SKIPPED the web patcher (no node)"
elif [ ! -f web/doomed.fwsc ]; then
  echo "web: SKIPPED the web patcher (no web/doomed.fwsc: a --release build writes it)"
else
  node tests/web_test.mjs web/doomed.fwsc build/host/web $WEB_WADS
fi
# the update path from felucca-bsp (ota.c, the update loader) with a package made in the test: the identity, the
# firmware's own frames, an install that keeps the project slots and the settings, refusals before any erase
cc -O2 -Wall -Wno-unused-function -o build/host/loader_test tests/loader_test.c
build/host/loader_test
# the flash parts accepted (flash_id.h), and no bare ID comparison left in the platform or the rescue
cc -O2 -Wall -Ifirmware/src -o build/host/flash_id_test tests/flash_id_test.c
build/host/flash_id_test
if grep -n '== 0x856014' firmware/src/platform.c firmware/src/recovery.c; then echo "bare flash ID comparison"; exit 1; fi
python3 tests/check_host.py
