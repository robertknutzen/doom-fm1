/* SPDX-License-Identifier: GPL-2.0-or-later */
/* oplvoice: notes on an OPL2 with the instruments of a GENMIDI lump.
 *
 * After Chocolate Doom's src/i_oplmusic.c (Copyright (C) 1993-1996 Id Software, Inc., Copyright (C) 2005-2014
 * Simon Howard; GPL-2.0-or-later), its "Doom 1.9" driver with no OPL3: the frequency table and the volume table
 * are its tables, and the registers a note writes are the ones it writes, in its order:
 *
 *   an instrument into a voice   carrier then modulator: 40 (level: the carrier at its quietest, the modulator's
 *                                own unless the two are added), 20, 60, 80, E0; then C0 (feedback | 0x30)
 *   the volume                   the carrier's 40 from the note's velocity and the part's volume through the
 *                                volume table; the modulator's too when the two operators are added
 *   the pitch                    A0, then B0 with the key-on bit; from the note, the instrument's base note
 *                                offset (not for fixed-pitch instruments), the part's bend, and for a second
 *                                voice the instrument's fine tuning
 *   key off                      B0 without the key-on bit
 *
 * A voice keeps the instrument it was last loaded with, so a note with the same instrument writes only volume
 * and pitch. Percussion parts play instrument 128 + key - 35 at note 60 (most are fixed pitch).
 *
 * Not Chocolate Doom's (DOOMed's own rules; tests/opltrace.c prints the registers either way):
 *   - a new note on a key the part already holds releases the held one first (a retriggered drum does not
 *     pile up voices);
 *   - with no voice free, the oldest held note is released, all its voices (DMX picks by MIDI channel and
 *     prefers second voices);
 *   - the second voice of a double-voice instrument may take a voice that way too, but never from a percussion
 *     part and never from its own part (a chord does not eat its own notes for their second voices): then it
 *     is left out (DMX never takes a voice for it);
 *   - a pitch bend does not reorder the voices.
 * Free voices are taken longest-free first, as DMX does: a released note rings out as long as possible.
 *   - more than nine voices (limit): a second OPL2 beside the first, its registers at 0x100 + register, where
 *     an OPL3 has its second bank (Doom's OPL3 mode had 18 voices too, on one chip); past 18 a third, at 0x200. */
#include "oplvoice.h"

#define FLAG_FIXED 1u
#define FLAG_2VOICE 4u
/* an instrument record: flags u16, fine tuning, fixed note, then two voices of 16 bytes: the modulator (tremolo,
 * attack, sustain, waveform, scale, level), feedback, the carrier (the same six), one unused, base note offset s16 */
enum { I_FLAGS = 0, I_FINE = 2, I_FIXED = 3, I_VOICE = 4, V_MOD = 0, V_FEEDBACK = 6, V_CAR = 7, V_OFFSET = 14, V_LEN = 16,
       O_TREMOLO = 0, O_ATTACK, O_SUSTAIN, O_WAVEFORM, O_SCALE, O_LEVEL };

static const uint8_t OP1[OPLV_CHIP_VOICES] = { 0x00, 0x01, 0x02, 0x08, 0x09, 0x0a, 0x10, 0x11, 0x12 };   /* modulators */
static const uint8_t OP2[OPLV_CHIP_VOICES] = { 0x03, 0x04, 0x05, 0x0b, 0x0c, 0x0d, 0x13, 0x14, 0x15 };   /* carriers */

/* F-numbers, 32 steps a semitone: the first 284 entries are the lowest notes, the rest one octave that higher
 * notes loop through with the block number. The last entry is, in the original, a read past the table's end. */
