/* SPDX-License-Identifier: GPL-3.0-only */
/* The voice allocator's own rules (firmware/src/oplvoice.c, where it leaves Chocolate Doom's), on a made-up bank:
 * program 0 one voice, program 1 double voice, program 2 fixed pitch; percussion key 36 one voice, key 40 double. */
#include <stdio.h>
#include <string.h>
#include "../firmware/src/oplvoice.h"

static uint8_t bank[175][36];
static uint8_t reg[256];
static uint32_t writes, keyoffs;
static void wr(void *ctx, uint16_t r, uint8_t v)
{
    (void)ctx;
    if (r >= 0xB0u && r <= 0xB8u && (reg[r] & 0x20u) && !(v & 0x20u)) keyoffs++;
    reg[r & 0xFFu] = v; writes++;
}
static int bad, n;
static void ok(int cond, const char *what) { n++; if (!cond) { bad++; printf("FAIL: oplvoice: %s\n", what); } }
static oplv o;
static uint32_t held(uint32_t part, uint32_t key)       /* voices holding that note */
{
    uint32_t i, k = 0;
    for (i = 0; i < 9u; i++) if (o.v[i].part == part && o.v[i].key == key) k++;
    return k;
}
static uint32_t keyed(void) { uint32_t i, k = 0; for (i = 0; i < 9u; i++) k += (reg[0xB0u + i] >> 5) & 1u; return k; }
static void fresh(void) { memset(reg, 0, sizeof reg); o.single = 0; oplv_init(&o, (const uint8_t (*)[36])bank, wr, 0); o.part[0].drum = 1; }

