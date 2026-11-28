# DOOMed: a GENMIDI groovebox for the M-VAVE FM-1

Custom firmware for the M-VAVE FM-1 whose only sound source is an emulated OPL2 playing the instrument bank from
Doom's GENMIDI lump: 128 melodic patches and 47 percussion patches, on nine voices (up to 27 in the menu), played the way Doom's DMX sound
library played them. It is a five-track step sequencer and a five-part MIDI sound module.

DOOMed is a fork of [OPLBOX](https://github.com/LXXero/oplbox) (GPL-3.0) by **LXXero**, forked at commit
[`cd008e1`](https://github.com/LXXero/oplbox/commit/cd008e19c5e0e6a45779ea57bcb0fb76d74e8ab6) (28 October 2026).
The history up to that commit is LXXero's work on OPLBOX, kept here as it was. OPLBOX is built on Dinghy, Felucca
and SLOOP, and DOOMed keeps their boot path, update loader, USB rescue and installer unchanged. Thanks to LXXero
for OPLBOX, which made DOOMed possible: see [CREDITS.md](CREDITS.md) for everyone else.

**Status: 0.1, not released. It runs on an FM-1:** installed with `tools/fm1_install.py`, playing patterns and MIDI,
with saving and loading, the voice count and the mixer in use. The host simulator's tests cover the rest.

![The main screen, the grid, the scope and the menu](docs/views.png)

## What it does

- **Five tracks.** D is the drum track: the 47 percussion patches on keys 35 to 81. Tracks 2 to 5 are melodic,
  each with one of the 128 patches, a level and an octave.
- **Sequencer.** 64 steps per track, each track with its own length, so tracks of different lengths drift against
  each other. A step holds up to four notes and a gate length. There are 16 patterns per project (0-F), swing, mutes, step
  entry and live recording, and takes counted in by a metronome or started by your first note or MIDI Start.
  A song chains patterns, each row with its passes and its own track mutes.
  Ten projects fit in the flash slots.
- **MIDI module.** MIDI comes in over USB and the TRS jack. Five channels in a row play the five tracks, the
  drums on the first (1-5 by default, or any five from 2-6 to 12-16). It takes note on/off, program change, CC 7, CC
  120/123 and pitch bend. The sequencer can follow external MIDI clock, start, continue and stop.
- **Sound.** DOSBox's dbopl as OPLBOX reduced it to one OPL2. The voice engine follows Chocolate Doom's
  `i_oplmusic.c`: the same frequency and volume tables, double-voice instruments with fine tuning, fixed-pitch
  percussion and base note offsets. For the same notes it writes the same OPL registers in the same order as
  Chocolate Doom, and the host tests check this.
- **Screen.** A status bar in the style of an old shooter, drawn from scratch (`tools/gen_art.py`). It shows tempo,
  pattern, a nine-segment voice meter, the step, and a helmeted face that nods on the beat and gets more alarmed
  as the voices fill up. Built with `FACE=` (below), it shows Doom's own face from your WAD instead.

The manual, starting with a step-by-step walkthrough, is [docs/MANUAL.md](docs/MANUAL.md).

## Your WAD in a browser (web patcher)

The easiest way to get your own Doom's instruments, face and sound effects onto an FM-1, with no build tools: a
page that takes a release firmware (Freedoom's data built in), puts your WAD's bank, face and 26 sounds into it,
and installs it over USB.

```sh
python3 tools/serve_web.py               # then open http://localhost:8000 in Chrome, Edge or Firefox
```

1. Connect the FM-1 with a USB data cable and switch it on.
2. Choose your WAD (`doom1.wad`, `doom.wad`, `doom2.wad`, `freedoom2.wad`, or a PWAD). The page shows what it found:
   the bank, the face, which of the 26 sounds, and how much of the firmware's room they take.
3. Press **Install on the FM-1** and allow MIDI access. The bar goes green when the FM-1 has restarted with it.

The WAD never leaves your computer: the page reads it and patches the firmware in the browser (`web/wad.js`,
`web/fwsc.js`) and installs it over WebMIDI (`web/install.js`, the same update as `tools/fm1_install.py`). Whatever
a WAD lacks is kept from the firmware: a PWAD with three sounds changes those three. **Download .fwsc** saves the
patched firmware instead, for `tools/fm1_install.py` or a browser without WebMIDI (Safari). Installing keeps the six
project slots and the settings. A firmware made from a WAD that isn't free (anything but Freedoom's) is for your own
FM-1: don't share it.

The page patches `web/doomed.fwsc`, which a release build writes (below, with Freedoom's WAD for `GENMIDI=`,
`FACE=` and `SFX=`). WebMIDI needs `https` or `localhost`, so open the page through `tools/serve_web.py`, not as a
file; `web/` can also be published as it is (GitHub Pages, say) with a release package beside it.

## The instrument bank

No GENMIDI data is in this repository. The build takes it as an argument: a WAD with a GENMIDI lump (`doom.wad`,
`doom2.wad`, `freedoom1.wad`, a PWAD) or the lump as a file of its own (`.op2`).

```sh
tools/get_genmidi.sh                      # Freedoom's (BSD) and DMXOPL's (MIT) banks into .cache/genmidi/
./build.sh GENMIDI=.cache/genmidi/freedoom.op2
./build.sh GENMIDI=~/doom2.wad            # your own copy of the game: a firmware for your own FM-1
```

Freedoom's and DMXOPL's banks can be redistributed. A firmware built from id Software's WADs contains their
instrument data, so keep such a build to yourself.

## Doom's face in the status bar (optional)

```sh
./build.sh GENMIDI=~/doom2.wad FACE=~/doom2.wad
```

`FACE=` takes the status-bar face (the `STF*` patches and the `PLAYPAL` colours) from a Doom WAD at build time
(`tools/doomface.py`; or later, from the web patcher). The bar then shows it at twice its size in place of DOOMed's own face. The voices are its
health: the more you hold, the more beaten it looks. A note cut to make room is a hit (ouch), every voice held is a
rampage, a new pattern gives the evil grin, and an audio overload is death. While playing it nods on every beat,
glances for a beat at the start of each bar (right and left on alternate bars), and changes its look only on the
beat. Nothing of it is in this repository. It is id Software's art, so a firmware built with it is for your own
FM-1, and `--release` takes `FACE=` only from Freedoom's WAD.

## Doom's sound effects on the drum track (optional)

```sh
./build.sh GENMIDI=~/doom1.wad SFX=~/doom1.wad                    # id's sounds: for your own unit
./build.sh GENMIDI=.cache/genmidi/freedoom.op2 SFX=.cache/freedoom/freedoom1.wad   # Freedoom's: releasable
```

`SFX=` takes 26 of the game's sound effects (pistol, shotgun, doors, switches, pick-ups, the player, zombies, imps,
demons) from a Doom WAD at build time (`tools/doomsfx.py`, which lists them). They play on the drum track from key
82: OCT+ past `W3` reaches the `FX` window. Freedoom's WAD (BSD 3-clause; `tools/get_genmidi.sh` keeps it in
`.cache/freedoom/`) has its own recordings under the same names, and a release build may carry them. Any other WAD's
sounds are its owner's: `--release` refuses them.

