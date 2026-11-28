# DOOMed 0.1 (unreleased, identity FM-1_951; runs on an FM-1)

The first version, forked from OPLBOX at cd008e1.

- Accepts the UC25HQ80 flash chip (`0xB36014`) beside the Puya P25Q80, in the platform and in the USB rescue,
  after Dinghy f77bf03. Without it, a newer FM-1 saved nothing and refused the updater and the rescue.
- Removed from OPLBOX: the Macs Opera player, the 18 built-in songs, the tracker and instrument editors, the
  arpeggiator, the Nuked-OPL3 core, the WiFi and Bluetooth test pages and their stacks, tools, tests and docs.
- `tools/genmidi2c.py`: a GENMIDI lump from a WAD or an `.op2` file as a C table, validated. The build and the
  tests take `GENMIDI=path`, and no bank is in the repository.
- The voice engine (`oplvoice.c`), after Chocolate Doom's `i_oplmusic.c`. It writes the same registers as Chocolate
  Doom for the same notes; when voices run out it uses its own stealing rule.
- VOICES in the menu: 9 (an OPL2, the default), 12, 15 or 18 voices; past nine a second OPL2 runs beside the
  first, its registers at 0x100 like an OPL3's second bank. At nine the registers are still Chocolate Doom's. The
  menu scrolls; the voice meter and the mixer show a second row / column.
- Saved projects read back: the slots are read through XIP, which needs the plain (unencrypted) window that
  `fl_plain_window_init` sets up and nothing called. Every slot read as empty after a save.
- The USB name is `DOOMed FM-1` (MIDI port and audio device), not `Felucca`.
- The EDIT cursor is a white frame with a black line inside, not orange: track 2 is orange too.
- VOICES goes to 27: past 18 a third OPL2 runs beside the other two (registers at 0x200), only while the limit
  reaches it. The voice meter shows a row of nine a chip, the mixer a column a chip.
- MIDI CHANNELS picks any five channels in a row, 1-5 to 12-16: the drums on the first, tracks 2-5 on the next
  four, so the drums are no longer fixed on channel 10. The default is 1-5; settings saved by an earlier build
  start at 1-5 too. `tools/play_mus.py --channel N` follows it.
- Steps with notes show the beat too: off the quarter notes (all but 1, 5, 9, 13) a filled step is 5/8 of its
  track's colour, on them the full colour, so a full row still shows where each beat starts. Muted, two greys.
- EDIT: the gate set with K2 carries on to the next notes entered on empty steps, not back to 2.
- The web patcher (`web/`, served by `tools/serve_web.py`): choose a WAD in the browser and its instrument bank,
  face and 26 sound effects go into a release firmware, installed over WebMIDI (or downloaded as a `.fwsc`). The WAD
  stays on the computer; what it lacks is kept from the firmware, so a PWAD can change a few sounds.
- The bank, the face and the sounds are now one block after the code (`tools/wadblob.py`, `firmware/app.ld`), read
  at power-on, instead of C tables compiled in. The build takes the same `GENMIDI=`, `FACE=`, `SFX=`. A release may
  carry Freedoom's face too, and a `--release` build copies its package to `web/doomed.fwsc`.
- KEY TRANSPOSE in the menu: the panel keys of tracks 2-5 play -12 .. +12 semitones from where OCT- / OCT+ put
  them, saved with the other settings. The drum keys and MIDI in are not shifted. Settings saved by an earlier build
  load as they were, with KEY TRANSPOSE 0.
- BOOST in the menu: the mix 0, +3, +6 or +9 dB louder (jack, speaker and USB audio), with a soft limit from -2.5 dBFS
  so loud passages round off instead of clipping. Doom's music peaks around -16 dBFS and the jack and speaker
  play 6 dB under full scale, so at 0 dB it was quiet. Saved with the settings, in a spare byte. No +12: that
  loud, a full mix could damage the built-in speaker.
