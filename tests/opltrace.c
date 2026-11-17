/* SPDX-License-Identifier: GPL-3.0-only */
/* opltrace: a MIDI phrase through DOOMed's voice engine (firmware/src/oplvoice.c), the OPL2 register writes printed
 * one a line, to compare with what Doom's own driver writes for the same notes (tests/chocolate_ref.c runs Chocolate
 * Doom's i_oplmusic.c on the same phrase and prints the same format).
 *
 *   opltrace [-1] [-w OUT.wav] GENMIDI.op2 PHRASE(.txt | .mid)
 *
 *   -1          double-voice instruments play their first voice only
 *   -w OUT.wav  also render the phrase through the firmware's OPL core (16-bit mono, 49716 Hz)
 *
 * Output: "microseconds register value", register and value in hex; the chip's start-up writes are at time 0.
 * MIDI channel N is part N - 1; channel 10 plays the percussion instruments. The last line, "# ...", counts the
 * notes cut for a new one and the second voices left out. */
#include "phrase.h"
#include "../firmware/src/oplvoice.h"
#include "../firmware/src/dbopl2.h"

static uint64_t now_us;
static dbopl2 chip;
static int render;
static void wr(void *ctx, uint16_t reg, uint8_t val)
{
    (void)ctx;
    printf("%9llu %02X %02X\n", (unsigned long long)now_us, reg, val);
    if (render) dbopl2_write(&chip, reg, val);
}

int main(int argc, char **argv)
{
    static uint8_t lump[11908 + 1];
    static oplv o;
    const char *wav = 0;
    uint32_t n, i, single = 0;
    uint64_t done = 0;
    int16_t *pcm = 0;
    size_t pcm_n = 0;
    ph_ev *ev;
    FILE *f;
    int a = 1;
    for (; a < argc && argv[a][0] == '-'; a++) {
        if (!strcmp(argv[a], "-1")) single = 1;
        else if (!strcmp(argv[a], "-w") && a + 1 < argc) wav = argv[++a];
        else { a = argc; break; }
    }
    if (argc - a != 2) { fprintf(stderr, "usage: opltrace [-1] [-w OUT.wav] GENMIDI.op2 PHRASE(.txt | .mid)\n"); return 2; }
    if (!(f = fopen(argv[a], "rb"))) { perror(argv[a]); return 1; }
    if (fread(lump, 1, sizeof lump, f) != 11908 || memcmp(lump, "#OPL_II#", 8)) {
        fprintf(stderr, "%s: not a GENMIDI lump (tools/genmidi2c.py --lump takes one out of a WAD)\n", argv[a]); return 1; }
    fclose(f);
    ev = phrase_load(argv[a + 1], &n);
    render = wav != 0;
    dbopl2_reset(&chip);
    o.single = (uint8_t)single;
    oplv_init(&o, (const uint8_t (*)[36])(lump + 8), wr, 0);
    o.part[9].drum = 1;
    for (i = 0; i < n; i++) {
        uint32_t ch = ev[i].st & 15u;
        if (render && ev[i].us > done) {             /* the samples up to this event */
            size_t k = (size_t)((ev[i].us - done) * 49716u / 1000000u), j;
            int32_t blk[256];
            done += (uint64_t)k * 1000000u / 49716u;
            pcm = realloc(pcm, (pcm_n + k) * sizeof *pcm);
            while (k) {
                uint32_t m = k > 256u ? 256u : (uint32_t)k;
                memset(blk, 0, sizeof blk);
                dbopl2_generate(&chip, m, blk);
                for (j = 0; j < m; j++) pcm[pcm_n++] = (int16_t)(blk[j] > 32767 ? 32767 : blk[j] < -32768 ? -32768 : blk[j]);
                k -= m;
            }
        }
        now_us = ev[i].us;
        switch (ev[i].st & 0xF0u) {
        case 0x80: oplv_note_off(&o, ch, ev[i].d1); break;
        case 0x90: oplv_note_on(&o, ch, ev[i].d1, ev[i].d2); break;
        case 0xB0:
            if (ev[i].d1 == 7u) oplv_volume(&o, ch, ev[i].d2);
            else if (ev[i].d1 == 123u) oplv_all_off(&o, ch);
            break;
        case 0xC0: oplv_program(&o, ch, ev[i].d1); break;
        case 0xE0: oplv_bend(&o, ch, (int32_t)ev[i].d2 - 64); break;
        default: break;
        }
    }
    printf("# %u notes cut for a new one, %u second voices left out\n", o.stolen, o.dropped);
    if (wav) {
        uint32_t bytes = (uint32_t)pcm_n * 2u, v[] = {16, 0x00010001u, 49716, 49716 * 2u, 0x00100002u};
        if (!(f = fopen(wav, "wb"))) { perror(wav); return 1; }
        fwrite("RIFF", 1, 4, f); bytes += 36; fwrite(&bytes, 4, 1, f); bytes -= 36;
        fwrite("WAVEfmt ", 1, 8, f); fwrite(v, 4, 5, f);
        fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
        fwrite(pcm, 2, pcm_n, f);
        fclose(f);
    }
    return 0;
}