static const uint16_t frequency_curve[668] = {
    0x133, 0x133, 0x134, 0x134, 0x135, 0x136, 0x136, 0x137, 0x137, 0x138, 0x138, 0x139,
    0x139, 0x13a, 0x13b, 0x13b, 0x13c, 0x13c, 0x13d, 0x13d, 0x13e, 0x13f, 0x13f, 0x140,
    0x140, 0x141, 0x142, 0x142, 0x143, 0x143, 0x144, 0x144, 0x145, 0x146, 0x146, 0x147,
    0x147, 0x148, 0x149, 0x149, 0x14a, 0x14a, 0x14b, 0x14c, 0x14c, 0x14d, 0x14d, 0x14e,
    0x14f, 0x14f, 0x150, 0x150, 0x151, 0x152, 0x152, 0x153, 0x153, 0x154, 0x155, 0x155,
    0x156, 0x157, 0x157, 0x158, 0x158, 0x159, 0x15a, 0x15a, 0x15b, 0x15b, 0x15c, 0x15d,
    0x15d, 0x15e, 0x15f, 0x15f, 0x160, 0x161, 0x161, 0x162, 0x162, 0x163, 0x164, 0x164,
    0x165, 0x166, 0x166, 0x167, 0x168, 0x168, 0x169, 0x16a, 0x16a, 0x16b, 0x16c, 0x16c,
    0x16d, 0x16e, 0x16e, 0x16f, 0x170, 0x170, 0x171, 0x172, 0x172, 0x173, 0x174, 0x174,
    0x175, 0x176, 0x176, 0x177, 0x178, 0x178, 0x179, 0x17a, 0x17a, 0x17b, 0x17c, 0x17c,
    0x17d, 0x17e, 0x17e, 0x17f, 0x180, 0x181, 0x181, 0x182, 0x183, 0x183, 0x184, 0x185,
    0x185, 0x186, 0x187, 0x188, 0x188, 0x189, 0x18a, 0x18a, 0x18b, 0x18c, 0x18d, 0x18d,
    0x18e, 0x18f, 0x18f, 0x190, 0x191, 0x192, 0x192, 0x193, 0x194, 0x194, 0x195, 0x196,
    0x197, 0x197, 0x198, 0x199, 0x19a, 0x19a, 0x19b, 0x19c, 0x19d, 0x19d, 0x19e, 0x19f,
    0x1a0, 0x1a0, 0x1a1, 0x1a2, 0x1a3, 0x1a3, 0x1a4, 0x1a5, 0x1a6, 0x1a6, 0x1a7, 0x1a8,
    0x1a9, 0x1a9, 0x1aa, 0x1ab, 0x1ac, 0x1ad, 0x1ad, 0x1ae, 0x1af, 0x1b0, 0x1b0, 0x1b1,
    0x1b2, 0x1b3, 0x1b4, 0x1b4, 0x1b5, 0x1b6, 0x1b7, 0x1b8, 0x1b8, 0x1b9, 0x1ba, 0x1bb,
    0x1bc, 0x1bc, 0x1bd, 0x1be, 0x1bf, 0x1c0, 0x1c0, 0x1c1, 0x1c2, 0x1c3, 0x1c4, 0x1c4,
    0x1c5, 0x1c6, 0x1c7, 0x1c8, 0x1c9, 0x1c9, 0x1ca, 0x1cb, 0x1cc, 0x1cd, 0x1ce, 0x1ce,
    0x1cf, 0x1d0, 0x1d1, 0x1d2, 0x1d3, 0x1d3, 0x1d4, 0x1d5, 0x1d6, 0x1d7, 0x1d8, 0x1d8,
    0x1d9, 0x1da, 0x1db, 0x1dc, 0x1dd, 0x1de, 0x1de, 0x1df, 0x1e0, 0x1e1, 0x1e2, 0x1e3,
    0x1e4, 0x1e5, 0x1e5, 0x1e6, 0x1e7, 0x1e8, 0x1e9, 0x1ea, 0x1eb, 0x1ec, 0x1ed, 0x1ed,
    0x1ee, 0x1ef, 0x1f0, 0x1f1, 0x1f2, 0x1f3, 0x1f4, 0x1f5, 0x1f6, 0x1f6, 0x1f7, 0x1f8,
    0x1f9, 0x1fa, 0x1fb, 0x1fc, 0x1fd, 0x1fe, 0x1ff, 0x200, 0x201, 0x201, 0x202, 0x203,
    0x204, 0x205, 0x206, 0x207, 0x208, 0x209, 0x20a, 0x20b, 0x20c, 0x20d, 0x20e, 0x20f,
    0x210, 0x210, 0x211, 0x212, 0x213, 0x214, 0x215, 0x216, 0x217, 0x218, 0x219, 0x21a,
    0x21b, 0x21c, 0x21d, 0x21e, 0x21f, 0x220, 0x221, 0x222, 0x223, 0x224, 0x225, 0x226,
    0x227, 0x228, 0x229, 0x22a, 0x22b, 0x22c, 0x22d, 0x22e, 0x22f, 0x230, 0x231, 0x232,
    0x233, 0x234, 0x235, 0x236, 0x237, 0x238, 0x239, 0x23a, 0x23b, 0x23c, 0x23d, 0x23e,
    0x23f, 0x240, 0x241, 0x242, 0x244, 0x245, 0x246, 0x247, 0x248, 0x249, 0x24a, 0x24b,
    0x24c, 0x24d, 0x24e, 0x24f, 0x250, 0x251, 0x252, 0x253, 0x254, 0x256, 0x257, 0x258,
    0x259, 0x25a, 0x25b, 0x25c, 0x25d, 0x25e, 0x25f, 0x260, 0x262, 0x263, 0x264, 0x265,
    0x266, 0x267, 0x268, 0x269, 0x26a, 0x26c, 0x26d, 0x26e, 0x26f, 0x270, 0x271, 0x272,
    0x273, 0x275, 0x276, 0x277, 0x278, 0x279, 0x27a, 0x27b, 0x27d, 0x27e, 0x27f, 0x280,
    0x281, 0x282, 0x284, 0x285, 0x286, 0x287, 0x288, 0x289, 0x28b, 0x28c, 0x28d, 0x28e,
    0x28f, 0x290, 0x292, 0x293, 0x294, 0x295, 0x296, 0x298, 0x299, 0x29a, 0x29b, 0x29c,
    0x29e, 0x29f, 0x2a0, 0x2a1, 0x2a2, 0x2a4, 0x2a5, 0x2a6, 0x2a7, 0x2a9, 0x2aa, 0x2ab,
    0x2ac, 0x2ae, 0x2af, 0x2b0, 0x2b1, 0x2b2, 0x2b4, 0x2b5, 0x2b6, 0x2b7, 0x2b9, 0x2ba,
    0x2bb, 0x2bd, 0x2be, 0x2bf, 0x2c0, 0x2c2, 0x2c3, 0x2c4, 0x2c5, 0x2c7, 0x2c8, 0x2c9,
    0x2cb, 0x2cc, 0x2cd, 0x2ce, 0x2d0, 0x2d1, 0x2d2, 0x2d4, 0x2d5, 0x2d6, 0x2d8, 0x2d9,
    0x2da, 0x2dc, 0x2dd, 0x2de, 0x2e0, 0x2e1, 0x2e2, 0x2e4, 0x2e5, 0x2e6, 0x2e8, 0x2e9,
    0x2ea, 0x2ec, 0x2ed, 0x2ee, 0x2f0, 0x2f1, 0x2f2, 0x2f4, 0x2f5, 0x2f6, 0x2f8, 0x2f9,
    0x2fb, 0x2fc, 0x2fd, 0x2ff, 0x300, 0x302, 0x303, 0x304, 0x306, 0x307, 0x309, 0x30a,
    0x30b, 0x30d, 0x30e, 0x310, 0x311, 0x312, 0x314, 0x315, 0x317, 0x318, 0x31a, 0x31b,
    0x31c, 0x31e, 0x31f, 0x321, 0x322, 0x324, 0x325, 0x327, 0x328, 0x329, 0x32b, 0x32c,
    0x32e, 0x32f, 0x331, 0x332, 0x334, 0x335, 0x337, 0x338, 0x33a, 0x33b, 0x33d, 0x33e,
    0x340, 0x341, 0x343, 0x344, 0x346, 0x347, 0x349, 0x34a, 0x34c, 0x34d, 0x34f, 0x350,
    0x352, 0x353, 0x355, 0x357, 0x358, 0x35a, 0x35b, 0x35d, 0x35e, 0x360, 0x361, 0x363,
    0x365, 0x366, 0x368, 0x369, 0x36b, 0x36c, 0x36e, 0x370, 0x371, 0x373, 0x374, 0x376,
    0x378, 0x379, 0x37b, 0x37c, 0x37e, 0x380, 0x381, 0x383, 0x384, 0x386, 0x388, 0x389,
    0x38b, 0x38d, 0x38e, 0x390, 0x392, 0x393, 0x395, 0x397, 0x398, 0x39a, 0x39c, 0x39d,
    0x39f, 0x3a1, 0x3a2, 0x3a4, 0x3a6, 0x3a7, 0x3a9, 0x3ab, 0x3ac, 0x3ae, 0x3b0, 0x3b1,
    0x3b3, 0x3b5, 0x3b7, 0x3b8, 0x3ba, 0x3bc, 0x3bd, 0x3bf, 0x3c1, 0x3c3, 0x3c4, 0x3c6,
    0x3c8, 0x3ca, 0x3cb, 0x3cd, 0x3cf, 0x3d1, 0x3d2, 0x3d4, 0x3d6, 0x3d8, 0x3da, 0x3db,
    0x3dd, 0x3df, 0x3e1, 0x3e3, 0x3e4, 0x3e6, 0x3e8, 0x3ea, 0x3ec, 0x3ed, 0x3ef, 0x3f1,
    0x3f3, 0x3f5, 0x3f6, 0x3f8, 0x3fa, 0x3fc, 0x3fe, 0x36c,
};

