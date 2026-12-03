/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Dzwiek Dooma na IC-705: efekty z pliku gry (lumpy DS*, 8 bitow, zwykle 11025 Hz)
 * miksowane do 48 kHz stereo i wysylane do ukladu dzwiekowego SSIF0 przez DMA kanal 4.
 * OWNER_REPORTED 2026-11-30 (film 17183, test dzwieku 2): tony slychac w glosniku,
 * uklad pobiera ok. 48 kHz (pomiar 48768 Hz przy zalozonym zegarze 400 MHz).
 * Muzyka: emulowany uklad OPL3 (patrz nizej). */
#include "doomtype.h"
#include "i_sound.h"
#include "w_wad.h"
#include "z_zone.h"
#include "plat.h"
#include <string.h>
#include <stdio.h>

int use_libsamplerate = 0;              /* zmienne konfiguracji wymagane przy FEATURE_SOUND */
float libsamplerate_scale = 0.65f;

#define NCH 8
void ic_music_mix(int *out_l, int *out_r, int n);
#define FS 48000u
typedef struct {
    const uint8_t *data;                /* probki 8-bit bez znaku */
    uint32_t len, pos, step;            /* pos, step: 16.16 */
    int vl, vr;                         /* 0..255 */
    int active;
    int lump;                           /* trzymany lump (PU_STATIC) albo -1 */
} chan_t;
static chan_t ch[NCH];
static int inited = 0;

/* ---- miksowanie: n ramek stereo do bufora slow 32-bitowych (probka w gornych 16 bitach) */
void ic_sound_mix(uint32_t *dst, int n)
{
    static int acc_l[2048], acc_r[2048];
    if (n > 2048) n = 2048;
    memset(acc_l, 0, sizeof(int) * (size_t)n); memset(acc_r, 0, sizeof(int) * (size_t)n);
    ic_music_mix(acc_l, acc_r, n);                      /* muzyka (OPL, 16 bit) */
    for (int i = 0; i < n; i++) {
        int l = acc_l[i], r = acc_r[i];
        for (int c = 0; c < NCH; c++) {
            chan_t *k = &ch[c];
            if (!k->active) continue;
            uint32_t ip = k->pos >> 16;
            if (ip >= k->len) { k->active = 0; continue; }
            int s = ((int)k->data[ip] - 128) << 8;
            l += (s * k->vl >> 8) * 3 / 4; r += (s * k->vr >> 8) * 3 / 4;
            k->pos += k->step;
        }
        if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
        if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
        dst[2 * i] = (uint32_t)(uint16_t)l << 16;
        dst[2 * i + 1] = (uint32_t)(uint16_t)r << 16;
    }
}

static void set_vol(chan_t *k, int vol, int sep)
{
    /* vol 0..127, sep 0..254 (128 = srodek), jak w chocolate-doom */
    if (vol < 0) vol = 0; if (vol > 127) vol = 127;
    if (sep < 0) sep = 0; if (sep > 254) sep = 254;
    k->vl = (vol * (254 - sep)) / 127;
    k->vr = (vol * sep) / 127;
}

static boolean S_Init(boolean use_sfx_prefix) { (void)use_sfx_prefix; memset(ch, 0, sizeof ch); for (int i = 0; i < NCH; i++) ch[i].lump = -1; inited = 1; return true; }
static void S_Shutdown(void) { inited = 0; }
static int S_GetSfxLumpNum(sfxinfo_t *s)
{
    char n[16];
    snprintf(n, sizeof n, "ds%s", s->name);
    return W_CheckNumForName(n);
}
/* Lump dzwieku jest trzymany (PU_STATIC) tylko gdy gra; potem wraca do PU_CACHE, zeby
 * strefa mogla go usunac.  Wczesniej zostawal PU_STATIC na zawsze: pamiec gry malala
 * i dzielila sie na kawalki (duze mapy Freedoom konczyly sie "Z_Malloc: failed"). */
