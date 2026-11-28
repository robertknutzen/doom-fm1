/* SPDX-License-Identifier: GPL-3.0-only */
/* DOOMed: the M-VAVE FM-1 as a groovebox whose one sound source is an OPL2 playing the instrument bank of Doom's
 * GENMIDI lump: 128 melodic patches and 47 percussion patches on nine voices. It is a five-part MIDI sound module
 * too. A fork of OPLBOX (LXXero), which is built on Dinghy (zvenson) / Felucca (Leo Kuroshita, Hügelton
 * Instruments) / SLOOP (isod89), GPL-3.0. OPL core: DOSBox's dbopl (GPL-2+), as OPLBOX reduced it to one OPL2.
 * Voice engine after Chocolate Doom's i_oplmusic.c (GPL-2+): oplvoice.c.
 *
 * Five tracks: D the drums (the percussion bank, keys 35..81; built with SFX=, Doom's sound effects from 82), 2..5 melodic. A project is 16 patterns (0..F) of up to 64
 * steps a track; six projects fit the flash slots.
 *
 *   PLAY           start from the top / stop      HOME     back to the first step (EDIT: the cursor too)
 *   REC            record what the keys and MIDI play into the pattern, while it plays (the LED says armed). PLAY
 *                  with REC armed is a take: COUNT IN (the menu) counts 1 or 2 bars in, or waits for a note or MIDI
 *                  Start; after one pass of the selected track REC goes off and the pattern plays on
 *   EDIT           step entry: the keys put notes on the cursor's step (again: take them off), then it moves on
 *   SEQ            the grid: all five tracks, 16 steps a page; again: the song (its rows, SONG / PATTERN mode)
 *   FX             nine oscilloscopes, one a voice
 *   GLO            the menu: MIDI channels, clock, count-in, second voices, key velocity, save, load, copy, clear
 *   SAVE           the menu's SAVE line; SAVE again writes the project to the slot shown
 *   ARP            mute / unmute the selected track; LFO held: the keys F3 G3 A3 B3 C4 mute tracks D 2 3 4 5
 *   LFO tapped     the mixer: a fader a track; K1..K4 the levels of tracks 2..5, ALGO the selected one's; the keys
 *                  F3 G3 A3 B3 C4 mute D 2 3 4 5, D4 E4 F4 G4 A4 solo them (the key LEDs show which)
 *   OCT- OCT+      the keys' octave on the selected track (the drums: which 27 of the 47 keys; then FX, the sounds)
 *   SELECT         the track                      PRESETS  its patch            ALGO   its level
 *   K1             tempo 30..300                  K2       pattern 0..9 (playing: after its longest track)
 *   K3             the track's length 1..64       K4       swing 50..75 %
 *   in EDIT:       K1 the cursor, K2 the step's gate, K4 its velocity, SCL clears it, ENV skips it (a rest)
 *   in the menu:   SELECT the line, K1 its value, ENV does it (twice for the ones that destroy something)
 *   MASTER         volume (platform.c)
 *
 * MIDI in, USB and the TRS jack alike: five channels in a row play the five tracks, the first the drums (1-5, 2-6 ..
 * 12-16: the menu). Note on / off, program change, controller 7 (level), 120 / 123 (all notes off),
 * pitch bend. With the clock set to EXTERNAL the sequencer runs on MIDI clock, start, continue and stop.
 *
 * The platform (boot, USB, updater, rescue, keys, screen) is platform.c. */
