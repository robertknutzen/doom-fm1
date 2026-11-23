/* SPDX-License-Identifier: GPL-2.0-or-later */
/* oplvoice: notes on an OPL2 with the instruments of a GENMIDI lump, the way Doom's DMX sound library played
 * them. After Chocolate Doom's src/i_oplmusic.c (Copyright (C) 1993-1996 Id Software, Inc., Copyright (C)
 * 2005-2014 Simon Howard), its "Doom 1.9" driver on an OPL2: see oplvoice.c for what is the same and what is not. */
#ifndef OPLVOICE_H
#define OPLVOICE_H
#include <stdint.h>

#define OPLV_VOICES 27u                     /* at most: three OPL2s (Doom's OPL3 mode stopped at 18, two) */
#define OPLV_CHIP_VOICES 9u                  /* a chip's; voice v is channel v % 9 of chip v / 9, whose registers
                                              * the write function gets as 0x100 * chip + register */
#define OPLV_PARTS 16u                       /* parts: MIDI channels to a MIDI player, tracks to DOOMed */
#define OPLV_NONE 0xFFu
#define OPLV_INSTR_LEN 36u                   /* a GENMIDI instrument record */
#define OPLV_MELODIC 128u                    /* instruments 0..127: General MIDI programs; then 47 percussion, */
#define OPLV_PERC_LO 35u                     /* one for each of the keys 35.. */
#define OPLV_PERC_HI 81u                     /* ..81 */

typedef void (*oplv_write_fn)(void *ctx, uint16_t reg, uint8_t val);

typedef struct {
    uint8_t part;                            /* the part playing it; OPLV_NONE: free */
    uint8_t key;                             /* the key that started it: what a note-off names */
    uint8_t note;                            /* the note played: the key, or a fixed-pitch instrument's own */
    uint8_t second;                          /* 1: the second voice of a double-voice instrument */
    uint8_t note_vol, car_vol, mod_vol;      /* the note's velocity; the level registers as written */
    uint8_t loaded_second;
    uint16_t loaded;                         /* the instrument (and voice of it) whose registers the channel holds */
    uint16_t instr;                          /* the instrument playing */
    uint16_t freq;                           /* A0 | B0 << 8 as written, without the key-on bit */
} oplv_voice;

typedef struct {
    uint8_t prog;                            /* the melodic instrument, 0..127 */
    uint8_t volume;                          /* 0..127, as MIDI controller 7 */
    uint8_t drum;                            /* 1: keys 35..81 play the percussion instruments */
    int8_t bend;                             /* -64..63: the pitch wheel's upper 7 bits, 32 a semitone */
} oplv_part;

typedef struct {
    const uint8_t (*bank)[OPLV_INSTR_LEN];   /* 175 instruments, as in the lump */
    oplv_write_fn write;
    void *ctx;
    oplv_voice v[OPLV_VOICES];
    uint8_t free_list[OPLV_VOICES], alloc_list[OPLV_VOICES];   /* free: longest free first; alloc: oldest note first */
    uint8_t free_n, alloc_n;
    uint8_t single;                          /* 1: double-voice instruments play their first voice only */
    uint8_t limit;                           /* the voices in use, 9..OPLV_VOICES (0: 9); kept across oplv_init */
    oplv_part part[OPLV_PARTS];
    uint32_t stolen, dropped;                /* notes cut for a new one; second voices that found no voice */
} oplv;

void oplv_init(oplv *o, const uint8_t (*bank)[OPLV_INSTR_LEN], oplv_write_fn write, void *ctx);   /* and the chips' registers */
void oplv_note_on(oplv *o, uint32_t part, uint32_t key, uint32_t vel);   /* vel 0: a note-off */
void oplv_note_off(oplv *o, uint32_t part, uint32_t key);
void oplv_program(oplv *o, uint32_t part, uint32_t prog);                /* from the next note on */
void oplv_volume(oplv *o, uint32_t part, uint32_t vol);                  /* sounding notes follow */
void oplv_bend(oplv *o, uint32_t part, int32_t bend);                    /* -64..63; sounding notes follow */
void oplv_all_off(oplv *o, uint32_t part);                               /* every note of the part released */
static inline uint32_t oplv_used(const oplv *o) { return o->alloc_n; }   /* voices holding a note, 0..limit */
#endif
