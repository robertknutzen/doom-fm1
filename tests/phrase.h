/* SPDX-License-Identifier: GPL-3.0-only */
/* A phrase for tests/opltrace.c and tests/chocolate_ref.c: MIDI channel messages at times, from a text file or a
 * Standard MIDI File (format 0 or 1; tempo changes followed; SysEx and other meta events skipped).
 *
 * The text form, a line each, times in milliseconds, channels 1..16 (10 is percussion), '#' starts a comment:
 *   MS on CH KEY VEL      MS off CH KEY       MS prog CH PROGRAM(0..127)
 *   MS vol CH VOLUME      MS bend CH MSB(0..127, 64 the middle)      MS alloff CH      MS end */
#ifndef PHRASE_H
#define PHRASE_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t us; uint32_t order; uint8_t st, d1, d2; } ph_ev;   /* st 0xFF: the end of the phrase */

static int ph_cmp(const void *a, const void *b)
{
    const ph_ev *x = a, *y = b;
    return x->us < y->us ? -1 : x->us > y->us ? 1 : x->order < y->order ? -1 : x->order > y->order;
}

static void ph_add(ph_ev **ev, uint32_t *n, uint64_t at, uint32_t st, uint32_t d1, uint32_t d2)
{
    *ev = realloc(*ev, (*n + 1u) * sizeof **ev);
    (*ev)[*n] = (ph_ev){ at, *n, (uint8_t)st, (uint8_t)d1, (uint8_t)d2 };
    ++*n;
}

static uint32_t ph_be(const uint8_t *p, uint32_t n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }

/* a Standard MIDI File: ticks first (us holds ticks, st 0xFE marks a tempo change with the tempo in order's place),
 * then the times through the tempo map */
static ph_ev *ph_smf(const uint8_t *d, size_t len, uint32_t *count, const char *path)
{
    typedef struct { uint64_t tick; uint32_t seq, tempo; uint8_t st, d1, d2; } raw_ev;
    raw_ev *raw = 0;
    ph_ev *ev = 0;
    uint32_t n = 0, ntrk, div, t, i, tempo = 500000;
    uint64_t last_tick = 0, us = 0, end = 0;
    size_t pos = 14;
    if (len < 14 || ph_be(d + 4, 4) < 6) { fprintf(stderr, "%s: not a MIDI file\n", path); exit(1); }
    ntrk = ph_be(d + 10, 2); div = ph_be(d + 12, 2);
    if (div & 0x8000u || !div) { fprintf(stderr, "%s: SMPTE time division is not supported\n", path); exit(1); }
    pos = 8 + ph_be(d + 4, 4);
    for (t = 0; t < ntrk && pos + 8 <= len; t++) {
        size_t e = pos + 8 + ph_be(d + pos + 4, 4), p = pos + 8;
        uint64_t tick = 0;
        uint32_t run = 0;
        if (memcmp(d + pos, "MTrk", 4) || e > len) { fprintf(stderr, "%s: bad track %u\n", path, t); exit(1); }
        while (p < e) {
            uint32_t dt = 0, st, a = 0, b = 0, c;
            do { c = d[p++]; dt = dt << 7 | (c & 0x7Fu); } while ((c & 0x80u) && p < e);
            tick += dt;
            st = d[p];
            if (st & 0x80u) p++; else st = run;
            if (st == 0xFFu) {                         /* meta: type, length, data */
                uint32_t type = d[p++], ml = 0;
                do { c = d[p++]; ml = ml << 7 | (c & 0x7Fu); } while ((c & 0x80u) && p < e);
                if (type == 0x51u && ml == 3u) {
                    raw = realloc(raw, (n + 1u) * sizeof *raw);
                    raw[n] = (raw_ev){ tick, n, ph_be(d + p, 3), 0xFE, 0, 0 }; n++;
                }
                p += ml;
                continue;
            }
            if (st == 0xF0u || st == 0xF7u) {          /* SysEx: length, data */
                uint32_t ml = 0;
                do { c = d[p++]; ml = ml << 7 | (c & 0x7Fu); } while ((c & 0x80u) && p < e);
                p += ml;
                continue;
            }
            if (st < 0x80u) { fprintf(stderr, "%s: data byte without a status in track %u\n", path, t); exit(1); }
            run = st;
            a = d[p++];
            if ((st & 0xE0u) != 0xC0u) b = d[p++];
            raw = realloc(raw, (n + 1u) * sizeof *raw);
            raw[n] = (raw_ev){ tick, n, 0, (uint8_t)st, (uint8_t)a, (uint8_t)b }; n++;
        }
        if (tick > end) end = tick;
        pos = e;
    }
    for (i = 1; i < n; i++) {                           /* by tick, the file's order within a tick (insertion: stable) */
        raw_ev x = raw[i];
        uint32_t k = i;
        while (k && raw[k - 1u].tick > x.tick) { raw[k] = raw[k - 1u]; k--; }
        raw[k] = x;
    }
    *count = 0;
    for (i = 0; i < n; i++) {
        us += (raw[i].tick - last_tick) * tempo / div;
        last_tick = raw[i].tick;
        if (raw[i].st == 0xFEu) tempo = raw[i].tempo;
        else ph_add(&ev, count, us, raw[i].st, raw[i].d1, raw[i].d2);
    }
    ph_add(&ev, count, us + (end - last_tick) * tempo / div + 1000000u, 0xFF, 0, 0);   /* a second for the releases */
    free(raw);
    return ev;
}