#define APP_NAME "DOOMED"
#include "platform.c"
#ifdef DINGHY_HOST                            /* the fake FM-1 has no tick counter and no busy wait */
#define FM1_TICKS_PER_US 24u
static uint32_t fm1_ticks(void) { return 0; }
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#define RING_PUBLISH()
static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) { c ^= *p++; for (k = 0; k < 8u; k++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
    return ~c;
}
#endif
#include "art.h"                              /* the status bar's sprites: build/gen/, drawn by tools/gen_art.py */
#ifdef SHIPPED_PROJECTS
#include "shipped.h"                          /* build PROJECT=a.dmp,...: projects for empty slots (tools/fm1_projects.py) */
#endif
/* ---- the WAD's data: the instrument bank, Doom's face and the sound effects, in one block (tools/wadblob.py has its
 * layout). The device build puts it after the code (firmware/app.ld: _wad_blob), where the web patcher
 * (web/fwsc.js) writes another WAD's over it; the host simulator has it as an array. Nothing of a WAD is built in. */
#ifdef DINGHY_HOST
#include "wadblob.h"                          /* build/gen/, by tools/wadblob.py --c */
#define WAD_DATA WAD_BLOB
#else
extern const uint8_t _wad_blob[];
#define WAD_DATA _wad_blob
#endif
#define WAD_MAGIC 0x44415744u                 /* "DWAD" */
#define WAD_VER 2u
#define WAD_HDR 256u
#define WAD_NSFX 26u
#define GENMIDI_N 175u
#define GENMIDI_MELODIC 128u
#define GENMIDI_INSTR_LEN 36u
#define GENMIDI_NAME_LEN 32u
#define WAD_BANK_LEN (8u + GENMIDI_N * (GENMIDI_INSTR_LEN + GENMIDI_NAME_LEN))   /* 11 908 */
#define DOOMFACE_W 24u                        /* the face: 32 frames of 24 x 31 after a 256-entry palette */
#define DOOMFACE_H 31u
#define DOOMFACE_N 32u
#define WAD_FACE_LEN (512u + DOOMFACE_N * DOOMFACE_W * DOOMFACE_H)
#define DOOMFACE_ST(l, d) ((l) * 3u + (d))
#define DOOMFACE_OUCH(l) (15u + (l))
#define DOOMFACE_EVL(l) (20u + (l))
#define DOOMFACE_KILL(l) (25u + (l))
#define DOOMFACE_DEAD 30u
#define DOOMFACE_GOD 31u
#include "oplvoice.c"                         /* notes -> OPL2 registers, as Doom's sound library wrote them (GPL-2+) */
#include "seq.c"                              /* the step sequencer */
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

#define N_TRACKS SEQ_TRACKS
static seq_project prj __attribute__((section(".pool")));   /* the project being played and edited (46 KB) */
static struct { uint8_t ver, midi_block, clock_ext, single, slot, key_vel, voices, count_in; int8_t key_tr; uint8_t boost, pad[2]; } set = { 2, 0, 0, 0, 0, 100, 9, 0, 0, 0, {0} };
#define SET_OLD_LEN 8u                        /* the settings before KEY TRANSPOSE: the first eight bytes, which load as they were */
/* voices: 9, 12, 15 or 18 (a byte that was padding: settings from before it read 0, which is 9). count_in: REC's
 * take, 0 at once, 1 or 2 bars of clicks, 3 waiting for a note or MIDI Start (the last padding byte); its bit 7 is
 * SONG mode (PLAY plays the song), bit 6 PO SYNC (a pulse on the left channel, 2 a quarter note). key_tr: KEY
 * TRANSPOSE, -12..12 semitones on the panel keys of tracks 2-5. boost: BOOST, 0..3 (0, +3 .. +9 dB on the mix) */
#define COUNT_IN() (set.count_in & 3u)
#define SONG_MODE() ((uint32_t)set.count_in >> 7)
#define SYNC_OUT() (((uint32_t)set.count_in >> 6) & 1u)

static volatile uint32_t chip_run;            /* 1: the ISR generates sound (main writes, ISR reads) */
static volatile uint32_t audio_us;            /* the last ISR's render time, for the screen */
static volatile uint32_t overload;            /* the ISR could not keep up for 1/4 s and stopped itself */
static uint32_t over_n;                       /* consecutive interrupts over budget */
#define ISR_BUDGET_US 5805u                   /* 256 frames at 44.1 kHz */

/* OPL2 runs at 49716 Hz; the FM-1 at 44100. Native samples are generated as needed and interpolated: no division. */
#define RS_STEP 73875u                        /* 49716 / 44100 in Q16 */
static uint32_t rs_phase;                     /* resampler phase (Q16) */
static int32_t s_prev, s_cur;                 /* the last two native samples */

/* the core is its own object (tools/build.py, tests/run_host.sh: dbopl2.c at -O2 with DBOPL2_SCOPE_N; the app,
 * the USB stack included, at -Os). The scope screen reads the taps the generator keeps (dbopl2.h). */
#include "dbopl2.h"
#define SCOPE_N DBOPL2_SCOPE_N
#define N_CHIPS (OPLV_VOICES / OPLV_CHIP_VOICES)
static dbopl2 chip[N_CHIPS];                  /* the second runs only past nine voices (set.voices), the third past 18 */
#define NAT_CHUNK 128u                        /* native samples generated per block, at most */
static int32_t nat[NAT_CHUNK];
static uint32_t nat_rd, nat_n;

/* ---- the voices and the sequencer. The audio ISR owns the chip, the voice engine (five parts on nine voices:
 * part 0 the drums, 1..4 the melodic tracks; nine voices on the first chip, up to nine more on each of the second and third) and the sequencer's player. The main loop posts what it wants into a
 * ring the ISR empties before each block of samples (at most 128 native samples, 2.6 ms); MIDI in is read there
 * too. So the chip has one writer and there is no lock. With chip_run 0 the ISR touches none of it and the main
 * loop may (loading a project).
 *
 * Cost in the audio path, on top of the OPL core's samples: a note is 2 to 13 register writes (26 for a
 * double-voice instrument); a sequencer tick (96 a quarter note: 192 a second at 120 BPM) is a loop over at most
 * 24 held notes, and every 24th tick one over the five tracks' steps; MIDI in is a ring read. Nothing is added per
 * sample. */
static oplv eng;
static seq sq;
static volatile uint32_t voices_used;         /* for the screen: voices holding a note, 0..eng.limit */
static volatile uint32_t trk_hit[N_TRACKS];   /* fm1_ms (never 0) of each track's last note, for its lamp */
static volatile uint32_t ui_poke;             /* the ISR changed something the screen shows (a MIDI program change) */
#ifdef DINGHY_HOST
static uint32_t host_notes[N_TRACKS];         /* notes started per track, for tests/host.c's checks */
#endif
/* ---- Doom's sound effects (the WAD block's): the drum track's keys from 82 play them, one-shots to their end, as the
 * game plays them: 8-bit at 11 025 Hz, each sample held for four of the DAC's (11 025 x 4 = 44 100), no
 * interpolation. The audio ISR owns the voices; a sound started again restarts its voice (a pistol fired fast does
 * not pile up), else a free voice, else the oldest. Loudness: the note's velocity times the drum track's level when
 * it starts. Cost: nothing while none plays; a load, a multiply and an add per playing voice per sample. */
#define SFX_KEY 82u                           /* the first sound's key: GENMIDI's percussion ends at 81 */
#define SFX_VOICES 8u
#define SFX_SHIFT 10                          /* full scale at velocity and level 127 would be >> 6. 10: measured on the device
                                              * over USB audio, the sounds sit level with the GENMIDI drums at the same
                                              * velocity (at 7 they were 18 dB louder: median -22 against -40 dBFS) */
/* the keys' names, in the order of tools/doomsfx.py SOUNDS (the block's) */
static const char *const SFX_NAME[WAD_NSFX] = {
    "PISTOL", "SHOTGUN", "SHOTGUN COCK", "PUNCH", "DEMON BITE", "DOOR OPEN", "DOOR CLOSE", "FAST DOOR OPEN",
    "FAST DOOR CLS", "SWITCH ON", "SWITCH OFF", "LIFT START", "TELEPORT", "ITEM UP", "WEAPON UP", "POWER UP",
    "OOF", "PLAYER PAIN", "ZOMBIE", "ZOMBIE DEATH", "DEMON SIGHT", "IMP", "IMP DEATH 1", "IMP DEATH 2", "DEMON",
    "DEMON PAIN" };
static struct { const int8_t *pcm; uint32_t len; } sfx_src[WAD_NSFX];   /* len 0: the key has none */
static uint32_t sfx_any;                      /* some key has a sound: the drum track has its FX window */
#define DRUM_WINDOWS ((int32_t)(3u + sfx_any))   /* W1..W3 the percussion bank, then FX */
static struct { const int8_t *p; uint32_t pos, len, gain, sound, age; } sfx[SFX_VOICES];   /* len 0: free */
static uint32_t sfx_mask, sfx_age;            /* bit v: voice v plays */
static int sfx_key(uint32_t n) { return n >= SFX_KEY && n - SFX_KEY < WAD_NSFX && sfx_src[n - SFX_KEY].len != 0; }
static void sfx_on(uint32_t i, uint32_t vel)  /* (ISR) */
{
    uint32_t v, pick = SFX_VOICES, oldest = 0;
    for (v = 0; v < SFX_VOICES; v++) if (sfx[v].len && sfx[v].sound == i) { pick = v; break; }
    if (pick == SFX_VOICES) for (v = 0; v < SFX_VOICES; v++) if (!sfx[v].len) { pick = v; break; }
    if (pick == SFX_VOICES) for (v = pick = 0; v < SFX_VOICES; v++) if (sfx_age - sfx[v].age > oldest) { oldest = sfx_age - sfx[v].age; pick = v; }
    sfx[pick].p = sfx_src[i].pcm;
    sfx[pick].pos = 0; sfx[pick].len = sfx_src[i].len << 2;
    sfx[pick].gain = vel * prj.level[0];
    sfx[pick].sound = i; sfx[pick].age = ++sfx_age;
    sfx_mask |= 1u << pick;
}
static void sfx_stop(void) { uint32_t v; for (v = 0; v < SFX_VOICES; v++) sfx[v].len = 0; sfx_mask = 0; }
static inline int32_t sfx_mix(void)           /* (ISR) the next DAC sample of the voices playing */
{
    int32_t s = 0;
    uint32_t v, m = sfx_mask;
    for (v = 0; m; v++, m >>= 1) {
        if (!(m & 1u)) continue;
        s += sfx[v].p[sfx[v].pos >> 2] * (int32_t)sfx[v].gain;
        if (++sfx[v].pos >= sfx[v].len) { sfx[v].len = 0; sfx_mask &= ~(1u << v); }
    }
    return s >> SFX_SHIFT;
}

/* ---- the block read at power-on (data_apply): the bank, its names, the face (0: the bar's own, art.h), the sounds.
 * A block that is not whole (it cannot be: the update checks the package) leaves the bank silent and says so. */
static const uint8_t (*bank_instr)[GENMIDI_INSTR_LEN];
static const char (*bank_name)[GENMIDI_NAME_LEN];
static const uint8_t *face_px;
static const uint16_t *face_pal;
static uint32_t wad_ok;                       /* the block is whole */
static char wad_name[17];                     /* its name ("doom1.wad") */
static uint8_t WAD_NONE[GENMIDI_N][GENMIDI_INSTR_LEN] __attribute__((section(".pool")));   /* the bank when the block */
static char WAD_NONE_NAME[GENMIDI_N][GENMIDI_NAME_LEN] __attribute__((section(".pool")));    /* is bad: zeros, silent */
static void data_apply(void)
{
    const uint8_t *w = WAD_DATA;
    uint32_t i, len = rd32(w + 8), cap = rd32(w + 32), bank = rd32(w + 36), face = rd32(w + 40);
    wad_ok = rd32(w) == WAD_MAGIC && (rd32(w + 4) & 0xFFFFu) == WAD_VER && len >= WAD_HDR && len <= cap &&
             bank >= WAD_HDR && bank + WAD_BANK_LEN <= len && (!face || (face >= WAD_HDR && face + WAD_FACE_LEN <= len && !(face & 1u))) &&
             crc32(w + 16, len - 16u) == rd32(w + 12);
    for (i = 0; i < WAD_NSFX; i++) { sfx_src[i].pcm = 0; sfx_src[i].len = 0; }
    sfx_any = 0; face_px = 0; face_pal = 0; wad_name[0] = 0;
    if (!wad_ok) { bank_instr = WAD_NONE; bank_name = WAD_NONE_NAME; return; }
    bank_instr = (const uint8_t (*)[GENMIDI_INSTR_LEN])(w + bank + 8u);
    bank_name = (const char (*)[GENMIDI_NAME_LEN])(w + bank + 8u + GENMIDI_N * GENMIDI_INSTR_LEN);
    if (face) { face_pal = (const uint16_t *)(const void *)(w + face); face_px = w + face + 512u; }
    for (i = 0; i < WAD_NSFX; i++) {
        uint32_t o = rd32(w + 48u + 8u * i), n = rd32(w + 52u + 8u * i);
        if (!n || o < WAD_HDR || o + n > len) continue;
        sfx_src[i].pcm = (const int8_t *)(const void *)(w + o); sfx_src[i].len = n; sfx_any = 1;
    }
    for (i = 0; i < 16u && w[16 + i] >= 32u && w[16 + i] < 127u; i++) wad_name[i] = (char)w[16 + i];
    wad_name[i] = 0;
}
static void part_on(uint32_t t, uint32_t n, uint32_t v)    /* (ISR) a note to the FM voices or a sound */
{
    if (!t && n >= SFX_KEY) { if (sfx_key(n)) sfx_on(n - SFX_KEY, v); return; }
    oplv_note_on(&eng, t, n, v);
}
static void part_off(uint32_t t, uint32_t n) { if (t || n < SFX_KEY) oplv_note_off(&eng, t, n); }   /* sounds play out */
static void part_all_off(uint32_t t) { oplv_all_off(&eng, t); if (!t) sfx_stop(); }

static void eng_write(void *ctx, uint16_t reg, uint8_t val) { (void)ctx; if ((reg >> 8) < N_CHIPS) dbopl2_write(&chip[reg >> 8], reg & 0xFFu, val); }
static void hit(uint32_t t)
{
    trk_hit[t] = fm1_ms | 1u;
#ifdef DINGHY_HOST
    host_notes[t]++;
#endif
}
static void sq_on(void *ctx, uint32_t t, uint32_t n, uint32_t v) { (void)ctx; part_on(t, n, v); hit(t); }
static void sq_off(void *ctx, uint32_t t, uint32_t n) { (void)ctx; part_off(t, n); }

/* the clock: 96 ticks a quarter note. Internal: counted in native samples from the tempo, so a tick falls on its
 * sample. External: every MIDI clock (24 a quarter) is four ticks, the first at once, the other three spread over
 * the time the last clocks took; a clock that comes early plays what is left of the four first, so the count
 * never drifts from the sender's. */
#define SPT_Q16(bpm) (2036367360u / (bpm))    /* native samples a tick, Q16: 49716 * 60 / 96 / bpm */
static uint32_t tick_acc;                     /* Q16 native samples until the next tick */
static uint32_t spt_q16 = SPT_Q16(120u), spt_bpm;
static uint32_t ext_left;                     /* external: ticks of the current clock still to play */
static uint32_t ext_gap;                      /* external: native samples since the last clock */
static volatile uint32_t ext_per;             /* external: samples a clock, Q8, smoothed; 0: not known yet */

/* PO SYNC: a pulse every eighth note (2 a quarter, as Pocket Operators and Volcas take it) while the sequencer
 * plays, counted on its own from the start so pattern changes do not break the spacing; none while counting in */
static uint32_t sync_n;                       /* (ISR) ticks since play began */
static uint32_t sync_due;                     /* (ISR) a pulse starts with the next output frame */
static void tick(void)                        /* (ISR) one tick of the sequencer, and the sync pulse on its eighths */
{
    if (sq.playing && sq.cue != 1u) {
        if (sync_n % (SEQ_PPQN / 2u) == 0u) sync_due = 1;
        sync_n++;
    }
    seq_tick(&sq);
}

static void transport(uint32_t what)          /* (ISR) 0 stop, 1 start from the top, 2 continue */
{
    if (what == 1u) { seq_start(&sq); tick_acc = 0; ext_left = 0; sync_n = 0; }
    else if (what == 2u) seq_continue(&sq);
    else { seq_stop(&sq); sync_n = 0; }
}
/* (ISR) PLAY: count 0 at once, 1 or 2 bars counted in, 3 waiting; take: steps until REC ends (0: never) */
#define CLICK_HI 76u                          /* the count-in: the percussion bank's high wood block, then the low */
#define CLICK_LO 77u
static void play(uint32_t count, uint32_t take)
{
    seq_cue(&sq, count >= 3u ? SEQ_CUE_WAIT : count, take);
    tick_acc = 0; ext_left = 0; sync_n = 0;
}

static void note_in(uint32_t t, uint32_t n, uint32_t v)   /* (ISR) a key or a MIDI note on track t */
{
    if (!t && (n < OPLV_PERC_LO || (n > OPLV_PERC_HI && !sfx_key(n)))) return;
    part_on(t, n, v);
    if (sq.cue == 2u && sq.rec) { tick_acc = 0; ext_left = 0; }   /* waiting: this note starts the take */
    seq_rec_on(&sq, t, n, v);
    hit(t);
}
static void note_out(uint32_t t, uint32_t n)
{
    part_off(t, n);
    seq_rec_off(&sq, t, n);
}

/* MIDI channel (0..15) -> track, or -1: set.midi_block is the first of five channels in a row (0..11), the drums,
 * then tracks 2-5 */
#define MIDI_FIRST_MAX (16u - N_TRACKS)
static int32_t midi_track(uint32_t ch)
{
    uint32_t base = set.midi_block;
    if (ch >= base && ch < base + N_TRACKS) return (int32_t)(ch - base);
    return -1;
}

static void midi_in(void)                     /* (ISR) everything that has come in over USB and the TRS jack */
{
    uint8_t st, d1, d2;
    int src;
    while ((src = midi_get(&st, &d1, &d2)) != 0) {
        int32_t t;
        if (src < 0) {                        /* the ring overflowed: note-offs may be among what was lost */
            for (t = 0; t < (int32_t)N_TRACKS; t++) part_all_off((uint32_t)t);
            continue;
        }
        if (st >= 0xF8u) {
            if (!set.clock_ext) {             /* internal: only a take waiting hears start (continue) and stop */
                if (sq.cue == 2u && (st == 0xFAu || st == 0xFBu)) transport(1);
                else if (sq.cue == 2u && st == 0xFCu) transport(0);
                continue;
            }
            if (st == 0xFAu) transport(1);
            else if (st == 0xFBu) transport(2);
            else if (st == 0xFCu) transport(0);
            else if (st == 0xF8u) {
                if (ext_gap && ext_gap < 49716u) {
                    uint32_t p = ext_gap << 8, e = ext_per;
                    ext_per = e ? (uint32_t)((int32_t)e + ((int32_t)p - (int32_t)e) / 4) : p;
                } else
                    ext_per = 0;              /* the first clock, or the first after a second's silence */
                ext_gap = 0;
                spt_q16 = ext_per ? ext_per << 6 : SPT_Q16(120u);
                if (sq.playing || sq.cue == 1u) {
                    while (ext_left) { tick(); ext_left--; }
                    tick();
                    ext_left = 3; tick_acc = spt_q16;
                }
            }
            continue;
        }
        if ((t = midi_track(st & 15u)) < 0) continue;
        switch (st & 0xF0u) {
        case 0x90:                            /* velocity 0 is a note-off */
            if (d2) note_in((uint32_t)t, d1, d2); else note_out((uint32_t)t, d1);
            break;
        case 0x80: note_out((uint32_t)t, d1); break;
        case 0xB0:
            if (d1 == 7u) { prj.level[t] = d2; oplv_volume(&eng, (uint32_t)t, d2); ui_poke = 1; }
            else if (d1 == 120u || d1 == 123u) part_all_off((uint32_t)t);
            break;
        case 0xC0:
            if (t) { prj.prog[t] = d1; oplv_program(&eng, (uint32_t)t, d1); ui_poke = 1; }
            break;
        case 0xE0: oplv_bend(&eng, (uint32_t)t, (int32_t)d2 - 64); break;
        default: break;
        }
    }
}

/* ---- main loop -> ISR */
enum { EV_ON = 1, EV_OFF, EV_PROG, EV_VOL, EV_ALLOFF, EV_PLAY, EV_STOP, EV_PAT, EV_REC, EV_SINGLE, EV_SONG, EV_SONGMUTE };
#define EQ_N 64u
static volatile uint32_t eq[EQ_N];
static volatile uint32_t eq_w, eq_r;
static void ev_post(uint32_t type, uint32_t part, uint32_t a, uint32_t b)   /* main loop only */
{
    uint32_t w = eq_w;
    if (w - eq_r >= EQ_N) return;             /* full (the ISR is stopped): dropped */
    eq[w % EQ_N] = type | part << 8 | a << 16 | b << 24;
    RING_PUBLISH();
    eq_w = w + 1u;
}
static void ev_run(uint32_t e)                /* (ISR) */
{
    uint32_t part = (e >> 8) & 0xFFu, a = (e >> 16) & 0xFFu, b = e >> 24;
    switch (e & 0xFFu) {
    case EV_ON: note_in(part, a, b); break;
    case EV_OFF: note_out(part, a); break;
    case EV_PROG: oplv_program(&eng, part, a); break;
    case EV_VOL: oplv_volume(&eng, part, a); break;
    case EV_ALLOFF: part_all_off(part); break;
    case EV_PLAY: play(a, b); break;
    case EV_STOP: transport(0); break;
    case EV_PAT: seq_queue(&sq, a); break;
    case EV_REC: sq.rec = (uint8_t)a; break;
    case EV_SONG: seq_song(&sq, a, b); break;
    case EV_SONGMUTE: if (sq.song_on && sq.song_row == b) sq.song_mute = (uint8_t)a; break;   /* the row playing edited */
    case EV_SINGLE: eng.single = (uint8_t)a; break;
    default: break;
    }
}

static void refill(void)                      /* (ISR) the next block of native samples */
{
    uint32_t k = NAT_CHUNK, i;
    midi_in();
    while (eq_r != eq_w) { ev_run(eq[eq_r % EQ_N]); eq_r++; }
    if (sq.playing || sq.cue == 1u) {
        if (!set.clock_ext) {
            uint32_t bpm = seq_bpm(&prj);
            if (bpm != spt_bpm) { spt_bpm = bpm; spt_q16 = SPT_Q16(bpm); }
            while (tick_acc < (1u << 16)) { tick(); tick_acc += spt_q16; }
            k = tick_acc >> 16;
        } else {
            spt_bpm = 0;
            while (ext_left && tick_acc < (1u << 16)) { tick(); ext_left--; tick_acc += spt_q16; }
            if (ext_left) k = tick_acc >> 16;
        }
        if (k > NAT_CHUNK) k = NAT_CHUNK;
        if (!k) k = 1;
        tick_acc = tick_acc > k << 16 ? tick_acc - (k << 16) : 0u;
    }
    if (ext_gap < 0x10000000u) ext_gap += k;
    voices_used = oplv_used(&eng);
    for (i = 0; i < k; i++) nat[i] = 0;
#ifdef DINGHY_HOST
#define GENERATE(c) dbopl2_generate((c), k, nat)
#else
#define GENERATE(c) FL_FAR(dbopl2_generate)((c), k, nat)   /* RAM code: beyond the call range of XIP, through a pointer */
#endif
    GENERATE(&chip[0]);
    if (eng.limit > OPLV_CHIP_VOICES) {       /* the other chips add to the same samples; the scope shows the first
                                               * only, so its taps are off and their write index put back meanwhile */
        uint32_t on = dbopl2_scope_on, w = dbopl2_scope_w, c;
        dbopl2_scope_on = 0;
        for (c = 1; c < N_CHIPS && eng.limit > c * OPLV_CHIP_VOICES; c++) GENERATE(&chip[c]);
        dbopl2_scope_w = w; dbopl2_scope_on = on;
    }
#undef GENERATE
    nat_rd = 0; nat_n = k;
}
static inline int32_t next_native(void)
{
    if (nat_rd == nat_n)
        refill();
    return nat[nat_rd++];
}

/* PO SYNC's pulse, 4.3 ms high (a PO's own, recorded from its jack): app_audio marks its frames in sync_mark; platform.c puts them on the left channel
 * after the USB tap and the MASTER knob (sync_on), so the recording stays mono and the pulse keeps its level */
#define SYNC_FRAMES 190u
/* BOOST: the mix times 1.41 .. 2.83 (+3 .. +9 dB), the jack, the speaker and USB audio alike. No +12: that loud, a
 * full mix drives the FM-1's small speaker hard enough to risk it (other firmwares have damaged speakers). Above the knee it bends
 * towards full scale instead of clipping flat: x' = K + o (R / (o + R)), o the part over K, R the room left (a
 * division only on loud samples). At 0 dB the mix is as it was, hard clipped at full scale. */
#define BOOST_MAX 3u
static const uint16_t BOOST_Q8[BOOST_MAX + 1u] = { 256, 362, 512, 724 };
static volatile int32_t boost_q8 = 256;       /* (main writes, ISR reads) */
#define CLIP_K 24576                          /* -2.5 dBFS */
static inline int32_t soft_clip(int32_t x)
{
    const uint32_t r = 32767u - CLIP_K;
    uint32_t o;                               /* at most 2^18 over: o * r stays in 32 bits */
    if (x > CLIP_K) { o = (uint32_t)(x - CLIP_K); if (o > 0x3FFFFu) o = 0x3FFFFu; return CLIP_K + (int32_t)(o * r / (o + r)); }
    if (x < -CLIP_K) { o = (uint32_t)(-x - CLIP_K); if (o > 0x3FFFFu) o = 0x3FFFFu; return -CLIP_K - (int32_t)(o * r / (o + r)); }
    return x;
}
static uint32_t sync_left;                    /* (ISR) frames of the pulse still to play */
static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, t0 = fm1_ticks();
    if (!chip_run) {                          /* silence: main has the chip. MIDI in is thrown away meanwhile, so a
                                               * full ring does not hold up the USB endpoint (and SysEx with it) */
        uint8_t st, d1, d2;
        while (midi_get(&st, &d1, &d2)) { }
        return;
    }
    for (i = 0; i < n; i++) {
        int32_t s;
        rs_phase += RS_STEP;
        while (rs_phase >= (1u << 16)) {
            rs_phase -= 1u << 16;
            s_prev = s_cur;
            s_cur = next_native();
        }
        s = s_prev + (((s_cur - s_prev) * (int32_t)rs_phase) >> 16);   /* unity: the OPL's full scale is the DAC's */
        if (sfx_mask) s += sfx_mix();
        s = boost_q8 == 256 ? (s > 32767 ? 32767 : s < -32768 ? -32768 : s) : soft_clip((s * boost_q8) >> 8);
        out[2u * i] += s;
        out[2u * i + 1u] += s;
        if (sync_due) { sync_due = 0; sync_left = SYNC_FRAMES; }
        sync_mark[i] = sync_left != 0u;
        if (sync_left) sync_left--;
    }
    sync_on = SYNC_OUT();
    audio_us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    /* over budget a quarter second in a row: the sound stops itself, so the main loop, USB and the
     * updater keep the device reachable (OPLBOX 0.1 on hardware: 100 %+ and the hub could not talk to it) */
    if (audio_us > ISR_BUDGET_US) {
        if (++over_n >= 43u) { chip_run = 0; overload = 1; over_n = 0; }
    } else
        over_n = 0;
}