/* MIDI volume (velocity, controller 7) to an OPL level */
static const uint8_t volume_mapping_table[128] = {
      0,   1,   3,   5,   6,   8,  10,  11,  13,  14,  16,  17,  19,  20,  22,  23,
     25,  26,  27,  29,  30,  32,  33,  34,  36,  37,  39,  41,  43,  45,  47,  49,
     50,  52,  54,  55,  57,  59,  60,  61,  63,  64,  66,  67,  68,  69,  71,  72,
     73,  74,  75,  76,  77,  79,  80,  81,  82,  83,  84,  84,  85,  86,  87,  88,
     89,  90,  91,  92,  92,  93,  94,  95,  96,  96,  97,  98,  99,  99, 100, 101,
    101, 102, 103, 103, 104, 105, 105, 106, 107, 107, 108, 109, 109, 110, 110, 111,
    112, 112, 113, 113, 114, 114, 115, 115, 116, 117, 117, 118, 118, 119, 119, 120,
    120, 121, 121, 122, 122, 123, 123, 123, 124, 124, 125, 125, 126, 126, 127, 127,
};

/* voice vi's register: its chip's bank (0x100 for the second, 0x200 the third), the operator or channel offset within it */
static uint16_t op_reg(uint32_t base, const uint8_t *ops, uint32_t vi)
{
    return (uint16_t)((vi / OPLV_CHIP_VOICES) << 8 | (base + ops[vi % OPLV_CHIP_VOICES]));
}
static uint16_t ch_reg(uint32_t base, uint32_t vi)
{
    return (uint16_t)((vi / OPLV_CHIP_VOICES) << 8 | (base + vi % OPLV_CHIP_VOICES));
}

