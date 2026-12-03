/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* ic705d01 -- test ekranu dla osobnego obrazu DOOM (bez APRS i FT8).
 *
 * doom_takeover() jest wolane z kafelka DOOM/TEST (doom_tile.S) i NIE WRACA:
 *  1. wylacza przerwania (zadania RTOS dzialaja w trybie SYS, wiec cpsid dziala),
 *  2. rysuje paski testowe w obu buforach ekranu 480x272 RGB565 (patrz FB nizej),
 *  3. czysci pamiec podreczna L1 i L2 (PL310 0x3FFFF000) dla bufora,
 *  4. powtarza rysowanie przez ok. 10-40 s (petla oczekiwania, bez zegara),
 *  5. restartuje radio fabryczna funkcja 0x200780B4 (watchdog -> reset; ten sam
 *     kod, ktorego uzywa fabryka; VERIFIED_STATIC, dzialanie HYPOTHESIS).
 * Nic tu nie nadaje i nie zapisuje nic poza buforem obrazu.
 */
#include <stdint.h>

/* OWNER_REPORTED 2026-11-30 (ic705d02, okno VDC INFO, film): warstwa GR2 kanalu 0
   pokazuje na zmiane dwa bufory 0x208AE000 i 0x208EDC00 (podwojne buforowanie),
   linia 960 B (FLM3 = 0x03C00000), format 0 = RGB565, szerokosc 480 (FLM6 = 0x01DF1800).
   Wczesniejszy adres 0x209B3780 (ic705d01) nie byl wyswietlany. */
static volatile uint16_t *FB;
__attribute__((unused)) static const uintptr_t fbs[2] = { 0x208AE000u, 0x208EDC00u };
#define W       480
#define H       272
#define L2_BASE 0x3FFFF000u
#define RESET   0x200780B4u

#ifdef DOOMTEST_HOST
extern uint16_t host_fb[W * H];
#endif

static uint16_t rgb(unsigned r, unsigned g, unsigned b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

/* 5x7, wiersz = 5 bitow (bit 4 = lewy) */
static const uint8_t glyphs[][7] = {
    {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, /* D */
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* O */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, /* M */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, /* T */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, /* E */
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, /* S */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, /* spacja */
};
static const uint8_t msg[] = {0, 1, 1, 2, 6, 3, 4, 5, 3}; /* "DOOM TEST" */

static void rect(int x0, int y0, int w, int h, uint16_t c)
{
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            FB[y * W + x] = c;
}

static void draw_one(void)
{
    static const uint8_t bars[8][3] = {
        {255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
        {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0}};
    for (int i = 0; i < 8; i++)
        rect(i * 60, 0, 60, 150, rgb(bars[i][0], bars[i][1], bars[i][2]));
    /* trzy przejscia tonalne: czerwony, zielony, niebieski */
    for (int x = 0; x < W; x++) {
        unsigned v = (unsigned)(x * 255 / (W - 1));
        for (int y = 150; y < 170; y++) FB[y * W + x] = rgb(v, 0, 0);
        for (int y = 170; y < 190; y++) FB[y * W + x] = rgb(0, v, 0);
        for (int y = 190; y < 210; y++) FB[y * W + x] = rgb(0, 0, v);
    }
    /* czarne pole z napisem DOOM TEST */
    rect(0, 210, W, 62, rgb(0, 0, 0));
    const int s = 7, gw = 6 * s, x0 = (W - 9 * gw + s) / 2, y0 = 216;
    for (int k = 0; k < 9; k++)
        for (int r = 0; r < 7; r++)
            for (int c = 0; c < 5; c++)
                if (glyphs[msg[k]][r] & (0x10 >> c))
                    rect(x0 + k * gw + c * s, y0 + r * s, s, s, rgb(255, 64, 0));
    /* znaczniki orientacji: bialy kwadrat w lewym gornym rogu na czarnym tle,
       czerwony w prawym dolnym */
    rect(0, 0, 24, 24, rgb(0, 0, 0));
    rect(4, 4, 16, 16, rgb(255, 255, 255));
    rect(W - 20, H - 20, 16, 16, rgb(255, 0, 0));
}

void doom_draw_test(void)
{
#ifdef DOOMTEST_HOST
    FB = host_fb; draw_one();
#else
    for (int i = 0; i < 2; i++) { FB = (volatile uint16_t *)fbs[i]; draw_one(); }
#endif
}

#ifndef DOOMTEST_HOST
static void cache_clean(void)
{
    uintptr_t a, b = fbs[0], e = fbs[1] + W * H * 2;   /* oba bufory, ciagle */
    for (a = b & ~31u; a < e; a += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" ::"r"(a) : "memory"); /* DCCMVAC */
    __asm__ volatile("dsb" ::: "memory");
    for (a = b & ~31u; a < e; a += 32)
        *(volatile uint32_t *)(L2_BASE + 0x7B0) = a;                          /* clean by PA */
    *(volatile uint32_t *)(L2_BASE + 0x730) = 0;                              /* cache sync */
    __asm__ volatile("dsb" ::: "memory");
}

static void wait_a_bit(void)
{
    for (volatile uint32_t i = 0; i < 40000000u; i++) { }
}

void doom_takeover(void)
{
    __asm__ volatile("cpsid if" ::: "memory");
    for (int round = 0; round < 10; round++) {
        doom_draw_test();
        cache_clean();
        wait_a_bit();
    }
    ((void (*)(void))RESET)();
    for (;;) { }
}
#endif