/* ---- the chip and the project, from the main loop with the ISR off them */
static uint32_t rec_arm;                      /* REC: the keys and MIDI are recorded while the pattern plays */
static uint32_t entry_gate = SEQ_GATE_DEFAULT;   /* EDIT: the gate K2 set last, given to a note entered on a fresh step */
static uint32_t step_gate(const seq_step *st) /* the gate a step plays at, or an empty one will get */
{
    return st->gate ? st->gate : seq_step_count(st) ? SEQ_GATE_DEFAULT : entry_gate;
}

static void chip_off(void)                    /* main takes the chip: the ISR that may be running finishes */
{
    chip_run = 0;
    fm1_delay_ms(7);
    sfx_stop();
}

static void project_fix(void)                 /* a project from flash: every field into its range */
{
    uint32_t k, t;
    for (k = 0; k < SEQ_PATTERNS; k++)
        for (t = 0; t < N_TRACKS; t++)
            if (prj.pat[k].len[t] < 1u || prj.pat[k].len[t] > SEQ_STEPS) prj.pat[k].len[t] = 16;
    for (t = 0; t < N_TRACKS; t++) {
        prj.prog[t] &= 127u; prj.level[t] &= 127u; prj.mute[t] &= 1u;
        if (prj.oct[t] < (t ? -3 : 0) || prj.oct[t] > (t ? 3 : DRUM_WINDOWS - 1)) prj.oct[t] = 0;
    }
    seq_set_bpm(&prj, seq_bpm(&prj));
    if (prj.swing < 50u || prj.swing > 75u) prj.swing = 50;
    if (prj.song_n > SEQ_SONG_ROWS) prj.song_n = 0;
    prj.song_loop &= 1u;
    for (k = 0; k < SEQ_SONG_ROWS; k++) {
        uint8_t *r = prj.song[k];
        if (r[0] >= SEQ_PATTERNS) r[0] = 0;
        if (r[1] < 1u || r[1] > 64u) r[1] = 1;
        r[2] &= 0x1Fu;
    }
}

static void engine_init(void)                 /* (ISR off) the chips and the voice engine from scratch */
{
    uint32_t t;
    for (t = 0; t < N_CHIPS; t++) dbopl2_reset(&chip[t]);
    eng.single = set.single;
    eng.limit = set.voices;
    oplv_init(&eng, bank_instr, eng_write, 0);
    eng.part[0].drum = 1;
    for (t = 0; t < N_TRACKS; t++) { oplv_program(&eng, t, prj.prog[t]); oplv_volume(&eng, t, prj.level[t]); }
}
static void engine_apply(void)                /* the voice count changed: the engine again, the sequencer as it was */
{
    chip_off();
    engine_init();
    chip_run = 1;
}
static void project_apply(void)               /* (ISR off) the chip and the engine from scratch, the sequencer at the top */
{
    engine_init();
    seq_init(&sq, &prj, sq_on, sq_off, 0);
    sq.rec = (uint8_t)rec_arm;
    sq.click[0] = CLICK_HI; sq.click[1] = CLICK_LO;
    seq_song(&sq, SONG_MODE(), 0);
    eq_r = eq_w;
    nat_rd = nat_n = 0; rs_phase = 0; s_prev = s_cur = 0;
    tick_acc = 0; ext_left = 0; spt_bpm = 0;
}

/* ---- the project slots: 6 x 48 KiB at 0x98000..0xE0000 (where OPLBOX keeps its songs, and the 32 KiB after them),
 * all in the data area platform.c's FL_RANGE_OK allows and the update loader keeps.
 * [magic "DMPG"][length][crc32][version] then the project; a slot with another magic (OPLBOX's, or DOOMed's 10 x
 * 32 KiB slots of ten patterns, "DMPJ") reads as empty until a project is saved over it. Saving erases twelve sectors
 * with the interrupts off (about 0.6 s of silence), so the sequencer is stopped first. */
#define N_SLOTS 6u
#define SLOT_BASE 0x98000u
#define SLOT_SIZE 0xC000u
#define SLOT_MAGIC 0x47504D44u                /* "DMPG": sixteen patterns */
#define SLOT_HDR 16u
static uint8_t slot_buf[SLOT_SIZE] __attribute__((section(".pool")));   /* a project's bytes on the way to flash */
#ifdef DINGHY_HOST
static uint8_t host_flash[N_SLOTS][SLOT_SIZE];
static const uint8_t *slot_ptr(uint32_t i) { return host_flash[i]; }
static char *host_slot_name(char *name, uint32_t i)   /* HOST_SLOTS=prefix: the slots are files prefix1.dmp .. prefix6.dmp */
{
    const char *pre = getenv("HOST_SLOTS");
    if (!pre) return 0;
    snprintf(name, 256, "%s%u.dmp", pre, i + 1u);
    return name;
}
static int slot_program(uint32_t i, const uint8_t *src, uint32_t n)
{
    uint32_t k;
    char name[256];
    FILE *f;
    for (k = 0; k < SLOT_SIZE; k++) host_flash[i][k] = k < n ? src[k] : 0xFF;
    printf("%6u ms  slot %u written (%u B)\n", fm1_ms, i + 1u, n);
    if (host_slot_name(name, i) && (f = fopen(name, "wb"))) { fwrite(src, 1, n, f); fclose(f); }
    return 0;
}
static int slot_erase(uint32_t i)
{
    char name[256];
    memset(host_flash[i], 0xFF, SLOT_SIZE);
    printf("%6u ms  slot %u cleared\n", fm1_ms, i + 1u);
    if (host_slot_name(name, i)) remove(name);
    return 0;
}
static void host_slots_read(void)
{
    uint32_t i;
    char name[256];
    FILE *f;
    memset(host_flash, 0xFF, sizeof host_flash);
    for (i = 0; i < N_SLOTS; i++)
        if (host_slot_name(name, i) && (f = fopen(name, "rb"))) { if (!fread(host_flash[i], 1, SLOT_SIZE, f)) host_flash[i][0] = 0xFF; fclose(f); }
}
#else
static const uint8_t *slot_ptr(uint32_t i) { return fm1_xip_ptr(SLOT_BASE + i * SLOT_SIZE); }
static int slot_program(uint32_t i, const uint8_t *src, uint32_t n)
{
    uint32_t off = SLOT_BASE + i * SLOT_SIZE, s, took;
    int rc;
    if (!flash_ok) return -1;
    for (s = 0; s < SLOT_SIZE; s += 0x1000u)
        if ((rc = fl_erase4k(off + s, &took)) != 0) return rc;
    if ((rc = fl_write(off + SLOT_HDR, src + SLOT_HDR, n - SLOT_HDR)) != 0) return rc;
    if ((rc = fl_write(off, src, SLOT_HDR)) != 0) return rc;             /* the header last: a cut save stays empty */
    fl_inval(off, SLOT_SIZE);                                            /* the XIP cache: read what was written */
    return 0;
}
static int slot_erase(uint32_t i)             /* the slot's twelve sectors, the header's first: empty even if cut */
{
    uint32_t off = SLOT_BASE + i * SLOT_SIZE, s, took;
    int rc;
    if (!flash_ok) return -1;
    for (s = 0; s < SLOT_SIZE; s += 0x1000u)
        if ((rc = fl_erase4k(off + s, &took)) != 0) return rc;
    fl_inval(off, SLOT_SIZE);
    return 0;
}
#endif

/* The project is bytes only, so its layout is the same everywhere */
typedef char prj_fits_a_slot[SLOT_HDR + sizeof prj <= SLOT_SIZE ? 1 : -1];   /* 46 376 of 49 136 B */
static int slot_used(uint32_t i)              /* a project is in slot i */
{
    const uint8_t *p = slot_ptr(i);
    uint32_t n = rd32(p + 4);
    return rd32(p) == SLOT_MAGIC && n == sizeof prj && crc32(p + SLOT_HDR, n) == rd32(p + 8);
}
static void project_read(uint32_t i)          /* (slot_used) into prj */
{
    memcpy(&prj, slot_ptr(i) + SLOT_HDR, sizeof prj);
}
static uint32_t usb_staged;                   /* bytes a USB restore has written into slot_buf (0: none) */
static int project_write(uint32_t i)          /* prj into slot i (the sound off meanwhile, or not started) */
{
    usb_staged = 0;                           /* slot_buf is SAVE's now: a restore under way must start again */
    memcpy(slot_buf + SLOT_HDR, &prj, sizeof prj);
    wr32(slot_buf, SLOT_MAGIC); wr32(slot_buf + 4, sizeof prj); wr32(slot_buf + 8, crc32(slot_buf + SLOT_HDR, sizeof prj)); wr32(slot_buf + 12, 1);
    return slot_program(i, slot_buf, SLOT_HDR + sizeof prj);
}
#ifdef SHIPPED_PROJECTS
typedef char shipped_fit[SHIPPED_PRJ_SIZE == sizeof prj ? 1 : -1];   /* built from projects of another version */
static uint32_t shipped_unpack(const uint8_t *z, uint32_t zn, uint8_t *out)   /* -> bytes, 0 if it does not fit */
{
    uint32_t i = 0, o = 0, n;
    while (i + 2u <= zn) {
        n = (uint32_t)z[i] | (uint32_t)z[i + 1] << 8; i += 2;
        if (n > zn - i || o + n > SLOT_SIZE) return 0;
        while (n--) out[o++] = z[i++];
        if (i + 2u > zn) return 0;
        n = (uint32_t)z[i] | (uint32_t)z[i + 1] << 8; i += 2;
        if (o + n > SLOT_SIZE) return 0;
        while (n--) out[o++] = 0;
    }
    return o;
}
static uint32_t shipped_install(void)         /* at power-on: each built-in project into its slot if empty; -> the
                                               * slots written, a bit each */
{
    uint32_t i, n, done = 0;
    for (i = 0; i < SHIPPED_N && i < N_SLOTS; i++) {
        if (slot_used(i)) continue;
        n = shipped_unpack(SHIPPED[i], SHIPPED_ZLEN[i], slot_buf);
        if (n == SLOT_HDR + sizeof prj && !slot_program(i, slot_buf, n) && slot_used(i)) done |= 1u << i;
    }
    return done;
}
#endif
static int project_save(uint32_t i)
{
    int rc;
    chip_off();
    seq_stop(&sq);                            /* (its notes end; the chip keeps its state) */
    rc = project_write(i);
    chip_run = 1;
    return rc;
}
static uint32_t slot_forgotten;               /* a slot clear over USB took the slot last saved / loaded: the main
                                               * loop saves the settings */
static int project_clear(uint32_t i)          /* slot i emptied; the project playing stays, but no longer has a slot */
{
    int rc;
    usb_staged = 0;
    chip_off();
    seq_stop(&sq);
    rc = slot_erase(i);
    chip_run = 1;
    if (!rc && set.slot == i + 1u) { set.slot = 0; slot_forgotten = 1; }
    return rc;
}
static int project_load(uint32_t i)
{
    if (!slot_used(i)) return -1;
    chip_off();
    project_read(i);
    project_fix();
    project_apply();
    chip_run = 1;
    return 0;
}

/* ---- the screen. 240 x 240: a line of state (y 0..17), the view (y 20..173), the status bar (y 176..239). */
#define C_ACC RGB(255, 170, 60)
#define C_MUTE RGB(110, 110, 110)
#define C_MUTE_BEAT RGB(160, 160, 160)       /* a muted track's step on a quarter note */
#define C_TXT RGB(220, 220, 220)
#define C_RED RGB(255, 60, 60)
#define C_SELBG RGB(60, 22, 14)               /* the selected track's row */
#define C_CELL RGB(44, 44, 44)                /* an empty step */
#define C_CELL_BEAT RGB(72, 72, 72)           /* an empty step on a quarter note */
#define C_BAR RGB(88, 76, 64)                 /* the status bar's metal */
#define C_BAR_LT RGB(140, 124, 106)
#define C_BAR_DK RGB(36, 30, 26)
#define C_LABEL RGB(200, 184, 160)
#define C_SEG_OFF RGB(48, 12, 8)
#define C_SEG_RING RGB(130, 40, 20)
#define C_SCOPE_AXIS RGB(44, 44, 44)
static const uint16_t TRK_COL[N_TRACKS] = { RGB(255, 80, 50), RGB(255, 170, 60), RGB(90, 220, 110), RGB(90, 190, 255), RGB(200, 130, 255) };
#define VIEW_Y 20u
#define BAR_Y 176u

