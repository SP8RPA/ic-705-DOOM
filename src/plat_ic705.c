/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Sprzet IC-705 dla Dooma (radio zatrzymane, przerwania wylaczone).
 * Wszystko z testow na radiu: ekran ic705d02/d03, karta ic705d04, restart ic705d01. */
#include "plat.h"

volatile uint16_t *const plat_fb[2] = { (volatile uint16_t *)0x208AE000u, (volatile uint16_t *)0x208EDC00u };

#define SDHI 0xE804E000u
uint16_t plat_sd_rd16(uint32_t o) { return *(volatile uint16_t *)(SDHI + o); }
uint32_t plat_sd_rd32(uint32_t o) { return *(volatile uint32_t *)(SDHI + o); }
void plat_sd_wr16(uint32_t o, uint16_t v) { *(volatile uint16_t *)(SDHI + o) = v; }

/* Czas: licznik cykli procesora z dzielnikiem /64 (wlaczany w plat_hw_init).
 * Zegar procesora 400 MHz to HYPOTHESIS (najwyzszy dla tego ukladu); test d04 dal
 * predkosc karty zgodna z tym zalozeniem rzedu wielkosci. 400e6/64 = 6250 tykniec/ms. */
#ifndef IC_CPU_HZ
#define IC_CPU_HZ 400000000u
#endif
#define TICKS_PER_MS (IC_CPU_HZ / 64u / 1000u)
static uint32_t last = 0, acc_ms = 0, acc_rem = 0;

static uint32_t ccnt(void) { uint32_t c; __asm__ volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(c)); return c; }

void plat_hw_init(void)
{
    uint32_t v;
    __asm__ volatile("mrc p15, 0, %0, c9, c12, 0" : "=r"(v));
    v |= 1u | 4u | 8u;                           /* E, kasuj licznik, dzielnik /64 */
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 0" ::"r"(v));
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 1" ::"r"(0x80000000u));
    last = ccnt(); acc_ms = 0; acc_rem = 0;
}

uint32_t plat_ms(void)
{
    uint32_t now = ccnt(), d = now - last;      /* przepelnienie co ~11 min -- roznica i tak dobra */
    last = now;
    acc_rem += d;
    acc_ms += acc_rem / TICKS_PER_MS;
    acc_rem %= TICKS_PER_MS;
    return acc_ms;
}

void plat_idle_ms(uint32_t ms)
{
    uint32_t t = plat_ms();
    while (plat_ms() - t < ms) { }
}

void plat_flush_fb(void)
{
    uintptr_t a, b = 0x208AE000u, e = 0x208EDC00u + LCD_W * LCD_H * 2;
    for (a = b; a < e; a += 32) __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" ::"r"(a) : "memory");
    __asm__ volatile("dsb" ::: "memory");
    for (a = b; a < e; a += 32) *(volatile uint32_t *)0x3FFFF7B0u = a;      /* L2 PL310: czysc po adresie */
    *(volatile uint32_t *)0x3FFFF730u = 0;                                  /* L2: synchronizacja */
    __asm__ volatile("dsb" ::: "memory");
}

void plat_reset(void)
{
    ((void (*)(void))0x200780B4u)();             /* fabryczny restart (watchdog) */
    for (;;) { }
}

/* ---- dzwiek: SSIF0 + DMA kanal 4, jak fabryka (0x200FEF94..), OWNER_REPORTED test 2 */
#define R32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define SSI 0xE820B000u
#define CH4 0xE8200100u
static uint32_t *ab[2]; static uint32_t abytes; static uint32_t a_last_sr;

static void a_program(void)
{
    R32(CH4 + 0x28) = 1u << 3;                                   /* SWRST */
    R32(CH4 + 0x00) = (uint32_t)(uintptr_t)ab[0]; R32(CH4 + 0x04) = SSI + 0x18; R32(CH4 + 0x08) = abytes;
    R32(CH4 + 0x0C) = (uint32_t)(uintptr_t)ab[1]; R32(CH4 + 0x10) = SSI + 0x18; R32(CH4 + 0x14) = abytes;
    R32(CH4 + 0x2C) = 0x6122226Cu;
    R32(CH4 + 0x30) = 0; R32(CH4 + 0x34) = 0;
    R32(CH4 + 0x28) = 1u;                                        /* SETEN */
    a_last_sr = (R32(CH4 + 0x24) >> 7) & 1;
}

int plat_audio_start(uint32_t *b0, uint32_t *b1, int frames)
{
    ab[0] = b0; ab[1] = b1; abytes = (uint32_t)frames * 8u;
    R32(SSI + 0x04) = 0;
    if (!(R32(SSI + 0x10) & 0x08)) R32(SSI + 0x10) = (R32(SSI + 0x10) & ~0xC0u) | 0x08;   /* TIE */
    if (!(R32(SSI + 0x00) & 0x02)) R32(SSI + 0x00) |= 0x02;                               /* TEN */
    a_program();
    return 0;
}

int plat_audio_free(void)
{
    uint32_t st = R32(CH4 + 0x24);
    if (!(st & 1)) { a_program(); return -1; }                   /* stanal (za pozno uzupelniony) */
    uint32_t sr = (st >> 7) & 1;
    if (sr == a_last_sr) return -1;
    int f = (int)a_last_sr;
    a_last_sr = sr;
    R32(CH4 + 0x28) = (1u << 5) | (1u << 6);                     /* CLREND, CLRTC */
    R32(CH4 + 0x2C) = R32(CH4 + 0x2C) | (1u << 30);              /* REN: dalej drugim buforem */
    return f;
}

void plat_audio_filled(int idx, uint32_t *buf, int frames)
{
    (void)idx;
    uintptr_t a = (uintptr_t)buf & ~31u, e = (uintptr_t)buf + (uint32_t)frames * 8u;
    for (uintptr_t x = a; x < e; x += 32) __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" ::"r"(x) : "memory");
    __asm__ volatile("dsb" ::: "memory");
    for (uintptr_t x = a; x < e; x += 32) R32(0x3FFFF7B0u) = x;
    R32(0x3FFFF730u) = 0;
    __asm__ volatile("dsb" ::: "memory");
}
