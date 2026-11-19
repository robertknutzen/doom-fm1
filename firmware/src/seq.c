/* SPDX-License-Identifier: GPL-3.0-only */
/* seq: DOOMed's step sequencer (seq.h).
 *
 * Time. seq_tick is one tick, 96 a quarter note, 24 a step. Steps come in pairs: the first on ticks 0, 48, 96, ...,
 * the second 24 ticks later plus the swing (50 % none, 75 % twelve ticks late). A step's notes are held for its gate
 * (6 ticks a unit) and end before a step that begins on the same tick starts its own.
 *
 * Tracks. Each track plays step (the pattern's step count) modulo its own length, so tracks of different lengths
 * drift against each other until the pattern is started again. A muted track starts no notes; the ones it holds end
 * at their gate. With any track soloed, only soloed tracks start notes (a mute still wins).
 *
 * Patterns. seq_queue changes the pattern when its longest track ends (a multiple of that track's length), and the
 * new one starts from its first step.
 *
 * Recording. With rec set and the sequencer playing, a key lands on the step nearest in time: the one that has
 * begun when less than half of it has passed, else the next, which then does not play that note again under the
 * player's finger. The key's release sets the step's gate to how long it was held.
 *
 * Takes. seq_cue starts from the top after a count-in (a click on track 0 every quarter note, the bar's first beat
 * accented; a key in its last half step lands on step 0), or waits for the first recorded note, which starts it on
 * step 0. With a take length the recording ends after that many steps and the pattern plays on.
 *
 * Songs. In song mode play starts on a row of the project's song: its pattern, with its tracks muted (on top of the
 * project's mutes). When the pattern's longest track ends, the row has had a pass; after its passes the next row
 * starts, from its first step. After the last row the song starts again, or stops (song_loop). */
#include "seq.h"

/* the default patches are E1M1's: distortion guitar, overdriven guitar, picked bass (an octave down); then strings */
static const uint8_t SEQ_DEFAULT_PROG[SEQ_TRACKS] = { 0, 30, 29, 34, 48 };
static const int8_t SEQ_DEFAULT_OCT[SEQ_TRACKS] = { 0, 0, 0, -1, 0 };

static uint32_t track_len(const seq_pattern *p, uint32_t t)
{
    uint32_t n = p->len[t];
    return n < 1u ? 1u : n > SEQ_STEPS ? SEQ_STEPS : n;
}
static uint32_t swing_ticks(const seq_project *p)
{
    uint32_t sw = p->swing < 50u ? 50u : p->swing > 75u ? 75u : p->swing;
    return (sw - 50u) * 2u * SEQ_STEP_TICKS / 100u;
}

uint32_t seq_bpm(const seq_project *p)
{
    uint32_t b = p->bpm[0] | (uint32_t)p->bpm[1] << 8;
    return b < 30u ? 30u : b > 300u ? 300u : b;
}
void seq_set_bpm(seq_project *p, uint32_t bpm)
{
    if (bpm < 30u) bpm = 30u;
    if (bpm > 300u) bpm = 300u;
    p->bpm[0] = (uint8_t)bpm; p->bpm[1] = (uint8_t)(bpm >> 8);
}

void seq_project_init(seq_project *p)
{
    uint32_t i, k;
    for (i = 0; i < sizeof *p; i++) ((uint8_t *)p)[i] = 0;
    for (k = 0; k < SEQ_PATTERNS; k++)
        for (i = 0; i < SEQ_TRACKS; i++) p->pat[k].len[i] = 16;
    for (i = 0; i < SEQ_TRACKS; i++) { p->prog[i] = SEQ_DEFAULT_PROG[i]; p->level[i] = 100; p->oct[i] = SEQ_DEFAULT_OCT[i]; }
    seq_set_bpm(p, 120);
    p->swing = 50;
    p->song_loop = 1;
}