static const uint8_t *instr_of(const oplv *o, uint32_t instr) { return o->bank[instr]; }
static const uint8_t *voice_of(const oplv *o, const oplv_voice *v) { return instr_of(o, v->instr) + I_VOICE + V_LEN * v->second; }

static void load_operator(oplv *o, uint32_t vi, const uint8_t *ops, const uint8_t *d, int max_level, uint8_t *volume)
{
    uint32_t level = d[O_SCALE] | (max_level ? 0x3fu : d[O_LEVEL]);
    *volume = (uint8_t)level;
    o->write(o->ctx, op_reg(0x40u, ops, vi), (uint8_t)level);
    o->write(o->ctx, op_reg(0x20u, ops, vi), d[O_TREMOLO]);
    o->write(o->ctx, op_reg(0x60u, ops, vi), d[O_ATTACK]);
    o->write(o->ctx, op_reg(0x80u, ops, vi), d[O_SUSTAIN]);
    o->write(o->ctx, op_reg(0xE0u, ops, vi), d[O_WAVEFORM]);
}

static void set_instrument(oplv *o, uint32_t vi, uint32_t instr, uint32_t second)
{
    oplv_voice *v = &o->v[vi];
    const uint8_t *d;
    v->instr = (uint16_t)instr; v->second = (uint8_t)second;
    if (v->loaded == instr && v->loaded_second == second)
        return;
    v->loaded = (uint16_t)instr; v->loaded_second = (uint8_t)second;
    d = voice_of(o, v);
    /* the carrier first, at its quietest until set_volume; the modulator too when the two are added */
    load_operator(o, vi, OP2, d + V_CAR, 1, &v->car_vol);
    load_operator(o, vi, OP1, d + V_MOD, (d[V_FEEDBACK] & 1u) != 0, &v->mod_vol);
    o->write(o->ctx, ch_reg(0xC0u, vi), (uint8_t)(d[V_FEEDBACK] | 0x30u));
}

