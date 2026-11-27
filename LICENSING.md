# Licensing

DOOMed is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

`firmware/bsp/`, felucca-bsp's chip and board layer, is MPL-2.0 (each file's SPDX line, full text in
`firmware/bsp/LICENSE`). Those files sit inside the GPL-3.0-only work as MPL-2.0 files, as MPL-2.0 section 3.3
allows. A firmware built from DOOMed is GPL-3.0-only as a whole.

Files after Chocolate Doom and DOSBox are GPL-2.0-or-later, each marked by its SPDX line, and are used here under
GPL-3.0.

## Who made what

| | |
| --- | --- |
| The chip and board layer, `firmware/bsp/` (registers, boot entry, USB, the updater `ota.c`, the update loader), **MPL-2.0**: felucca-bsp d6b8f77, vendored as OPLBOX carries it | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments, Charles Vestal, Kerem Kilic (keremimo), and the others named in `firmware/bsp/NOTICE` |
| The rest of the platform: `app.ld`, `firmware/src/` `recovery.c`, `lcd.c`, `gfx.c`, `bootguard.h`, `uac_fir.h`; `tools/build.py`, `fm1_install.py`, `fm1pkg_make.py`, `lz4blk.py`, `get_toolchain.sh` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| Dinghy: the wiring `platform.c`, the host mode `tests/host.c`, `tests/loader_test.c`, `docs/API.md`, `docs/RULES.md`, `docs/MAKE-IT-YOURS.md`; `firmware/src/midi_uart.c` (Dinghy 0.4, from sloopDX after Felucca Salt); the flash-ID fix in `flash_id.h` (Dinghy f77bf03) | zvenson, https://github.com/zvenson/dinghy |
| OPLBOX: the audio path DOOMed keeps (the resampler, the overload guard, the scope, the battery icon, the slot store), `dbopl2.c` as an OPL2, `tests/dbcmp.c` | LXXero and the OPLBOX contributors, https://github.com/LXXero/oplbox |
| DOOMed: `firmware/src/doomed.c`, `seq.c/.h`, `oplvoice.c/.h` (with Chocolate Doom, below), `tools/genmidi2c.py`, `tools/gen_art.py` and the pixel art it draws, `tools/get_genmidi.sh`, `tools/get_chocolate.sh`, the tests in `tests/` not named above, the docs | the DOOMed authors |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Chocolate Doom `src/i_oplmusic.c` (Copyright (C) 1993-1996 Id Software, Inc., Copyright (C) 2005-2014 Simon Howard): DOOMed's voice engine `firmware/src/oplvoice.c` follows it and carries its frequency and volume tables. `tests/chocolate_ref.c` compiles the original from a checkout fetched at test time. No Chocolate Doom file is in this tree | GPL-2.0-or-later (combined under GPL-3.0) | <https://github.com/chocolate-doom/chocolate-doom> |
| DOSBox OPL emulator `dbopl` (DOSBox r3635 via Chocolate Doom 2.2.1, Copyright (C) 2002-2010 The DOSBox Team), reduced to an OPL2 as `firmware/src/dbopl2.c`; its tables generated into `dbopl2_tables.h` by `host/dbopl_gen.c` | GPL-2.0-or-later (combined under GPL-3.0) | <https://www.dosbox.com> |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## The instrument bank

No GENMIDI data is in this tree. A firmware contains the bank its build was given, and that bank's licence applies
to it:

- Freedoom's GENMIDI: BSD-3-Clause (Freedoom). Redistributable.
- DMXOPL (sneakernets): MIT. Redistributable.
- The GENMIDI of `doom.wad` / `doom2.wad`: id Software's. Build from it only for your own use.

## The sound effects

No sound is in this tree either. A firmware built with `SFX=` contains the sound effects of the WAD it was given
(`tools/doomsfx.py`), and that WAD's licence applies to them:

- Freedoom's `freedoom1.wad`: BSD-3-Clause (Copyright © 2001-2024 Contributors to the Freedoom project; the licence
  text is the release's `COPYING.txt`, which `tools/get_genmidi.sh` keeps in `.cache/freedoom/`). Redistributable:
  give that text with a firmware that carries them.
- `doom1.wad` / `doom.wad` / `doom2.wad`: id Software's. Build from them only for your own use. `--release` refuses
  any WAD that is not Freedoom's.

The web patcher (`web/`) does the same in a browser: the firmware it makes carries the bank, face and sounds of the
WAD it was given, under that WAD's licence. Made from id Software's WADs, it is for your own FM-1. The page and its
release package (Freedoom's data) can be shared; the patched firmware only when the WAD's licence allows.

## The screenshots

`docs/views.png` and `docs/img/start-*.png` are the host simulator's screens (`tools/manual_shots.sh`) with
Freedoom's bank and face. The face, and the patch names from that bank, are Freedoom's: BSD-3-Clause, Copyright ©
2001-2024 Contributors to the Freedoom project; the licence text is in `assets/freedoom/COPYING.txt` (the 0.13.0
release's). Nothing from id Software's WADs is in them.

## Trademarks

"Doom" is a trademark of id Software. "Felucca" and "Hügelton Instruments" are names of Hügelton Instruments.
"M-VAVE" and "FM-1" belong to their owners. DOOMed is not made or endorsed by any of them. The status bar's art is
original and drawn by `tools/gen_art.py`. The only game graphics in this tree are Freedoom's face in the screenshots
(below). A build given `FACE=` takes Doom's
status-bar face from that WAD (`tools/doomface.py`): id Software's art, so keep such a build to yourself, as with
their GENMIDI. `--release` takes it only from Freedoom's WAD (BSD-3-Clause), whose face is its own art.