static void u2s(char *s, uint32_t v, uint32_t digits)   /* decimal, fixed width, no printf on the chip */
{
    uint32_t i;
    for (i = digits; i-- > 0;) { s[i] = (char)('0' + v % 10u); v /= 10u; }
    s[digits] = 0;
}
static char *cat(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *catn(char *d, uint32_t v, uint32_t digits) { u2s(d, v, digits); return d + digits; }
static char *catu(char *d, uint32_t v)        /* decimal, no padding */
{
    uint32_t n = v >= 100u ? 3u : v >= 10u ? 2u : 1u;
    return catn(d, v, n);
}
static char hexc(uint32_t v) { return (char)(v < 10u ? '0' + v : 'A' + v - 10u); }   /* a pattern: one hex digit */
static char *cath(char *d, uint32_t v) { d[0] = hexc(v); d[1] = 0; return d + 1; }
static char *catmax(char *d, const char *s, uint32_t max) { while (*s && max--) *d++ = *s++; *d = 0; return d; }

static void cv_sprite(int32_t x, int32_t y, uint32_t w, uint32_t h, const uint8_t *px, const uint16_t *palette)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            uint32_t c = px[j * w + i];
            if (c) cv_pset(x + (int32_t)i, y + (int32_t)j, palette[c]);
        }
}
static int32_t cv_tiny(int32_t x, int32_t y, const char *s, uint16_t c)   /* the 5 x 7 label font; the end x */
{
    for (; *s; s++, x += 6) {
        uint32_t ch = (uint8_t)*s, r, k;
        if (ch >= 'a' && ch <= 'z') ch -= 32u;
        if (ch < TINY_FIRST || ch > TINY_LAST) ch = ' ';
        for (r = 0; r < TINY_H; r++) {
            uint32_t bits = TINY_FONT[ch - TINY_FIRST][r];
            for (k = 0; k < TINY_W; k++)
                if (bits & (16u >> k)) cv_pset(x + (int32_t)k, y + (int32_t)r, c);
        }
    }
    return x;
}
static void cv_number(int32_t x, int32_t y, int32_t v, uint32_t places, uint32_t base)   /* the bar's numerals, right-aligned; v < 0: dashes */
{
    uint32_t i, d[4], n = 0, u = (uint32_t)v;
    if (v < 0) { for (i = 0; i < places; i++) cv_sprite(x + (int32_t)(i * (DIGIT_W + 2u)), y, DIGIT_W, DIGIT_H, DIGIT_PX[DIGIT_MINUS], DIGIT_PAL); return; }
    do { d[n++] = u % base; u /= base; } while (u && n < places);
    for (i = 0; i < n; i++)
        cv_sprite(x + (int32_t)((places - 1u - i) * (DIGIT_W + 2u)), y, DIGIT_W, DIGIT_H, DIGIT_PX[d[i]], DIGIT_PAL);
}

/* ---- the battery: ADC ch3 (PB1, the battery divider), read once a second, smoothed, drawn as a 3-bar icon at
 * the top right (x 225..238, y 5..14). The thresholds are raw ADC counts, not volts: 531 / 561 / 591 for
 * 1 / 2 / 3 bars, the values Felucca and SLOOP use (ui_draw.c batt_level); OPLBOX's, unchanged. */
static const uint16_t BATT_LEVEL[3] = { 531, 561, 591 };   /* raw count at which 1, 2, 3 bars show */
#define BATT_HYST 4                           /* counts past a threshold before the bars change: no flicker */
static int32_t batt_avg;                      /* the smoothed count x 16; 0 = not read yet */
static uint32_t batt_lvl;                     /* bars shown, 0..3 */

static void batt_draw(void)                   /* the icon; after anything that redraws the top line */
{
    uint32_t i;
    uint16_t edge = batt_avg && !batt_lvl ? C_RED : C_MUTE;
    cv_begin(14, 10, C_BLACK);
    cv_rect(0, 0, 12, 1, edge); cv_rect(0, 9, 12, 1, edge);   /* the body, 12 x 10 */
    cv_rect(0, 0, 1, 10, edge); cv_rect(11, 0, 1, 10, edge);
    cv_rect(12, 3, 2, 4, edge);               /* the terminal */
    for (i = 0; i < batt_lvl; i++)
        cv_rect((int32_t)(2u + 3u * i), 2, 2, 6, C_TXT);
    cv_blit(225, 5);
}

static void batt_poll(void)                   /* one reading; the icon again when the bars change */
{
    int32_t a = fm1_adc_read(FM1_ADC_BATT), raw;
    uint32_t lvl, first = !batt_avg;
    if (a <= 0)                               /* -1: the ADC timed out */
        return;
    batt_avg = first ? a * 16 : batt_avg + (a * 16 - batt_avg) / 4;   /* about 4 s to settle */
    raw = batt_avg / 16;
    lvl = first ? 0u : batt_lvl;
    while (lvl < 3u && raw >= BATT_LEVEL[lvl] + (first ? 0 : BATT_HYST)) lvl++;
    while (lvl > 0u && raw < BATT_LEVEL[lvl - 1u] - (first ? 0 : BATT_HYST)) lvl--;
    if (first || lvl != batt_lvl) { batt_lvl = lvl; batt_draw(); }
}

/* ---- what the main loop keeps */
enum { V_MAIN, V_GRID, V_SCOPE, V_MENU, V_MIXER, V_SONG };
static uint32_t view, sel, cur, edit;         /* the screen; the selected track; EDIT's cursor step; EDIT on */
static uint32_t last_drum = 36;               /* the drum key played last: the drum row names it */
static const char *msg;                       /* a message in the top line, until msg_until */
static uint32_t msg_until;
static void say(const char *m) { msg = m; msg_until = fm1_ms + 2000u; }

/* the 27 keys: F3 (MIDI 53) up, shifted by the track's octave and KEY TRANSPOSE; on the drum track a window of the
 * keys 35..81, or (window 4, FX: built with SFX=) the sounds from key 82, not transposed */
static uint32_t key_note(uint32_t t, uint32_t key)
{
    int32_t n;
    if (!t && prj.oct[0] >= 3) { n = (int32_t)SFX_KEY + (int32_t)key; return sfx_key((uint32_t)n) ? (uint32_t)n : 0u; }
    if (!t) { n = 35 + (int32_t)key + 10 * prj.oct[0]; return n > 81 ? 0u : (uint32_t)n; }
    n = 53 + (int32_t)key + 12 * prj.oct[t] + set.key_tr;
    return n < 1 || n > 127 ? 0u : (uint32_t)n;
}
static seq_pattern *pat_now(void) { return &prj.pat[sq.pat]; }
static uint32_t len_of(uint32_t t) { uint32_t n = pat_now()->len[t]; return n < 1u ? 1u : n > SEQ_STEPS ? SEQ_STEPS : n; }
static int32_t wrap(int32_t v, int32_t n) { return ((v % n) + n) % n; }
static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- the top line */
static void draw_header(void)
{
    char s[8];
    int32_t x;
    cv_begin(222, 18, C_BLACK);
    if (msg)
        cv_text(4, 1, &FONT_S, msg, overload ? C_RED : C_TXT);
    else {
        x = cv_text(4, 1, &FONT_S, APP_NAME, C_RED);
        s[0] = 'S'; if (set.slot) catu(s + 1, set.slot); else { s[1] = '-'; s[2] = 0; }
        x = cv_text(x + 10, 1, &FONT_S, s, C_MUTE);
        if (SONG_MODE()) {                    /* SONG, and playing one its row of the rows: SONG 3/8 */
            x = cv_text(x + 10, 1, &FONT_S, "SONG", C_ACC);
            if (sq.playing && sq.song_on) { char *e = catu(s, sq.song_row + 1u); *e++ = '/'; catu(e, prj.song_n); x = cv_text(x + 6, 1, &FONT_S, s, C_ACC); }
        }
        if (set.clock_ext) x = cv_text(x + 10, 1, &FONT_S, "EXT", C_ACC);
        if (rec_arm) x = cv_text(x + 10, 1, &FONT_S, "REC", C_RED);
        if (sq.cue == 2u) x = cv_text(x + 10, 1, &FONT_S, "WAIT", C_ACC);
        else if (sq.cue == 1u) { s[0] = 'I'; s[1] = 'N'; s[2] = ' '; catu(s + 3, (sq.cue_left + SEQ_PPQN - 1u) / SEQ_PPQN); x = cv_text(x + 10, 1, &FONT_S, s, C_ACC); }
        if (edit) cv_text(x + 10, 1, &FONT_S, "EDIT", C_ACC);
    }
    cv_blit(0, 0);
    batt_draw();
}

/* ---- the main view: five track rows (y 20..139) and the selected track's 64 steps (y 142..173) */
static void track_name(char *s, uint32_t t)   /* "038 Synth Bass 1" / "36 Bass Drum 1", 18 characters at most */
{
    char *p;
    if (t) { p = catn(s, prj.prog[t], 3); *p++ = ' '; catmax(p, bank_name[prj.prog[t]], 14); }
    else if (last_drum >= SFX_KEY) { p = catu(s, last_drum); *p++ = ' '; catmax(p, last_drum - SFX_KEY < WAD_NSFX ? SFX_NAME[last_drum - SFX_KEY] : "", 14); }
    else { p = catn(s, last_drum, 2); *p++ = ' '; catmax(p, bank_name[GENMIDI_MELODIC + last_drum - 35u], 15); }
}
static void draw_track(uint32_t t)
{
    char s[24];
    uint16_t col = prj.mute[t] ? C_MUTE : TRK_COL[t];
    cv_begin(240, 24, t == sel ? C_SELBG : C_BLACK);
    s[0] = t ? (char)('1' + t) : 'D'; s[1] = 0;
    cv_text(11, 4, &FONT_S, s, col);
    track_name(s, t);
    cv_text(26, 4, &FONT_S, s, t == sel ? C_TXT : C_MUTE);
    if (prj.mute[t])
        cv_tiny(180, 9, "MUTE", C_RED);
    else {
        cv_rect(176, 9, 40, 6, C_CELL);
        cv_rect(176, 9, (int32_t)(prj.level[t] * 40u / 127u), 6, col);
    }
    if (t) { s[0] = prj.oct[t] < 0 ? '-' : prj.oct[t] > 0 ? '+' : ' '; s[1] = (char)('0' + (prj.oct[t] < 0 ? -prj.oct[t] : prj.oct[t])); }
    else if (prj.oct[0] >= 3) { s[0] = 'F'; s[1] = 'X'; }
    else { s[0] = 'W'; s[1] = (char)('1' + prj.oct[0]); }
    s[2] = 0;
    cv_tiny(222, 9, s, C_MUTE);
    cv_blit(0, VIEW_Y + 24u * t);
}
static void draw_lamp(uint32_t t, uint32_t on) { lcd_fill(2, VIEW_Y + 4u + 24u * t, 5, 16, on ? TRK_COL[t] : C_CELL); }

static uint16_t dim565(uint16_t c)           /* 5/8 of the colour, each channel (as C_CELL is to C_CELL_BEAT) */
{
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    return (uint16_t)(((r * 5u / 8u) << 11) | ((g * 5u / 8u) << 5) | (b * 5u / 8u));
}
/* a step on a quarter note is brighter than the three after it, empty or not, so the beats show in a full row */
static uint16_t cell_colour(const seq_pattern *p, uint32_t t, uint32_t i, uint32_t pos)
{
    if (i == pos) return C_WHITE;
    if (seq_step_count(&p->step[t][i])) {
        if (prj.mute[t]) return (i & 3u) ? C_MUTE : C_MUTE_BEAT;   /* 5/8 of grey would be an empty beat's */
        return (i & 3u) ? dim565(TRK_COL[t]) : TRK_COL[t];
    }
    return (i & 3u) ? C_CELL : C_CELL_BEAT;
}
/* the EDIT cursor is a white frame with a black line inside it: white is no track's colour, and the black keeps it
 * apart from a white (playing) step */
static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c); cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c); cv_rect(x + w - 1, y, 1, h, c);
}
static void draw_strip(void)                  /* 4 rows of 16 */
{
    const seq_pattern *p = pat_now();
    uint32_t len = len_of(sel), i, pos = sq.playing ? sq.pos[sel] : 0xFFu;
    cv_begin(240, 32, C_BLACK);
    for (i = 0; i < SEQ_STEPS; i++) {
        int32_t x = 1 + 15 * (int32_t)(i & 15u), y = 8 * (int32_t)(i >> 4);
        if (i >= len) { cv_rect(x + 5, y + 3, 4, 1, C_CELL); continue; }
        cv_rect(x, y, 14, 7, cell_colour(p, sel, i, pos));
        if (edit && i == cur) { cv_frame(x, y, 14, 7, C_WHITE); cv_frame(x + 1, y + 1, 12, 5, C_BLACK); }
    }
    cv_blit(0, 142);
}

/* ---- the grid (SEQ): the five tracks, 16 steps a page (y 20..159), a line about the cursor (y 162..172) */
static uint32_t grid_page(void) { return edit ? cur / 16u : sq.playing ? sq.pos[sel] / 16u : 0u; }
static void draw_grid_row(uint32_t t, uint32_t page)
{
    const seq_pattern *p = pat_now();
    uint32_t len = len_of(t), i, pos = sq.playing ? sq.pos[t] : 0xFFu;
    char s[2];
    cv_begin(240, 28, t == sel ? C_SELBG : C_BLACK);
    s[0] = t ? (char)('1' + t) : 'D'; s[1] = 0;
    cv_text(3, 6, &FONT_S, s, prj.mute[t] ? C_MUTE : TRK_COL[t]);
    for (i = 0; i < 16u; i++) {
        uint32_t st = page * 16u + i, n;
        int32_t x = 15 + 14 * (int32_t)i;
        if (st >= len) { cv_rect(x + 5, 13, 3, 2, C_CELL); continue; }
        cv_rect(x, 3, 13, 22, cell_colour(p, t, st, pos));
        n = seq_step_count(&p->step[t][st]);  /* its notes, as marks: a chord shows as more */
        if (n > 1u && st != pos) { uint32_t k; for (k = 0; k < n; k++) cv_rect(x + 2, 21 - 4 * (int32_t)k, 9, 2, C_BLACK); }
        if (edit && t == sel && st == cur) { cv_frame(x, 3, 13, 22, C_WHITE); cv_frame(x + 1, 4, 11, 20, C_BLACK); }
    }
    cv_blit(0, VIEW_Y + 28u * t);
}
static void draw_grid_info(uint32_t page)
{
    char s[48], *p;
    const seq_step *st = &pat_now()->step[sel][cur];
    cv_begin(240, 11, C_BLACK);
    p = catn(cat(s, "PAGE "), page + 1u, 1);
    p = catn(cat(p, "/4  LEN "), len_of(sel), 2);
    if (edit) {
        p = catn(cat(p, "  STEP "), cur + 1u, 2);
        p = catn(cat(p, "  GATE "), step_gate(st), 3);
        if (seq_step_count(st)) catn(cat(p, "  VEL "), st->vel[0], 3);
    }
    cv_tiny(3, 2, s, C_LABEL);
    cv_blit(0, 162);
}

/* ---- the scope (FX): nine boxes, three a row, one a voice of the chip, labelled with the track and the patch it
 * plays. The trace is the voice's own output before mixing, 4 native samples a pixel, triggered on a rising zero
 * crossing, its height set by its peak. (OPLBOX's scope.) */
