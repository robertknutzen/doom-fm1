# DOOMed manual

## Getting started

A first pattern from an empty project: a drum beat, a guitar riff, then play, save and load. The pictures come from
the simulator (`tools/manual_shots.sh`), which shows the CPU load as 0 %; on the FM-1 it shows the real figure.

### 1. Switch on

<img src="img/start-01-start.png" width="240" alt="The main view of a new project">

The main view: one row per track, **D** (the drums) and **2**–**5**, each with its patch, level and octave. The
selected track is highlighted. Below the rows are its steps, 16 per row. `S-` at the top means the project hasn't
been saved yet. A new project has 16-step patterns at 120 BPM. SELECT picks the track.

### 2. Enter a drum beat

<img src="img/start-02-edit-drums.png" width="240" alt="EDIT on the drum track, five steps entered, the cursor on step 9">

With **D** selected, press **EDIT**. `EDIT` appears at the top, and a white frame marks the cursor's step.

- **Put a note on the step:** press a key. The cursor moves to the next step when you let go. At window `W1` the
  drum keys run up from F3 = 35 Acoustic Bass Drum, one General MIDI drum per key: **F♯3** is 36 Bass Drum,
  **G♯3** 38 Snare, **C4** 42 Closed Hi-Hat. The drum row names the last drum key you played.
- **Several drums on one step:** press the keys together (up to four).
- **Leave a step empty:** press **ENV**.
- **Take a note off again:** press its key on that step.

The picture shows kick and hat on step 1, hat on 3, snare and hat on 5, hat on 7, kick on 8, with the cursor on
step 9. Carry on to step 16. The cursor then wraps back to step 1.

### 3. A riff on track 2, with a longer gate

<img src="img/start-03-gate.png" width="240" alt="Track 2 selected in EDIT, GATE 4 in the status bar">

1. Turn **SELECT** to track **2** (still in EDIT).
2. Press **OCT−** once, so the keys start at F2.
3. Turn **K2** to set the gate: how long each note holds, in quarter-steps (2 = half a step, 4 = a full step).
   The status bar shows `GATE 4`.
4. Enter the riff as you entered the drums. The picture's riff is A2 A2 A3 – A2 A2 G3 – A2 A2 F3 – A2 A2 E3 F3, where
   – is an ENV rest. Every note you enter on an empty step gets the gate you set last, so set it once and play.

### 4. Play it

<img src="img/start-04-play.png" width="240" alt="The pattern playing, the playhead on track 2's strip">

Press **EDIT** to leave step entry, then **PLAY**. The white step is the playhead, and each track's lamp flashes on
its notes. **K1** sets the tempo, **K4** the swing, and **HOME** goes back to step 1. Press **PLAY** again to stop.

### 5. See everything, and mix

<img src="img/start-05-grid.png" width="240" alt="The grid: all five tracks, 16 steps"> <img src="img/start-06-mixer.png" width="240" alt="The mixer: five faders">

- **The grid:** press **SEQ** for all five tracks at once, 16 steps per page. Press **SEQ** again for the song view, and a third time to go back.
- **The mixer:** tap **LFO**. **K1**–**K4** set the levels of tracks 2–5 and **ALGO** the selected track's. The
  first five white keys mute tracks, the next five solo them. Tap **LFO** again to close it.

### 6. Save

<img src="img/start-07-save-menu.png" width="240" alt="SAVE TO SLOT 1 EMPTY"> <img src="img/start-08-saved.png" width="240" alt="PROJECT SAVED, slot 1 USED">

1. Press **SAVE**. This only opens the menu at `SAVE TO SLOT`.
2. Turn **K1** to pick a slot, 1–6.
3. Press **SAVE** again to save. The sound stops for about 0.6 seconds, and the top line reads `PROJECT SAVED`.
   SAVE overwrites a slot that's `USED` without asking. **ENV** saves too, but over a used slot it asks
   `ENV: SURE?` first and needs a second ENV within three seconds.

Changes you make after saving are lost at power-off, so save before switching off. At power-on, the slot you
saved or loaded last is loaded again.

### 7. Load

<img src="img/start-09-load-sure.png" width="240" alt="LOAD SLOT, ENV: SURE?"> <img src="img/start-10-loaded.png" width="240" alt="PROJECT LOADED">

1. Press **GLO** for the menu.
2. Turn **SELECT** to `LOAD SLOT`, and **K1** to the slot.
3. Press **ENV**. The line asks `ENV: SURE?`, because loading replaces what you have.
4. Press **ENV** again within three seconds. The top line reads `PROJECT LOADED`.