static void set_volume(oplv *o, uint32_t vi, uint32_t volume)
{
    oplv_voice *v = &o->v[vi];
    const uint8_t *d = voice_of(o, v);
    uint32_t midi_volume, full_volume, car_volume, mod_volume;
    v->note_vol = (uint8_t)volume;
    midi_volume = 2u * (volume_mapping_table[o->part[v->part].volume] + 1u);
    full_volume = (volume_mapping_table[v->note_vol] * midi_volume) >> 9;
    car_volume = 0x3fu - full_volume;
    if (car_volume != (v->car_vol & 0x3fu)) {
        v->car_vol = (uint8_t)(car_volume | (v->car_vol & 0xc0u));
        o->write(o->ctx, op_reg(0x40u, OP2, vi), v->car_vol);
        if ((d[V_FEEDBACK] & 1u) != 0 && d[V_MOD + O_LEVEL] != 0x3fu) {
            mod_volume = d[V_MOD + O_LEVEL];
            if (mod_volume < car_volume)
                mod_volume = car_volume;
            mod_volume |= v->mod_vol & 0xc0u;
            if (mod_volume != v->mod_vol) {
                v->mod_vol = (uint8_t)mod_volume;
                o->write(o->ctx, op_reg(0x40u, OP1, vi), (uint8_t)(mod_volume | (d[V_MOD + O_SCALE] & 0xc0u)));
            }
        }
    }
}

static uint32_t frequency_for(const oplv *o, const oplv_voice *v)
{
    const uint8_t *in = instr_of(o, v->instr), *d = voice_of(o, v);
    int32_t note = v->note, freq_index;
    uint32_t sub_index, octave;
    if (!((in[I_FLAGS] | (uint32_t)in[I_FLAGS + 1] << 8) & FLAG_FIXED))
        note += (int16_t)(d[V_OFFSET] | (uint16_t)d[V_OFFSET + 1] << 8);
    while (note < 0) note += 12;
    while (note > 95) note -= 12;
    freq_index = 64 + 32 * note + o->part[v->part].bend;
    if (v->second)
        freq_index += (in[I_FINE] / 2) - 64;
    if (freq_index < 0)
        freq_index = 0;
    if (freq_index < 284)
        return frequency_curve[freq_index];
    sub_index = (uint32_t)(freq_index - 284) % (12u * 32u);
    octave = (uint32_t)(freq_index - 284) / (12u * 32u);
    if (octave >= 7u)
        octave = 7u;
    return frequency_curve[sub_index + 284u] | (octave << 10);
}