static void release_lump(int c)
{
    int l = ch[c].lump;
    if (l < 0) return;
    ch[c].lump = -1;
    for (int i = 0; i < NCH; i++) if (i != c && ch[i].lump == l) return;   /* inny kanal jeszcze gra */
    W_ReleaseLumpNum(l);
}
static void S_Update(void)
{
    void ic_sound_pump(void);
    ic_sound_pump();
    for (int c = 0; c < NCH; c++) if (!ch[c].active && ch[c].lump >= 0) release_lump(c);
}
static void S_UpdateParams(int c, int vol, int sep) { if (c >= 0 && c < NCH) set_vol(&ch[c], vol, sep); }
static int S_Start(sfxinfo_t *s, int c, int vol, int sep)
{
    if (c < 0 || c >= NCH) return -1;
    int lump = s->lumpnum;
    if (lump < 0) lump = S_GetSfxLumpNum(s);
    if (lump < 0) return -1;
    ch[c].active = 0;
    release_lump(c);
    const uint8_t *d = W_CacheLumpNum(lump, PU_STATIC);
    int ln = W_LumpLength(lump);
    /* naglowek DMX: 03 00, czestotliwosc (16 bit), dlugosc (32 bit), 16 bajtow wypelnienia */
    if (ln < 8 || d[0] != 3 || d[1] != 0) { W_ReleaseLumpNum(lump); return -1; }
    ch[c].lump = lump;
    uint32_t rate = d[2] | d[3] << 8, n = d[4] | d[5] << 8 | (uint32_t)d[6] << 16 | (uint32_t)d[7] << 24;
    if (n > (uint32_t)ln - 8) n = (uint32_t)ln - 8;
    const uint8_t *pcm = d + 8;
    if (n > 32) { pcm += 16; n -= 32; }           /* pomin wypelnienie z obu stron */
    chan_t *k = &ch[c];
    k->active = 0;
    k->data = pcm; k->len = n; k->pos = 0;
    k->step = (uint32_t)(((uint64_t)(rate ? rate : 11025) << 16) / FS);
    set_vol(k, vol, sep);
    k->active = 1;
    return c;
}
static void S_Stop(int c) { if (c >= 0 && c < NCH) ch[c].active = 0; }
static boolean S_IsPlaying(int c) { return c >= 0 && c < NCH && ch[c].active; }
static void S_Cache(sfxinfo_t *s, int n) { (void)s; (void)n; }

static snddevice_t devs[] = { SNDDEVICE_SB, SNDDEVICE_PAS, SNDDEVICE_GUS, SNDDEVICE_WAVEBLASTER,
                              SNDDEVICE_SOUNDCANVAS, SNDDEVICE_AWE32 };
sound_module_t DG_sound_module = {
    devs, sizeof devs / sizeof devs[0], S_Init, S_Shutdown, S_GetSfxLumpNum, S_Update,
    S_UpdateParams, S_Start, S_Stop, S_IsPlaying, S_Cache,
};

/* ---- muzyka: emulacja karty AdLib/OPL (chocolate-doom i_oplmusic.c + Nuked OPL3), utwory
 * MUS i MIDI z pliku gry, brzmienia z lumpu GENMIDI.  Probki daje ic_music_mix(). */
extern music_module_t music_opl_module;
music_module_t DG_music_module;
void ic_music_mix(int *out_l, int *out_r, int n);

/* ---- wyjscie: dwa bufory po FR ramek, uzupelniane, gdy uklad przejdzie na drugi */
#define FR 2048
static uint32_t abuf[2][FR * 2] __attribute__((aligned(32)));
int plat_audio_start(uint32_t *b0, uint32_t *b1, int frames);   /* 0 = ok */
int plat_audio_free(void);                                       /* indeks bufora do napelnienia albo -1 */
void plat_audio_filled(int idx, uint32_t *buf, int frames);
static int out_ok = 0;

void ic_sound_pump(void)
{
    if (!out_ok) return;
    int f;
    void ic_input_sample(void);
    ic_input_sample();
    while ((f = plat_audio_free()) >= 0) { ic_sound_mix(abuf[f], FR); plat_audio_filled(f, abuf[f], FR); ic_input_sample(); }
}

void ic_sound_start(void)
{
    DG_music_module = music_opl_module;                 /* przed I_InitMusic w doomgeneric_Create */
    memset(abuf, 0, sizeof abuf);
    out_ok = plat_audio_start(abuf[0], abuf[1], FR) == 0;
    printf("sound: %s\n", out_ok ? "SSIF0 48 kHz, 8 channels + OPL music" : "none");
}

void I_InitTimidityConfig(void) { }