To keep projects on a computer, or move them between FM-1s, `tools/fm1_projects.py` backs slots up to files and
restores them over USB (see the README). A restore stops the sound for about half a second, as SAVE does, and the
top line reads `PROJECT RESTORED`; load the slot to play it.

The rest of this manual goes through each part in detail.

## The screen

- **Top line:** `DOOMED`, the project's slot (`S3`, `S-` if unsaved), then `EXT` when the clock is external, `REC`
  when recording is armed, `IN 4`..`IN 1` (the beats left) during a count-in or `WAIT` while a take waits, and
  `EDIT` in step entry. Messages appear here for two seconds.
- **Main view:** one row per track: a lamp that flashes on each note, the track (`D`, `2`-`5`), the patch number
  and name (the drum row names the last drum key played), the level bar or `MUTE`, and the octave (the drums show
  the key window, `W1`-`W3`, or `FX` for the sound effects). Below the rows are the selected track's 64 steps, 16 per row. Lit steps have notes,
  the white step is the playhead, and a white frame marks the EDIT cursor.
- **Status bar:** TEMPO (dashes while waiting for an external clock), PAT (a small digit is the pattern queued, which
  starts when the playing pattern's longest track ends), the face, VOICES (one segment per chip voice: bright for a held note, dark red while it rings
  out), STEP, the CPU load of the audio interrupt, and the track's length and the swing. In EDIT that last line
  shows the cursor step's gate and velocity instead (amber; `VEL -` for an empty step).
- **The face** follows the voices in use: bored (none), awake (1-2), grinning (3-5), straining (6-8), screaming
  (all the voices, or a note was just cut to make room). With more than nine voices (VOICES in the menu) the
  bands are thirds of the count, and the voice meter shows a row of nine a chip (two or three rows). It shows knocked out after an audio
  overload, and nods on every beat while playing.
- **Doom's face** replaces it in a firmware built with `FACE=` (see the README). The voices are its health: the more
  are held, the more beaten it looks. A note cut to make room is a hit (ouch), every voice held is a rampage, a new
  pattern gives the evil grin for a second, and an audio overload is death. While playing it nods on every beat,
  glances for a beat at the start of each bar (right and left on alternate bars), and changes its look only on the
  beat.

## Buttons and knobs

