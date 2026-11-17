/* SPDX-License-Identifier: GPL-3.0-only */
/* DOOMed: the M-VAVE FM-1 as a groovebox whose one sound source is an OPL2 playing the instrument bank of Doom's
 * GENMIDI lump. A fork of OPLBOX (LXXero), which is built on Dinghy (zvenson) / Felucca (Leo Kuroshita, Hügelton
 * Instruments) / SLOOP (isod89), GPL-3.0. OPL core: DOSBox's dbopl (GPL-2+), as OPLBOX reduced it to one OPL2.
 *
 * This file is the app: the audio path (the chip at 49716 Hz, resampled to the FM-1's 44100), and the screens.
 * The platform (boot, USB, updater, rescue, keys, screen) is platform.c. */
#define APP_NAME "DOOMED"
#include "platform.c"
#ifdef DINGHY_HOST                            /* the fake FM-1 has no tick counter and no busy wait */
#define FM1_TICKS_PER_US 24u
static uint32_t fm1_ticks(void) { return 0; }
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static inline uint32_t irq_save(void) { return 0; }
static inline void irq_restore(uint32_t f) { (void)f; }
#endif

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
static dbopl2 chip;
#define NAT_CHUNK 128u                        /* native samples generated per block */
static int32_t nat[NAT_CHUNK];
static uint32_t nat_rd, nat_n;
static void chip_reset(void) { dbopl2_reset(&chip); nat_rd = nat_n = 0; rs_phase = 0; s_prev = s_cur = 0; }

static void refill(void)                      /* (ISR) the next block of native samples */
{
    uint32_t k = NAT_CHUNK, i;
    for (i = 0; i < k; i++) nat[i] = 0;
#ifdef DINGHY_HOST
    dbopl2_generate(&chip, k, nat);
#else
    FL_FAR(dbopl2_generate)(&chip, k, nat);   /* RAM code: beyond the call range of XIP, through a pointer */
#endif
    nat_rd = 0; nat_n = k;
}
static inline int32_t next_native(void)
{
    if (nat_rd == nat_n)
        refill();
    return nat[nat_rd++];
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t i, t0 = fm1_ticks();
    if (!chip_run)
        return;                               /* silence: main has the chip */
    for (i = 0; i < n; i++) {
        int32_t s;
        rs_phase += RS_STEP;
        while (rs_phase >= (1u << 16)) {
            rs_phase -= 1u << 16;
            s_prev = s_cur;
            s_cur = next_native();
        }
        s = s_prev + (((s_cur - s_prev) * (int32_t)rs_phase) >> 16);   /* unity: the OPL's full scale is the DAC's */
        if (s > 32767) s = 32767; else if (s < -32768) s = -32768;
        out[2u * i] += s;
        out[2u * i + 1u] += s;
    }
    audio_us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    /* over budget a quarter second in a row: the sound stops itself, so the main loop, USB and the
     * updater keep the device reachable (OPLBOX 0.1 on hardware: 100 %+ and the hub could not talk to it) */
    if (audio_us > ISR_BUDGET_US) {
        if (++over_n >= 43u) { chip_run = 0; overload = 1; over_n = 0; }
    } else
        over_n = 0;
}

/* ---- the screen */
#define C_ACC RGB(255, 170, 60)
#define C_MUTE RGB(110, 110, 110)
#define C_TXT RGB(220, 220, 220)
#define C_RED RGB(255, 60, 60)

static void u2s(char *s, uint32_t v, uint32_t digits)   /* decimal, fixed width, no printf on the chip */
{
    uint32_t i;
    for (i = digits; i-- > 0;) { s[i] = (char)('0' + v % 10u); v /= 10u; }
    s[digits] = 0;
}
static char *cat(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *catn(char *d, uint32_t v, uint32_t digits) { u2s(d, v, digits); return d + digits; }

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

#ifdef DINGHY_HOST
static uint32_t host_cell(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; return 0; }   /* tests/host.c's checks */
#endif
static const char *app_crash_note(uint32_t i) { (void)i; return 0; }
static void app_usb_cmd(const uint8_t *d, uint32_t n) { (void)d; (void)n; }   /* no SysEx commands of its own */

static void app_main(void)
{
    uint32_t t_status = 0, t_batt = 0;
    chip_reset();
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 80, 240, &FONT_L, APP_NAME, C_RED, 1);
    draw_text_box(0, 124, 240, &FONT_S, "V" APP_VER, C_MUTE, 1);
    batt_poll();
    chip_run = 1;
    for (;;) {
        uint32_t rel;
        platform_poll();
        {   uint8_t st, d1, d2;
            while (midi_get(&st, &d1, &d2)) { }   /* drain MIDI in: a full ring NAKs the USB endpoint, locking SysEx out */
        }
        (void)fm1_input_edges(&rel);
        if (fm1_ms - t_batt >= 1000u) { t_batt = fm1_ms; batt_poll(); }
        if (fm1_ms - t_status >= 250u) {
            char s[24], *p;
            uint32_t us = audio_us;
            t_status = fm1_ms;
            p = catn(cat(s, "CPU "), us * 100u / ISR_BUDGET_US, 3);
            cat(p, overload ? "% OVERLOAD" : "%");
            draw_text_box(0, 216, 240, &FONT_S, s, overload ? C_RED : C_MUTE, 1);
        }
    }
}
