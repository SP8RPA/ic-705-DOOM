/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* ic705d05 -- program startowy Dooma w obrazie (osobny obraz DOOM, bez APRS i FT8).
 * Kafelek DOOM/PLAY -> doom_takeover():
 *  1. przerwania wylaczone, wlasny stos,
 *  2. zatrzymanie wszystkich 16 kanalow DMA (dzwiek itp. pisalyby dalej po pamieci,
 *     ktora teraz bierze Doom; CHCTRL +0x28, kanaly 8..15 od +0x400 -- uklad z
 *     fabrycznych odwolan 0xE8200068/E8/128/../5A8; HYPOTHESIS),
 *  3. karta SD i FAT jak w ic705d04 (dziala na radiu), plik DOOM/DOOM.BIN do 0x20400000,
 *  4. sprawdzenie znacznika, dlugosci i CRC32; przy bledzie komunikat i restart,
 *  5. pamiec podreczna -> skok do Dooma.  Wyjscie z Dooma = fabryczny restart radia.
 * Karta tylko czytana.  Nic tu nie nadaje. */
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOAD_AT  0x20400000u
#define LOAD_MAX (0x2084C000u - LOAD_AT)

void plat_hw_init(void);

/* --- minimum biblioteki dla sd.c / fat.c / console.c */
void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
static uint8_t *brk_p = (uint8_t *)0x209A0000u;           /* wolne po zatrzymaniu radia */
void *malloc(size_t n) { void *p = brk_p; brk_p += (n + 15) & ~(size_t)15; return p; }
void free(void *p) { (void)p; }
int memcmp(const void *a, const void *b, size_t n) { const uint8_t *x = a, *y = b; for (; n; n--, x++, y++) if (*x != *y) return *x - *y; return 0; }

static void say(const char *s) { con_puts(s); con_show(); }
static void hex8(uint32_t v) { char b[9]; for (int i = 0; i < 8; i++) b[i] = "0123456789ABCDEF"[(v >> (28 - 4 * i)) & 15]; b[8] = 0; con_puts(b); }
static void dec(uint32_t v) { char t[11]; int n = 0; do t[n++] = (char)('0' + v % 10); while (v /= 10); while (n) con_putc(t[--n]); }

static void fail(const char *why, uint32_t code)
{
    con_color(0xF800); con_puts("ERROR: "); con_puts(why); con_puts("  code "); hex8(code); con_putc('\n');
    con_color(0xFFFF); say("radio restarts in about 30 s...\n");
    plat_idle_ms(30000);
    plat_reset();
}

static void dma_stop(void)
{
    for (int ch = 0; ch < 16; ch++) {
        uintptr_t b = (ch < 8 ? 0xE8200000u + ch * 0x40u : 0xE8200400u + (ch - 8) * 0x40u);
        *(volatile uint32_t *)(b + 0x28) = 1u << 1;                  /* CLREN: kanal stop */
        for (int n = 0; n < 100000 && (*(volatile uint32_t *)(b + 0x24) & 1u); n++) { }   /* CHSTAT.EN */
    }
}

static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & -(c & 1u)); }
    return ~c;
}

void loader_main(void)
{
    plat_hw_init();
    dma_stop();
    con_init();
    con_color(0xFFE0); say("IC-705 DOOM loader\n"); say("Modified firmware by SP8RPA\n"); con_color(0xFFFF);
    if (sd_init() < 0) fail("SD card", sd_last_err);
    if (fat_mount() < 0) fail("FAT on the SD card", sd_last_err);
    fat_file_t f;
    if (fat_open("DOOM/DOOM.BIN", &f) < 0) fail("file DOOM/DOOM.BIN not found", 0);
    if (f.size < 64 || f.size > LOAD_MAX) fail("bad DOOM.BIN size", f.size);
    con_puts("DOOM.BIN "); dec(f.size); say(" B, loading...\n");
    uint8_t *dst = (uint8_t *)LOAD_AT;
    uint32_t t0 = plat_ms(), got = 0;
    while (got < f.size) {
        uint32_t k = f.size - got > 65536 ? 65536 : f.size - got;
        if (fat_read(&f, dst + got, k) != k) fail("reading DOOM.BIN", sd_last_err);
        got += k;
    }
    uint32_t ms = plat_ms() - t0;
    con_puts("loaded in "); dec(ms); say(" ms\n");
    if (memcmp(dst + 4, "IC705DOOM", 9) != 0) fail("not a DOOM.BIN for the IC-705", *(uint32_t *)(dst + 4));
    if (*(uint32_t *)(dst + 16) != f.size) fail("length in file", *(uint32_t *)(dst + 16));
    uint32_t want = *(uint32_t *)(dst + 20), have = crc32(dst + 24, f.size - 24);
    if (want != have) fail("CRC32 (file damaged)", have);
    con_puts("CRC32 "); hex8(have); say(" OK -- starting Doom\n");
    /* kod zapisany przez dane -> pamiec podreczna rozkazow */
    for (uintptr_t a = LOAD_AT & ~31u; a < LOAD_AT + f.size; a += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" ::"r"(a) : "memory");      /* DCCMVAC */
    __asm__ volatile("dsb" ::: "memory");
    for (uintptr_t a = LOAD_AT & ~31u; a < LOAD_AT + f.size; a += 32) *(volatile uint32_t *)0x3FFFF7B0u = a;
    *(volatile uint32_t *)0x3FFFF730u = 0;
    __asm__ volatile("dsb\n mcr p15, 0, %0, c7, c5, 0\n mcr p15, 0, %0, c7, c5, 6\n dsb\n isb" ::"r"(0) : "memory");
    ((void (*)(void))LOAD_AT)();
    fail("Doom returned", 0);
}

/* wolane z kafelka (doom_tile.S), nie wraca */
__attribute__((naked)) void doom_takeover(void)
{
    __asm__ volatile("cpsid if\n ldr sp, =0x209E0000\n bl loader_main\n 1: b 1b\n .ltorg");
}
