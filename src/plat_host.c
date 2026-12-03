/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Komputer (x86-64 Linux, bez biblioteki C): emulator SDHI na pliku obrazu karty,
 * ekran do plikow PPM, czas wirtualny.  Do sprawdzenia calego portu przed radiem. */
#include "plat.h"
#include <stddef.h>

#ifdef __i386__
/* wersja 32-bitowa (./build.sh host32): wskazniki 4 B jak na radiu, wiec zuzycie pamieci
 * przez mapy jest takie jak na IC-705 (x86-64 zawyza je prawie dwukrotnie) */
static long sys(long n, long a, long b, long c)
{
    static const unsigned char map[61] = { [0] = 3, [1] = 4, [2] = 5, [3] = 6, [8] = 19, [60] = 1 };
    long r;
    __asm__ volatile("int $0x80" : "=a"(r) : "a"((long)map[n]), "b"(a), "c"(b), "d"(c) : "memory");
    return r;
}
#else
static long sys(long n, long a, long b, long c)
{
    long r;
    __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return r;
}
#endif
static void wr(const char *s) { long n = 0; while (s[n]) n++; sys(1, 2, (long)s, n); }

static uint16_t fbm[2][LCD_W * LCD_H];
volatile uint16_t *const plat_fb[2] = { fbm[0], fbm[1] };

/* sterta: duzy statyczny obszar jak RAM radia (ok. 5 MB) */
/* sterty jak na radiu (link.ld): glowna ~4,09 MB, druga 714 KB */
__asm__(".bss\n.globl __heap_start\n.globl __heap_end\n.balign 16\n__heap_start: .skip 4289920\n__heap_end:\n"
        ".globl __heap2_start\n.globl __heap2_end\n.balign 16\n__heap2_start: .skip 731136\n__heap2_end:\n.text\n");

/* ---- karta */
static int imgfd = -1;
static uint16_t reg[0x80];
static uint8_t buf[512];
static int bpos = -1;
static uint16_t *R(uint32_t o) { return &reg[o / 2]; }
static uint32_t vclock = 0;

uint16_t plat_sd_rd16(uint32_t o)
{
    if (o == 0x30) { uint16_t v = (uint16_t)(buf[bpos] | buf[bpos + 1] << 8); bpos += 2; if (bpos >= 512) { *R(0x1C) |= 4; bpos = -1; } return v; }
    return *R(o);
}
uint32_t plat_sd_rd32(uint32_t o) { uint32_t a = plat_sd_rd16(o); uint32_t b = plat_sd_rd16(o); return a | b << 16; }
void plat_sd_wr16(uint32_t o, uint16_t v)
{
    if (o == 0x1C || o == 0x1E) { *R(o) &= v; return; }
    *R(o) = v;
    if (o == 0x00) {
        uint32_t lba = *R(4) | (uint32_t)*R(6) << 16;
        sys(8, imgfd, (long)lba * 512, 0);
        if (sys(0, imgfd, (long)buf, 512) != 512) { *R(0x1C) |= 1; *R(0x1E) |= 0x40; return; }
        bpos = 0; *R(0x1C) |= 1; *R(0x1E) |= 0x0100;
        vclock += 0;                 /* czas odczytu pomijamy */
    }
}

/* ---- czas wirtualny: kazde pytanie o czas to 1 ms */
uint32_t plat_ms(void) { return vclock++; }
void plat_idle_ms(uint32_t ms) { vclock += ms; }

