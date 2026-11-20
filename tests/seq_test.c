/* SPDX-License-Identifier: GPL-3.0-only */
/* The sequencer (firmware/src/seq.c) on its own: every note it starts and ends is logged with the tick, and the log
 * is checked: step timing, swing, gates, track lengths, mutes, the pattern change at the bar, stop, live recording. */
#include <stdio.h>
#include <string.h>
#include "../firmware/src/seq.h"

typedef struct { uint32_t tick; uint8_t on, track, note, vel; } logev;
static logev lg[4096];
static uint32_t lg_n, now;
static void on(void *c, uint32_t t, uint32_t n, uint32_t v) { (void)c; if (lg_n < 4096u) lg[lg_n++] = (logev){ now, 1, (uint8_t)t, (uint8_t)n, (uint8_t)v }; }
static void off(void *c, uint32_t t, uint32_t n) { (void)c; if (lg_n < 4096u) lg[lg_n++] = (logev){ now, 0, (uint8_t)t, (uint8_t)n, 0 }; }
static int bad, checks;
static void ok(int cond, const char *what) { checks++; if (!cond) { bad++; printf("FAIL: seq: %s\n", what); } }

static seq_project prj;
static seq s;
static void run(uint32_t ticks) { while (ticks--) { seq_tick(&s); now++; } }
static void fresh(void) { seq_project_init(&prj); seq_init(&s, &prj, on, off, 0); lg_n = 0; now = 0; }
static uint32_t count(int on_, uint32_t track, uint32_t note)
{
    uint32_t i, n = 0;
    for (i = 0; i < lg_n; i++) n += lg[i].on == on_ && lg[i].track == track && (!note || lg[i].note == note);
    return n;
}
static uint32_t nth(int on_, uint32_t track, uint32_t note, uint32_t k)   /* the tick of the k-th such event, or ~0 */
{
    uint32_t i;
    for (i = 0; i < lg_n; i++)
        if (lg[i].on == on_ && lg[i].track == track && (!note || lg[i].note == note) && !k--) return lg[i].tick;
    return ~0u;
}
static int balanced(void)                                 /* every note started was ended, none ended twice */
{
    static int16_t held[SEQ_TRACKS][128];
    uint32_t i, t, n;
    memset(held, 0, sizeof held);
    for (i = 0; i < lg_n; i++) {
        held[lg[i].track][lg[i].note] += lg[i].on ? 1 : -1;
        if (held[lg[i].track][lg[i].note] < 0 || held[lg[i].track][lg[i].note] > 1) return 0;
    }
    for (t = 0; t < SEQ_TRACKS; t++) for (n = 0; n < 128u; n++) if (held[t][n]) return 0;
    return 1;
}

