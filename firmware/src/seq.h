/* SPDX-License-Identifier: GPL-3.0-only */
/* seq: DOOMed's step sequencer. Five tracks (0 the drums), 64 steps, 8 patterns a project; a step holds up to four
 * notes and one gate length. Plain C with no hardware in it: the firmware's audio interrupt clocks it (seq_tick, 96
 * ticks a quarter note) and gets the notes back through two callbacks; tests/seq_test.c runs it on a computer. */
#ifndef SEQ_H
#define SEQ_H
#include <stdint.h>

#define SEQ_TRACKS 5u
#define SEQ_STEPS 64u
#define SEQ_PATTERNS 10u                    /* numbered 0..9 on the screen (projects saved before had 8) */
#define SEQ_NOTES 4u                         /* notes a step holds */
#define SEQ_PPQN 96u                         /* ticks a quarter note */
#define SEQ_STEP_TICKS 24u                   /* a step is a sixteenth */
#define SEQ_GATE_TICKS 6u                    /* a gate is counted in quarters of a step */
#define SEQ_GATE_DEFAULT 2u                  /* half a step */
#define SEQ_HELD 24u                         /* notes the player holds at once: more end the oldest early */
#define SEQ_REC_HELD 8u                      /* keys held while recording whose length is being measured */
#define SEQ_NO_PATTERN 0xFFu
#define SEQ_SONG_ROWS 64u                   /* a song's rows */

typedef struct {
    uint8_t note[SEQ_NOTES];                 /* MIDI notes (the drum track: keys 35..81); 0: none */
    uint8_t vel[SEQ_NOTES];
    uint8_t gate;                            /* the notes' length in quarter steps, 1..255 */
} seq_step;

typedef struct {
    seq_step step[SEQ_TRACKS][SEQ_STEPS];
    uint8_t len[SEQ_TRACKS];                 /* each track's length, 1..64 steps: tracks of different lengths drift */
} seq_pattern;

/* a project: what a flash slot stores. Bytes only, so its image is the same on every compiler. */
typedef struct {
    seq_pattern pat[SEQ_PATTERNS];
    uint8_t prog[SEQ_TRACKS];                /* the melodic tracks' instrument, 0..127 (track 0: not used) */
    uint8_t level[SEQ_TRACKS];               /* 0..127 */
    uint8_t mute[SEQ_TRACKS];
    int8_t oct[SEQ_TRACKS];                  /* the keys' octave on that track, -3..3 (the drums: window 0..2) */
    uint8_t bpm[2];                          /* 30..300, low byte first */
    uint8_t swing;                           /* 50..75 %: where the second sixteenth of each pair falls */
    uint8_t pad;
    /* the song (projects saved before it end at pad: theirs is empty) */
    uint8_t song_n;                          /* rows in use, 0..64 */
    uint8_t song_loop;                       /* 1: after the last row, the first again; 0: stop */
    uint8_t song[SEQ_SONG_ROWS][3];          /* a row: pattern 0..9, passes 1..64, mute mask (bit t: track t) */
} seq_project;

typedef void (*seq_on_fn)(void *ctx, uint32_t track, uint32_t note, uint32_t vel);
typedef void (*seq_off_fn)(void *ctx, uint32_t track, uint32_t note);

typedef struct {
    seq_project *prj;
    seq_on_fn on;
    seq_off_fn off;
    void *ctx;
    uint8_t playing, rec;
    uint8_t cue;                             /* before a take: 0 none, 1 counting in (cue_left ticks), 2 waiting */
    uint8_t take;                            /* a take's length in steps: then rec ends and play goes on; 0 none */
    volatile uint8_t take_done;              /* set when a take ended (rec cleared); the app clears it */
    uint8_t click[2];                        /* the count-in's notes on track 0: the bar's first beat, the others */
    uint32_t cue_left;
    uint8_t song_on;                         /* song mode: patterns chain by the project's song rows */
    uint8_t song_from, song_row, song_pass;  /* the row play starts from; the row playing, and its pass */
    uint8_t song_mute;                       /* the row's mutes, on top of the project's */
    uint8_t solo;                            /* bit t: track t soloed; with any set, only soloed tracks start notes */
    uint8_t pat, next_pat;                   /* the pattern playing; the one queued for the next bar, or SEQ_NO_PATTERN */
    uint32_t tick;                           /* ticks since the pattern started */
    uint32_t gstep;                          /* the step the pattern is on, counted from its start (not wrapped) */
    uint32_t since;                          /* ticks since that step began */
    uint32_t beat;                           /* quarter notes since the start, for the screen */
    uint8_t pos[SEQ_TRACKS];                 /* the step each track is on */
    struct { uint8_t track, note; uint16_t left; } held[SEQ_HELD];
    uint32_t n_held;
    struct { uint8_t track, note, pat, step, used; uint16_t ticks; } rec_held[SEQ_REC_HELD];
} seq;

void seq_project_init(seq_project *p);       /* empty patterns of 16 steps, 120 BPM, no swing, the default patches */
void seq_init(seq *s, seq_project *prj, seq_on_fn on, seq_off_fn off, void *ctx);
void seq_start(seq *s);                      /* from the top; the first step sounds on the next seq_tick */
void seq_continue(seq *s);                   /* from where it stopped */
void seq_stop(seq *s);                       /* and the notes it holds end */
void seq_tick(seq *s);                       /* one tick of the clock, 96 a quarter note; nothing while stopped */
void seq_queue(seq *s, uint32_t pat);        /* that pattern when the longest track ends; at once while stopped.
                                              * It leaves song mode */
/* song mode on / off, from that row. Playing, turned on: that row from the pattern's end; off: the row's mutes go */
void seq_song(seq *s, uint32_t on, uint32_t row);
/* a take (stopped): bars 1, 2 count in that many bars of clicks, SEQ_CUE_WAIT waits for the first recorded note
 * (or seq_start), 0 starts at once; take: steps after which rec ends and play goes on (0: none) */
#define SEQ_CUE_WAIT 0xFFu
void seq_cue(seq *s, uint32_t bars, uint32_t take);
uint32_t seq_bpm(const seq_project *p);
void seq_set_bpm(seq_project *p, uint32_t bpm);
/* live recording (playing, s->rec set): a key down lands on the nearest step, a key up sets that step's gate */
void seq_rec_on(seq *s, uint32_t track, uint32_t note, uint32_t vel);
void seq_rec_off(seq *s, uint32_t track, uint32_t note);
/* a step's notes */
uint32_t seq_step_count(const seq_step *st);
int seq_step_has(const seq_step *st, uint32_t note);
void seq_step_add(seq_step *st, uint32_t note, uint32_t vel);   /* a fifth note replaces the oldest; a note twice: its velocity */
void seq_step_remove(seq_step *st, uint32_t note);
void seq_step_clear(seq_step *st);
#endif