- The manual starts with Getting started: a beat, a riff, play, save and load, with screenshots from the simulator
  (`tools/manual_shots.sh`, `tests/script_start.txt`, also run by `tests/run_host.sh`).
- `FACE=path` in the build: the status bar shows Doom's face from your WAD (`tools/doomface.py`), at 2x, its
  frame chosen from the voices; for your own unit, refused by `--release`.
- Song mode: SEQ twice opens the song, a list of rows, each a pattern, its passes (1-64) and its track mutes
  (on top of the live mutes). K3 there turns SONG mode on (PLAY plays the song), K4 picks LOOP or STOP at the end;
  K2 elsewhere goes back to PATTERN mode. The song is saved with the project (194 bytes more).
- Takes: PLAY with REC armed counts in 1 or 2 bars on a wood block, or waits for the first note or MIDI Start
  (COUNT IN in the menu: OFF, 1 BAR, 2 BARS, WAIT). After one pass of the selected track, REC turns off and the
  pattern plays on. REC pressed while playing records as before, with no end.
- USB audio (the FM-1 as a recording device on the computer) takes the mix before the MASTER knob, at full level:
  the knob sets only the jack and the speaker. It used to follow the knob, so a quiet MASTER recorded near silence.
- A queued pattern starts when the playing pattern's longest track ends, not at the next 16-step bar.
- Sixteen patterns a project, numbered 0-F (one hex digit on the bar, the menu and the song), and six project
  slots of 48 KiB in 0x98000..0xE0000 (OPLBOX's song slots and the 32 KiB after them). Saving is silent for about
  0.6 s. Projects saved before (ten or eight patterns, 32 KiB slots) are not read: their slots show EMPTY.
- The sequencer: five tracks, 64 steps, sixteen patterns, six project slots.
- MIDI in over USB and the TRS jack (Dinghy 0.4's reader), channel blocks, MIDI clock.
- The status bar and face, drawn in `tools/gen_art.py`.
- `SFX=path` in the build: 26 of Doom's sound effects from a WAD (`tools/doomsfx.py`) on the drum track from key 82,
  the `FX` window after `W3`, and from MIDI channel 10. One-shots to their end, eight at once, the same sound
  restarting its voice; velocity times the drum level. id's sounds are for your own unit; Freedoom's
  (`tools/get_genmidi.sh` now keeps `freedoom1.wad` in `.cache/freedoom/`) are BSD and a `--release` may carry them.
  Tested by `tests/script_sfx.txt`.
- PO SYNC in the menu: the jack's left channel carries a 4.3 ms pulse every eighth note (2 a quarter, as Pocket
  Operators and Volcas take it) while the sequencer plays, and the right the sound. The pulse ignores MASTER; USB
  audio keeps the sound on both channels. Kept in a spare bit of the settings, so earlier settings still load.
  Tested by `tests/script_sync.txt` and `tests/check_sync.py`.
- Project backup over USB: `tools/fm1_projects.py` lists the slots, backs them up to `.dmp` files (a slot exactly
  as flash holds it) and restores a file into a slot, through four SysEx commands of the app's own in the
  updater's framing (INFO, READ, WRITE, COMMIT; a restore is checked for size and CRC before it is written).
  `PROJECT=a.dmp[,b.dmp...]` in the build carries them: slot 1, 2, ... get them at power-on when empty. Tested by
  `tests/projects_test.py` against the app in the simulator.
- Clearing a slot: CLEAR SLOT in the menu (after LOAD SLOT; K1 the slot, ENV twice), and
  `tools/fm1_projects.py clear SLOT ... [--yes]` through a fifth command, CLEAR (0x64). The slot's sectors are
  erased; the project playing stays, without a slot if it came from that one.
- Package identity `FM-1_95N` (a private build, not on the hub), settings magic `DMED`, slot magic `DMPG`. OPLBOX's settings and songs
  are not read, and stay in flash until overwritten.

OPLBOX's own history is in its repository, https://github.com/LXXero/oplbox, and in this repository's git log
before b148959.