/* ---- a step's notes */
uint32_t seq_step_count(const seq_step *st)
{
    uint32_t i, n = 0;
    for (i = 0; i < SEQ_NOTES; i++) n += st->note[i] != 0;
    return n;
}
int seq_step_has(const seq_step *st, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < SEQ_NOTES; i++) if (note && st->note[i] == note) return 1;
    return 0;
}
void seq_step_add(seq_step *st, uint32_t note, uint32_t vel)
{
    uint32_t i;
    if (!note || note > 127u) return;
    if (!vel) vel = 1;
    if (vel > 127u) vel = 127;
    if (!seq_step_count(st) && !st->gate) st->gate = SEQ_GATE_DEFAULT;
    for (i = 0; i < SEQ_NOTES; i++) if (st->note[i] == note) { st->vel[i] = (uint8_t)vel; return; }
    for (i = 0; i < SEQ_NOTES; i++) if (!st->note[i]) break;
    if (i == SEQ_NOTES) {                    /* full: the oldest goes */
        for (i = 0; i + 1u < SEQ_NOTES; i++) { st->note[i] = st->note[i + 1u]; st->vel[i] = st->vel[i + 1u]; }
        i = SEQ_NOTES - 1u;
    }
    st->note[i] = (uint8_t)note; st->vel[i] = (uint8_t)vel;
}
void seq_step_remove(seq_step *st, uint32_t note)
{
    uint32_t i, k = 0;
    for (i = 0; i < SEQ_NOTES; i++)
        if (st->note[i] && st->note[i] != note) { st->note[k] = st->note[i]; st->vel[k] = st->vel[i]; k++; }
    for (; k < SEQ_NOTES; k++) { st->note[k] = 0; st->vel[k] = 0; }
}
void seq_step_clear(seq_step *st)
{
    uint32_t i;
    for (i = 0; i < SEQ_NOTES; i++) { st->note[i] = 0; st->vel[i] = 0; }
    st->gate = 0;
}

/* ---- the player */
static void held_end(seq *s, uint32_t i)
{
    uint32_t k;
    s->off(s->ctx, s->held[i].track, s->held[i].note);
    s->n_held--;
    for (k = i; k < s->n_held; k++) s->held[k] = s->held[k + 1u];
}

static void hold(seq *s, uint32_t track, uint32_t note, uint32_t ticks)
{
    uint32_t i;
    for (i = 0; i < s->n_held; i++)
        if (s->held[i].track == track && s->held[i].note == note) { held_end(s, i); break; }
    if (s->n_held == SEQ_HELD) held_end(s, 0);
    s->held[s->n_held].track = (uint8_t)track; s->held[s->n_held].note = (uint8_t)note;
    s->held[s->n_held].left = (uint16_t)ticks;
    s->n_held++;
}

/* is this step's note under the player's finger (recording)? An early key's note is passed over once */
static int rec_covers(seq *s, uint32_t track, uint32_t step, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < SEQ_REC_HELD; i++) {
        if (!s->rec_held[i].used || s->rec_held[i].track != track || s->rec_held[i].note != note) continue;
        if (s->rec_held[i].used == 2u) {     /* released before its step came: this is that step */
            if (s->rec_held[i].pat == s->pat && s->rec_held[i].step == step) { s->rec_held[i].used = 0; return 1; }
            continue;
        }
        if (s->rec_held[i].used == 3u && s->rec_held[i].pat == s->pat && s->rec_held[i].step == step)
            s->rec_held[i].used = 1;         /* an early key's step has come */
        return 1;                            /* the key is down */
    }
    return 0;
}

static uint32_t pattern_len(const seq_pattern *p)   /* its longest track */
{
    uint32_t t, n = 1;
    for (t = 0; t < SEQ_TRACKS; t++) if (track_len(p, t) > n) n = track_len(p, t);
    return n;
}

static void song_load(seq *s)                /* the row song_row: its pattern and mutes */
{
    const uint8_t *r = s->prj->song[s->song_row];
    s->pat = r[0] < SEQ_PATTERNS ? r[0] : 0u;
    s->song_mute = r[2] & 0x1Fu;
    s->song_pass = 0;
}
#define SONG_JUMP 0xFFu                       /* song_pass: go to song_row when the pattern ends (switched on playing) */

/* a pattern's end in song mode: 1 a new row starts (from step 0), 0 the same row again, -1 the song is over */
static int song_end(seq *s)
{
    uint32_t n = s->prj->song_n > SEQ_SONG_ROWS ? SEQ_SONG_ROWS : s->prj->song_n, passes;
    if (!n) { s->song_on = 0; s->song_mute = 0; return 0; }
    if (s->song_pass == SONG_JUMP) { if (s->song_row >= n) s->song_row = 0; song_load(s); return 1; }
    passes = s->song_row < n ? s->prj->song[s->song_row][1] : 0u;
    if (++s->song_pass < (passes ? passes : 1u) && s->song_row < n) return 0;
    if (s->song_row + 1u < n) s->song_row++;
    else if (s->prj->song_loop) s->song_row = 0;
    else return -1;
    song_load(s);
    return 1;
}