static int shot = 0;
static void save(const char *path)
{
    int fd = (int)sys(2, (long)path, 01 | 0100 | 01000, 0644);
    static char hdr[] = "P6 480 272 255\n";
    sys(1, fd, (long)hdr, sizeof hdr - 1);
    static uint8_t line[LCD_W * 3];
    for (int y = 0; y < LCD_H; y++) {
        for (int x = 0; x < LCD_W; x++) {
            uint16_t c = fbm[0][y * LCD_W + x];
            line[x * 3] = (uint8_t)((c >> 11) << 3); line[x * 3 + 1] = (uint8_t)(((c >> 5) & 63) << 2); line[x * 3 + 2] = (uint8_t)((c & 31) << 3);
        }
        sys(1, fd, (long)line, sizeof line);
    }
    sys(3, fd, 0, 0);
}
void plat_flush_fb(void)
{
    static int n = 0;
    n++;
    /* co ~200 przerysowan zapisz klatke (konsola i gra) */
#ifdef IC_HOST_TITLE
    if (n % 25 == 0 && shot < 300) {
#else
    if (n % 200 == 0 && shot < 60) {
#endif
        char p[32] = "host_out/f000.ppm";
        p[10] = (char)('0' + shot / 100); p[11] = (char)('0' + shot / 10 % 10); p[12] = (char)('0' + shot % 10);
        save(p); shot++;
    }
}
void plat_reset(void)
{
    save("host_out/last.ppm");
    wr("PLAT: restart radia (koniec)\n");
    sys(60, 0, 0, 0);
    for (;;) { }
}

void ic_main(void);
static const char *card;
void _start_c(long *sp)
{
    char **argv = (char **)(sp + 1);
    card = argv[1];
    imgfd = (int)sys(2, (long)card, 0, 0);
    if (imgfd < 0) { wr("brak obrazu karty\n"); sys(60, 1, 0, 0); }
    *R(0xE4) = 1; *R(0x24) = 0; *R(0x1E) = 0x2000; *R(0xD8) = 0x1010;   /* jak na radiu (ic705d04) */
    ic_main();
}
#ifdef __i386__
__asm__(".globl _start\n_start:\n mov %esp, %eax\n and $-16, %esp\n sub $12, %esp\n push %eax\n call _start_c\n hlt\n");
#else
__asm__(".globl _start\n_start:\n mov %rsp, %rdi\n and $-16, %rsp\n call _start_c\n hlt\n");
#endif

/* ---- dzwiek na komputerze: co 2048 ramek (42,7 ms czasu wirtualnego) bufor "zabrany",
 * a jego zawartosc dopisywana do host_out/sound.raw (16 bit, stereo, 48 kHz) */
static int a_fd = -1, a_next = 0; static uint32_t a_t = 0, a_period = 43;
int plat_audio_start(uint32_t *b0, uint32_t *b1, int frames)
{
    (void)b0; (void)b1; a_period = (uint32_t)frames * 1000u / 48000u;
    a_fd = (int)sys(2, (long)"host_out/sound.raw", 01 | 0100 | 01000, 0644);
    a_t = vclock;
    return a_fd < 0 ? -1 : 0;
}
int plat_audio_free(void)
{
    (void)plat_ms();                        /* czas plynie tez w petlach czekania (OPL_Delay) */
    if (vclock - a_t < a_period) return -1;
    a_t += a_period;
    int f = a_next; a_next ^= 1;
    return f;
}
void plat_audio_filled(int idx, uint32_t *buf, int frames)
{
    (void)idx;
    static int16_t out[4096];
    for (int i = 0; i < frames * 2 && i < 4096; i++) out[i] = (int16_t)(buf[i] >> 16);
    sys(1, a_fd, (long)out, frames * 4);
}

/* na komputerze nie ma pokretel */
void ic_input_sample(void) { }

#ifdef __i386__
/* dzielenie 64-bitowe dla wersji 32-bitowej (brak 32-bitowego libgcc) */
typedef unsigned long long u64_t;
static u64_t udm(u64_t n, u64_t d, u64_t *rem)
{
    u64_t q = 0, r = 0;
    for (int i = 63; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) { r -= d; q |= (u64_t)1 << i; }
    }
    if (rem) *rem = r;
    return q;
}
u64_t __udivdi3(u64_t n, u64_t d) { return udm(n, d, 0); }
u64_t __umoddi3(u64_t n, u64_t d) { u64_t r; udm(n, d, &r); return r; }
long long __divdi3(long long n, long long d)
{
    int neg = (n < 0) ^ (d < 0);
    u64_t q = udm(n < 0 ? -(u64_t)n : (u64_t)n, d < 0 ? -(u64_t)d : (u64_t)d, 0);
    return neg ? -(long long)q : (long long)q;
}
long long __moddi3(long long n, long long d)
{
    u64_t r;
    udm(n < 0 ? -(u64_t)n : (u64_t)n, d < 0 ? -(u64_t)d : (u64_t)d, &r);
    return n < 0 ? -(long long)r : (long long)r;
}
#endif
