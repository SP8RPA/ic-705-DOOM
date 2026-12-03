/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* TEST WEJSC 2 (jako DOOM.BIN): na zatrzymanym radiu
 *  1. przeglada szyny I2C RIIC0..RIIC3 (0xFCFEE000 + 0x400n) i znajduje uklady, ktore
 *     odpowiadaja (adres potwierdzony ACK) -- tylko adresowanie i odczyt, bez zapisu danych,
 *  2. dla znalezionych ukladow co chwile czyta 8 bajtow od rejestru 0 i pokazuje je
 *     (kontroler dotyku dalby tu zmiany przy dotknieciu),
 *  3. porty GPIO: przez pierwsze 3 s uczy sie, ktore bity migaja same (szum), potem
 *     zapisuje tylko zmiany pozostalych bitow jako zdarzenia "Pn.b 0->1",
 *  4. pokretlo strojenia: licznik MTU2 kanal 1 (TCNT 0xFCFF0386, tryb liczenia faz;
 *     OWNER_REPORTED 2026-11-30 film 17157: zmienial sie przy kreceniu).
 * Uklad rejestrow RIIC wg mapy RZ/A1 i zgodny z fabrycznymi odwolaniami (0xFCFEE404/410/41C/
 * 424/440) -- HYPOTHESIS, test to sprawdza.  Kazde czekanie ma limit czasu.
 * Po 180 s restart radia.  Nic tu nie nadaje. */
#include "plat.h"
#include <stdio.h>
#include <string.h>

void ic_halt(const char *why) __attribute__((noreturn));
extern void con_goto(int r);

#define R8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define R16(a) (*(volatile uint16_t *)(uintptr_t)(a))

enum { ICCR1 = 0x00, ICCR2 = 0x04, ICSR2 = 0x24, ICDRT = 0x48, ICDRR = 0x4C };

static void line(int row, uint16_t color, const char *s)
{
    con_goto(row); con_color(color);
    char b[61]; int n = 0;
    while (s[n] && n < 60) { b[n] = s[n]; n++; }
    while (n < 60) b[n++] = ' ';
    b[60] = 0;
    con_puts(b);
}

static int wait8(uint32_t a, uint8_t mask, int set, uint32_t n)
{
    while (n--) { uint8_t v = R8(a); if (set ? (v & mask) : !(v & mask)) return 0; }
    return -1;
}

/* koniec transakcji: STOP i czekanie na niego */
static void i2c_stop(uint32_t b)
{
    R8(b + ICSR2) = (uint8_t)(R8(b + ICSR2) & ~0x08);   /* skasuj STOP */
    R8(b + ICCR2) = 0x08;                                 /* SP */
    wait8(b + ICSR2, 0x08, 1, 200000);
    (void)R8(b + ICDRR);
    R8(b + ICSR2) = (uint8_t)(R8(b + ICSR2) & ~0x18);   /* skasuj STOP i NACKF */
}

/* 1 = uklad odpowiada, 0 = brak (NACK), <0 = blad.  Odczyt n>=1 bajtow (bez zapisu).
 * Kolejnosc wg odbioru nadrzednego RIIC: ACKBT (ICMR3 bit 3, zapis z ACKWP bit 4) ustawiany
 * przy odczycie przedostatniego bajtu -> ostatni bajt dostaje NACK, potem STOP. */
#define ICMR3 0x10
static void ackbt(uint32_t b, int v)
{
    uint8_t m = R8(b + ICMR3) | 0x10;
    R8(b + ICMR3) = v ? (uint8_t)(m | 0x08) : (uint8_t)(m & ~0x08);
}
static int i2c_read(uint32_t b, uint8_t addr, uint8_t *dst, int n)
{
    if (!(R8(b + ICCR1) & 0x80)) return -9;               /* ICE = 0: szyna wylaczona */
    if (wait8(b + ICCR2, 0x80, 0, 200000) < 0) return -8;  /* BBSY: szyna zajeta */
    ackbt(b, 0);
    R8(b + ICCR2) = 0x02;                                  /* ST: start */
    if (wait8(b + ICSR2, 0x80, 1, 200000) < 0) { i2c_stop(b); return -7; }   /* TDRE */
    R8(b + ICDRT) = (uint8_t)(addr << 1 | 1);
    if (wait8(b + ICSR2, 0x30, 1, 200000) < 0) { i2c_stop(b); return -6; }   /* RDRF albo NACKF */
    if (R8(b + ICSR2) & 0x10) { i2c_stop(b); return 0; }                     /* NACK: brak ukladu */
    if (n == 1) ackbt(b, 1);
    (void)R8(b + ICDRR);                                    /* odczyt pozorny: start pierwszego bajtu */
    for (int i = 0; i < n; i++) {
        if (wait8(b + ICSR2, 0x20, 1, 200000) < 0) { ackbt(b, 0); i2c_stop(b); return -5; }
        if (i == n - 2) ackbt(b, 1);
        if (i == n - 1) { R8(b + ICSR2) = (uint8_t)(R8(b + ICSR2) & ~0x08); R8(b + ICCR2) = 0x08; }
        dst[i] = R8(b + ICDRR);
    }
    wait8(b + ICSR2, 0x08, 1, 200000);
    ackbt(b, 0);
    R8(b + ICSR2) = (uint8_t)(R8(b + ICSR2) & ~0x18);
    return 1;
}

