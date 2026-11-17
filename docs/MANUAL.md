# DOOMed controls

## The screen

- **Top line:** `DOOMED`, the project's slot (`S3`, `S-` if unsaved), then `EXT` when the clock is external, `REC`
  when recording is armed and `EDIT` in step entry. Messages appear here for two seconds.
- **Main view:** one row per track: a lamp that flashes on each note, the track (`D`, `2`-`5`), the patch number
  and name (the drum row names the last drum key played), the level bar or `MUTE`, and the octave (the drums show
  the key window, `W1`-`W3`). Below the rows are the selected track's 64 steps, 16 per row. Lit steps have notes,
  the white step is the playhead, and a white frame marks the EDIT cursor.
- **Status bar:** TEMPO (dashes while waiting for an external clock), PAT (a small digit is the pattern queued for
  the next bar), the face, VOICES (one segment per chip voice: bright for a held note, dark red while it rings
  out), STEP, the CPU load of the audio interrupt, and the track's length and the swing. In EDIT that last line
  shows the cursor step's gate and velocity instead (amber; `VEL -` for an empty step).
- **The face** follows the voices in use: bored (none), awake (1-2), grinning (3-5), straining (6-8), screaming
  (all the voices, or a note was just cut to make room). With more than nine voices (VOICES in the menu) the
  bands are thirds of the count, and the voice meter shows two rows of nine. It shows knocked out after an audio
  overload, and nods on every beat while playing.

## Buttons and knobs

| | |
| --- | --- |
| **PLAY** | start from the top / stop. After an audio overload, PLAY clears it |
| **HOME** | back to step 1 (the EDIT cursor too) |
| **REC** | arm recording: while the pattern plays, the keys and incoming MIDI land on the nearest step, held as long as you held them |
| **EDIT** | step entry on / off |
| **SEQ** | the grid: all five tracks, 16 steps per page (the page follows the playhead or the cursor) |
| **FX** | the scope: nine oscilloscopes, one per voice of the first chip, labelled with the track and patch |
| **GLO** | the menu |
| **SAVE** | opens the menu at SAVE TO SLOT; press SAVE again to save |
| **ARP** | mute / unmute the selected track |
| **LFO** (tapped) | the mixer (below) on / off |
| **LFO** (held) | the first five white keys (F3 G3 A3 B3 C4) mute tracks D 2 3 4 5 |
| **OCT− / OCT+** | the selected track's octave, −3..+3. On the drums it moves the 27 keys across the 47 drum keys |
| **SELECT** | the track |
| **PRESETS** | the track's patch, 0-127 (not on the drums) |
| **ALGO** | the track's level |
| **K1** | tempo, 30-300 BPM |
| **K2** | pattern 1-8: queued for the next bar while playing, immediate while stopped |
| **K3** | the selected track's length, 1-64 steps |
| **K4** | swing, 50-75 % |
| **MASTER** | volume |

## The mixer (LFO tapped)

A fader for each track: its patch, its level (bar and number), the voices it holds (the red column), a lamp that
flashes on each note, and M / S. The selected track is highlighted. A track a solo silences turns grey.

| | |
| --- | --- |
| **K1 K2 K3 K4** | the levels of tracks 2 3 4 5 |
| **ALGO** | the selected track's level (SELECT picks it, so this is how the drums are set) |
| **F3 G3 A3 B3 C4** | mute D 2 3 4 5 |
| **D4 E4 F4 G4 A4** | solo D 2 3 4 5: with any track soloed, the sequencer plays only soloed tracks (a mute still wins) |

The key LEDs show the mutes and solos, and the keys play no notes while the mixer is open. Levels and mutes are
saved with the project. Solos are not, and a project load clears them. Tap LFO again (or press SEQ, FX or GLO) to
leave.

## Keys

The 27 keys play the selected track: melodic tracks from F3 at octave 0, the drums from key 35 (Acoustic Bass
Drum) at window 1. They play at the key velocity set in the menu.

## Step entry (EDIT)

Each key puts its note on the cursor's step, or takes it off if the note is already there. Keys pressed together
go in as a chord, up to four notes. When all keys are up, the cursor moves to the next step. The key LEDs show the
cursor step's notes.

| | |
| --- | --- |
| **K1** | move the cursor |
| **K2** | the step's gate, in quarter-steps (2 = half a step, 4 = a full step, longer ties over), shown as `GATE` at the bottom right. The gate set last carries on: notes entered on empty steps get it too, until you change it |
| **K4** | the step's velocity |
| **SCL** | clear the step |
| **ENV** | skip a step (a rest) |

While recording a playing pattern, the keys record rather than enter steps.

## The menu (GLO)

SELECT picks a line (the menu scrolls) and K1 changes its value. ENV runs the action. Actions that destroy
something (LOAD, COPY, CLEAR, NEW, and SAVE over a used slot) ask `ENV: SURE?` and need a second ENV within three
seconds.

| | |
| --- | --- |
| MIDI CHANNELS | which four channels play tracks 2-5: 1-4, 5-8, 9-12, 13-16. Channel 10 is always the drums, so the 9-12 block reaches only three tracks |
| CLOCK | INTERNAL, or EXTERNAL: MIDI clock (USB or TRS) drives the sequencer, MIDI start/continue/stop control it, and PLAY does nothing |
| 2ND VOICES | ON: double-voice instruments use two voices, as in Doom. OFF: one, so more notes fit |
| VOICES | 9, 12, 15 or 18. Nine is Doom on an OPL2 (a Sound Blaster); more run a second OPL2, as Doom's OPL3 mode had 18. More voices cost CPU while they sound: watch the CPU figure (keep it under 85 %). Changing it stops the notes that sound; the pattern plays on |
| KEY VELOCITY | the panel keys' velocity |
| SAVE TO SLOT | K1 picks the slot (1-9). Saving stops the sequencer and is silent for about half a second |
| LOAD SLOT | the slot's project replaces the current one |
| COPY PATTERN TO | the playing pattern onto another |
| CLEAR TRACK / CLEAR PATTERN | the selected track in this pattern / every track in this pattern |
| NEW PROJECT | an empty project, 120 BPM, the default patches: E1M1's (2 Distortion Guitar, 3 Overdriven Guitar, 4 picked Electric Bass an octave down), 5 String Ensemble |

The MIDI, clock, voice, voice count and velocity settings, and the slot last saved or loaded, survive power-off.
The slot is loaded again at power-on. Changes made after the last save are not kept: save before switching off.

## MIDI

| Message | Effect |
| --- | --- |
| Note on / off | plays the track, and records it when REC is armed and the pattern plays |
| Program change | the track's patch (melodic tracks) |
| CC 7 | the track's level |
| CC 120, 123 | all notes off on that track |
| Pitch bend | the upper 7 bits, ±2 semitones, as Doom |
| Clock, start, continue, stop | with CLOCK set to EXTERNAL |

USB and the TRS jack are merged. Over USB the FM-1 shows up as `DOOMed FM-1`.