The bank, the face and the sounds go into one block after the code (`tools/wadblob.py`, which has its layout;
`firmware/app.ld`: from `0x02022000`, 442,588 bytes of room). The firmware reads them from there at power-on, and
that block is what the web patcher replaces.

## Projects: backup, restore, clear, and built in (optional)

```sh
python3 tools/fm1_projects.py list                        # which of the six slots are used
python3 tools/fm1_projects.py backup                      # every used slot -> projects/slotN.dmp
python3 tools/fm1_projects.py restore projects/slot1.dmp 4  # a file into slot 4 (asks before replacing a used one)
python3 tools/fm1_projects.py clear 4 5                   # empties slots 4 and 5 (asks first; --yes doesn't)
./build.sh GENMIDI=~/doom1.wad PROJECT=projects/mine.dmp  # built in: slot 1 gets it at power-on, if empty
```

`tools/fm1_projects.py` talks to the FM-1 running DOOMed over USB-MIDI. A `.dmp` file is a slot exactly as the
flash holds it (header, CRC, project), the same as the host simulator's slot files. `PROJECT=` takes one file or
several, comma-separated, for slots 1, 2, ...: at power-on each goes into its slot only when that slot is empty, so
nobody's saved work is overwritten, and on an FM-1 with no project loaded the first becomes the current one (in
SONG mode if it has a song). Files from a firmware whose project format differs are refused, at the restore or at
the build. `projects/*.dmp` is git-ignored: what you build in is yours to give away, or not.