static void update_frequency(oplv *o, uint32_t vi)
{
    oplv_voice *v = &o->v[vi];
    uint32_t freq = frequency_for(o, v);
    if (v->freq != freq) {
        o->write(o->ctx, ch_reg(0xA0u, vi), (uint8_t)(freq & 0xffu));
        o->write(o->ctx, ch_reg(0xB0u, vi), (uint8_t)((freq >> 8) | 0x20u));
        v->freq = (uint16_t)freq;
    }
}

static void release_at(oplv *o, uint32_t index)          /* the voice at alloc_list[index]: key off, to the free list's end */
{
    uint32_t vi = o->alloc_list[index], i;
    oplv_voice *v = &o->v[vi];
    o->write(o->ctx, ch_reg(0xB0u, vi), (uint8_t)(v->freq >> 8));
    v->part = OPLV_NONE;
    v->note = 0;
    o->alloc_n--;
    for (i = index; i < o->alloc_n; i++)
        o->alloc_list[i] = o->alloc_list[i + 1u];
    o->free_list[o->free_n++] = (uint8_t)vi;
}

static uint32_t release_note(oplv *o, uint32_t part, uint32_t key)   /* every voice of that note; how many */
{
    uint32_t i, n = 0;
    for (i = 0; i < o->alloc_n; i++) {
        const oplv_voice *v = &o->v[o->alloc_list[i]];
        if (v->part == part && v->key == key) {
            release_at(o, i);
            i--;
            n++;
        }
    }
    return n;
}

/* no voice free: release the oldest held note. For a second voice, not a percussion part's and not one of its
 * own part; 0 when there is none to take */
static int steal(oplv *o, int for_second, uint32_t part)
{
    uint32_t i;
    for (i = 0; i < o->alloc_n; i++) {
        const oplv_voice *v = &o->v[o->alloc_list[i]];
        if (for_second && (o->part[v->part].drum || v->part == part))
            continue;
        release_note(o, v->part, v->key);
        o->stolen++;
        return 1;
    }
    return 0;
}

static void voice_on(oplv *o, uint32_t part, uint32_t instr, uint32_t second, uint32_t note, uint32_t key, uint32_t vel)
{
    const uint8_t *in = instr_of(o, instr);
    uint32_t vi = o->free_list[0], i;
    oplv_voice *v = &o->v[vi];
    o->free_n--;
    for (i = 0; i < o->free_n; i++)
        o->free_list[i] = o->free_list[i + 1u];
    o->alloc_list[o->alloc_n++] = (uint8_t)vi;
    v->part = (uint8_t)part;
    v->key = (uint8_t)key;
    v->note = (uint8_t)(((in[I_FLAGS] | (uint32_t)in[I_FLAGS + 1] << 8) & FLAG_FIXED) ? in[I_FIXED] : note);
    set_instrument(o, vi, instr, second);
    set_volume(o, vi, vel);
    v->freq = 0;
    update_frequency(o, vi);
}

void oplv_note_off(oplv *o, uint32_t part, uint32_t key)
{
    if (part < OPLV_PARTS)
        release_note(o, part, key & 0x7fu);
}

void oplv_note_on(oplv *o, uint32_t part, uint32_t key, uint32_t vel)
{
    uint32_t instr, note;
    const uint8_t *in;
    if (part >= OPLV_PARTS)
        return;
    key &= 0x7fu;
    if (vel > 127u) vel = 127u;
    if (!vel) {
        release_note(o, part, key);
        return;
    }
    if (o->part[part].drum) {
        if (key < OPLV_PERC_LO || key > OPLV_PERC_HI)
            return;
        instr = OPLV_MELODIC + key - OPLV_PERC_LO;
        note = 60;
    } else {
        instr = o->part[part].prog;
        note = key;
    }
    in = instr_of(o, instr);
    release_note(o, part, key);
    if (!o->free_n)
        steal(o, 0, part);
    voice_on(o, part, instr, 0, note, key, vel);
    if (((in[I_FLAGS] | (uint32_t)in[I_FLAGS + 1] << 8) & FLAG_2VOICE) && !o->single) {
        if (!o->free_n && !steal(o, 1, part)) {
            o->dropped++;
            return;
        }
        voice_on(o, part, instr, 1, note, key, vel);
    }
}