static void step_begin(seq *s, uint32_t g)
{
    const seq_pattern *p;
    uint32_t t, i;
    if (s->take && g >= s->take) { s->rec = 0; s->take = 0; s->take_done = 1; }   /* the take is over: play on */
    if (g && s->song_on && g % pattern_len(&s->prj->pat[s->pat]) == 0u) {
        int e = song_end(s);
        if (e < 0) { seq_stop(s); return; }
        if (e > 0) { s->tick = 0; g = 0; }
    }
    if (g && s->next_pat != SEQ_NO_PATTERN && g % pattern_len(&s->prj->pat[s->pat]) == 0u) {
        s->pat = s->next_pat; s->next_pat = SEQ_NO_PATTERN;
        s->tick = 0; g = 0;
    }
    s->gstep = g; s->since = 0;
    p = &s->prj->pat[s->pat];
    for (t = 0; t < SEQ_TRACKS; t++) {
        uint32_t st = g % track_len(p, t);
        const seq_step *sp = &p->step[t][st];
        s->pos[t] = (uint8_t)st;
        if (s->prj->mute[t] || ((s->song_mute >> t) & 1u) || (s->solo && !((s->solo >> t) & 1u))) continue;
        for (i = 0; i < SEQ_NOTES; i++) {
            uint32_t note = sp->note[i];
            if (!note || rec_covers(s, t, st, note)) continue;
            hold(s, t, note, (sp->gate ? sp->gate : SEQ_GATE_DEFAULT) * SEQ_GATE_TICKS);
            s->on(s->ctx, t, note, sp->vel[i] ? sp->vel[i] : 100u);
        }
    }
}

static void begin(seq *s)                    /* from the top, the notes held (a click) left to end */
{
    uint32_t t;
    if (s->next_pat != SEQ_NO_PATTERN) { s->pat = s->next_pat; s->next_pat = SEQ_NO_PATTERN; }
    if (s->song_on) {                        /* song mode: from its first row played, or out of it with no rows */
        if (s->song_from < s->prj->song_n && s->song_from < SEQ_SONG_ROWS) { s->song_row = s->song_from; song_load(s); }
        else if (s->prj->song_n) { s->song_row = 0; song_load(s); }
        else { s->song_on = 0; s->song_mute = 0; }
    }
    s->tick = 0; s->gstep = 0; s->since = 0; s->beat = 0; s->cue = 0; s->cue_left = 0;
    for (t = 0; t < SEQ_TRACKS; t++) s->pos[t] = 0;
    s->playing = 1;
}

void seq_tick(seq *s)
{
    uint32_t i, r;
    if (!s->playing && s->cue != 1u) return;
    for (i = 0; i < s->n_held;) {
        if (s->held[i].left <= 1u) held_end(s, i);
        else { s->held[i].left--; i++; }
    }
    for (i = 0; i < SEQ_REC_HELD; i++)
        if ((s->rec_held[i].used & 1u) && s->rec_held[i].ticks < 0xFFFFu) s->rec_held[i].ticks++;   /* 1, 3: the key is down */
    if (s->cue == 1u) {                      /* counting in: a click each quarter, then the take from the top */
        if (s->cue_left % SEQ_PPQN == 0u) {
            uint32_t first = (s->cue_left / SEQ_PPQN) % 4u == 0u, note = s->click[first ? 0 : 1];
            if (note) { hold(s, 0, note, SEQ_PPQN / 8u); s->on(s->ctx, 0, note, first ? 127u : 96u); }
        }
        if (--s->cue_left == 0u) begin(s);
        return;
    }
    if (s->tick && s->tick % SEQ_PPQN == 0u) s->beat++;
    r = s->tick % (2u * SEQ_STEP_TICKS);
    if (r == 0u) step_begin(s, 2u * (s->tick / (2u * SEQ_STEP_TICKS)));
    else if (r == SEQ_STEP_TICKS + swing_ticks(s->prj)) step_begin(s, 2u * (s->tick / (2u * SEQ_STEP_TICKS)) + 1u);
    else s->since++;
    s->tick++;
}

void seq_init(seq *s, seq_project *prj, seq_on_fn on, seq_off_fn off, void *ctx)
{
    uint32_t i;
    for (i = 0; i < sizeof *s; i++) ((uint8_t *)s)[i] = 0;
    s->prj = prj; s->on = on; s->off = off; s->ctx = ctx;
    s->next_pat = SEQ_NO_PATTERN;
}

void seq_stop(seq *s)
{
    uint32_t i;
    s->playing = 0; s->cue = 0; s->cue_left = 0; s->take = 0;
    while (s->n_held) held_end(s, 0);
    for (i = 0; i < SEQ_REC_HELD; i++) s->rec_held[i].used = 0;
}