## Build

Linux x86-64 (macOS through Docker), Python 3 with Pillow, the JieLi toolchain and three files of the JieLi AC79 SDK:

```sh
tools/get_toolchain.sh                    # the toolchain into ~/.jieli
git clone --depth 1 -b AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK ~/fw-AC79_AIoT_SDK
./build.sh GENMIDI=path                   # -> build/doomed.fwsc
./build.sh GENMIDI=path --release 0.1     # -> build/doomed-0.1.fwsc, identity FM-1_951
```

The build checks the image size, RAM, the RAM code, ROM references and that only `firmware/bsp/` touches
registers.

## Test (host simulator)

```sh
tools/get_chocolate.sh                    # optional: Chocolate Doom's source and the original dbopl, as references
tests/run_host.sh GENMIDI=.cache/genmidi/freedoom.op2
```

This runs:

- the GENMIDI tool against a synthetic lump, 10 malformed inputs and both free banks;
- the voice allocator's rules (`tests/oplvoice_test.c`) and the sequencer (`tests/seq_test.c`);
- four MIDI phrases (single notes, every program, every drum, bend and volume) through DOOMed's engine
  (`tests/opltrace.c`) and through Chocolate Doom's own `i_oplmusic.c` and `opl.c` compiled unmodified
  (`tests/chocolate_ref.c`). The register writes must be identical;
- the OPL core in lockstep with the original dbopl on those traces, sample for sample;
- the firmware in the simulator, driven through the panel and MIDI (`tests/script_seq.txt`: step entry, playback,
  a pattern change, MIDI channels, save/new/load, MIDI clock), with screenshots and a WAV;
- OPLBOX's loader, updater and flash-chip tests, unchanged.

To compare against your own build of Chocolate Doom, `tests/opltrace.c` prints `microseconds register value` for
any phrase file or `.mid`:

```sh
build/host/opltrace build/host/genmidi.op2 song.mid > doomed.txt
build/host/chocolate_ref build/host/genmidi.op2 song.mid > chocolate.txt
diff doomed.txt chocolate.txt                     # only the last line, a comment, differs, unless voices ran out
```

When notes outnumber the voices, DOOMed releases the oldest held note. A second voice never takes a voice from
the drums or from its own track. That is DOOMed's rule, not DMX's, so phrases that run out of voices differ by
design.

## Install

Before the first install, read [docs/HARDWARE.md](docs/HARDWARE.md): the exact command, the way back to M-VAVE's
firmware, and what to do if the screen stays black.

Installation is the same as for any Felucca-family firmware: `tools/fm1_install.py doomed-0.1.fwsc`, or a local
file through the FM-1 Firmware Hub. To open the USB rescue, hold **OCT−** before switching on. The screen then
reads `DOOMED USB RESCUE`.

DOOMed accepts both flash chips FM-1s carry: the Puya P25Q80 (`0x856014`) and, on newer units, the UC25HQ80
(`0xB36014`). Upstream OPLBOX accepts only the first. On a newer unit it saves nothing and its updater and rescue
refuse to install, so do not put upstream OPLBOX on such a unit.

**Tested on:** DOOMed has only been tested on one FM-1, the author's, which has the UC25HQ80 flash chip
(`0xB36014`). On that unit DOOMed has been:

- installed over [Polly](https://charlesvestal.github.io/fm1-polly/install/), whose installer had put
  [m-bootloader](https://github.com/jvitkauskas/m-bootloader) on the unit (probably 1.2), then updated over itself
  many times with m-bootloader in place,
- installed over official V16 (`FM-1_016`) on the stock bootloader (M-VAVE's update had replaced m-bootloader),
  with the projects restored from a backup afterwards,
- installed over official V15 (`FM-1_015`) with `tools/fm1_install.py`, right after the unit was put back to V15
  with its factory presets (see "Going back to M-VAVE's firmware" below). The six slots read as empty afterwards,
  as expected.
- installed with [m-bootloader](https://github.com/jvitkauskas/m-bootloader) put back on the unit, then switched
  to another firmware and back to DOOMed (2026-11-28).

DOOMed never writes the boot area, so it keeps whichever bootloader is there.

**Recommended: install m-bootloader first.** [m-bootloader](https://github.com/jvitkauskas/m-bootloader) replaces
the stock boot code with a recovery menu (hold **PLAY** at power-on, or it opens by itself when the firmware is
missing or broken) that can take a new firmware over USB whatever is installed. With it you can switch between
DOOMed and other firmwares and still have a way back if an install goes wrong. DOOMed's own USB rescue
(**OCT−** at power-on) only helps while DOOMed is the firmware installed. M-VAVE's updaters put the stock boot
code back, so reinstall m-bootloader after using them.

DOOMed should also work on the older Puya P25Q80 (`0x856014`), the chip OPLBOX and Felucca were first written
for. DOOMed uses their flash code unchanged, and both chips take the same commands. But it has not been tested on
a P25Q80. To see which chip your unit has, run `tools/fm1_projects.py list` once DOOMed is installed.

### Going back to M-VAVE's firmware, with the factory presets

M-VAVE's usual updater (M-Updater / M-UPGRADE) installs the stock firmware but leaves its presets broken: garbage
names and notes that never stop. Reset Patches and reinstalling do not fix that. The stock firmware keeps its
presets in the same flash area where DOOMed, and other custom firmwares, keep their data, and that updater never
rewrites it. M-VAVE's *other* updater does. This was done on the author's unit, from DOOMed back to V15:

1. Back up your projects: `tools/fm1_projects.py backup`. They do not carry over.
2. On Windows, download M-VAVE's alternative updater,
   [FM1.zip](https://community.m-vave.com/bbs/api/software?file=FM1.zip), and unzip it. Don't run it from inside
   the zip.
3. Get the firmware you want as a `.fwsc` file from M-VAVE, e.g. V15 (`FM-1_015`) or V16, the
   [latest](https://yms-file-store.oss-cn-hongkong.aliyuncs.com/software/firmware/FM-1.fwsc).
4. Connect the FM-1, close other MIDI apps, and run `M-UPGRADE-FM1\M-UPGRADE-FM1.exe`. Choose the `.fwsc` in its
   file dialog and install it. Without a file it installs its own built-in firmware, V14.
5. When the FM-1 is back, press **Update Preset**. This erases the preset area and writes the factory bank the
   program carries, and it takes care of what DOOMed left there.
6. Switch off and on. Preset names should read normally (PIANO 1, GRANDPIANO, ...) and notes should stop when
   you let go.

Tested: V15 with the factory presets, on the UC25HQ80 unit above (2026-11-27). Not tested: the same route to V16.
The preset bank comes from the V14-era program. If presets look wrong on a later firmware, install the program's
built-in V14, press Update Preset again, then update with M-VAVE's usual updater, which keeps presets.

On stock V15 some factory presets, e.g. 034 DS GUITAR, cannot be switched from mono to poly in EDIT. That is the
stock firmware, not something DOOMed left behind. To go back to DOOMed, install it as before (see
[docs/HARDWARE.md](docs/HARDWARE.md)) and restore your projects with `tools/fm1_projects.py restore`.

### Switching firmwares: your data

- **Back up before you install.** DOOMed's six project slots use the same flash area where OPLBOX keeps its
  songs (`0x98000`–`0xE0000`). Another firmware's data there shows as empty slots in DOOMed. It is not read
  and not erased, but saving a project over a slot overwrites it.
- **Leaving DOOMed:** back up your projects first (`tools/fm1_projects.py backup`), then install the other
  firmware with its own updater. For the stock firmware, use the steps in "Going back to M-VAVE's firmware" above
  so the presets come back too. DOOMed projects do not carry over.
- During an install, keep the FM-1 charged and the cable steady, and close other MIDI apps. If an install is
  cut off, [m-bootloader](https://github.com/jvitkauskas/m-bootloader) (recommended, see "Install" above) or
  DOOMed's USB rescue (**OCT−** at power-on) gets you back.

Flash map (1 MiB). DOOMed's firmware only erases or programs the ranges marked *written by the firmware*.
Each slot and the settings sector has a magic word and a CRC-32, and is written header last. A slot or sector
that fails the check counts as empty.

| Range | What | Written by |
|---|---|---|
| `0x00000`–`0x04000` | flash head: JieLi's boot code, or m-bootloader in its place | nothing in DOOMed |
| `0x04000`–`0x93000` | the firmware image and the WAD data | the update loader only |
| `0x93000`–`0x97000` | update records | the update loader (erases a finished one) |
| `0x97000`–`0x98000` | Felucca data area, unused by DOOMed | nothing in DOOMed |
| `0x98000`–`0xE0000` | project slots 1–6, 48 KiB each, 4 KiB-aligned | the firmware (SAVE, USB restore) |
| `0xE0000`–`0xE5000` | update-loader staging | the firmware (when an update starts) |
| `0xE5000`–`0xFC000` | update records (the stock firmware's at `0xE8F00`) | the update loader (erases a finished one) |
| `0xFC000`–`0xFD000` | DOOMed settings (GLO page) | the firmware |
| `0xFD000`–`0x100000` | rest of Felucca's globals area | nothing in DOOMed |

## Files

| | |
| --- | --- |
| `firmware/src/doomed.c` | the app: audio interrupt, clock, MIDI in, the screens, the slots |
| `firmware/src/oplvoice.c/.h` | the voice engine, after Chocolate Doom (GPL-2.0-or-later) |
| `firmware/src/seq.c/.h` | the sequencer, plain C, tested on its own |
| `firmware/src/dbopl2.c/.h` | the OPL2 core (DOSBox dbopl, via OPLBOX) |
| `firmware/src/midi_uart.c` | MIDI in on the TRS jack (Dinghy 0.4) |
| `firmware/src/platform.c`, `recovery.c`, `bootguard.h`, `firmware/bsp/` | the platform, the rescue, the boot guard, the updater: OPLBOX's, with the flash-ID fix and TRS MIDI switched on |
| `tools/genmidi2c.py` | GENMIDI (WAD or .op2) to a C table |
| `tools/gen_art.py` | the status bar's pixel art |
| `tools/doomface.py` | Doom's status-bar face from your WAD, for `FACE=` |
| `tools/doomsfx.py` | Doom's sound effects from a WAD, for `SFX=` |
| `tools/wadblob.py` | the bank, face and sounds as the one block the firmware reads |
| `web/` | the web patcher: `index.html`, `wad.js` (a WAD to the block), `fwsc.js` (a package opened, patched, sealed), `install.js` (the update over WebMIDI) |
| `tools/serve_web.py` | serves `web/` on localhost |
| `tools/fm1_projects.py` | back up and restore projects over USB; projects built in, for `PROJECT=` |
| `tests/` | the host simulator and the tests above |

## Licence

GPL-3.0-only, with `firmware/bsp/` under MPL-2.0. See [LICENSING.md](LICENSING.md) and [CREDITS.md](CREDITS.md).
"Doom" is a trademark of id Software. DOOMed is not affiliated with id Software, M-VAVE, OPLBOX or Felucca, and
contains no game assets.