int main(void)
{
    seq_step *st;
    uint32_t i;

    ok(sizeof(seq_step) == 9 && sizeof(seq_pattern) == 5 * 64 * 9 + 5 && sizeof(seq_project) == 16 * (5 * 64 * 9 + 5) + 24 + 2 + 64 * 3,
       "the project is bytes only: 46378 of them (sixteen patterns, a song of 64 rows)");
    fresh();
    ok(seq_bpm(&prj) == 120 && prj.swing == 50 && prj.pat[SEQ_PATTERNS - 1].len[4] == 16 && prj.level[0] == 100, "a new project: 120 BPM, 16 steps, level 100");
    seq_set_bpm(&prj, 1000); ok(seq_bpm(&prj) == 300, "tempo clamps at 300");
    seq_set_bpm(&prj, 1); ok(seq_bpm(&prj) == 30, "and at 30");

    /* a step's notes */
    st = &prj.pat[0].step[1][0];
    seq_step_add(st, 60, 100); seq_step_add(st, 64, 90); seq_step_add(st, 67, 80);
    ok(seq_step_count(st) == 3 && seq_step_has(st, 64) && st->gate == SEQ_GATE_DEFAULT, "three notes in a step, the default gate");
    seq_step_add(st, 64, 50);
    ok(seq_step_count(st) == 3 && st->vel[1] == 50, "the same note again changes its velocity");
    seq_step_add(st, 70, 1); seq_step_add(st, 72, 1);
    ok(seq_step_count(st) == 4 && !seq_step_has(st, 60) && seq_step_has(st, 72) && st->note[0] == 64, "a fifth note replaces the oldest");
    seq_step_remove(st, 67);
    ok(seq_step_count(st) == 3 && st->note[0] == 64 && st->note[1] == 70 && st->note[2] == 72 && !st->note[3], "a note removed, the rest closed up");
    seq_step_clear(st);
    ok(seq_step_count(st) == 0 && st->gate == 0, "a step cleared");

    /* timing: steps 0, 4, 8, 12 on the drums, gate 2 (12 ticks) */
    fresh();
    for (i = 0; i < 16u; i += 4u) seq_step_add(&prj.pat[0].step[0][i], 36, 100);
    run(10);
    ok(lg_n == 0, "nothing plays while stopped");
    now = 0; seq_start(&s); run(96 * 4);
    ok(count(1, 0, 36) == 4 && nth(1, 0, 36, 0) == 0 && nth(1, 0, 36, 1) == 96 && nth(1, 0, 36, 3) == 288, "four kicks, a quarter note (96 ticks) apart, the first at once");
    ok(nth(0, 0, 36, 0) == 12 && nth(0, 0, 36, 3) == 300, "each ends after its gate, 12 ticks");
    run(96 * 4);
    ok(count(1, 0, 36) == 8 && nth(1, 0, 36, 4) == 384, "the pattern loops after 16 steps");
    ok(s.beat == 7 && s.pos[0] == 15, "the beat counter and the position follow");
    seq_stop(&s);
    ok(balanced(), "every note that began has ended");

    /* a full-step gate ends before the next step's note; a long gate is cut by its own retrigger */
    fresh();
    seq_step_add(&prj.pat[0].step[1][0], 60, 100); prj.pat[0].step[1][0].gate = 4;
    seq_step_add(&prj.pat[0].step[1][1], 60, 100); prj.pat[0].step[1][1].gate = 255;
    prj.pat[0].len[1] = 2;
    seq_start(&s); run(96);
    ok(nth(0, 1, 60, 0) == 24 && nth(1, 1, 60, 1) == 24 && lg[1].on == 0 && lg[2].on == 1, "a gate of one step: off, then the next step's on, on the same tick");
    ok(nth(0, 1, 60, 1) == 48 && nth(1, 1, 60, 2) == 48, "a gate longer than the loop ends when the note comes again");
    seq_stop(&s);
    ok(balanced() && lg[lg_n - 1].on == 0 && lg[lg_n - 1].tick == 96, "stop ends the held note");

    /* swing: the second step of each pair late */
    fresh();
    for (i = 0; i < 4u; i++) seq_step_add(&prj.pat[0].step[0][i], 42, 100);
    prj.swing = 75;
    seq_start(&s); run(96);
    ok(nth(1, 0, 42, 0) == 0 && nth(1, 0, 42, 1) == 36 && nth(1, 0, 42, 2) == 48 && nth(1, 0, 42, 3) == 84, "swing 75 %: steps at 0, 36, 48, 84");
    seq_stop(&s);
    prj.swing = 62; lg_n = 0; now = 0;
    seq_start(&s); run(96);
    ok(nth(1, 0, 42, 1) == 29, "swing 62 %: the second step 5 ticks late");
    seq_stop(&s);

    /* track lengths: 3 against 4 */
    fresh();
    seq_step_add(&prj.pat[0].step[1][0], 60, 100); prj.pat[0].len[1] = 3;
    seq_step_add(&prj.pat[0].step[2][0], 48, 100); prj.pat[0].len[2] = 4;
    seq_start(&s); run(24 * 12);
    ok(count(1, 1, 60) == 4 && count(1, 2, 48) == 3 && nth(1, 1, 60, 1) == 72 && nth(1, 2, 48, 1) == 96, "a 3-step track and a 4-step track each loop on their own");
    run(1);
    ok(nth(1, 1, 60, 4) == 288 && nth(1, 2, 48, 3) == 288, "and meet again after 12 steps");
    seq_stop(&s);

    /* mute */
    fresh();
    for (i = 0; i < 16u; i++) { seq_step_add(&prj.pat[0].step[0][i], 36, 100); seq_step_add(&prj.pat[0].step[3][i], 72, 100); }
    seq_start(&s); run(24 * 4);
    prj.mute[3] = 1; run(24 * 4);
    prj.mute[3] = 0; run(24 * 4);
    ok(count(1, 0, 36) == 12 && count(1, 3, 72) == 8 && nth(1, 3, 72, 4) == 192, "a muted track starts no notes; unmuted it is in step");
    seq_stop(&s);
    ok(balanced(), "mutes leave no note hanging");

    /* solo */
    fresh();
    for (i = 0; i < 16u; i++) { seq_step_add(&prj.pat[0].step[0][i], 36, 100); seq_step_add(&prj.pat[0].step[2][i], 48, 100); seq_step_add(&prj.pat[0].step[3][i], 72, 100); }
    s.solo = 1u << 2;
    seq_start(&s); run(24 * 4);
    ok(count(1, 2, 48) == 4 && count(1, 0, 36) == 0 && count(1, 3, 72) == 0, "a soloed track plays alone");
    s.solo |= 1u << 3; prj.mute[3] = 1; run(24 * 4);
    ok(count(1, 2, 48) == 8 && count(1, 3, 72) == 0, "two soloed, one of them muted: the mute wins");
    s.solo = 0; prj.mute[3] = 0; run(24 * 4);
    ok(count(1, 0, 36) == 4 && count(1, 3, 72) == 4, "no solo: all play again");
    seq_stop(&s);

    /* patterns: queued for the bar; at once while stopped */
    fresh();
    for (i = 0; i < 16u; i++) seq_step_add(&prj.pat[0].step[0][i], 36, 100);
    seq_step_add(&prj.pat[1].step[0][0], 38, 100); seq_step_add(&prj.pat[1].step[0][1], 40, 100);
    seq_queue(&s, 3);
    ok(s.pat == 3 && s.next_pat == SEQ_NO_PATTERN, "stopped: the pattern changes at once");
    seq_queue(&s, 0);
    seq_start(&s); run(24 * 5);
    seq_queue(&s, 1);
    ok(s.pat == 0 && s.next_pat == 1, "playing: the pattern is queued");
    run(24 * 13);
    ok(s.pat == 1 && count(1, 0, 36) == 16 && nth(1, 0, 38, 0) == 384 && nth(1, 0, 40, 0) == 408, "it starts at the end of the pattern (16 steps), from its first step");
    seq_queue(&s, 1);
    ok(s.next_pat == SEQ_NO_PATTERN, "queueing the playing pattern queues nothing");
    seq_queue(&s, 0); seq_queue(&s, 1);
    ok(s.next_pat == SEQ_NO_PATTERN, "nor does going back to it");
    seq_stop(&s);

    /* the pattern changes when its longest track ends: 16 and 24 steps, the change at step 24 */
    fresh();
    prj.pat[0].len[2] = 24;
    seq_step_add(&prj.pat[1].step[0][0], 38, 100);
    seq_start(&s); run(24 * 3);
    seq_queue(&s, 1);
    run(24 * 13);
    ok(s.pat == 0, "not at the bar (step 16) with a 24-step track");
    run(24 * 8 + 1);
    ok(s.pat == 1 && nth(1, 0, 38, 0) == 24 * 24, "but after step 24, the longest track's end");
    seq_stop(&s);

    /* a take: a bar of clicks (76 accented, then 77), step 0 a quarter after the last */
    fresh();
    s.click[0] = 76; s.click[1] = 77;
    seq_step_add(&prj.pat[0].step[0][0], 36, 100);
    seq_cue(&s, 1, 16);
    ok(s.cue == 1 && !s.playing, "a count-in: not playing yet");
    run(96 * 4 - 1);
    ok(count(1, 0, 76) == 1 && count(1, 0, 77) == 3 && nth(1, 0, 76, 0) == 0 && nth(1, 0, 77, 0) == 96 && nth(1, 0, 77, 2) == 288,
       "four clicks a quarter apart, the first accented");
    ok(count(1, 0, 36) == 0 && !s.playing, "nothing of the pattern during them");
    run(2);
    ok(s.playing && s.cue == 0 && nth(1, 0, 36, 0) == 384, "the pattern from step 0, a quarter after the last click");
    seq_stop(&s);
    ok(balanced(), "the clicks end");
    fresh();
    s.click[0] = 76; s.click[1] = 77;
    seq_cue(&s, 2, 0); run(96 * 8);
    ok(count(1, 0, 76) == 2 && count(1, 0, 77) == 6 && s.playing, "two bars: eight clicks, two accented");
    seq_stop(&s);
    ok(s.cue == 0 && !s.playing, "stop during a count-in ends it");

    /* a key in the count-in's last half step lands on step 0, and is not played twice */
    fresh();
    s.rec = 1;
    seq_cue(&s, 1, 0); run(96 * 4 - 10);
    seq_rec_on(&s, 2, 50, 100);
    ok(seq_step_has(&prj.pat[0].step[2][0], 50), "an early downbeat lands on step 0");
    run(20); seq_rec_off(&s, 2, 50);
    ok(count(1, 2, 50) == 0, "and does not sound again under the finger");
    seq_stop(&s);
    fresh();
    s.rec = 1;
    seq_cue(&s, 1, 0); run(40);
    seq_rec_on(&s, 2, 52, 100);
    for (i = 0; i < 16u && !seq_step_has(&prj.pat[0].step[2][i], 52); i++) {}
    ok(i == 16, "a key early in the count-in is not recorded");
    seq_stop(&s);

    /* waiting: nothing plays until the first recorded note, which starts the take on step 0 */
    fresh();
    s.rec = 1;
    seq_cue(&s, SEQ_CUE_WAIT, 16);
    run(500);
    ok(s.cue == 2 && !s.playing && lg_n == 0, "waiting: nothing ticks");
    seq_rec_on(&s, 1, 60, 90);
    ok(s.playing && s.cue == 0 && seq_step_has(&prj.pat[0].step[1][0], 60), "the first note starts it, on step 0");
    run(24); seq_rec_off(&s, 1, 60);
    ok(count(1, 1, 60) == 0 && prj.pat[0].step[1][0].gate == 4, "not played twice; its gate from the key");
    fresh();
    s.rec = 1;
    seq_cue(&s, SEQ_CUE_WAIT, 16);
    seq_start(&s);
    ok(s.playing && s.take == 16, "or a start (MIDI Start), the take kept");
    seq_stop(&s);

    /* the take ends after its steps: rec off, play on */
    fresh();
    s.rec = 1;
    seq_cue(&s, 0, 12);
    run(24 * 11 + 3);
    seq_rec_on(&s, 3, 40, 100); run(2); seq_rec_off(&s, 3, 40);
    ok(s.rec && !s.take_done && seq_step_has(&prj.pat[0].step[3][11], 40), "recording through the take's last step");
    run(24);
    ok(!s.rec && s.take_done && s.playing, "after it: REC off, still playing");
    seq_rec_on(&s, 3, 41, 100);
    for (i = 0; i < 16u && !seq_step_has(&prj.pat[0].step[3][i], 41); i++) {}
    ok(i == 16, "nothing more is recorded");
    seq_stop(&s);
    fresh();
    s.rec = 1;
    seq_start(&s); run(24 * 40);
    ok(s.rec && !s.take_done, "a plain start (REC while playing): no end");
    seq_stop(&s);

    /* songs: rows of a pattern, its passes and its mutes, played in order */
    fresh();
    for (i = 0; i < 16u; i++) { seq_step_add(&prj.pat[0].step[0][i], 36, 100); seq_step_add(&prj.pat[0].step[2][i], 48, 100); }
    for (i = 0; i < 16u; i++) { seq_step_add(&prj.pat[1].step[0][i], 38, 100); seq_step_add(&prj.pat[1].step[2][i], 50, 100); }
    prj.song_n = 2; prj.song_loop = 1;
    prj.song[0][0] = 0; prj.song[0][1] = 2; prj.song[0][2] = 1u << 2;   /* pattern 0 twice, track 2 muted */
    prj.song[1][0] = 1; prj.song[1][1] = 1; prj.song[1][2] = 0;         /* pattern 1 once */
    seq_song(&s, 1, 0);
    seq_start(&s);
    ok(s.pat == 0 && s.song_row == 0 && s.song_mute == 4, "a song starts on its row: the pattern and its mutes");
    run(24 * 32);
    ok(count(1, 0, 36) == 32 && count(1, 2, 48) == 0 && count(1, 0, 38) == 0, "two passes of pattern 0, track 2 muted by the row");
    run(1);
    ok(s.pat == 1 && s.song_row == 1 && nth(1, 0, 38, 0) == 24 * 32 && nth(1, 2, 50, 0) == 24 * 32, "then pattern 1, the mute lifted");
    run(24 * 16 - 1);
    run(1);
    ok(s.pat == 0 && s.song_row == 0 && s.song_pass == 0 && s.playing, "LOOP: after the last row, the first again");
    prj.mute[0] = 1; run(24);
    ok(count(1, 0, 36) == 33, "a live mute adds to the row's (the first step had begun)");
    prj.mute[0] = 0;
    seq_stop(&s);
    ok(balanced(), "a song leaves no note hanging");

    fresh();
    for (i = 0; i < 16u; i++) seq_step_add(&prj.pat[1].step[0][i], 38, 100);
    prj.pat[1].len[3] = 24;                                    /* the longest track sets a pass */
    prj.song_n = 2; prj.song_loop = 0;
    prj.song[0][0] = 1; prj.song[0][1] = 1;
    prj.song[1][0] = 2; prj.song[1][1] = 1;
    seq_song(&s, 1, 1);
    seq_cue(&s, 1, 0); run(96 * 4 + 1);
    ok(s.pat == 2 && s.song_row == 1, "a count-in starts the song on its first row played");
    run(24 * 16);
    ok(!s.playing, "STOP: after the last row, play stops");
    seq_stop(&s);
    seq_song(&s, 1, 0); seq_start(&s); run(24 * 17);
    ok(s.pat == 1 && count(1, 0, 38) == 17, "a pass is the longest track: 24 steps, not 16");
    run(24 * 7 + 1);
    ok(s.pat == 2 && s.song_row == 1, "then the next row");
    seq_stop(&s);

    fresh();
    prj.song_n = 3; prj.song_loop = 1;
    for (i = 0; i < 3u; i++) { prj.song[i][0] = (uint8_t)i; prj.song[i][1] = 1; }
    seq_song(&s, 1, 2); seq_start(&s); run(24 * 4);
    prj.song_n = 1;                                            /* the row playing deleted */
    run(24 * 12 + 1);
    ok(s.playing && s.song_row == 0 && s.pat == 0, "rows deleted under the one playing: the song goes on from the first");
    seq_queue(&s, 3);
    ok(!s.song_on && s.next_pat == 3, "a pattern queued leaves the song");
    run(24 * 16);
    ok(s.pat == 3, "and plays on as a pattern");
    seq_song(&s, 1, 0);
    run(24 * 15);
    ok(s.pat == 3, "song mode switched on while playing: the pattern ends first");
    run(24);
    ok(s.pat == 0 && s.song_row == 0, "then the song's row");
    seq_song(&s, 0, 0);
    ok(!s.song_on && s.song_mute == 0, "switched off: no song, no row mutes");
    seq_stop(&s);
    fresh();
    seq_song(&s, 1, 0); seq_start(&s);
    ok(!s.song_on && s.playing, "an empty song plays the pattern");
    seq_stop(&s);

    /* continue */
    fresh();
    for (i = 0; i < 16u; i++) seq_step_add(&prj.pat[0].step[0][i], 36, 100);
    seq_start(&s); run(24 * 3 + 5);
    seq_stop(&s); run(50);
    seq_continue(&s); run(24);
    ok(count(1, 0, 36) == 5 && nth(1, 0, 36, 4) == 24 * 3 + 5 + 50 + 19, "continue goes on from where it stopped");
    seq_stop(&s);

    /* live recording: late keys land on the step that began, early ones on the next and are not played twice */
    fresh();
    s.rec = 1;
    seq_start(&s); run(24 * 2 + 3);                       /* 3 ticks into step 2 */
    seq_rec_on(&s, 1, 60, 90);
    run(30); seq_rec_off(&s, 1, 60);                      /* held 30 ticks: gate 5 */
    ok(seq_step_has(&prj.pat[0].step[1][2], 60) && prj.pat[0].step[1][2].vel[0] == 90 && prj.pat[0].step[1][2].gate == 5, "a key just after a step lands on it, its length the gate");
    run(24 * 2 - 9);                                      /* 4*24 + 20: 20 ticks into step 4 */
    seq_rec_on(&s, 1, 62, 100);
    ok(seq_step_has(&prj.pat[0].step[1][5], 62), "a key late in a step lands on the next");
    run(10);                                              /* step 5 has begun */
    ok(count(1, 1, 62) == 0, "which does not play it again under the finger");
    run(2); seq_rec_off(&s, 1, 62);
    ok(prj.pat[0].step[1][5].gate == 2, "its gate from the key (12 ticks)");
    run(24 * 4 - 36 + 20);                                /* 8*24 + 20 */
    seq_rec_on(&s, 0, 38, 100); run(2); seq_rec_off(&s, 0, 38);   /* a drum hit, released before its step */
    run(24);
    ok(seq_step_has(&prj.pat[0].step[0][9], 38) && count(1, 0, 38) == 0, "an early key released before its step: still not played twice");
    lg_n = 0;
    run(24 * 16);
    ok(count(1, 1, 60) == 1 && count(1, 1, 62) == 1 && count(1, 0, 38) == 1, "the next time round all three play");
    s.rec = 0;
    seq_rec_on(&s, 1, 70, 100);
    ok(!seq_step_has(&prj.pat[0].step[1][s.pos[1]], 70), "nothing is recorded with REC off");
    seq_stop(&s);
    s.rec = 1; seq_rec_on(&s, 1, 71, 100);
    for (i = 0; i < 16u && !seq_step_has(&prj.pat[0].step[1][i], 71); i++) {}
    ok(i == 16, "nor while stopped");

    /* more notes than the player holds: the oldest ends early, none hangs */
    fresh();
    for (i = 0; i < 16u; i++) {
        uint32_t k;
        for (k = 0; k < 4u; k++) seq_step_add(&prj.pat[0].step[1 + i % 4][i], 40 + 4 * i + k, 100);
        prj.pat[0].step[1 + i % 4][i].gate = 200;
    }
    seq_start(&s); run(24 * 16);
    ok(s.n_held == SEQ_HELD, "the player holds at most 24 notes");
    seq_stop(&s);
    ok(balanced(), "and ends every one");

    if (bad) return 1;
    printf("seq: %d checks passed (steps, swing, gates, lengths, mutes, patterns, recording, takes, songs)\n", checks);
    return 0;
}
