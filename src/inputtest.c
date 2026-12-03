/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* TEST WEJSC (zamiast DOOM.BIN, ten sam program startowy ic705d05): na zatrzymanym radiu
 * czyta na zywo miejsca, z ktorych moga przychodzic klawisze, pokretla i dotyk, i pokazuje,
 * co sie zmienia.  Tylko odczyt, poza oproznianiem kolejek odbiorczych portow szeregowych.
 *  - porty GPIO: PPR0..PPR11 (0xFCFE3200 + 4n), stan pinow,
 *  - liczniki MTU2 kanaly 0..4 (TCNT), w trybie liczenia faz zmieniaja sie przy krecu pokretla,
 *  - przetwornik ADC: ADDRA..ADDRH (0xE8005800..), dotyk rezystancyjny dalby tu zmiany,
 *  - porty szeregowe SCIF0..4 (0xE8007000 + 0x800n): bajty od innych ukladow w radiu.
 * Adresy rejestrow wg mapy ukladu RZ/A1 -- HYPOTHESIS, wlasnie ten test je sprawdza.
 * Po 150 s restart radia. Nic tu nie nadaje. */
#include "plat.h"
#include <stdio.h>
#include <string.h>

void ic_halt(const char *why) __attribute__((noreturn));

#define R16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define R8(a)  (*(volatile uint8_t *)(uintptr_t)(a))

static const uint32_t tcnt[5] = { 0xFCFF0306u, 0xFCFF0386u, 0xFCFF0006u, 0xFCFF0210u, 0xFCFF0212u };
static const uint32_t tmdr[5] = { 0xFCFF0301u, 0xFCFF0381u, 0xFCFF0001u, 0xFCFF0202u, 0xFCFF0203u };

static uint16_t gpio0[12], gchg[12], t0[5], a0[8], amin[8], amax[8];
static uint32_t scnt[5];
static uint8_t slast[5][8];

static void line(int row, uint16_t color, const char *s)
{
    extern void con_goto(int r);
    con_goto(row);
    con_color(color);
    char b[61]; int n = 0;
    while (s[n] && n < 60) { b[n] = s[n]; n++; }
    while (n < 60) b[n++] = ' ';
    b[60] = 0;
    con_puts(b);
}

static void scif_poll(int n)
{
    uint32_t b = 0xE8007000u + 0x800u * (uint32_t)n;
    for (int k = 0; k < 32; k++) {
        uint16_t fdr = R16(b + 0x1C) & 0x1F;          /* SCFDR: bajty w kolejce odbiorczej */
        if (!fdr) break;
        uint8_t c = R8(b + 0x14);                     /* SCFRDR */
        memmove(slast[n], slast[n] + 1, 7); slast[n][7] = c; scnt[n]++;
    }
    uint16_t fsr = R16(b + 0x10);
    if (fsr & 0x9D) R16(b + 0x10) = (uint16_t)(fsr & ~0x9Du);   /* kasuj RDF/DR/ER/BRK/FER/PER */
    R16(b + 0x24) = 0;                                          /* SCLSR: przepelnienie */
}