typedef struct { int bus; uint8_t addr; uint8_t d[8], d0[8]; int rc, changed; } dev_t;
static dev_t devs[12];
static int ndev = 0;
static char ev[6][61];
static int nev = 0;

static void add_event(const char *s)
{
    if (nev == 6) { memmove(ev[0], ev[1], sizeof ev[0] * 5); nev = 5; }
    strncpy(ev[nev], s, 60); ev[nev][60] = 0; nev++;
}

void ic_main(void)
{
    con_init();
    char b[96];
    line(0, 0xFFE0, "IC-705 TEST WEJSC 2: przeglad szyn I2C...");
    con_show();
    char bus_s[4][40];
    for (int bus = 0; bus < 4; bus++) {
        uint32_t base = 0xFCFEE000u + 0x400u * (uint32_t)bus;
        int found = 0, err = 0;
        if (!(R8(base + ICCR1) & 0x80)) { snprintf(bus_s[bus], sizeof bus_s[bus], "wylaczona"); continue; }
        for (int a = 0x08; a < 0x78; a++) {
            uint8_t t[1];
            int r = i2c_read(base, (uint8_t)a, t, 1);
            if (r < 0) err = r;
            if (r == 1 && ndev < 12) { devs[ndev].bus = bus; devs[ndev].addr = (uint8_t)a; ndev++; found++; }
        }
        snprintf(bus_s[bus], sizeof bus_s[bus], "%d ukl.%s%d", found, err ? " blad " : "", err);
    }
    for (int i = 0; i < ndev; i++) {
        uint32_t base = 0xFCFEE000u + 0x400u * (uint32_t)devs[i].bus;
        devs[i].rc = i2c_read(base, devs[i].addr, devs[i].d0, 8);
        memcpy(devs[i].d, devs[i].d0, 8);
    }
    uint16_t g0[12], noise[12] = {0}, gl[12];
    for (int i = 0; i < 12; i++) g0[i] = gl[i] = R16(0xFCFE3200u + 4u * i);
    uint16_t m0 = R16(0xFCFF0386u);
    uint32_t start = plat_ms(), lastdraw = 0;
    for (;;) {
        uint32_t now = plat_ms() - start;
        for (int i = 0; i < 12; i++) {
            uint16_t v = R16(0xFCFE3200u + 4u * i), d = v ^ gl[i];
            if (now < 3000) noise[i] |= d;
            else if (d & ~noise[i]) {
                for (int k = 0; k < 16; k++) if ((d & ~noise[i]) >> k & 1) {
                    snprintf(b, sizeof b, "%3u.%u s  port P%d bit %d: %d -> %d", (unsigned)(now / 1000), (unsigned)(now / 100 % 10), i, k, (gl[i] >> k) & 1, (v >> k) & 1);
                    add_event(b);
                }
            }
            gl[i] = v;
        }
        if (now - lastdraw < 80) continue;
        lastdraw = now;
        for (int i = 0; i < ndev; i++) {
            uint32_t base = 0xFCFEE000u + 0x400u * (uint32_t)devs[i].bus;
            uint8_t t[8];
            if (i2c_read(base, devs[i].addr, t, 8) == 1) { if (memcmp(t, devs[i].d0, 8)) devs[i].changed = 1; memcpy(devs[i].d, t, 8); }
        }
        snprintf(b, sizeof b, "TEST WEJSC 2  restart za %u s  %s", (unsigned)(now < 180000 ? (180000 - now) / 1000 : 0),
                 now < 3000 ? "NIE DOTYKAJ (nauka szumu)" : "");
        line(0, 0xFFE0, b);
        snprintf(b, sizeof b, "I2C0: %s  I2C1: %s  I2C2: %s  I2C3: %s", bus_s[0], bus_s[1], bus_s[2], bus_s[3]);
        line(1, 0xFFFF, b);
        for (int i = 0; i < 8; i++) {
            if (i < ndev) {
                int o = snprintf(b, sizeof b, "I2C%d adr %02X:", devs[i].bus, devs[i].addr);
                for (int k = 0; k < 8; k++) o += snprintf(b + o, sizeof b - o, " %02X", devs[i].d[k]);
                if (devs[i].rc != 1) snprintf(b + o, sizeof b - o, " (odczyt %d)", devs[i].rc);
                line(2 + i, devs[i].changed ? 0xFFE0 : 0xFFFF, b);
            } else line(2 + i, 0, "");
        }
        snprintf(b, sizeof b, "pokretlo strojenia (MTU1): %+d", (int)(int16_t)(R16(0xFCFF0386u) - m0));
        line(10, 0x07FF, b);
        for (int i = 0; i < 6; i++) line(11 + i, 0xFFE0, i < nev ? ev[i] : "");
        if (!nev) line(11, 0x8410, "zdarzenia GPIO: na razie brak");
        con_show();
        if (now > 180000) ic_halt("koniec testu wejsc 2");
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