void seq_start(seq *s)                       /* (a take going on: it keeps its length) */
{
    uint32_t take = s->take;
    seq_stop(s);
    s->take = (uint8_t)take;
    begin(s);
}

void seq_cue(seq *s, uint32_t bars, uint32_t take)
{
    seq_stop(s);
    s->take = (uint8_t)(take > 255u ? 255u : take); s->take_done = 0;
    if (bars == SEQ_CUE_WAIT) s->cue = 2;
    else if (bars) { s->cue = 1; s->cue_left = bars * 4u * SEQ_PPQN; }
    else begin(s);
}

void seq_continue(seq *s) { s->cue = 0; s->cue_left = 0; s->playing = 1; }

void seq_song(seq *s, uint32_t on, uint32_t row)
{
    s->song_on = (uint8_t)(on != 0);
    s->song_from = (uint8_t)(row < SEQ_SONG_ROWS ? row : 0u);
    if (!on) { s->song_mute = 0; return; }
    if (s->playing) { s->song_row = s->song_from; s->song_pass = SONG_JUMP; s->next_pat = SEQ_NO_PATTERN; }
}

void seq_queue(seq *s, uint32_t pat)
{
    if (pat >= SEQ_PATTERNS) return;
    s->song_on = 0; s->song_mute = 0;
    if (!s->playing) { s->pat = (uint8_t)pat; s->next_pat = SEQ_NO_PATTERN; return; }
    s->next_pat = pat == s->pat ? SEQ_NO_PATTERN : (uint8_t)pat;
}

/* ---- live recording */
void seq_rec_on(seq *s, uint32_t track, uint32_t note, uint32_t vel)
{
    seq_pattern *p = &s->prj->pat[s->pat];
    uint32_t g = s->gstep, step_len, st, i, early = 0, slot = SEQ_REC_HELD;
    if (!s->rec || track >= SEQ_TRACKS || !note || note > 127u) return;
    if (s->cue == 2u) { begin(s); p = &s->prj->pat[s->pat]; g = 0; }   /* waiting: this note starts the take */
    if (s->cue == 1u) {                      /* counting in: only a key in its last half step, onto step 0 */
        if (s->cue_left > SEQ_STEP_TICKS / 2u) return;
        p = &s->prj->pat[s->next_pat != SEQ_NO_PATTERN ? s->next_pat : s->pat];
        st = 0; early = 1;
        seq_step_add(&p->step[track][0], note, vel);
        goto measure;
    }
    if (!s->playing) return;
    step_len = (g & 1u) ? SEQ_STEP_TICKS - swing_ticks(s->prj) : SEQ_STEP_TICKS + swing_ticks(s->prj);
    if (s->since * 2u >= step_len) { g++; early = 1; }   /* nearer the step to come */
    st = g % track_len(p, track);
    seq_step_add(&p->step[track][st], note, vel);
measure:
    for (i = 0; i < SEQ_REC_HELD; i++) {
        if (s->rec_held[i].used && s->rec_held[i].track == track && s->rec_held[i].note == note) { slot = i; break; }
        if (!s->rec_held[i].used && slot == SEQ_REC_HELD) slot = i;
    }
    if (slot == SEQ_REC_HELD) return;        /* more keys than are measured: the step keeps its gate */
    s->rec_held[slot].track = (uint8_t)track; s->rec_held[slot].note = (uint8_t)note;
    s->rec_held[slot].pat = (uint8_t)(p - s->prj->pat); s->rec_held[slot].step = (uint8_t)st;
    s->rec_held[slot].ticks = 0;
    s->rec_held[slot].used = (uint8_t)(early ? 3u : 1u);   /* 3: down, its step still to come */
}

void seq_rec_off(seq *s, uint32_t track, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < SEQ_REC_HELD; i++) {
        uint32_t u = s->rec_held[i].used, gate;
        if ((u != 1u && u != 3u) || s->rec_held[i].track != track || s->rec_held[i].note != note) continue;
        gate = (s->rec_held[i].ticks + SEQ_GATE_TICKS / 2u) / SEQ_GATE_TICKS;
        s->prj->pat[s->rec_held[i].pat].step[track][s->rec_held[i].step].gate = (uint8_t)(gate < 1u ? 1u : gate > 255u ? 255u : gate);
        s->rec_held[i].used = (uint8_t)(u == 3u ? 2u : 0u);   /* 2: its step, when it comes, passes the note over once */
    }
}