#define SC_BOXW 80u
#define SC_BOXH 51u
static void draw_scope(void)
{
    static int16_t snap[SCOPE_N];
    uint32_t w0 = dbopl2_scope_w, r, c, k;
    char name[12];
    for (r = 0; r < 3u; r++) {
        cv_begin(240, SC_BOXH, C_BLACK);
        for (c = 0; c < 3u; c++) {
            uint32_t ch = r * 3u + c, x0 = c * SC_BOXW, t = 0, px, lit, part = eng.v[ch].part, instr = eng.v[ch].instr;
            int32_t ylast = 0, peak = 0;
            for (k = 0; k < SCOPE_N; k++) {   /* oldest .. newest; the peak sets the gain */
                int32_t v = snap[k] = dbopl2_scope[ch][(w0 + k) & (SCOPE_N - 1u)];
                if (v < 0) v = -v;
                if (v > peak) peak = v;
            }
            lit = peak >= 48;                 /* below that it is the tail of a release: flat */
            if (peak < 48) peak = 48;
            for (k = 1; k < 200u; k++)        /* trigger: the first rising zero crossing */
                if (snap[k - 1] < 0 && snap[k] >= 0) { t = k; break; }
            if (part < N_TRACKS && instr < GENMIDI_N) {
                name[0] = part ? (char)('1' + part) : 'D'; name[1] = ' ';
                catmax(name + 2, bank_name[instr], 7);
            } else { name[0] = '-'; name[1] = 0; }
            cv_text((int32_t)x0 + 3, 0, &FONT_S, name, part < N_TRACKS ? TRK_COL[part] : C_MUTE);
            cv_line((int32_t)x0 + 2, 34, (int32_t)x0 + (int32_t)SC_BOXW - 3, 34, C_SCOPE_AXIS);
            if (c) cv_line((int32_t)x0, 2, (int32_t)x0, (int32_t)SC_BOXH - 3, C_SCOPE_AXIS);
            for (px = 0; px < 76u; px++) {
                int32_t v = lit ? (snap[t + px * 4u] * 15) / peak : 0, y;
                y = 34 - v;
                if (px) cv_line((int32_t)(x0 + 1u + px), ylast, (int32_t)(x0 + 2u + px), y, lit ? C_ACC : C_MUTE);
                ylast = y;
            }
        }
        cv_blit(0, VIEW_Y + r * SC_BOXH);
    }
}

/* ---- the menu (GLO) */
enum { M_BLOCK, M_CLOCK, M_SYNC, M_COUNT, M_SINGLE, M_VOICES, M_VEL, M_TRANS, M_BOOST, M_SAVE, M_LOAD, M_CLRSLOT, M_COPY, M_CLRTRK, M_CLRPAT, M_NEW, M_ITEMS };
static const char *const M_NAME[M_ITEMS] = { "MIDI CHANNELS", "CLOCK", "PO SYNC", "COUNT IN", "2ND VOICES", "VOICES", "KEY VELOCITY", "KEY TRANSPOSE", "BOOST",
                                             "SAVE TO SLOT", "LOAD SLOT", "CLEAR SLOT",
                                             "COPY PATTERN TO", "CLEAR TRACK", "CLEAR PATTERN", "NEW PROJECT" };
#define M_ROWS 10u                            /* the lines the view shows; the menu scrolls to keep m_sel in them */
static uint32_t m_top, m_sel, m_slot, m_copy, m_armed, m_armed_until;   /* the line; SAVE / LOAD / CLEAR's slot; COPY's target; a line waiting for ENV again */
static void menu_value(char *s, uint32_t i)
{
    char *p = s;
    *s = 0;
    switch (i) {
    case M_BLOCK: catu(cat(catu(s, set.midi_block + 1u), "-"), set.midi_block + N_TRACKS); break;
    case M_CLOCK: cat(s, set.clock_ext ? "EXTERNAL" : "INTERNAL"); break;
    case M_SYNC: cat(s, SYNC_OUT() ? "ON" : "OFF"); break;
    case M_COUNT: { static const char *const COUNT[4] = { "OFF", "1 BAR", "2 BARS", "WAIT" }; cat(s, COUNT[COUNT_IN()]); break; }
    case M_SINGLE: cat(s, set.single ? "OFF" : "ON"); break;
    case M_VOICES: catn(s, set.voices, 2); break;
    case M_VEL: catn(s, set.key_vel, 3); break;
    case M_TRANS: if (set.key_tr) *p++ = set.key_tr > 0 ? '+' : '-'; catu(p, (uint32_t)(set.key_tr < 0 ? -set.key_tr : set.key_tr)); break;
    case M_BOOST: if (set.boost) { p = cat(s, "+"); p = catu(p, 3u * set.boost); } cat(p, set.boost ? " dB" : "0 dB"); break;
    case M_SAVE: case M_LOAD: case M_CLRSLOT: p = catu(s, m_slot + 1u); cat(p, slot_used(m_slot) ? " USED" : " EMPTY"); break;
    case M_COPY: cath(s, m_copy); break;
    case M_CLRTRK: s[0] = sel ? (char)('1' + sel) : 'D'; s[1] = 0; break;
    case M_CLRPAT: cath(s, sq.pat); break;
    default: break;
    }
}
static void draw_menu_row(uint32_t i, uint32_t row)
{
    char s[24];
    int on = i == m_sel;
    cv_begin(240, 15, on ? C_SELBG : C_BLACK);
    cv_text(6, 0, &FONT_S, M_NAME[i], on ? C_TXT : C_MUTE);
    if (on && m_armed == i + 1u) cat(s, "ENV: SURE?");
    else menu_value(s, i);
    cv_text(234 - text_w(&FONT_S, s), 0, &FONT_S, s, on ? C_ACC : C_MUTE);
    cv_blit(0, VIEW_Y + 2u + 15u * row);
}

/* ---- the song (SEQ twice): a title line, then the rows, 15 px each, scrolled to keep the cursor in view. A row: its
 * number, its pattern, its passes, the five tracks (a muted one dark and struck through); the row playing marked,
 * with its pass. */
#define SONG_ROWS_SHOWN 9u
static uint32_t song_cur, song_top;                 /* the song's cursor row; the first row shown */
static void draw_song_title(void)
{
    char s[24], *p;
    cv_begin(240, 15, C_BLACK);
    cv_text(6, 0, &FONT_S, SONG_MODE() ? "SONG MODE" : "PATTERN MODE", SONG_MODE() ? C_ACC : C_MUTE);
    p = catu(s, prj.song_n); p = cat(p, prj.song_n == 1u ? " ROW " : " ROWS "); cat(p, prj.song_loop ? "LOOP" : "STOP");
    cv_text(234 - text_w(&FONT_S, s), 0, &FONT_S, s, C_LABEL);
    cv_blit(0, VIEW_Y + 2u);
}
static void draw_song_row(uint32_t i, uint32_t row)   /* song row i (i == song_n: the line that says how to add) */
{
    char s[12], *p;
    uint32_t on = i == song_cur, t, playing = sq.playing && sq.song_on && sq.song_row == i;
    cv_begin(240, 15, on ? C_SELBG : C_BLACK);
    if (i < prj.song_n) {
        const uint8_t *r = prj.song[i];
        if (playing) cv_text(1, 0, &FONT_S, ">", C_WHITE);
        catn(s, i + 1u, 2);
        cv_text(10, 0, &FONT_S, s, on ? C_TXT : C_MUTE);
        p = cat(s, "PAT "); cath(p, r[0]);
        cv_text(36, 0, &FONT_S, s, on ? C_ACC : C_TXT);
        p = cat(s, "x"); catu(p, r[1]);
        cv_text(92, 0, &FONT_S, s, on ? C_ACC : C_TXT);
        if (playing) { p = catu(s, sq.song_pass == 0xFFu ? 1u : sq.song_pass + 1u); *p++ = '/'; catu(p, r[1]); cv_tiny(124, 4, s, C_LABEL); }
        for (t = 0; t < N_TRACKS; t++) {      /* D 2 3 4 5 */
            int32_t x = 160 + 15 * (int32_t)t, muted = (r[2] >> t) & 1u;
            s[0] = t ? (char)('1' + t) : 'D'; s[1] = 0;
            cv_text(x, 0, &FONT_S, s, muted ? C_MUTE : TRK_COL[t]);
            if (muted) cv_rect(x - 1, 7, 10, 1, C_RED);
        }
    } else if (i == prj.song_n)
        cv_text(10, 0, &FONT_S, prj.song_n ? "+ ENV ADDS A ROW" : "EMPTY: ENV ADDS A ROW", on ? C_TXT : C_MUTE);
    cv_blit(0, VIEW_Y + 17u + 15u * row);
}

/* ---- the status bar: TEMPO, PAT, the face, VOICES, STEP. The face follows the voice load and nods on the beat. */
static void cv_inset(int32_t x, int32_t y, int32_t w, int32_t h)
{
    cv_rect(x, y, w, h, C_BLACK);
    cv_rect(x, y, w, 1, C_BAR_DK); cv_rect(x, y, 1, h, C_BAR_DK);
    cv_rect(x, y + h - 1, w, 1, C_BAR_LT); cv_rect(x + w - 1, y, 1, h, C_BAR_LT);
}
static void draw_bar_frame(void)
{
    static const uint8_t RIVET[4][2] = { {2, 2}, {236, 2}, {2, 60}, {236, 60} };
    uint32_t i;
    cv_begin(240, 64, C_BAR);
    cv_rect(0, 0, 240, 1, C_BAR_LT); cv_rect(0, 0, 1, 64, C_BAR_LT);
    cv_rect(0, 63, 240, 1, C_BAR_DK); cv_rect(239, 0, 1, 64, C_BAR_DK);
    for (i = 0; i < 4u; i++) { cv_rect(RIVET[i][0], RIVET[i][1], 2, 2, C_BAR_DK); cv_pset(RIVET[i][0], RIVET[i][1], C_BAR_LT); }
    cv_inset(5, 5, 52, 28); cv_inset(61, 5, 26, 28); cv_inset(91, face_px ? 1 : 5, 52, face_px ? 62 : 54); cv_inset(147, 5, 50, 28); cv_inset(201, 5, 34, 28);
    cv_tiny(16, 37, "TEMPO", C_LABEL); cv_tiny(65, 37, "PAT", C_LABEL); cv_tiny(154, 37, "VOICES", C_LABEL); cv_tiny(206, 37, "STEP", C_LABEL);
    cv_blit(0, BAR_Y);
}
static void draw_bar_tempo(int32_t bpm) { cv_begin(50, 26, C_BLACK); cv_number(2, 2, bpm, 3, 10); cv_blit(6, BAR_Y + 6u); }
static void draw_bar_pat(uint32_t pat, uint32_t next)   /* the pattern; one queued shows small beside it */
{
    char s[2] = { hexc(next), 0 };            /* patterns 0..F */
    cv_begin(24, 26, C_BLACK);
    cv_number(next < SEQ_PATTERNS ? 1 : 5, 2, (int32_t)pat, 1, 16);
    if (next < SEQ_PATTERNS) cv_tiny(17, 17, s, C_ACC);
    cv_blit(62, BAR_Y + 6u);
}
/* Doom's face (the block's: face_px) at twice its size, 48 x 60 in a box the bar's full height: the 24 x 31 window
 * less its bottom row (only the most beaten frames reach it, with a row of chin) */
static void draw_bar_doomface(uint32_t frame, uint32_t nod)   /* nod: 2 px lower, on the beat */
{
    const uint8_t *px = face_px + frame * DOOMFACE_W * DOOMFACE_H;
    uint32_t x, y;
    cv_begin(50, 60, C_BLACK);
    for (y = 0; y < 30u; y++)
        for (x = 0; x < DOOMFACE_W; x++) {
            uint32_t c = px[y * DOOMFACE_W + x];
            if (c) cv_rect(1 + 2 * (int32_t)x, 2 * (int32_t)y + (nod ? 2 : 0), 2, 2, face_pal[c]);
        }
    cv_blit(92, BAR_Y + 2u);
}
/* the face's state, worst last: 0..3 the health from the voices (more held, more beaten, as the original face's moods
 * 0..3), 4 every voice held (a rampage), 5 a note cut for a new one (a hit: ouch), 6 an audio overload (death).
 * Playing, the state the face shows changes only on the beat: the worst of the beat just gone. Stopped, it follows
 * at once. */
enum { DF_ALL = 4, DF_HIT = 5, DF_DEAD = 6 };
/* which frame: the state, a new pattern the evil grin for a second (a new weapon), and playing, a glance for a beat
 * at the start of each bar, right and left on alternate bars (beat counts quarter notes from the start), as Doom's
 * idle face looks about */
static uint32_t doomface_frame(uint32_t state, uint32_t evil, uint32_t glance, uint32_t beat)
{
    if (state == DF_DEAD) return DOOMFACE_DEAD;
    if (state == DF_HIT) return DOOMFACE_OUCH(4u);
    if (state == DF_ALL) return DOOMFACE_KILL(4u);
    if (evil) return DOOMFACE_EVL(state);
    return DOOMFACE_ST(state, glance ? ((beat >> 2) & 1u ? 0u : 2u) : 1u);
}
static void draw_bar_face(uint32_t mood, uint32_t nod)   /* the bar's own face (the block has no Doom face) */
{
    cv_begin(50, 52, C_BLACK);
    cv_sprite(3, 4 + (nod ? 2 : 0), FACE_W, FACE_H, FACE_PX[mood], FACE_PAL);
    cv_blit(92, BAR_Y + 6u);
}
static void draw_bar_voices(uint32_t held, uint32_t ringing, uint32_t n)   /* bit v: voice v holds a note / still sounds;
                                                                           * n voices: a row of nine a chip */
{
    uint32_t i;
    cv_begin(48, 26, C_BLACK);
    for (i = 0; i < n; i++) {
        int32_t row = (int32_t)(i / OPLV_CHIP_VOICES), col = (int32_t)(i % OPLV_CHIP_VOICES);
        uint16_t c = (held >> i) & 1u ? C_RED : (ringing >> i) & 1u ? C_SEG_RING : C_SEG_OFF;
        if (n > 2u * OPLV_CHIP_VOICES) cv_rect(2 + 5 * col, 1 + 8 * row, 4, 7, c);
        else if (n > OPLV_CHIP_VOICES) cv_rect(2 + 5 * col, 3 + 11 * row, 4, 9, c);
        else cv_rect(2 + 5 * col, 3, 4, 20, c);
    }
    cv_blit(148, BAR_Y + 6u);
}
static void draw_bar_step(uint32_t step) { cv_begin(32, 26, C_BLACK); cv_number(1, 2, (int32_t)step, 2, 10); cv_blit(202, BAR_Y + 6u); }
/* the bar's bottom lines: the CPU load; then the track's length and the swing, or in EDIT the cursor step's gate
 * (quarter steps) and velocity (vel 0: the step is empty, "VEL -") */