int main(void)
{
    uint32_t i;
    for (i = 0; i < 175u; i++) { bank[i][4 + 6] = (uint8_t)(i & 0x0Eu); bank[i][4 + 16 + 6] = 1; bank[i][4 + 5] = 20; }
    bank[1][0] = 4; bank[1][2] = 140;                    /* program 1: double voice, fine tuning */
    bank[2][0] = 1; bank[2][3] = 50;                     /* program 2: fixed pitch, note 50 */
    bank[128 + 40 - 35][0] = 4;                          /* percussion key 40: double voice */

    fresh();                                             /* free voices: longest free first */
    for (i = 0; i < 3u; i++) oplv_note_on(&o, 1, 60 + i, 100);
    ok(o.v[0].key == 60 && o.v[1].key == 61 && o.v[2].key == 62 && oplv_used(&o) == 3, "the first notes take voices 0, 1, 2");
    oplv_note_off(&o, 1, 60);
    oplv_note_off(&o, 1, 61);
    oplv_note_on(&o, 1, 70, 100);
    ok(o.v[3].key == 70 && o.v[0].part == OPLV_NONE, "a new note takes a never-used voice before a released one");
    for (i = 0; i < 5u; i++) oplv_note_on(&o, 1, 80 + i, 100);
    oplv_note_on(&o, 1, 90, 100);
    oplv_note_on(&o, 1, 91, 100);
    ok(o.v[0].key == 90 && o.v[1].key == 91 && o.stolen == 0 && oplv_used(&o) == 9, "then the voice released first, then the next: no note cut");

    oplv_note_on(&o, 1, 92, 100);                        /* no voice free: the oldest held note goes */
    ok(o.stolen == 1 && !held(1, 62) && o.v[2].key == 92 && oplv_used(&o) == 9 && keyed() == 9, "with nine held, the oldest held note (62) is cut");
    oplv_note_on(&o, 1, 93, 100);
    ok(o.stolen == 2 && !held(1, 70) && o.v[3].key == 93, "then the next oldest (70)");

    fresh();                                             /* double voice */
    o.part[1].prog = 1;
    oplv_note_on(&o, 1, 60, 100);
    ok(held(1, 60) == 2 && o.v[0].second == 0 && o.v[1].second == 1 && keyed() == 2, "a double-voice note takes two voices");
    ok(((o.v[1].freq & 0x3FFu) != (o.v[0].freq & 0x3FFu)), "its second voice is detuned by the fine tuning");
    oplv_note_off(&o, 1, 60);
    ok(oplv_used(&o) == 0 && keyed() == 0, "a note-off releases both");
    o.single = 1;
    oplv_note_on(&o, 1, 60, 100);
    ok(held(1, 60) == 1, "single mode: the first voice only");
    o.single = 0;

    fresh();                                             /* a second voice takes a voice, but not a drum's */
    o.part[1].prog = 1; o.part[2].prog = 0;
    for (i = 0; i < 8u; i++) oplv_note_on(&o, 2, 40 + i, 100);
    oplv_note_on(&o, 1, 60, 100);                        /* first voice: the last free one; second: cuts key 40 */
    ok(held(1, 60) == 2 && !held(2, 40) && o.stolen == 1 && o.dropped == 0, "the second voice cuts the oldest held note of a melodic part");
    fresh();
    o.part[1].prog = 1;
    for (i = 0; i < 4u; i++) oplv_note_on(&o, 0, 36, 100), oplv_note_on(&o, 0, 37 + i, 100);   /* 36 retriggers; 37..40: 40 is double */
    ok(oplv_used(&o) == 6 && held(0, 36) == 1 && held(0, 40) == 2, "percussion: a retriggered key holds one voice; key 40 two");
    for (i = 0; i < 3u; i++) oplv_note_on(&o, 0, 41 + i, 100);
    ok(oplv_used(&o) == 9, "nine percussion voices held");
    oplv_note_on(&o, 1, 60, 100);
    ok(held(1, 60) == 1 && o.dropped == 1 && o.stolen == 1 && !held(0, 37) && held(0, 36) == 1, "a melodic first voice cuts the oldest drum (37; 36 was hit again later); its second voice takes none from the drums and is left out");
    ok(oplv_used(&o) == 9 && held(0, 40) == 2 && held(0, 43) == 1, "the other drums play on");
    oplv_note_on(&o, 1, 62, 100);
    ok(held(1, 62) == 1 && held(1, 60) == 1 && o.dropped == 2, "nor does a second voice cut a note of its own part");

    fresh();                                             /* retrigger, fixed pitch, velocity 0, percussion range */
    oplv_note_on(&o, 1, 60, 100);
    keyoffs = 0;
    oplv_note_on(&o, 1, 60, 90);
    ok(held(1, 60) == 1 && keyoffs == 1 && o.v[1].key == 60 && o.v[0].part == OPLV_NONE, "the same key again: the held one is released, the new one on another voice");
    oplv_note_on(&o, 1, 60, 0);
    ok(oplv_used(&o) == 0, "velocity 0 is a note-off");
    o.part[1].prog = 2;
    oplv_note_on(&o, 1, 30, 100); oplv_note_on(&o, 1, 90, 100);
    ok(o.v[2].note == 50 && o.v[3].note == 50 && o.v[2].freq == o.v[3].freq && o.v[2].key == 30, "a fixed-pitch instrument plays its own note for any key");
    writes = 0;
    oplv_note_on(&o, 0, 34, 100); oplv_note_on(&o, 0, 82, 100);
    ok(writes == 0 && oplv_used(&o) == 2, "percussion keys outside 35..81 play nothing");
    oplv_note_on(&o, 0, 36, 100);
    ok(o.v[4].instr == 129 && o.v[4].note == 60, "percussion key 36 is instrument 129 at note 60");

    fresh();                                             /* volume, bend, all off, the instrument cache */
    oplv_note_on(&o, 3, 60, 127);
    ok((reg[0x43] & 0x3Fu) == 0x3Fu - ((127u * 2u * (114u + 1u)) >> 9), "velocity 127 at volume 100: the carrier's level");
    oplv_volume(&o, 3, 127);
    ok((reg[0x43] & 0x3Fu) == 0, "volume 127: the carrier at full level");
    oplv_volume(&o, 3, 0);
    ok((reg[0x43] & 0x3Fu) == 0x3Fu, "volume 0: silent");
    { uint32_t f0 = o.v[0].freq; oplv_bend(&o, 3, 32); ok(o.v[0].freq != f0 && (reg[0xB0] & 0x20u), "a bend moves the held note, still keyed"); }
    oplv_note_on(&o, 4, 64, 100);
    oplv_all_off(&o, 3);
    ok(oplv_used(&o) == 1 && held(4, 64) == 1, "all off releases that part's notes only");
    oplv_note_off(&o, 4, 64);
    writes = 0;
    oplv_note_on(&o, 4, 64, 100);                        /* voice 2: never loaded */
    i = writes; writes = 0;
    oplv_note_off(&o, 4, 64);
    for (; o.free_list[0] != 2u;) { oplv_note_on(&o, 5, 1, 1); oplv_note_off(&o, 5, 1); }   /* until voice 2 is next */
    writes = 0;
    oplv_note_on(&o, 4, 64, 100);
    ok(i >= 13u && writes <= 3u && o.v[2].key == 64, "a voice that still holds the instrument writes only volume and pitch");
    if (bad) return 1;
    printf("oplvoice: %d checks passed (voice order, cutting the oldest note, second voices and the drums, retrigger)\n", n);
    return 0;
}