| | |
| --- | --- |
| **PLAY** | start from the top / stop. After an audio overload, PLAY clears it |
| **HOME** | back to step 1 (the EDIT cursor too) |
| **REC** | arm recording: while the pattern plays, the keys and incoming MIDI land on the nearest step, held as long as you held them. Pressed while playing, it records until you press it again. See [Recording a take](#recording-a-take) for PLAY with REC armed |
| **EDIT** | step entry on / off |
| **SEQ** | the grid: all five tracks, 16 steps per page (the page follows the playhead or the cursor). Again: the song view (see [Song mode](#song-mode)); a third time: back |
| **FX** | the scope: nine oscilloscopes, one per voice of the first chip, labelled with the track and patch |
| **GLO** | the menu |
| **SAVE** | opens the menu at SAVE TO SLOT; press SAVE again to save |
| **ARP** | mute / unmute the selected track |
| **LFO** (tapped) | the mixer (below) on / off |
| **LFO** (held) | the first five white keys (F3 G3 A3 B3 C4) mute tracks D 2 3 4 5 |
| **OCT− / OCT+** | the selected track's octave, −3..+3. On the drums it moves the 27 keys across the 47 drum keys, then (built with `SFX=`) to `FX`, the sound effects |
| **SELECT** | the track |
| **PRESETS** | the track's patch, 0-127 (not on the drums) |
| **ALGO** | the track's level |
| **K1** | tempo, 30-300 BPM |
| **K2** | pattern 0-F (sixteen, one hex digit): queued while playing, it starts when the playing pattern's longest track ends (a 32-step track: after 32 steps); immediate while stopped. Patterns count from 0, as in a tracker; a project starts on pattern 0. In SONG mode it switches back to PATTERN mode |
| **K3** | the selected track's length, 1-64 steps |
| **K4** | swing, 50-75 % |
| **MASTER** | volume |

## The mixer (LFO tapped)

A fader for each track: its patch, its level (bar and number), the voices it holds (the red columns, one a chip), a lamp that
flashes on each note, and M / S. The selected track is highlighted. A track a solo silences turns grey.

| | |
| --- | --- |
| **K1 K2 K3 K4** | the levels of tracks 2 3 4 5 |
| **ALGO** | the selected track's level (SELECT picks it, so this is how the drums are set) |
| **F3 G3 A3 B3 C4** | mute D 2 3 4 5 |
| **D4 E4 F4 G4 A4** | solo D 2 3 4 5: with any track soloed, the sequencer plays only soloed tracks (a mute still wins) |

The key LEDs show the mutes and solos (a mute key is lit while its track plays and dark when muted, as with LFO
held and in the song view; a solo key is lit when soloed), and the keys play no notes while the mixer is open. Levels and mutes are
saved with the project. Solos are not, and a project load clears them. Tap LFO again (or press SEQ, FX or GLO) to
leave.

## Keys

The 27 keys play the selected track: melodic tracks from F3 at octave 0, the drums from key 35 (Acoustic Bass
Drum) at window 1. They play at the key velocity set in the menu.

## Sound effects (built with `SFX=`, or from the web patcher)

A firmware built with `SFX=`, or patched with a WAD in the web patcher (see the README), plays 26 of Doom's sound effects on the drum track, from key 82.
OCT+ past `W3` gives the `FX` window: the keys from F3 up are the sounds below, and the top key is silent. They
are entered, recorded, muted and soloed like any drum note, and the drums' MIDI channel plays them too.

| Key | Sound | Key | Sound | Key | Sound |
| --- | --- | --- | --- | --- | --- |
| 82 | pistol | 91 | switch on | 100 | zombie |
| 83 | shotgun | 92 | switch off | 101 | zombie death |
| 84 | shotgun cock | 93 | lift start | 102 | demon sight |
| 85 | punch | 94 | teleport | 103 | imp |
| 86 | demon bite | 95 | item pick-up | 104 | imp death 1 |
| 87 | door open | 96 | weapon pick-up | 105 | imp death 2 |
| 88 | door close | 97 | power-up | 106 | demon |
| 89 | fast door open | 98 | oof | 107 | demon pain |
| 90 | fast door close | 99 | player pain | | |

Each sound plays to its end, as in the game: a note-off does not stop it (CC 120 / 123 on the drums' channel does). The
same sound started again starts over instead of doubling up; eight can play at once, beside the FM voices. Their
loudness is the note's velocity times the drum track's level when they start. They play at 11 025 Hz with no
smoothing, as Doom played them.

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

## Recording a take

Arm **REC** while stopped, then press **PLAY**. What happens first is set by COUNT IN in the menu:

- **OFF:** it starts at once.
- **1 BAR / 2 BARS:** a wood block counts in on the drum track, one click per beat with the first beat of each bar
  accented, and the take starts on the beat after the last click. The top line counts down the beats (`IN 4`), and
  the PLAY light flashes with each click. A note played in the last half step before the take starts lands on step 1.
- **WAIT:** nothing plays (`WAIT`, PLAY blinks) until the first note from the keys or MIDI, which starts the take
  and lands on step 1, or until MIDI Start (or Continue), even with the clock INTERNAL. MIDI Stop cancels the wait.
  This is for recording from external gear.

The take runs for one pass of the selected track's length. Then REC turns off and the pattern plays on, so you hear
what you recorded. Press PLAY to stop at any time, including during the count-in. HOME restarts without ending the
take's recording: it carries on as if REC had been pressed while playing. The click uses the drum track's level.

## Song mode

A song is a list of rows. Each row plays one pattern a number of times (its passes), with some tracks muted. Press
**SEQ** twice to open the song view.

| | |
| --- | --- |
| **SELECT** | the cursor row |
| **K1** | the row's pattern, 0-F |
| **K2** | the row's passes, 1-64. A pass is the pattern's longest track, as for a pattern change |
| **K3** | SONG or PATTERN mode (the view's top line says which) |
| **K4** | LOOP (after the last row, the first again) or STOP (play stops after the last row) |
| **F3 G3 A3 B3 C4** | mute or unmute tracks D 2 3 4 5 on the cursor row (lit: the track plays in that row; dark: muted). The other keys play as usual |
| **ENV** | add a row after the cursor, a copy of it (in an empty song: the playing pattern, nothing muted) |
| **SCL** | delete the cursor row |

In **SONG mode**, PLAY in any view plays the song from the cursor row. The top line shows `SONG`, and while it
plays, the row and the number of rows (`SONG 2/5`). The playing row is marked `>` with its pass (`1/2`). The song
keeps playing when you change views, and you can edit rows while it plays.

- **Mutes add up.** A track is silent if the row mutes it or you muted it yourself (ARP, LFO + keys, the mixer), so
  you can mute more on the fly. A row can't unmute a track you muted.
- **Leaving the song:** K3 in the song view, or **K2** in any other view, switches back to PATTERN mode. The
  pattern that is playing plays on, without the row's mutes.
- **HOME** restarts the song from the row it started on. MIDI Start does too, with the clock EXTERNAL.
- **REC** in a song records into the pattern that is playing, so a take still counts in or waits as set.
- SONG mode survives power-off. The song is saved with the project. Projects saved before there were songs load
  with an empty one.

## The menu (GLO)

SELECT picks a line (the menu scrolls) and K1 changes its value. ENV runs the action. Actions that destroy
something (LOAD, COPY, CLEAR, NEW, and SAVE over a used slot) ask `ENV: SURE?` and need a second ENV within three
seconds.

| | |
| --- | --- |
| MIDI CHANNELS | which five channels in a row play the tracks: 1-5 (the default), 2-6 .. 12-16. The first plays the drums, the next four tracks 2-5 |
| CLOCK | INTERNAL, or EXTERNAL: MIDI clock (USB or TRS) drives the sequencer, MIDI start/continue/stop control it, and PLAY does nothing |
| PO SYNC | ON: the left channel of the jack carries a sync pulse (4.3 ms, rising, every eighth note, two a quarter note) while the sequencer plays, for a Pocket Operator's SY modes or a Volca's sync in; the sound is on the right. The pulse plays at full level whatever MASTER is. Pulses start with the first step, after a count-in, and follow the clock, internal or external. USB audio still gets the sound on both channels. Tested with a PO-33 in SY4: it locks on and follows tempo changes made on the FM-1 |
| COUNT IN | what PLAY does with REC armed: OFF, 1 BAR or 2 BARS of clicks, or WAIT for a note or MIDI Start (see [Recording a take](#recording-a-take)) |
| 2ND VOICES | ON: double-voice instruments use two voices, as in Doom. OFF: one, so more notes fit |
| VOICES | 9, 12 .. 27. Nine is Doom on an OPL2 (a Sound Blaster); more run a second OPL2, as Doom's OPL3 mode had 18, and past 18 a third, which Doom never had. More voices cost CPU while they sound: watch the CPU figure (keep it under 85 %). Changing it stops the notes that sound; the pattern plays on |
| KEY VELOCITY | the panel keys' velocity |
| KEY TRANSPOSE | shifts the panel keys of tracks 2-5 by -12 .. +12 semitones (0 the default), on top of OCT- / OCT+. Notes entered in EDIT take the shifted pitch, and EDIT's key lights follow it. The drum track's keys, MIDI in and the patterns already recorded are not changed |
| BOOST | the whole mix louder: 0 dB (the default), +3, +6 or +9 dB, on the jack, the speaker and USB audio. Loud peaks are rounded off near full scale (a soft limit) rather than clipped, so at +9 a full mix gets squashed and a little crunchy. MASTER still sets the jack and speaker level after it. There is no +12: that loud, the built-in speaker could be damaged |
| SAVE TO SLOT | K1 picks the slot (1-6). Saving stops the sequencer and is silent for about 0.6 seconds |
| LOAD SLOT | the slot's project replaces the current one |
| CLEAR SLOT | K1 picks the slot; ENV, then ENV again at SURE?, empties it. The project playing stays, but if it came from that slot it no longer has one: save it again to keep it. Silent for about half a second |
| COPY PATTERN TO | the playing pattern onto another |
| CLEAR TRACK / CLEAR PATTERN | the selected track in this pattern / every track in this pattern |
| NEW PROJECT | an empty project, 120 BPM, the default patches: E1M1's (2 Distortion Guitar, 3 Overdriven Guitar, 4 picked Electric Bass an octave down), 5 String Ensemble |

The MIDI, clock, PO sync, count-in, voice, voice count, velocity, transpose and boost settings, and the slot last saved or loaded, survive power-off.
The slot is loaded again at power-on. Changes made after the last save are not kept: save before switching off.

## MIDI

| Message | Effect |
| --- | --- |
| Note on / off | plays the track, and records it when REC is armed and the pattern plays; the first starts a take that waits (COUNT IN: WAIT) |
| Program change | the track's patch (melodic tracks) |
| CC 7 | the track's level |
| CC 120, 123 | all notes off on that track (on the drums' channel, the sound effects stop too) |
| Pitch bend | the upper 7 bits, ±2 semitones, as Doom |
| Clock, start, continue, stop | with CLOCK set to EXTERNAL. With CLOCK INTERNAL, start and continue begin a take that waits, and stop cancels it |

USB and the TRS jack are merged. Over USB the FM-1 shows up as `DOOMed FM-1`.