static void draw_bar_info(uint32_t cpu, uint32_t len, uint32_t swing, uint32_t edit_on, uint32_t gate, uint32_t vel)
{
    char s[20], *p;
    cv_begin(82, 9, C_BAR);
    p = catn(cat(s, "CPU "), cpu > 999u ? 999u : cpu, 3); cat(p, "%");
    cv_tiny(2, 1, s, cpu > 85u ? C_RED : C_LABEL);
    cv_blit(5, BAR_Y + 49u);
    cv_begin(90, 9, C_BAR);
    if (edit_on) {
        p = cat(catu(cat(s, "GATE "), gate), " VEL ");
        if (vel) catu(p, vel); else cat(p, "-");
    } else {
        p = catn(cat(s, "LEN "), len, 2); catn(cat(p, " SW "), swing, 2);
    }
    cv_tiny(2, 1, s, edit_on ? C_ACC : C_LABEL);
    cv_blit(147, BAR_Y + 49u);
}

/* ---- the mixer (LFO tapped): a fader a track (x 48 t .. 48 t + 47, y 20..173): the track, its patch, its level as
 * a bar and a number, the voices it holds (a column of nine), M and S. The selected one stands out. */
static const uint8_t WHITE10[10] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16 };   /* F3 G3 A3 B3 C4: mutes; D4 E4 F4 G4 A4: solos */
static uint32_t track_voices(uint32_t t)      /* voices holding a note of track t (the ISR's, read for the screen) */
{
    uint32_t i, n = 0;
    for (i = 0; i < eng.limit; i++) n += eng.v[i].part == t;
    return n;
}
static void draw_mixer_strip(uint32_t t, uint32_t voices, uint32_t lamp)
{
    char s[12];
    int32_t h = (int32_t)(prj.level[t] * 86u / 127u), x;
    uint32_t i, muted = prj.mute[t], soloed = (sq.solo >> t) & 1u, silent = muted || (sq.solo && !soloed);
    uint16_t col = silent ? C_MUTE : TRK_COL[t];
    cv_begin(48, 154, t == sel ? C_SELBG : C_BLACK);
    s[0] = t ? (char)('1' + t) : 'D'; s[1] = 0;
    cv_text(20, 1, &FONT_S, s, col);
    {   char *e = t ? catmax(s, bank_name[prj.prog[t]], 7) : cat(s, "DRUMS");   /* centred: 6 px a character */
        cv_tiny(24 - 3 * (int32_t)(e - s), 20, s, t == sel ? C_TXT : C_MUTE);
    }
    cv_rect(13, 32, 18, 90, C_BAR_DK);                         /* the fader's slot */
    cv_rect(14, 33 + 86 - h, 16, h, col);
    cv_rect(11, 32 + 86 - h, 22, 3, t == sel ? C_WHITE : C_LABEL);   /* its cap */
    for (i = 0; i < eng.limit; i++) {                          /* the voices it holds, from the bottom: a column of
                                                               * nine a chip, side by side */
        int32_t cx = eng.limit > 2u * OPLV_CHIP_VOICES ? 34 + 5 * (int32_t)(i / OPLV_CHIP_VOICES) : i < OPLV_CHIP_VOICES ? 37 : 43;
        cv_rect(cx, 113 - 9 * (int32_t)(i % OPLV_CHIP_VOICES), 4, 7, i < voices ? C_RED : C_SEG_OFF);
    }
    cv_rect(34, 6, 6, 6, lamp ? col : C_CELL);                 /* a note just started */
    u2s(s, prj.level[t], 3);
    cv_tiny(15, 127, s, C_LABEL);
    x = 8;
    cv_rect(x, 139, 14, 11, muted ? C_RED : C_CELL);    cv_tiny(x + 4, 141, "M", muted ? C_BLACK : C_MUTE);
    x = 26;
    cv_rect(x, 139, 14, 11, soloed ? C_ACC : C_CELL);   cv_tiny(x + 4, 141, "S", soloed ? C_BLACK : C_MUTE);
    cv_blit(48u * t, VIEW_Y);
}

/* ---- the LEDs: the buttons say what is on, the keys show the cursor step's notes in EDIT, the mutes under LFO,
 * and in the mixer the mutes and solos */
static void leds(uint32_t lfo)
{
    static const uint8_t WHITE5[N_TRACKS] = { 0, 2, 4, 6, 7 };   /* F3 G3 A3 B3 C4 */
    static uint8_t shown[14 + 27];
    uint8_t want[14 + 27];
    uint32_t i;
    for (i = 0; i < sizeof want; i++) want[i] = 0;
    want[BTN_PLAY] = sq.cue == 1u ? sq.cue_left % SEQ_PPQN >= 3u * SEQ_PPQN / 4u :   /* counting in: a flash a beat */
                     sq.cue == 2u ? (fm1_ms >> 8) & 1u : sq.playing;                  /* waiting: a blink */ want[BTN_REC] = (uint8_t)rec_arm; want[BTN_EDIT] = (uint8_t)edit;
    want[BTN_SEQ] = view == V_GRID || view == V_SONG; want[BTN_FX] = view == V_SCOPE; want[BTN_GLO] = view == V_MENU;
    want[BTN_LFO] = view == V_MIXER;
    want[BTN_ARP] = prj.mute[sel];
    if (view == V_MIXER) { for (i = 0; i < N_TRACKS; i++) { want[14u + WHITE10[i]] = !prj.mute[i]; want[14u + WHITE10[5u + i]] = (sq.solo >> i) & 1u; } }
    else if (lfo) { for (i = 0; i < N_TRACKS; i++) want[14u + WHITE5[i]] = !prj.mute[i]; }   /* mute keys: lit plays, dark muted */
    else if (view == V_SONG) { if (song_cur < prj.song_n) for (i = 0; i < N_TRACKS; i++) want[14u + WHITE5[i]] = !((prj.song[song_cur][2] >> i) & 1u); }   /* lit: the track plays in the row */
    else if (edit) {
        const seq_step *st = &pat_now()->step[sel][cur];
        for (i = 0; i < 27u; i++) want[14u + i] = (uint8_t)seq_step_has(st, key_note(sel, i));
    }
    for (i = 0; i < sizeof want; i++)
        if (want[i] != shown[i]) { shown[i] = want[i]; fm1_led_key(i, want[i]); }
}

#ifdef DINGHY_HOST
/* tests/host.c's checks ("T is A B C V"): A 0: step C of track B in the pattern playing, gate << 16 | notes << 8 |
 * its first note. A 1: track B's C: 0 patch, 1 level, 2 mute, 3 octave + 8, 4 length, 5 position, 6 notes started.
 * A 2: C: 0 playing, 1 pattern, 2 tempo, 3 swing, 4 voices held, 5 REC, 6 view, 7 EDIT, 8 cursor, 9 MIDI block,
 * 10 external clock, 11 the slot, 12 the pattern queued (255 none), 13 notes cut, 14 selected track, 15 second
 * voices off, 16 key velocity, 17 the solo mask, 18 the voice count, 19 the cue (1 counting in, 2 waiting), 20 REC
 * armed, 21 COUNT IN, 22 the song playing (song mode in the player), 23 its row, 24 the row's pass, 25 the song's rows,
 * 26 LOOP, 27 SONG mode, 28 the song's cursor, 29 PO SYNC, 30 KEY TRANSPOSE + 12, 31 BOOST. A 3: slot B holds a project. A 5: song row B, pattern | passes << 8 |
 * mutes << 16. A 6 (built with SFX=): C 0 the sound voices playing (a bit each), 1 sounds started, 2 1 if sound B
 * plays. */
static uint32_t host_cell(uint32_t a, uint32_t b, uint32_t c)
{
    if (a == 0u && b < N_TRACKS && c < SEQ_STEPS) {
        const seq_step *st = &pat_now()->step[b][c];
        return (uint32_t)st->gate << 16 | seq_step_count(st) << 8 | st->note[0];
    }
    if (a == 1u && b < N_TRACKS) {
        const uint32_t v[7] = { prj.prog[b], prj.level[b], prj.mute[b], (uint32_t)(prj.oct[b] + 8), len_of(b), sq.pos[b], host_notes[b] };
        return c < 7u ? v[c] : 0u;
    }
    if (a == 2u) {
        const uint32_t v[32] = { sq.playing, sq.pat, seq_bpm(&prj), prj.swing, oplv_used(&eng), sq.rec, view, edit, cur, set.midi_block,
                                 set.clock_ext, set.slot, sq.next_pat, eng.stolen, sel, set.single, set.key_vel, sq.solo, eng.limit,
                                 sq.cue, rec_arm, COUNT_IN(), sq.song_on, sq.song_row, sq.song_pass, prj.song_n, prj.song_loop,
                                 SONG_MODE(), song_cur, SYNC_OUT(), (uint32_t)(set.key_tr + 12), set.boost };
        return c < 32u ? v[c] : 0u;
    }
    if (a == 3u && b < N_SLOTS) return (uint32_t)slot_used(b);
    if (a == 5u && b < SEQ_SONG_ROWS) return prj.song[b][0] | (uint32_t)prj.song[b][1] << 8 | (uint32_t)prj.song[b][2] << 16;
    if (a == 6u) {
        uint32_t v, on = 0;
        for (v = 0; v < SFX_VOICES; v++) on |= sfx[v].len && sfx[v].sound == b;
        return c == 0u ? sfx_mask : c == 1u ? sfx_age : c == 2u ? on : c == 3u && b < WAD_NSFX ? sfx_src[b].len : 0u;
    }
    if (a == 7u) return c == 0u ? wad_ok : c == 1u ? face_px != 0 : c == 2u ? sfx_any : c == 3u ? (uint32_t)DRUM_WINDOWS : 0u;
    if (a == 8u && b < GENMIDI_N) return c < 36u ? bank_instr[b][c] : c < 68u ? (uint8_t)bank_name[b][c - 36u] : 0u;
    return 0;
}
#endif
static const char *app_crash_note(uint32_t i) { (void)i; return 0; }
/* ---- project backup over USB (tools/fm1_projects.py), in the updater's framing: cmd d[2], the body from d + 6.
 * A slot's image is what flash holds: the 16-byte header (magic, length, CRC-32, version) and the project.
 *   0x60 INFO                       -> 1, slots, the project's size (u32), a bit a used slot, the flash chip's
 *                                      JEDEC ID (u24; 0 in the host simulator)
 *   0x61 READ slot off(u32) n(u16)  -> status, slot, off(u32), n bytes of the slot's image (n <= 256)
 *   0x62 WRITE slot off(u32) data   -> status: data into the staging buffer at off (a write starts at 0)
 *   0x63 COMMIT slot                -> status: the buffer, if it is a whole project (magic, length, CRC), into the
 *                                      slot. The sound stops for the write, as SAVE; the project playing stays
 *   0x64 CLEAR slot                 -> status: the slot erased (empty, or another firmware's data there, alike).
 *                                      The sound stops for the erase; the project playing stays
 * status 0 ok, 1 bad request, 2 slot empty, 3 not a project of this firmware, 4 the write failed. Integers are
 * little-endian. */
#define USB_INFO 0x60u
#define USB_READ 0x61u
#define USB_WRITE 0x62u
#define USB_COMMIT 0x63u
#define USB_CLEAR 0x64u
static void app_usb_cmd(const uint8_t *d, uint32_t n)
{
    static uint8_t r[8u + 256u];
    const uint8_t *b = d + 6;
    uint32_t len = n - 7u, cmd = d[2], slot = len ? b[0] : 0xFFu, off = len >= 5u ? rd32(b + 1) : 0u, i, k;
    if (cmd == USB_INFO) {
        r[0] = 1; r[1] = N_SLOTS; wr32(r + 2, sizeof prj); r[6] = 0;
        for (i = 0; i < N_SLOTS; i++) r[6] |= (uint8_t)(slot_used(i) << i);
#ifdef DINGHY_HOST
        k = 0;
#else
        k = flash_jedec;
#endif
        r[7] = (uint8_t)k; r[8] = (uint8_t)(k >> 8); r[9] = (uint8_t)(k >> 16);
        app_usb_reply(cmd, r, 10);
    } else if (cmd == USB_READ) {
        k = len >= 7u ? (uint32_t)b[5] | (uint32_t)b[6] << 8 : 0u;
        r[0] = slot >= N_SLOTS || len < 7u || k > 256u || off > SLOT_SIZE || k > SLOT_SIZE - off ? 1u
             : !slot_used(slot) ? 2u : 0u;
        r[1] = (uint8_t)slot; wr32(r + 2, off);
        if (r[0]) k = 0;
        for (i = 0; i < k; i++) r[6u + i] = slot_ptr(slot)[off + i];
        app_usb_reply(cmd, r, 6u + k);
    } else if (cmd == USB_WRITE) {
        k = len >= 5u ? len - 5u : 0u;
        r[0] = slot >= N_SLOTS || len < 5u || off > SLOT_SIZE || k > SLOT_SIZE - off ? 1u : 0u;
        if (!r[0]) {
            if (!off) usb_staged = 0;
            for (i = 0; i < k; i++) slot_buf[off + i] = b[5u + i];
            if (off + k > usb_staged) usb_staged = off + k;
        }
        app_usb_reply(cmd, r, 1);
    } else if (cmd == USB_COMMIT) {
        uint32_t plen = rd32(slot_buf + 4);
        r[0] = slot >= N_SLOTS ? 1u
             : rd32(slot_buf) != SLOT_MAGIC || plen != sizeof prj || usb_staged < SLOT_HDR + plen ||
               crc32(slot_buf + SLOT_HDR, plen) != rd32(slot_buf + 8) ? 3u : 0u;
        if (!r[0]) {
            chip_off();
            seq_stop(&sq);
            r[0] = slot_program(slot, slot_buf, SLOT_HDR + plen) ? 4u : 0u;
            chip_run = 1;
            if (!r[0]) { m_slot = slot; say("PROJECT RESTORED"); }
        }
        usb_staged = 0;
        app_usb_reply(cmd, r, 1);
    } else if (cmd == USB_CLEAR) {
        r[0] = slot >= N_SLOTS || len != 1u ? 1u : project_clear(slot) ? 4u : 0u;
        if (!r[0]) { m_slot = slot; say("SLOT CLEARED"); }
        app_usb_reply(cmd, r, 1);
    }
}