void oplv_program(oplv *o, uint32_t part, uint32_t prog)
{
    if (part < OPLV_PARTS)
        o->part[part].prog = (uint8_t)(prog & 0x7fu);
}

void oplv_volume(oplv *o, uint32_t part, uint32_t vol)
{
    uint32_t i;
    if (part >= OPLV_PARTS)
        return;
    o->part[part].volume = (uint8_t)(vol > 127u ? 127u : vol);
    for (i = 0; i < OPLV_VOICES; i++)
        if (o->v[i].part == part)
            set_volume(o, i, o->v[i].note_vol);
}

void oplv_bend(oplv *o, uint32_t part, int32_t bend)
{
    uint32_t i;
    if (part >= OPLV_PARTS)
        return;
    o->part[part].bend = (int8_t)(bend < -64 ? -64 : bend > 63 ? 63 : bend);
    for (i = 0; i < o->alloc_n; i++)
        if (o->v[o->alloc_list[i]].part == part)
            update_frequency(o, o->alloc_list[i]);
}

void oplv_all_off(oplv *o, uint32_t part)
{
    uint32_t i;
    for (i = 0; i < o->alloc_n; i++)
        if (o->v[o->alloc_list[i]].part == part) {
            release_at(o, i);
            i--;
        }
}

/* the chips' registers as DMX leaves them (Chocolate Doom's OPL_InitRegisters, no OPL3; the loops reach a few
 * registers that do not exist, as Doom's do), the second and third chips' only when the limit reaches them; then the voices
 * free and sixteen parts at program 0, volume 100 */
void oplv_init(oplv *o, const uint8_t (*bank)[OPLV_INSTR_LEN], oplv_write_fn write, void *ctx)
{
    uint32_t r, i, c, limit = o->limit;
    uint8_t single = o->single;
    if (limit < OPLV_CHIP_VOICES) limit = OPLV_CHIP_VOICES;
    if (limit > OPLV_VOICES) limit = OPLV_VOICES;
    for (i = 0; i < sizeof *o; i++)
        ((uint8_t *)o)[i] = 0;
    o->bank = bank; o->write = write; o->ctx = ctx; o->single = single; o->limit = (uint8_t)limit;
    for (c = 0; c * OPLV_CHIP_VOICES < limit; c++) {
        uint32_t b = c << 8;
        for (r = 0x40u; r <= 0x40u + 21u; r++) write(ctx, (uint16_t)(b | r), 0x3f);
        for (r = 0x60u; r <= 0xE0u + 21u; r++) write(ctx, (uint16_t)(b | r), 0x00);
        for (r = 1u; r < 0x40u; r++) write(ctx, (uint16_t)(b | r), 0x00);
        write(ctx, (uint16_t)(b | 0x04u), 0x60);  /* both timers reset */
        write(ctx, (uint16_t)(b | 0x04u), 0x80);
        write(ctx, (uint16_t)(b | 0x01u), 0x20);  /* the operators choose their waveforms */
        write(ctx, (uint16_t)(b | 0x08u), 0x40);  /* keyboard split */
    }
    for (i = 0; i < OPLV_VOICES; i++) {
        o->v[i].part = OPLV_NONE;
        o->v[i].loaded = 0xFFFFu;
    }
    for (i = 0; i < limit; i++)
        o->free_list[i] = (uint8_t)i;
    o->free_n = (uint8_t)limit;
    for (i = 0; i < OPLV_PARTS; i++)
        o->part[i].volume = 100;
}
