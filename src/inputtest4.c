/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* TEST WEJSC 4 (jako DOOM.BIN): odbior CALYCH ramek od procesora panelu przedniego.
 * Test 3 (OWNER_REPORTED 2026-11-30, film 17165): kazdy klawisz i dotyk dawal jeden bajt FC --
 * to poczatek ramki (fabryczny nadajnik 0x20120874 buduje ramki FC <adres> <dane> FE), a odbiornik
 * byl wylaczany po pierwszym bajcie.  Teraz odbiornik zostaje wlaczony do bajtu FE (limit czasu).
 * Protokol z fabrycznej funkcji odbioru bajtu 0x2006B4E8 (VERIFIED_STATIC):
 *  - panel sygnalizuje gotowosc stanem 0 na P5.4 (PPR5 bit 4),
 *  - procesor glowny: P5.3 jako zwykle wyjscie (0x2006B220 z r0=0: PM5/PMC5/PIPC5... bit 3 = 0),
 *    P5.3 := 0 (PSR5 = 0x00080000), ~50 jednostek opoznienia, SCSCR3 := 0x10 (odbiornik),
 *    czekanie na RDF (SCFSR3 bit 1), SCSCR3 := 0, bajt z SCFRDR3 (0xE8008814),
 *    kasowanie bledow (SCFSR &= ~0x90, SCLSR &= ~1), czekanie az P5.4 = 1, P5.3 := 1.
 * Znaczenie bajtow nieznane -- ten test je pokazuje.  Takze pokretla: MTU1 i bity P8.0/1, P8.10/11.
 * Nic tu nie nadaje.  Po 180 s restart radia. */
#include "plat.h"
#include <stdio.h>
#include <string.h>

void ic_halt(const char *why) __attribute__((noreturn));
extern void con_goto(int r);

#define R16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define R8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define W32(a, v) (*(volatile uint32_t *)(uintptr_t)(a) = (v))
#define SCIF3 0xE8008800u

static void line(int row, uint16_t color, const char *s)
{
    con_goto(row); con_color(color);
    char b[61]; int n = 0;
    while (s[n] && n < 60) { b[n] = s[n]; n++; }
    while (n < 60) b[n++] = ' ';
    b[60] = 0;
    con_puts(b);
}

/* jak fabryczne 0x20072CE4: n x 64 obrotow */
static void fdelay(unsigned n) { while (n--) for (volatile unsigned k = 64; k; k--) { } }
static int p54(void) { return (R16(0xFCFE3214u) >> 4) & 1; }
static void bitclr16(uint32_t a, uint16_t m) { R16(a) = (uint16_t)(R16(a) & ~m); }

static void front_rx_pins(void)
{
    static const uint32_t regs[] = { 0xFCFE3314u, 0xFCFE3414u, 0xFCFE7114u, 0xFCFE3514u,
                                     0xFCFE3614u, 0xFCFE3A14u, 0xFCFE7214u };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) bitclr16(regs[i], 0x0008);
    W32(0xFCFE3114u, 0x00080008u);          /* P5.3 = 1 (spoczynek) */
}

/* liczba odebranych bajtow ramki (do FE), 0 = panel nic nie ma, -1 = blad */
static int front_frame(uint8_t *out, int max)
{
    int t = 20;
    while (p54() && t) { fdelay(10); t--; }
    if (!t) return 0;
    W32(0xFCFE3114u, 0x00080000u);          /* P5.3 = 0: gotow do odbioru */
    fdelay(50);
    R16(SCIF3 + 0x08) = 0x10;               /* SCSCR: RE */
    int n = 0;
    uint32_t idle = 0;
    while (n < max && idle < 3000000u) {     /* do FE albo ok. kilku ms ciszy */
        uint16_t fsr = R16(SCIF3 + 0x10);
        if (fsr & 0x9D) R16(SCIF3 + 0x10) = (uint16_t)(fsr & ~0x9Du);
        if (R16(SCIF3 + 0x24) & 1) R16(SCIF3 + 0x24) = 0;
        if (R16(SCIF3 + 0x1C) & 0x1F) {
            uint8_t c = R8(SCIF3 + 0x14);
            out[n++] = c; idle = 0;
            if (c == 0xFE && n > 1) break;
        } else idle++;
    }
    R16(SCIF3 + 0x08) = 0;
    t = 20;
    while (!p54() && t) { fdelay(10); t--; }
    W32(0xFCFE3114u, 0x00080008u);          /* P5.3 = 1 */
    return n ? n : -1;
}