static ph_ev *phrase_load(const char *path, uint32_t *count)
{
    FILE *f = fopen(path, "rb");
    static uint8_t buf[1u << 20];
    size_t len;
    ph_ev *ev = 0;
    char *line, *save = 0;
    uint32_t lineno = 0;
    int ended = 0;
    if (!f) { perror(path); exit(1); }
    len = fread(buf, 1, sizeof buf - 1u, f);
    fclose(f);
    buf[len] = 0;
    if (len >= 4 && !memcmp(buf, "MThd", 4))
        return ph_smf(buf, len, count, path);
    *count = 0;
    for (line = strtok_r((char *)buf, "\n", &save); line; line = strtok_r(0, "\n", &save)) {
        char what[16];
        unsigned ms, ch = 1, a = 0, b = 0;
        int got;
        lineno++;
        if (strchr(line, '#')) *strchr(line, '#') = 0;
        got = sscanf(line, "%u %15s %u %u %u", &ms, what, &ch, &a, &b);
        if (got < 2) continue;
        if (!strcmp(what, "end")) { ph_add(&ev, count, (uint64_t)ms * 1000u, 0xFF, 0, 0); ended = 1; continue; }
        if (got < 3 || ch < 1 || ch > 16 || a > 127 || b > 127) { fprintf(stderr, "%s:%u: bad line\n", path, lineno); exit(1); }
        ch--;
        if (!strcmp(what, "on") && got == 5) ph_add(&ev, count, (uint64_t)ms * 1000u, 0x90u | ch, a, b);
        else if (!strcmp(what, "off") && got >= 4) ph_add(&ev, count, (uint64_t)ms * 1000u, 0x80u | ch, a, 0);
        else if (!strcmp(what, "prog") && got == 4) ph_add(&ev, count, (uint64_t)ms * 1000u, 0xC0u | ch, a, 0);
        else if (!strcmp(what, "vol") && got == 4) ph_add(&ev, count, (uint64_t)ms * 1000u, 0xB0u | ch, 7, a);
        else if (!strcmp(what, "bend") && got == 4) ph_add(&ev, count, (uint64_t)ms * 1000u, 0xE0u | ch, 0, a);
        else if (!strcmp(what, "alloff") && got == 3) ph_add(&ev, count, (uint64_t)ms * 1000u, 0xB0u | ch, 123, 0);
        else { fprintf(stderr, "%s:%u: unknown event '%s'\n", path, lineno, what); exit(1); }
    }
    qsort(ev, *count, sizeof *ev, ph_cmp);
    if (!ended && *count) ph_add(&ev, count, ev[*count - 1u].us + 1000000u, 0xFF, 0, 0);
    return ev;
}
#endif