void ic_main(void)
{
    con_init();
    for (int i = 0; i < 12; i++) gpio0[i] = R16(0xFCFE3200u + 4u * i);
    for (int i = 0; i < 5; i++) t0[i] = R16(tcnt[i]);
    for (int i = 0; i < 8; i++) { a0[i] = amin[i] = amax[i] = R16(0xE8005800u + 2u * i); }
    uint32_t start = plat_ms(), lastdraw = 0;
    char b[96];
    for (;;) {
        for (int n = 0; n < 5; n++) scif_poll(n);
        uint16_t g[12], a[8], t[5];
        for (int i = 0; i < 12; i++) { g[i] = R16(0xFCFE3200u + 4u * i); gchg[i] |= g[i] ^ gpio0[i]; }
        for (int i = 0; i < 8; i++) { a[i] = R16(0xE8005800u + 2u * i); if (a[i] < amin[i]) amin[i] = a[i]; if (a[i] > amax[i]) amax[i] = a[i]; }
        for (int i = 0; i < 5; i++) t[i] = R16(tcnt[i]);
        uint32_t now = plat_ms() - start;
        if (now - lastdraw < 60) continue;
        lastdraw = now;
        snprintf(b, sizeof b, "IC-705 TEST WEJSC  restart za %u s", (unsigned)(now < 150000 ? (150000 - now) / 1000 : 0));
        line(0, 0xFFE0, b);
        for (int r = 0; r < 2; r++) {
            int o = 0;
            o += snprintf(b + o, sizeof b - o, "P%c", r ? '6' : '0');
            for (int i = r * 6; i < r * 6 + 6; i++) o += snprintf(b + o, sizeof b - o, " %d:%04X", i, g[i]);
            line(1 + r, 0xFFFF, b);
            o = snprintf(b, sizeof b, "zm");
            for (int i = r * 6; i < r * 6 + 6; i++) o += snprintf(b + o, sizeof b - o, " %d:%04X", i, gchg[i]);
            line(3 + r, gchg[r * 6] | gchg[r * 6 + 1] | gchg[r * 6 + 2] | gchg[r * 6 + 3] | gchg[r * 6 + 4] | gchg[r * 6 + 5] ? 0xFFE0 : 0x8410, b);
        }
        int o = snprintf(b, sizeof b, "MTU TCNT");
        for (int i = 0; i < 5; i++) o += snprintf(b + o, sizeof b - o, " %04X", t[i]);
        line(5, 0xFFFF, b);
        o = snprintf(b, sizeof b, "MTU zmiana");
        int any = 0;
        for (int i = 0; i < 5; i++) { int d = (int16_t)(t[i] - t0[i]); any |= d; o += snprintf(b + o, sizeof b - o, " %+d", d); }
        o += snprintf(b + o, sizeof b - o, "  TMDR");
        for (int i = 0; i < 5; i++) o += snprintf(b + o, sizeof b - o, " %02X", R8(tmdr[i]));
        line(6, any ? 0xFFE0 : 0x8410, b);
        o = snprintf(b, sizeof b, "ADC");
        for (int i = 0; i < 8; i++) o += snprintf(b + o, sizeof b - o, " %04X", a[i]);
        line(7, 0xFFFF, b);
        o = snprintf(b, sizeof b, "ADC rozrzut");
        any = 0;
        for (int i = 0; i < 8; i++) { int d = amax[i] - amin[i]; any |= d > 0x100; o += snprintf(b + o, sizeof b - o, " %d", d >> 4); }
        line(8, any ? 0xFFE0 : 0x8410, b);
        for (int n = 0; n < 5; n++) {
            o = snprintf(b, sizeof b, "SCIF%d %6u:", n, (unsigned)scnt[n]);
            for (int k = 0; k < 8; k++) o += snprintf(b + o, sizeof b - o, " %02X", slast[n][k]);
            line(9 + n, scnt[n] ? 0xFFE0 : 0x8410, b);
        }
        line(15, 0x07FF, "naciskaj klawisze po kolei, krec pokretlami, dotykaj ekranu");
        line(16, 0x07FF, "zolte = cos sie zmienilo");
        con_show();
        if (now > 150000) ic_halt("koniec testu wejsc");
    }
}

void ic_halt(const char *why)
{
    line(16, 0xF800, why);
    con_show();
    plat_idle_ms(5000);
    plat_reset();
}

void ic_fault(uint32_t kind, uint32_t lr, uint32_t dfar, uint32_t dfsr)
{
    char b[96];
    snprintf(b, sizeof b, "BLAD PROCESORA %u LR %08X DFAR %08X DFSR %08X", (unsigned)kind, (unsigned)lr, (unsigned)dfar, (unsigned)dfsr);
    ic_halt(b);
}
