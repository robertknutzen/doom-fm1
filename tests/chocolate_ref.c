/* SPDX-License-Identifier: GPL-2.0-or-later */
/* chocolate_ref: the reference for tests/opltrace.c. Chocolate Doom's own src/i_oplmusic.c and opl/opl.c, unmodified,
 * compiled into this file from a checkout (tools/get_chocolate.sh: .cache/chocolate-doom), fed the same phrase, the
 * register writes printed in opltrace's format. No sound, no SDL, no WAD: the GENMIDI lump comes from a file, the
 * "sound card" is a driver that prints what is written to its ports.
 *
 *   chocolate_ref GENMIDI.op2 PHRASE(.txt | .mid)
 *
 * Set up as the game does it: OPL_InitRegisters(0) (an OPL2: no -opl3 in DMXOPTION), the instrument table, the
 * voices, music volume 127, every channel at InitChannel's defaults; the "Doom 1.9" driver, Chocolate Doom's default.
 * MIDI events go to ProcessEvent, as its track callback hands them over. */
#include "phrase.h"

static uint64_t now_us;
static uint8_t ref_lump[11908 + 1];

/* ---- Chocolate Doom, as it is */
#include "opl.c"
#include "i_oplmusic.c"

/* ---- what the two files want from the rest of the game: only the lump is really used */
void *W_CacheLumpName(const char *name, int tag) { (void)name; (void)tag; return ref_lump; }
static void ref_die(const char *what) { fprintf(stderr, "chocolate_ref: %s called\n", what); exit(3); }
#define REF_STUB(ret, name, args) ret name args { ref_die(#name); exit(3); }
int snd_samplerate = 44100;
const char *DEH_String(const char *s) { return s; }
REF_STUB(void, W_ReleaseLumpName, (const char *name))
REF_STUB(int, M_snprintf, (char *buf, size_t buf_len, const char *s, ...))
REF_STUB(boolean, M_StringConcat, (char *dest, const char *src, size_t dest_size))
REF_STUB(void *, Z_Malloc, (int size, int tag, void *ptr))
REF_STUB(void, Z_Free, (void *ptr))
REF_STUB(char *, M_TempFile, (const char *s))
REF_STUB(boolean, M_WriteFile, (const char *name, const void *source, int length))
REF_STUB(midi_file_t *, MIDI_LoadFile, (char *filename))
REF_STUB(void, MIDI_FreeFile, (midi_file_t *file))
REF_STUB(unsigned int, MIDI_GetFileTimeDivision, (midi_file_t *file))
REF_STUB(unsigned int, MIDI_NumTracks, (midi_file_t *file))
REF_STUB(midi_track_iter_t *, MIDI_IterateTrack, (midi_file_t *file, unsigned int track_num))
REF_STUB(void, MIDI_FreeIterator, (midi_track_iter_t *iter))
REF_STUB(unsigned int, MIDI_GetDeltaTime, (midi_track_iter_t *iter))
REF_STUB(int, MIDI_GetNextEvent, (midi_track_iter_t *iter, midi_event_t **event))
REF_STUB(void, MIDI_RestartIterator, (midi_track_iter_t *iter))
REF_STUB(MEMFILE *, mem_fopen_read, (void *buf, size_t buflen))
REF_STUB(MEMFILE *, mem_fopen_write, (void))
REF_STUB(void, mem_get_buf, (MEMFILE *stream, void **buf, size_t *buflen))
REF_STUB(void, mem_fclose, (MEMFILE *stream))
REF_STUB(boolean, mus2mid, (MEMFILE *musinput, MEMFILE *midioutput))

/* ---- the sound card: a register number to the register port, then its value to the data port */
static unsigned ref_reg;
static int ref_init(unsigned int port_base) { (void)port_base; return 1; }
static void ref_shutdown(void) {}
static unsigned int ref_read(opl_port_t port) { (void)port; return 0; }
static void ref_write(opl_port_t port, unsigned int value)
{
    if (port == OPL_DATA_PORT) printf("%9llu %02X %02X\n", (unsigned long long)now_us, ref_reg, value & 0xFFu);
    else ref_reg = value;
}
static void ref_set_callback(uint64_t us, opl_callback_t callback, void *data) { (void)us; (void)callback; (void)data; }
static void ref_clear_callbacks(void) {}
static void ref_lock(void) {}
static void ref_unlock(void) {}
static void ref_set_paused(int paused) { (void)paused; }
static void ref_adjust_callbacks(float value) { (void)value; }
static opl_driver_t ref_driver = { "trace", ref_init, ref_shutdown, ref_read, ref_write, ref_set_callback,
                                   ref_clear_callbacks, ref_lock, ref_unlock, ref_set_paused, ref_adjust_callbacks };

int main(int argc, char **argv)
{
    uint32_t n, i;
    ph_ev *ev;
    FILE *f;
    if (argc != 3) { fprintf(stderr, "usage: chocolate_ref GENMIDI.op2 PHRASE(.txt | .mid)\n"); return 2; }
    if (!(f = fopen(argv[1], "rb"))) { perror(argv[1]); return 1; }
    if (fread(ref_lump, 1, sizeof ref_lump, f) != 11908 || memcmp(ref_lump, "#OPL_II#", 8)) {
        fprintf(stderr, "%s: not a GENMIDI lump\n", argv[1]); return 1; }
    fclose(f);
    ev = phrase_load(argv[2], &n);

    driver = &ref_driver;                       /* opl.c's, as OPL_Init leaves it */
    opl_opl3mode = 0;                           /* I_OPL_InitMusic without "-opl3" */
    num_opl_voices = OPL_NUM_VOICES;
    OPL_InitRegisters(opl_opl3mode);
    init_stage_reg_writes = 0;                  /* OPL_Init's last step */
    LoadInstrumentTable();
    InitVoices();
    music_initialized = true;
    I_OPL_SetMusicVolume(127);
    start_music_volume = current_music_volume;  /* RestartSong */
    for (i = 0; i < MIDI_CHANNELS_PER_TRACK; ++i)
        InitChannel(&channels[i]);

    for (i = 0; i < n; i++) {
        midi_event_t e;
        if (ev[i].st == 0xFFu) continue;
        memset(&e, 0, sizeof e);
        e.event_type = ev[i].st & 0xF0u;
        e.data.channel.channel = ev[i].st & 15u;
        e.data.channel.param1 = ev[i].d1;
        e.data.channel.param2 = ev[i].d2;
        now_us = ev[i].us;
        ProcessEvent(0, &e);
    }
    return 0;
}
