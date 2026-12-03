/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* TEST DZWIEKU (jako DOOM.BIN): czy dzwiek z procesora glownego idzie do glosnika.
 * Droga fabryczna (VERIFIED_STATIC, 0x200FEF94..0x200FF0C4):
 *  - SSIF0 0xE820B000, SSICR = 0x022B0030 (slowo 32 bity, dane 24 bity, zegar z zewnatrz),
 *  - nadawanie przez DMA kanal 4 (0xE8200100): N0SA/N1SA = dwa bufory po 288 B na zmiane,
 *    N0DA/N1DA = SSIFTDR 0xE820B018, CHCFG = 0x6122226C, zadanie DMA SSIF0-TX w DMARS,
 *  - 288 B = 36 ramek x 2 kanaly x 32 bity; probka w gornych 16 bitach (jak odbior: ASR #16).
 * (sinus z tablicy 256 probek)
 * Test: odczyt stanu SSIF0/DMA, start kanalu 4 z naszymi buforami (ton), pomiar ile buforow
 * na sekunde zabiera uklad -> czestotliwosc probkowania.  Potem 3 tony i "syrena".
 * Nie nadaje: dzwiek trafia do ukladu dzwiekowego jak przy odtwarzaniu nagran, bez PTT.
 * Wersja 2 (OWNER_REPORTED 2026-11-30 film 17181, wersja 1): DMA przeslalo 2 bufory i stanelo
 * (STAT 0x62: END|TC), cisza; fabryka ponawia bit REN (CHCFG bit 30) w przerwaniu konca bloku,
 * ktore u nas jest wylaczone -- teraz po kazdej zmianie bufora: kasowanie END/TC i ponowny REN,
 * a gdy kanal mimo to stanie (EN = 0), ponowny start.
 * Po ok. 30 s restart radia. */
#include "plat.h"
#include <stdio.h>
#include <string.h>

void ic_halt(const char *why) __attribute__((noreturn));
extern void con_goto(int r);
extern int con_visible;

#define R32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define SSI 0xE820B000u
#define CH4 0xE8200100u

static void line(int row, uint16_t color, const char *s)
{
    con_goto(row); con_color(color);
    char b[61]; int n = 0;
    while (s[n] && n < 60) { b[n] = s[n]; n++; }
    while (n < 60) b[n++] = ' ';
    b[60] = 0;
    con_puts(b);
}

static uint32_t buf[2][72] __attribute__((aligned(32)));

static void clean(void *p, uint32_t n)
{
    uintptr_t a = (uintptr_t)p & ~31u, e = (uintptr_t)p + n;
    for (uintptr_t x = a; x < e; x += 32) __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" ::"r"(x) : "memory");
    __asm__ volatile("dsb" ::: "memory");
    for (uintptr_t x = a; x < e; x += 32) R32(0x3FFFF7B0u) = x;
    R32(0x3FFFF730u) = 0;
    __asm__ volatile("dsb" ::: "memory");
}

/* sinus: 256 probek na okres, amplituda 12000 */
static int16_t sine[256];
#include <math.h>
static void make_sine(void)
{
    for (int i = 0; i < 256; i++) sine[i] = (int16_t)(12000.0 * sin(i * (2 * M_PI / 256)));
}

static uint32_t phase = 0, step = 0;           /* 16.16 */
static void fill(uint32_t *d)
{
    for (int f = 0; f < 36; f++) {
        int16_t v = step ? sine[(phase >> 16) & 255] : 0;
        phase += step;
        d[2 * f] = (uint32_t)(uint16_t)v << 16;
        d[2 * f + 1] = (uint32_t)(uint16_t)v << 16;
    }
    clean(d, 288);
}

void ic_main(void)
{
    con_init();
    con_visible = 1;
    make_sine();
    char b[96];
    line(0, 0xFFE0, "IC-705 TEST DZWIEKU 2 (bez nadawania)");
    snprintf(b, sizeof b, "SSICR %08X SSISR %08X FCR %08X FSR %08X", (unsigned)R32(SSI + 0x00), (unsigned)R32(SSI + 0x04),
             (unsigned)R32(SSI + 0x10), (unsigned)R32(SSI + 0x14));
    line(1, 0xFFFF, b);
    snprintf(b, sizeof b, "DMA4 STAT %08X CFG %08X DMARS %08X", (unsigned)R32(CH4 + 0x24), (unsigned)R32(CH4 + 0x2C),
             (unsigned)R32(0xFCFE1008u));
    line(2, 0xFFFF, b);
    con_show();

    step = 0;
    fill(buf[0]); fill(buf[1]);
    R32(CH4 + 0x28) = 1u << 3;                      /* SWRST */
    R32(CH4 + 0x00) = (uint32_t)(uintptr_t)buf[0]; R32(CH4 + 0x04) = SSI + 0x18; R32(CH4 + 0x08) = 288;
    R32(CH4 + 0x0C) = (uint32_t)(uintptr_t)buf[1]; R32(CH4 + 0x10) = SSI + 0x18; R32(CH4 + 0x14) = 288;
    R32(CH4 + 0x2C) = 0x6122226Cu;
    R32(CH4 + 0x30) = 0; R32(CH4 + 0x34) = 0;
    /* SSI: kasuj bledy, wlacz nadawanie i zadania DMA, jesli nie byly wlaczone */
    R32(SSI + 0x04) = 0;
    if (!(R32(SSI + 0x10) & 0x08)) R32(SSI + 0x10) = (R32(SSI + 0x10) & ~0xC0u) | 0x08;   /* TIE */
    if (!(R32(SSI + 0x00) & 0x02)) R32(SSI + 0x00) |= 0x02;                               /* TEN */
    R32(CH4 + 0x28) = 1u;                           /* SETEN */

    uint32_t last_sr = (R32(CH4 + 0x24) >> 7) & 1, swaps = 0, t0 = plat_ms(), rate = 0, restarts = 0;
    static const struct { uint32_t ms; uint32_t hz; const char *name; } prog[] = {
        { 3000, 0, "cisza (pomiar)" }, { 2500, 440, "ton 440 Hz" }, { 2500, 880, "ton 880 Hz" },
        { 2500, 1760, "ton 1760 Hz" }, { 6000, 1, "syrena 300-1500 Hz" }, { 2000, 0, "koniec" } };
    unsigned pi = 0; uint32_t pstart = plat_ms(), lastdraw = 0;
    for (;;) {
        uint32_t st = R32(CH4 + 0x24), sr = (st >> 7) & 1, now = plat_ms();
        if (sr != last_sr) {                                   /* uklad przeszedl na drugi bufor */
            fill(buf[last_sr]); last_sr = sr; swaps++;          /* uzupelnij wolny */
            R32(CH4 + 0x28) = (1u << 5) | (1u << 6);            /* CLREND, CLRTC */
            R32(CH4 + 0x2C) = R32(CH4 + 0x2C) | (1u << 30);     /* REN: kontynuuj kolejnym */
        }
        if (!(st & 1)) {                                       /* kanal stanal: start od nowa */
            restarts++;
            R32(CH4 + 0x28) = (1u << 5) | (1u << 6);
            R32(CH4 + 0x2C) = 0x6122226Cu;
            R32(CH4 + 0x28) = 1u;
        }
        if (!rate && now - t0 >= 3000) rate = swaps * 36 / 3;
        uint32_t fs = rate ? rate : 48000;
        if (now - pstart >= prog[pi].ms) { pi++; pstart = now; if (pi >= sizeof prog / sizeof prog[0]) break; }
        uint32_t hz = prog[pi].hz;
        if (hz == 1) { uint32_t t = now - pstart; hz = 300 + (t % 2000 < 1000 ? t % 1000 : 1000 - t % 1000) * 12 / 10; }
        step = hz ? (uint32_t)(((uint64_t)hz * 256 << 16) / fs) : 0;
        if (now - lastdraw > 200) {
            lastdraw = now;
            snprintf(b, sizeof b, "bufory: %u  restarty: %u  STAT %08X  SSISR %08X", (unsigned)swaps, (unsigned)restarts, (unsigned)st, (unsigned)R32(SSI + 0x04));
            line(4, 0xFFFF, b);
            if (rate) snprintf(b, sizeof b, "probkowanie: ok. %u Hz", (unsigned)rate);
            else snprintf(b, sizeof b, "probkowanie: pomiar...");
            line(5, rate > 1000 ? 0x07E0 : 0xFFE0, b);
            snprintf(b, sizeof b, "teraz: %s", prog[pi].name);
            line(7, 0x07FF, b);
            line(9, 0x8410, "glosnosc pokretlem AF moze nie dzialac (radio stoi)");
            con_show();
        }
    }
    R32(CH4 + 0x28) = 1u << 1;                      /* CLREN */
    snprintf(b, sizeof b, "koniec testu: %u buforow, ok. %u Hz", (unsigned)swaps, (unsigned)rate);
    ic_halt(b);
}

void ic_halt(const char *why)
{
    line(16, 0xF800, why);
    con_show();
    plat_idle_ms(8000);
    plat_reset();
}

void ic_fault(uint32_t kind, uint32_t lr, uint32_t dfar, uint32_t dfsr)
{
    char b[96];
    snprintf(b, sizeof b, "BLAD PROCESORA %u LR %08X DFAR %08X", (unsigned)kind, (unsigned)lr, (unsigned)dfar);
    (void)dfsr;
    ic_halt(b);
}