#define NMSG 10
static char msg[NMSG][61];
static int nmsg = 0;
static uint8_t cur[24]; static int ncur = 0; static uint32_t cur_t = 0, last_rx = 0;
static uint32_t total = 0, errs = 0;

static void flush_msg(void)
{
    if (!ncur) return;
    char b[64]; int o = snprintf(b, sizeof b, "%3u.%u", (unsigned)(cur_t / 1000), (unsigned)(cur_t / 100 % 10));
    for (int i = 0; i < ncur && o < 57; i++) o += snprintf(b + o, sizeof b - o, " %02X", cur[i]);
    if (nmsg == NMSG) { memmove(msg[0], msg[1], sizeof msg[0] * (NMSG - 1)); nmsg--; }
    strncpy(msg[nmsg], b, 60); msg[nmsg][60] = 0; nmsg++;
    ncur = 0;
}

void ic_main(void)
{
    con_init();
    front_rx_pins();
    uint16_t m0 = R16(0xFCFF0386u);
    int e1 = 0, e2 = 0;
    uint16_t p8 = R16(0xFCFE3220u);
    unsigned q1 = p8 & 3, q2 = (p8 >> 10) & 3;
    static const int8_t qd[16] = { 0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0 };   /* kwadratura */
    uint32_t start = plat_ms(), lastdraw = 0;
    char b[96];
    for (;;) {
        uint32_t now = plat_ms() - start;
        uint8_t fr[24];
        int r = front_frame(fr, 24);
        if (r > 0) {
            flush_msg();
            cur_t = now;
            for (int i = 0; i < r; i++) cur[ncur++] = fr[i];
            total += (uint32_t)r; last_rx = now;
            flush_msg();
        } else if (r < 0) errs++;
        p8 = R16(0xFCFE3220u);
        unsigned n1 = p8 & 3, n2 = (p8 >> 10) & 3;
        e1 += qd[q1 << 2 | n1]; e2 += qd[q2 << 2 | n2]; q1 = n1; q2 = n2;
        if (now - lastdraw < 100) continue;
        lastdraw = now;
        snprintf(b, sizeof b, "TEST WEJSC 4 (ramki panelu)  restart za %u s", (unsigned)(now < 180000 ? (180000 - now) / 1000 : 0));
        line(0, 0xFFE0, b);
        snprintf(b, sizeof b, "bajty z panelu: %u  bledy: %u  P5.4=%d", (unsigned)total, (unsigned)errs, p54());
        line(1, 0xFFFF, b);
        snprintf(b, sizeof b, "pokretla: strojenie %+d  P8.0/1 %+d  P8.10/11 %+d",
                 (int)(int16_t)(R16(0xFCFF0386u) - m0), e1, e2);
        line(2, 0x07FF, b);
        line(3, 0x8410, "wiadomosci z panelu (czas s, bajty):");
        for (int i = 0; i < NMSG; i++) line(4 + i, 0xFFE0, i < nmsg ? msg[i] : "");
        line(15, 0x07FF, "klawisz po klawiszu, potem dotyk ekranu w rogach");
        con_show();
        if (now > 180000) ic_halt("koniec testu wejsc 4");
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
    snprintf(b, sizeof b, "BLAD PROCESORA %u LR %08X DFAR %08X", (unsigned)kind, (unsigned)lr, (unsigned)dfar);
    (void)dfsr;
    ic_halt(b);
}
