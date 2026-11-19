# Credits

DOOMed is a fork of OPLBOX. It stands on the work of the people and projects named here. Licences and copyright
lines are in [LICENSING.md](LICENSING.md); this file says who did what.

## Base

- **OPLBOX**, LXXero, https://github.com/LXXero/oplbox: the fork's base, forked at commit `cd008e1`
  (cd008e19c5e0e6a45779ea57bcb0fb76d74e8ab6, 28 October 2026); this repository's history up to it is LXXero's. It contributes the OPL2 audio path on the
  FM-1 (dbopl reduced to one OPL2 and checked against DOSBox, the resampler, the overload guard, the scope) and the
  flash slots.
- **Dinghy**, zvenson, https://github.com/zvenson/dinghy: OPLBOX's base, with its wiring (`platform.c`), its host
  mode (`tests/`) and its docs. DOOMed also takes from it the TRS MIDI reader (0.4) and the UC25HQ80 flash fix
  (f77bf03).
- **Felucca**, Leo Kuroshita (@kurogedelic), Hügelton Instruments, https://github.com/hugelton/Felucca: the
  platform (boot, USB, the updater, the rescue, the screen, the panel).
- **felucca-bsp**, https://github.com/hugelton/felucca-bsp: Felucca's chip and board layer (Leo Kuroshita,
  Charles Vestal, keremimo and the others in `firmware/bsp/NOTICE`).
- **SLOOP**, isod89, https://github.com/isod89/sloop-fm1: the changes to that platform that Dinghy builds on.

## Changes taken from others

- **dinghy PR #4**, sgarrettnelson: `fm1_lcd_hw_init()` before the OCT− check at power-on (via OPLBOX).
- **Felucca [Salt]**, ChanceTheMaker, and keremimo, who found the bug: the TRS ring read by content
  (`midi_uart.c`).

## Third-party code

- **Chocolate Doom**, Simon Howard and contributors, after id Software's DMX usage: `i_oplmusic.c`, which DOOMed's
  voice engine follows and which the tests compare it against.
- **DOSBox** `dbopl` (The DOSBox Team), via Chocolate Doom 2.2.1 and OPLBOX.
- **Terminus** font 8x16.

## Instrument banks used in testing

- **Freedoom** (the Freedoom project, BSD-3-Clause) and **DMXOPL** (sneakernets, MIT): fetched at test time,
  never stored here.