static void app_main(void)
{
    static uint8_t key_on[27], key_trk[27];   /* the note each held key started, and on which track */
    static uint32_t shown[48];                /* what the screen shows, a number per part of it (see below) */
    enum { S_HEAD, S_TRACK, S_LAMP = S_TRACK + N_TRACKS, S_STRIP = S_LAMP + N_TRACKS, S_GRID, S_GINFO = S_GRID + N_TRACKS,
           S_MENU, S_MIX = S_MENU + M_ROWS, S_TEMPO = S_MIX + N_TRACKS, S_PAT, S_FACE, S_VOICES, S_STEP, S_INFO, S_N };
    uint32_t lfo_used = 0, lfo_was = 0;      /* LFO: a key was pressed while it was held (then its release is no tap) */
    uint32_t t_ui = 0, t_batt = 0, t_scope = 0, t_cpu = 0, keys_prev = 0, redraw = 1, t, i, entered = 0;
    uint32_t set_dirty = 0, t_change = 0, cpu = 0, stolen_seen = 0, t_stolen = 0, beat_seen = 0, t_beat = 0, pat_want, beat_new;
    uint32_t pat_seen = 0xFFu, t_evil = 0;    /* the pattern last seen, and when it changed: the evil grin */
    uint32_t face_state = 0, face_peak = 0;   /* Doom's face: the state shown, and the worst since the last beat */
#ifdef DINGHY_HOST
    host_slots_read();
#endif
    data_apply();                             /* the WAD block: before the engine, which plays its bank */
    if (!wad_ok) { msg = "WAD DATA BAD: REINSTALL"; msg_until = fm1_ms + 0x7FFFFFFFu; }
    if (settings_load(&set, sizeof set)) settings_load(&set, SET_OLD_LEN);   /* an older build's: KEY TRANSPOSE 0 */
    if (set.ver < 2u) { set.ver = 2; set.midi_block = 0; }   /* 1: a block of four, the drums on 10; now 1-5 */
    if (set.midi_block > MIDI_FIRST_MAX) set.midi_block = 0;
    set.clock_ext &= 1u; set.single &= 1u;
    if (set.voices < 9u || set.voices > OPLV_VOICES || set.voices % 3u) set.voices = 9;
    if (set.slot > N_SLOTS) set.slot = 0;
    if (set.key_vel < 1u || set.key_vel > 127u) set.key_vel = 100;
    if (set.key_tr < -12 || set.key_tr > 12) set.key_tr = 0;
    if (set.boost > BOOST_MAX) set.boost = 0;
    boost_q8 = BOOST_Q8[set.boost];
    set.count_in &= 0xC3u;
#ifdef SHIPPED_PROJECTS
    {   uint32_t w = shipped_install();       /* with no project loaded, the first written is the one played; with a
                                               * song, in SONG mode */
        if (w && !set.slot) {
            for (i = 0; !(w >> i & 1u); i++) { }
            set.slot = (uint8_t)(i + 1u);
            if (((const seq_project *)(slot_ptr(i) + SLOT_HDR))->song_n) set.count_in |= 0x80u;
            set_dirty = 1; t_change = fm1_ms;
        }
    }
#endif
    seq_project_init(&prj);
    if (set.slot && slot_used(set.slot - 1u)) { project_read(set.slot - 1u); project_fix(); }
    else set.slot = 0;
    m_slot = set.slot ? set.slot - 1u : 0u;
    project_apply();
    pat_want = sq.pat;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    batt_poll();
    chip_run = 1;

    for (;;) {
        uint32_t b, rel, keys, down, up, k, lfo;
        int32_t spin, pre, alg, k1, k2, k3, k4;
        platform_poll();
        b = fm1_input_edges(&rel);
        keys = fm1_in.notes; down = keys & ~keys_prev; up = keys_prev & ~keys; keys_prev = keys;
        lfo = (fm1_in.buttons >> BTN_LFO) & 1u;
        spin = fm1_enc_take(ENC_SELECT); pre = fm1_enc_take(ENC_PRESETS); alg = fm1_enc_take(ENC_ALGORITHM);
        k1 = fm1_enc_take(ENC_KNOB1); k2 = fm1_enc_take(ENC_KNOB2); k3 = fm1_enc_take(ENC_KNOB3); k4 = fm1_enc_take(ENC_KNOB4);

        if (overload && !msg) say("OVERLOAD: PLAY RESUMES");
        if (msg && (int32_t)(msg_until - fm1_ms) <= 0 && !overload) msg = 0;

        /* ---- the views and the modes */
        if (b & (1u << BTN_SEQ)) { view = view == V_GRID ? V_SONG : view == V_SONG ? V_MAIN : V_GRID; redraw = 1; }   /* grid, song, back */
        if (b & (1u << BTN_FX)) { view = view == V_SCOPE ? V_MAIN : V_SCOPE; redraw = 1; }
        if (b & (1u << BTN_GLO)) { view = view == V_MENU ? V_MAIN : V_MENU; m_armed = 0; redraw = 1; }
        /* LFO: tapped, the mixer on / off; held while keys are pressed, those keys mute tracks (below). The press
         * and the release can come in the same pass (the simulator gives both at once) */
        if (b & (1u << BTN_LFO)) { lfo_used = 0; lfo_was = 1; }
        if (lfo_was && lfo && down) lfo_used = 1;
        if ((rel & (1u << BTN_LFO)) && lfo_was) {
            lfo_was = 0;
            if (!lfo_used) { view = view == V_MIXER ? V_MAIN : V_MIXER; redraw = 1; }
        }
        if (b & (1u << BTN_SAVE)) {
            if (view == V_MENU && m_sel == M_SAVE) {
                if (project_save(m_slot)) say("SAVE FAILED");
                else { set.slot = (uint8_t)(m_slot + 1u); set_dirty = 1; t_change = fm1_ms; say("PROJECT SAVED"); }
            } else { view = V_MENU; m_sel = M_SAVE; m_armed = 0; redraw = 1; }
        }
        dbopl2_scope_on = view == V_SCOPE;
        if (b & (1u << BTN_EDIT)) { edit ^= 1u; if (edit && cur >= len_of(sel)) cur = 0; entered = 0; }
        if (b & (1u << BTN_REC)) { rec_arm ^= 1u; ev_post(EV_REC, 0, rec_arm, 0); }

        /* ---- transport */
        if (b & (1u << BTN_PLAY)) {
            if (overload) {                   /* the ISR stopped itself: everything silent, then on again */
                chip_off(); seq_stop(&sq);
                for (t = 0; t < N_TRACKS; t++) oplv_all_off(&eng, t);
                overload = 0; msg = 0; chip_run = 1;
            } else if (sq.playing || sq.cue) ev_post(EV_STOP, 0, 0, 0);
            else {
                ev_post(EV_SONG, 0, SONG_MODE(), song_cur);   /* SONG mode: the song, from the song's cursor row */
                if (SONG_MODE() && !prj.song_n) say("SONG IS EMPTY");
                if (rec_arm) ev_post(EV_PLAY, 0, COUNT_IN(), len_of(sel));   /* a take: one pass of this track */
                else ev_post(EV_PLAY, 0, 0, 0);
            }
        }
        if (b & (1u << BTN_HOME)) { cur = 0; if (sq.playing) ev_post(EV_PLAY, 0, 0, 0); }
        if (sq.take_done) { sq.take_done = 0; rec_arm = 0; }   /* a take ended: REC off, the pattern plays on */
        if (slot_forgotten) { slot_forgotten = 0; set_dirty = 1; t_change = fm1_ms; redraw = 1; }

        /* ---- the tracks */
        if (b & (1u << BTN_ARP)) prj.mute[sel] ^= 1u;
        if (b & ((1u << BTN_OCT_UP) | (1u << BTN_OCT_DOWN))) {
            int32_t o = prj.oct[sel] + (int32_t)((b >> BTN_OCT_UP) & 1u) - (int32_t)((b >> BTN_OCT_DOWN) & 1u);
            prj.oct[sel] = (int8_t)clampi(o, sel ? -3 : 0, sel ? 3 : DRUM_WINDOWS - 1);
        }
        if (view == V_MENU) {
            if (spin) { m_sel = (uint32_t)wrap((int32_t)m_sel + spin, M_ITEMS); m_armed = 0; }
            if (k1) {
                m_armed = 0;
                switch (m_sel) {
                case M_BLOCK: set.midi_block = (uint8_t)clampi(set.midi_block + k1, 0, (int32_t)MIDI_FIRST_MAX); set_dirty = 1; break;
                case M_CLOCK: set.clock_ext = k1 > 0; set_dirty = 1; break;
                case M_SYNC: set.count_in = (uint8_t)((set.count_in & ~0x40u) | (k1 > 0 ? 0x40u : 0u)); set_dirty = 1; break;
                case M_COUNT: set.count_in = (uint8_t)((set.count_in & 0xC0u) | (uint32_t)clampi((int32_t)COUNT_IN() + k1, 0, 3)); set_dirty = 1; break;
                case M_SINGLE: set.single = k1 < 0; ev_post(EV_SINGLE, 0, set.single, 0); set_dirty = 1; break;
                case M_VOICES: {                  /* the engine again with the new count: sounding notes stop, the
                                                   * sequencer plays on */
                    uint32_t v = (uint32_t)clampi((int32_t)set.voices + 3 * k1, 9, (int32_t)OPLV_VOICES);
                    if (v != set.voices) { set.voices = (uint8_t)v; engine_apply(); set_dirty = 1; redraw = 1; }
                    break;
                }
                case M_VEL: set.key_vel = (uint8_t)clampi(set.key_vel + k1, 1, 127); set_dirty = 1; break;
                case M_TRANS: set.key_tr = (int8_t)clampi(set.key_tr + k1, -12, 12); set_dirty = 1; break;
                case M_BOOST: set.boost = (uint8_t)clampi(set.boost + k1, 0, (int32_t)BOOST_MAX); boost_q8 = BOOST_Q8[set.boost]; set_dirty = 1; break;
                case M_SAVE: case M_LOAD: case M_CLRSLOT: m_slot = (uint32_t)wrap((int32_t)m_slot + k1, N_SLOTS); break;
                case M_COPY: m_copy = (uint32_t)wrap((int32_t)m_copy + k1, SEQ_PATTERNS); break;
                default: break;
                }
                t_change = fm1_ms;
            }
            if (m_armed && (int32_t)(m_armed_until - fm1_ms) <= 0) m_armed = 0;
            if (b & (1u << BTN_ENV)) {
                int destroys = m_sel == M_LOAD || (m_sel == M_CLRSLOT && slot_used(m_slot)) || m_sel == M_COPY || m_sel >= M_CLRTRK || (m_sel == M_SAVE && slot_used(m_slot));
                if (m_sel < M_SAVE) { }
                else if (destroys && m_armed != m_sel + 1u) { m_armed = m_sel + 1u; m_armed_until = fm1_ms + 3000u; }
                else {
                    m_armed = 0;
                    switch (m_sel) {
                    case M_SAVE:
                        if (project_save(m_slot)) say("SAVE FAILED");
                        else { set.slot = (uint8_t)(m_slot + 1u); set_dirty = 1; t_change = fm1_ms; say("PROJECT SAVED"); }
                        break;
                    case M_LOAD:
                        if (project_load(m_slot)) say("THAT SLOT IS EMPTY");
                        else { set.slot = (uint8_t)(m_slot + 1u); set_dirty = 1; t_change = fm1_ms; pat_want = 0; cur = 0; say("PROJECT LOADED"); }
                        break;
                    case M_CLRSLOT:
                        if (!slot_used(m_slot)) say("THAT SLOT IS EMPTY");
                        else if (project_clear(m_slot)) say("CLEAR FAILED");
                        else say("SLOT CLEARED");
                        break;
                    case M_COPY: if (m_copy != sq.pat) { prj.pat[m_copy] = *pat_now(); say("PATTERN COPIED"); } break;
                    case M_CLRTRK: for (i = 0; i < SEQ_STEPS; i++) seq_step_clear(&pat_now()->step[sel][i]); say("TRACK CLEARED"); break;
                    case M_CLRPAT:
                        for (t = 0; t < N_TRACKS; t++) for (i = 0; i < SEQ_STEPS; i++) seq_step_clear(&pat_now()->step[t][i]);
                        say("PATTERN CLEARED");
                        break;
                    case M_NEW:
                        chip_off(); seq_project_init(&prj); project_apply(); chip_run = 1;
                        set.slot = 0; set_dirty = 1; t_change = fm1_ms; pat_want = 0; cur = 0; say("NEW PROJECT");
                        break;
                    default: break;
                    }
                }
            }
        } else {
            if (spin && view == V_SONG) { song_cur = (uint32_t)clampi((int32_t)song_cur + spin, 0, (int32_t)prj.song_n); spin = 0; }
            if (spin) { sel = (uint32_t)wrap((int32_t)sel + spin, N_TRACKS); if (cur >= len_of(sel)) cur = 0; entered = 0; }
            if (pre && sel) { prj.prog[sel] = (uint8_t)wrap(prj.prog[sel] + pre, 128); ev_post(EV_PROG, sel, prj.prog[sel], 0); }
            if (alg) { prj.level[sel] = (uint8_t)clampi(prj.level[sel] + 4 * alg, 0, 127); ev_post(EV_VOL, sel, prj.level[sel], 0); }
            if (view == V_MIXER) {            /* K1..K4: the levels of tracks 2..5 */
                const int32_t kk[4] = { k1, k2, k3, k4 };
                for (t = 0; t < 4u; t++)
                    if (kk[t]) { prj.level[t + 1u] = (uint8_t)clampi(prj.level[t + 1u] + 4 * kk[t], 0, 127); ev_post(EV_VOL, t + 1u, prj.level[t + 1u], 0); }
            } else if (view == V_SONG) {      /* K1 the row's pattern, K2 its passes, K3 SONG / PATTERN, K4 LOOP / STOP;
                                               * ENV adds a row after the cursor (a copy), SCL deletes it */
                uint8_t *r = song_cur < prj.song_n ? prj.song[song_cur] : 0;
                if (r && k1) r[0] = (uint8_t)clampi(r[0] + k1, 0, SEQ_PATTERNS - 1);
                if (r && k2) r[1] = (uint8_t)clampi(r[1] + k2, 1, 64);
                if (k3 && (k3 > 0) != SONG_MODE()) {
                    set.count_in ^= 0x80u; set_dirty = 1; t_change = fm1_ms;
                    ev_post(EV_SONG, 0, SONG_MODE(), song_cur < prj.song_n ? song_cur : 0u);
                }
                if (k4) prj.song_loop = k4 > 0;
                if ((b & (1u << BTN_ENV)) && prj.song_n < SEQ_SONG_ROWS) {
                    uint32_t at = song_cur < prj.song_n ? song_cur + 1u : prj.song_n, j;
                    for (j = prj.song_n; j > at; j--) { prj.song[j][0] = prj.song[j - 1u][0]; prj.song[j][1] = prj.song[j - 1u][1]; prj.song[j][2] = prj.song[j - 1u][2]; }
                    if (r) { prj.song[at][0] = r[0]; prj.song[at][1] = r[1]; prj.song[at][2] = r[2]; }
                    else { prj.song[at][0] = sq.pat; prj.song[at][1] = 1; prj.song[at][2] = 0; }
                    prj.song_n++; song_cur = at;
                }
                if ((b & (1u << BTN_SEL)) && r) {
                    uint32_t j;
                    for (j = song_cur; j + 1u < prj.song_n; j++) { prj.song[j][0] = prj.song[j + 1u][0]; prj.song[j][1] = prj.song[j + 1u][1]; prj.song[j][2] = prj.song[j + 1u][2]; }
                    prj.song_n--;
                }
            } else if (k3) { pat_now()->len[sel] = (uint8_t)clampi((int32_t)len_of(sel) + k3, 1, SEQ_STEPS); if (cur >= len_of(sel)) cur = len_of(sel) - 1u; }
            if (view == V_MIXER || view == V_SONG) { }
            else if (edit) {
                seq_step *st = &pat_now()->step[sel][cur];
                if (k1) { cur = (uint32_t)wrap((int32_t)cur + k1, (int32_t)len_of(sel)); entered = 0; }
                if (k2) { st->gate = (uint8_t)clampi((int32_t)step_gate(st) + k2, 1, 255); entry_gate = st->gate; }
                if (k4) for (i = 0; i < SEQ_NOTES; i++) if (st->note[i]) st->vel[i] = (uint8_t)clampi(st->vel[i] + 4 * k4, 1, 127);
                if (b & (1u << BTN_SEL)) seq_step_clear(st);
                if (b & (1u << BTN_ENV)) { cur = (cur + 1u) % len_of(sel); entered = 0; }
            } else {
                if (k1 && !set.clock_ext) seq_set_bpm(&prj, (uint32_t)clampi((int32_t)seq_bpm(&prj) + k1, 30, 300));
                if (k2) {                     /* (it leaves SONG mode) */
                    pat_want = (uint32_t)wrap((int32_t)pat_want + k2, SEQ_PATTERNS); ev_post(EV_PAT, 0, pat_want, 0);
                    if (SONG_MODE()) { set.count_in &= 0x7Fu; set_dirty = 1; t_change = fm1_ms; }
                }
                if (k4) prj.swing = (uint8_t)clampi(prj.swing + k4, 50, 75);
            }
        }

        /* ---- the keys: mutes under LFO; else notes on the selected track, and in EDIT (not while recording a
         * playing pattern) onto the cursor's step: a chord goes in together, the cursor moves on when all are up */
        for (k = 0; k < 27u; k++) {
            if ((up >> k) & 1u && key_on[k]) { ev_post(EV_OFF, key_trk[k], key_on[k], 0); key_on[k] = 0; }
            if (!((down >> k) & 1u)) continue;
            if (view == V_MIXER) {            /* the first five white keys mute, the next five solo */
                for (t = 0; t < 10u; t++)
                    if (WHITE10[t] == k) { if (t < N_TRACKS) prj.mute[t] ^= 1u; else sq.solo ^= (uint8_t)(1u << (t - N_TRACKS)); }
                continue;
            }
            if (lfo) {
                static const uint8_t WHITE5[N_TRACKS] = { 0, 2, 4, 6, 7 };
                for (t = 0; t < N_TRACKS; t++) if (WHITE5[t] == k) prj.mute[t] ^= 1u;
                continue;
            }
            if (view == V_SONG && song_cur < prj.song_n) {   /* F3 G3 A3 B3 C4: the row's mutes of D 2 3 4 5 */
                static const uint8_t WHITE5[N_TRACKS] = { 0, 2, 4, 6, 7 };
                for (t = 0; t < N_TRACKS; t++) if (WHITE5[t] == k) break;
                if (t < N_TRACKS) { prj.song[song_cur][2] ^= (uint8_t)(1u << t); ev_post(EV_SONGMUTE, 0, prj.song[song_cur][2], song_cur); continue; }
            }
            if ((i = key_note(sel, k)) != 0) {
                key_on[k] = (uint8_t)i; key_trk[k] = (uint8_t)sel;
                ev_post(EV_ON, sel, i, set.key_vel);
                if (!sel) last_drum = i;
                if (edit && view != V_MENU && view != V_SONG && !(rec_arm && (sq.playing || sq.cue))) {
                    seq_step *st = &pat_now()->step[sel][cur];
                    if (!seq_step_count(st) && !st->gate) st->gate = (uint8_t)entry_gate;   /* a fresh step: the gate set last */
                    if (seq_step_has(st, i)) seq_step_remove(st, i); else seq_step_add(st, i, set.key_vel);
                    entered = 1;
                }
            }
        }
        if (entered && !keys) { entered = 0; cur = (cur + 1u) % len_of(sel); }

        /* ---- the settings sector, two seconds after the last change and only while nothing plays: the erase
         * stops the interrupts for about 50 ms */
        if (set_dirty && !sq.playing && !sq.cue && fm1_ms - t_change >= 2000u) { set_dirty = 0; settings_save(&set, sizeof set); }
        if (fm1_ms - t_batt >= 1000u) { t_batt = fm1_ms; batt_poll(); }

        /* ---- the screen: each part has a number made of what it shows, and is drawn again when that changes */
        if (!redraw && fm1_ms - t_ui < 25u) continue;
        t_ui = fm1_ms;
        if (ui_poke) ui_poke = 0;
        if (redraw) {
            redraw = 0;
            lcd_fill(0, 18, 240, BAR_Y - 18u, C_BLACK);
            draw_bar_frame();
            for (i = 0; i < S_N; i++) shown[i] = ~0u;
        }
#define SHOW(slot, value, draw) do { uint32_t v_ = (value); if (shown[slot] != v_) { shown[slot] = v_; draw; } } while (0)
        SHOW(S_HEAD, (uint32_t)(uintptr_t)msg ^ set.slot << 1 ^ (uint32_t)set.clock_ext << 5 ^ rec_arm << 6 ^ edit << 7 ^ overload << 8 ^
             (uint32_t)sq.cue << 9 ^ (sq.cue_left + SEQ_PPQN - 1u) / SEQ_PPQN << 11 ^ SONG_MODE() << 15 ^
             (uint32_t)(sq.playing && sq.song_on) << 16 ^ (uint32_t)sq.song_row << 17 ^ (uint32_t)prj.song_n << 24, draw_header());
        if (pat_want != sq.pat && sq.next_pat == SEQ_NO_PATTERN) pat_want = sq.pat;   /* (the queued one has started) */
        if (view == V_MAIN) {
            uint32_t h = sel * 131u + sq.pat * 7u + len_of(sel) * 1009u + (edit ? cur + 1u : 0u) * 8191u + (sq.playing ? sq.pos[sel] + 1u : 0u) * 127u + prj.mute[sel];
            for (i = 0; i < SEQ_STEPS; i++) h = h * 33u + (seq_step_count(&pat_now()->step[sel][i]) != 0);
            for (t = 0; t < N_TRACKS; t++) {
                SHOW(S_TRACK + t, (t == sel) | (uint32_t)prj.mute[t] << 1 | (uint32_t)prj.prog[t] << 2 | (uint32_t)prj.level[t] << 9 |
                     (uint32_t)(prj.oct[t] + 8) << 16 | (t ? 0u : last_drum << 20), (draw_track(t), shown[S_LAMP + t] = ~0u));
                SHOW(S_LAMP + t, trk_hit[t] && fm1_ms - trk_hit[t] < 120u, draw_lamp(t, shown[S_LAMP + t]));
            }
            SHOW(S_STRIP, h, draw_strip());
        } else if (view == V_GRID) {
            uint32_t page = grid_page();
            const seq_step *st = &pat_now()->step[sel][cur];
            for (t = 0; t < N_TRACKS; t++) {
                uint32_t h = page * 3u + (t == sel) * 5u + sq.pat * 7u + len_of(t) * 1009u + (edit && t == sel ? cur + 1u : 0u) * 8191u +
                             (sq.playing ? sq.pos[t] + 1u : 0u) * 127u + prj.mute[t];
                for (i = 0; i < 16u; i++) h = h * 33u + seq_step_count(&pat_now()->step[t][(page * 16u + i) % SEQ_STEPS]);
                SHOW(S_GRID + t, h, draw_grid_row(t, page));
            }
            SHOW(S_GINFO, page | len_of(sel) << 2 | edit << 9 | cur << 10 | (uint32_t)st->gate << 16 | (uint32_t)st->vel[0] << 24 | (uint32_t)(seq_step_count(st) != 0) << 31,
                 draw_grid_info(page));
        } else if (view == V_SCOPE) {
            if (fm1_ms - t_scope >= 66u) { t_scope = fm1_ms; draw_scope(); }
        } else if (view == V_SONG) {
            uint32_t playing_row = sq.playing && sq.song_on ? sq.song_row + 1u : 0u;
            if (song_cur > prj.song_n) song_cur = prj.song_n;
            if (song_cur < song_top) song_top = song_cur;
            if (song_cur >= song_top + SONG_ROWS_SHOWN) song_top = song_cur + 1u - SONG_ROWS_SHOWN;
            SHOW(S_MENU, SONG_MODE() | (uint32_t)prj.song_loop << 1 | (uint32_t)prj.song_n << 2, draw_song_title());
            for (k = 0; k < SONG_ROWS_SHOWN; k++) {
                uint32_t ii = song_top + k, h = ii << 1 | (ii == song_cur) | (ii <= prj.song_n) << 8 | (ii == prj.song_n) << 9 | (prj.song_n != 0) << 10;
                if (ii < prj.song_n) h ^= (uint32_t)prj.song[ii][0] << 11 ^ (uint32_t)prj.song[ii][1] << 15 ^ (uint32_t)prj.song[ii][2] << 22 ^
                                         (playing_row == ii + 1u ? 1u << 27 ^ (uint32_t)sq.song_pass << 20 : 0u);
                SHOW(S_MENU + 1u + k, h, draw_song_row(ii, k));
            }
        } else if (view == V_MIXER) {
            for (t = 0; t < N_TRACKS; t++) {
                uint32_t vo = track_voices(t), lamp = trk_hit[t] && fm1_ms - trk_hit[t] < 120u;
                SHOW(S_MIX + t, (t == sel) | (uint32_t)prj.mute[t] << 1 | ((uint32_t)sq.solo << 2 & 0x7Cu) | (uint32_t)prj.level[t] << 7 |
                     (uint32_t)prj.prog[t] << 14 | vo << 21 | lamp << 26 | (uint32_t)(eng.limit / OPLV_CHIP_VOICES) << 27, draw_mixer_strip(t, vo, lamp));
            }
        } else {
            if (m_sel < m_top) m_top = m_sel;
            if (m_sel >= m_top + M_ROWS) m_top = m_sel + 1u - M_ROWS;
            for (k = 0; k < M_ROWS && m_top + k < M_ITEMS; k++) {
                char s[24];
                uint32_t j, ii = m_top + k, h = (ii == m_sel) | (m_armed == ii + 1u) << 1 | ii << 2;
                menu_value(s, ii);
                for (j = 0; s[j]; j++) h = h * 33u + (uint8_t)s[j];
                SHOW(S_MENU + k, h, draw_menu_row(ii, k));
            }
        }
        /* the bar */
        {   uint32_t held = 0, ring = 0, mood, nod, us = audio_us, bpm = seq_bpm(&prj), per = ext_per;
            if (fm1_ms - t_cpu >= 500u || !t_cpu) { t_cpu = fm1_ms | 1u; cpu = us * 100u / ISR_BUDGET_US; }
            SHOW(S_TEMPO, set.clock_ext ? (per ? 31818240u / per : 0xFFFFu) : bpm,
                 draw_bar_tempo(shown[S_TEMPO] == 0xFFFFu ? -1 : (int32_t)(shown[S_TEMPO] > 999u ? 999u : shown[S_TEMPO])));
            SHOW(S_PAT, sq.pat | (uint32_t)sq.next_pat << 8, draw_bar_pat(sq.pat, sq.next_pat));
            for (i = 0; i < eng.limit; i++) {
                const dbchan *c = &chip[i / OPLV_CHIP_VOICES].chan[i % OPLV_CHIP_VOICES];
                if (eng.v[i].part != OPLV_NONE) held |= 1u << i;
                else if (c->op[1].state != 0 || ((c->regC0 & 1u) && c->op[0].state != 0)) ring |= 1u << i;
            }
            SHOW(S_VOICES, held * 0x9E3779B1u ^ ring * 0x85EBCA6Bu ^ (uint32_t)eng.limit, draw_bar_voices(held, ring, eng.limit));
            if (eng.stolen != stolen_seen) { stolen_seen = eng.stolen; t_stolen = fm1_ms | 1u; }
            beat_new = sq.playing && sq.beat != beat_seen;
            if (beat_new) { beat_seen = sq.beat; t_beat = fm1_ms | 1u; }
            if (!sq.playing) beat_seen = ~0u;
            k = voices_used;
            mood = overload ? FACE_KO : (k >= eng.limit || (t_stolen && fm1_ms - t_stolen < 400u)) ? 4u :   /* by thirds of the voices */
                   3u * k >= 2u * eng.limit ? 3u : 3u * k >= eng.limit ? 2u : k >= 1u ? 1u : 0u;
            if (face_px) {
            if (sq.pat != pat_seen) { if (pat_seen != 0xFFu && sq.playing) t_evil = fm1_ms | 1u; pat_seen = sq.pat; }
            {   uint32_t now = overload ? (uint32_t)DF_DEAD : t_stolen && fm1_ms - t_stolen < 400u ? (uint32_t)DF_HIT :
                               k >= eng.limit ? (uint32_t)DF_ALL : mood, fr;
                if (!sq.playing || now == DF_DEAD) face_state = face_peak = now;
                else {
                    if (now > face_peak) face_peak = now;
                    if (beat_new) { face_state = face_peak; face_peak = now; }
                }
                nod = sq.playing && t_beat && fm1_ms - t_beat < 90u;
                fr = doomface_frame(face_state, t_evil && fm1_ms - t_evil < 1000u,
                                    sq.playing && t_beat && (beat_seen & 3u) == 0u && fm1_ms - t_beat < 60000u / bpm, beat_seen);
                SHOW(S_FACE, fr | nod << 8, draw_bar_doomface(fr, nod));
            }
            } else {
            nod = sq.playing && t_beat && fm1_ms - t_beat < 90u;
            SHOW(S_FACE, mood | nod << 4, draw_bar_face(mood, nod));
            }
            SHOW(S_STEP, edit ? cur + 1u : sq.playing ? sq.pos[sel] + 1u : 0u, draw_bar_step(shown[S_STEP]));
            {   const seq_step *st = &pat_now()->step[sel][cur];
                uint32_t gate = step_gate(st), vel = seq_step_count(st) ? st->vel[0] : 0u;
                if (edit) SHOW(S_INFO, cpu | 1u << 10 | gate << 11 | vel << 19 | 1u << 31, draw_bar_info(cpu, 0, 0, 1, gate, vel));
                else SHOW(S_INFO, cpu | len_of(sel) << 10 | (uint32_t)prj.swing << 17, draw_bar_info(cpu, len_of(sel), prj.swing, 0, 0, 0));
            }
        }
        leds(lfo);
    }
}
