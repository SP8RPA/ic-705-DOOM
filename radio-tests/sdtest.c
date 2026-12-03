/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* ic705d04 -- test karty SD na zatrzymanym radiu (osobny obraz DOOM, bez APRS i FT8).
 *
 * doom_takeover() (wolane z kafelka, doom_tile.S) NIE WRACA:
 *  1. wylacza przerwania,
 *  2. czysci ekran (oba bufory 0x208AE000 / 0x208EDC00, RGB565, 960 B na linie --
 *     OWNER_REPORTED 2026-11-30, ic705d02/d03),
 *  3. sam, bez fabrycznego sterownika, czyta karte SD przez uklad SDHI0 (0xE804E000)
 *     w trybie odpytywania (bez przerwan i bez DMA).  Uklad rejestrow z fabrycznego
 *     sterownika 0x202CD1F0..: STOP +0x08, SECCNT +0x0A, CC_EXT_MODE +0xD8 (bit 1 = DMA),
 *     dane SD_BUF0 +0x30 (fabryka podaje DMA adres base+0x30); komenda 0x7C12 = CMD18.
 *     Reszta (CMD +0x00, ARG +0x04/+0x06, INFO1 +0x1C, INFO2 +0x1E, CLK +0x24, SIZE +0x26,
 *     ERR +0x2C/+0x2E, HOST_MODE +0xE4) to standardowy uklad tego typu ukladu -- HYPOTHESIS,
 *     ten test ja sprawdza,
 *  4. czyta MBR, sektor startowy FAT, katalog glowny i katalog DOOM, i wypisuje je na ekranie,
 *  5. mierzy predkosc odczytu 128 KB z pliku FREEDOOM1.WAD (licznik cykli procesora),
 *  6. po ok. 30-60 s restartuje radio fabryczna funkcja 0x200780B4.
 * Karta jest tylko CZYTANA -- zadnego zapisu.  Nic tu nie nadaje.
 */
#include <stdint.h>
#include "font8x16.h"

/* fabryka nie zeruje naszej pamieci (C11 budowania): wszystkie zmienne w .data z wartoscia */
#define DATA __attribute__((section(".data")))

#define W 480
#define H 272
#define L2_BASE 0x3FFFF000u
#define RESET 0x200780B4u

#ifdef SDTEST_HOST
extern uint16_t host_fb[2][W * H];
uint16_t host_sd_rd16(uint32_t off);
void host_sd_wr16(uint32_t off, uint16_t v);
uint32_t host_sd_rd32(uint32_t off);
#define FB0 host_fb[0]
#define FB1 host_fb[1]
#define RD16(o) host_sd_rd16(o)
#define WR16(o, v) host_sd_wr16(o, v)
#define RD32(o) host_sd_rd32(o)
#else
#define FB0 ((volatile uint16_t *)0x208AE000u)
#define FB1 ((volatile uint16_t *)0x208EDC00u)
#define SDHI 0xE804E000u
#define RD16(o) (*(volatile uint16_t *)(SDHI + (o)))
#define WR16(o, v) (*(volatile uint16_t *)(SDHI + (o)) = (uint16_t)(v))
#define RD32(o) (*(volatile uint32_t *)(SDHI + (o)))
#endif

enum { SD_CMD = 0x00, SD_ARG0 = 0x04, SD_ARG1 = 0x06, SD_STOP = 0x08, SD_SECCNT = 0x0A,
       SD_INFO1 = 0x1C, SD_INFO2 = 0x1E, SD_CLK = 0x24, SD_SIZE = 0x26, SD_ERR1 = 0x2C,
       SD_ERR2 = 0x2E, SD_BUF0 = 0x30, CC_EXT = 0xD8, HOST_MODE = 0xE4, EXT_SWAP = 0xF0 };

/* ------------------------------------------------------------------ ekran */
DATA static int cx = 0, cy = 0;
DATA static uint16_t fg = 0xFFFF;

static void px(int x, int y, uint16_t c) { FB0[y * W + x] = c; FB1[y * W + x] = c; }

static void cls(void)
{
    for (int i = 0; i < W * H; i++) { FB0[i] = 0; FB1[i] = 0; }
    cx = cy = 0;
}

static void putch(char ch)
{
    if (ch == '\n' || cx >= 60) { cx = 0; cy++; if (ch == '\n') return; }
    if (cy >= 17) return;
    if (ch < 32 || ch > 126) ch = '?';
    const unsigned char *g = font8x16[ch - 32];
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 8; x++)
            px(cx * 8 + x, cy * 16 + y, (g[y] & (0x80 >> x)) ? fg : 0);
    cx++;
}
static void puts_(const char *s) { while (*s) putch(*s++); }
static void hexn(uint32_t v, int n) { while (n--) putch("0123456789ABCDEF"[(v >> (4 * n)) & 15]); }
static void dec(uint32_t v)
{
    char t[11]; int n = 0;
    do t[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n) putch(t[--n]);
}
static void color(uint16_t c) { fg = c; }
#define GREEN 0x07E0
#define RED   0xF800
#define YEL   0xFFE0
#define WHITE 0xFFFF
#define CYAN  0x07FF

#ifndef SDTEST_HOST
static void cache_clean(void)
{
    uintptr_t a, b = 0x208AE000u, e = 0x208EDC00u + W * H * 2;
    for (a = b; a < e; a += 32) __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" ::"r"(a) : "memory");
    __asm__ volatile("dsb" ::: "memory");
    for (a = b; a < e; a += 32) *(volatile uint32_t *)(L2_BASE + 0x7B0) = a;
    *(volatile uint32_t *)(L2_BASE + 0x730) = 0;
    __asm__ volatile("dsb" ::: "memory");
}
static uint32_t cycles(void)
{
    uint32_t c; __asm__ volatile("mrc p15, 0, %0, c9, c13, 0" : "=r"(c)); return c;
}
static void cycles_on(void)
{
    uint32_t v;
    __asm__ volatile("mrc p15, 0, %0, c9, c12, 0" : "=r"(v));
    v |= 1u | 4u;                                    /* E, reset licznika cykli */
    v &= ~8u;                                        /* bez dzielnika /64 */
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 0" ::"r"(v));
    __asm__ volatile("mcr p15, 0, %0, c9, c12, 1" ::"r"(0x80000000u)); /* wlacz CCNT */
}
#else
__attribute__((unused)) static void cache_clean(void) {}
uint32_t host_cycles(void);
static uint32_t cycles(void) { return host_cycles(); }
__attribute__((unused)) static void cycles_on(void) {}
#endif

/* ------------------------------------------------------------------ SD (tylko odczyt) */
DATA static int swapmode = 0;          /* 0 = bez zmian, 1 = zamiana bajtow w slowie 16-bit */
DATA static int wide = 0;              /* 1 = SD_BUF0 czytany 32-bitowo */
DATA static int blockaddr = 0;         /* 1 = karta SDHC/SDXC (adres = numer sektora) */
DATA static uint32_t last_err = 0;

static int wait_bits(uint32_t reg, uint16_t mask, int want_set, uint32_t spins)
{
    while (spins--) {
        uint16_t v = RD16(reg);
        if (reg == SD_INFO2 && (v & 0x807F)) { last_err = 0x20000u | v; return -2; } /* bledy */
        if (want_set ? (v & mask) : !(v & mask)) return 0;
    }
    last_err = 0x10000u | reg;
    return -1;
}

/* Jeden sektor 512 B: CMD17 (pojedynczy blok, odpowiedz automatyczna). */
static int sd_read_raw(uint32_t arg, uint8_t *dst)
{
    WR16(SD_INFO1, 0);                                              /* skasuj stare znaczniki */
    WR16(SD_INFO2, 0);                                              /* (tez bledy poprzedniej proby) */
    for (uint32_t n = 2000000; RD16(SD_INFO2) & 0x4000; )           /* CBSY = 0 */
        if (!--n) { last_err = 0x14000u; return -1; }
    WR16(SD_STOP, 0);
    WR16(SD_SIZE, 512);
    WR16(SD_ARG0, arg & 0xFFFF);
    WR16(SD_ARG1, arg >> 16);
    WR16(SD_CMD, 17);
    if (wait_bits(SD_INFO1, 0x0001, 1, 2000000) < 0) return -2;     /* odpowiedz */
    WR16(SD_INFO1, (uint16_t)~0x0001u);
    if (wait_bits(SD_INFO2, 0x0100, 1, 4000000) < 0) return -3;     /* BRE: dane w buforze */
    WR16(SD_INFO2, (uint16_t)~0x0100u);
    if (wide) {
        for (int i = 0; i < 512; i += 4) {
            uint32_t v = RD32(SD_BUF0);
            dst[i] = (uint8_t)v; dst[i + 1] = (uint8_t)(v >> 8);
            dst[i + 2] = (uint8_t)(v >> 16); dst[i + 3] = (uint8_t)(v >> 24);
        }
    } else {
        for (int i = 0; i < 512; i += 2) {
            uint16_t v = RD16(SD_BUF0);
            dst[i] = (uint8_t)v; dst[i + 1] = (uint8_t)(v >> 8);
        }
    }
    if (wait_bits(SD_INFO1, 0x0004, 1, 2000000) < 0) return -4;     /* koniec dostepu */
    WR16(SD_INFO1, (uint16_t)~0x0004u);
    if (swapmode)
        for (int i = 0; i < 512; i += 2) { uint8_t t = dst[i]; dst[i] = dst[i + 1]; dst[i + 1] = t; }
    return 0;
}

static int sd_read(uint32_t lba, uint8_t *dst)
{
    return sd_read_raw(blockaddr ? lba : lba << 9, dst);
}

/* ------------------------------------------------------------------ FAT (tylko odczyt) */
DATA static uint8_t sec[512] = {1}, fatsec[512] = {1};
DATA static uint32_t part_lba = 0, fat_lba = 0, data_lba = 0, root_clus = 0, root_lba = 0, root_cnt = 0, spc = 1, fat_type = 0;
DATA static uint32_t fat_cached = 0xFFFFFFFFu;

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static int is_bpb(const uint8_t *s)
{
    return s[510] == 0x55 && s[511] == 0xAA && le16(s + 11) == 512 && s[13] && (s[0] == 0xEB || s[0] == 0xE9);
}

static int fat_mount(void)
{
    if (sd_read(0, sec) < 0) return -1;
    if (sec[510] != 0x55 || sec[511] != 0xAA) return -2;
    part_lba = 0;
    if (!is_bpb(sec)) {                                  /* MBR: pierwsza partycja */
        part_lba = le32(sec + 446 + 8);
        uint32_t l = part_lba;
        int ok = 0;
        if (sd_read(l, sec) == 0 && is_bpb(sec)) ok = 1;
        if (!ok && !blockaddr) { blockaddr = 1; if (sd_read(l, sec) == 0 && is_bpb(sec)) ok = 1; }
        if (!ok && blockaddr) { blockaddr = 0; if (sd_read(l, sec) == 0 && is_bpb(sec)) ok = 1; }
        if (!ok) return -3;
    }
    uint32_t rsvd = le16(sec + 14), nfat = sec[16], rootent = le16(sec + 17);
    uint32_t fatsz = le16(sec + 22) ? le16(sec + 22) : le32(sec + 36);
    spc = sec[13];
    fat_lba = part_lba + rsvd;
    root_lba = fat_lba + nfat * fatsz;
    root_cnt = (rootent * 32 + 511) / 512;
    data_lba = root_lba + root_cnt;
    fat_type = rootent ? 16 : 32;
    root_clus = fat_type == 32 ? le32(sec + 44) : 0;
    return 0;
}

static uint32_t clus_lba(uint32_t c) { return data_lba + (c - 2) * spc; }

static uint32_t fat_next(uint32_t c)
{
    uint32_t off = fat_type == 32 ? c * 4 : c * 2;
    uint32_t l = fat_lba + off / 512;
    if (l != fat_cached) { if (sd_read(l, fatsec) < 0) return 0x0FFFFFFFu; fat_cached = l; }
    if (fat_type == 32) return le32(fatsec + off % 512) & 0x0FFFFFFFu;
    uint32_t v = le16(fatsec + off % 512);
    return v >= 0xFFF8 ? 0x0FFFFFFFu : v;
}

typedef struct { char name[13]; uint8_t attr; uint32_t clus, size; } dent_t;

/* Przejdz katalog (clus = 0 -> stary katalog glowny FAT16).  cb zwraca 1, zeby przerwac. */
static int dir_walk(uint32_t clus, int (*cb)(const dent_t *, void *), void *ctx)
{
    uint32_t c = clus, n = 0;
    for (;;) {
        uint32_t base = c ? clus_lba(c) : root_lba, cnt = c ? spc : root_cnt;
        for (uint32_t s = 0; s < cnt; s++) {
            if (sd_read(base + s, sec) < 0) return -1;
            for (int e = 0; e < 512; e += 32) {
                const uint8_t *p = sec + e;
                if (p[0] == 0) return 0;
                if (p[0] == 0xE5 || p[11] == 0x0F || (p[11] & 0x08)) continue;
                dent_t d; int k = 0;
                for (int i = 0; i < 8 && p[i] != ' '; i++) d.name[k++] = (char)p[i];
                if (p[8] != ' ') { d.name[k++] = '.'; for (int i = 8; i < 11 && p[i] != ' '; i++) d.name[k++] = (char)p[i]; }
                d.name[k] = 0;
                d.attr = p[11];
                d.clus = (uint32_t)le16(p + 20) << 16 | le16(p + 26);
                d.size = le32(p + 28);
                if (cb(&d, ctx)) return 1;
                if (++n > 4000) return 0;
            }
        }
        if (!c) return 0;
        c = fat_next(c);
        if (c < 2 || c >= 0x0FFFFFF8u) return 0;
    }
}

static int streq(const char *a, const char *b)
{
    if (*b == '*') {                                     /* "*.WAD" = dowolna nazwa z tym koncem */
        int la = 0, lb = 0; while (a[la]) la++; while (b[lb]) lb++;
        if (la < lb - 1) return 0;
        a += la - (lb - 1); b++;
    }
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

typedef struct { const char *want; dent_t found; int ok; int shown; int show; } find_t;

static int find_cb(const dent_t *d, void *v)
{
    find_t *f = v;
    if (f->show && f->shown < f->show) {
        color(d->attr & 0x10 ? CYAN : WHITE);
        puts_("  "); puts_(d->name);
        if (d->attr & 0x10) puts_("/");
        else { puts_("  "); dec(d->size); puts_(" B"); }
        putch('\n');
        f->shown++;
    }
    if (f->want && streq(d->name, f->want)) { f->found = *d; f->ok = 1; }
    return 0;
}

/* ------------------------------------------------------------------ test */
__attribute__((unused)) static void wait_long(void)
{
    for (volatile uint32_t i = 0; i < 40000000u; i++) { }
}

void sdtest_run(void)
{
    cls();
    color(YEL); puts_("IC-705 DOOM  test karty SD (tylko odczyt)\n");
    color(WHITE);
    uint16_t hm = RD16(HOST_MODE), clk = RD16(SD_CLK), cc = RD16(CC_EXT), sw = RD16(EXT_SWAP);
    puts_("HOST "); hexn(hm, 4); puts_(" CLK "); hexn(clk, 4); puts_(" EXT "); hexn(cc, 4);
    puts_(" SWAP "); hexn(sw, 4); puts_(" I2 "); hexn(RD16(SD_INFO2), 4); putch('\n');

    WR16(CC_EXT, cc & ~2u);                  /* bez DMA -- dane czyta procesor */
    wide = (hm & 1) ? 1 : 0;
    if (!(clk & 0x0100)) {                   /* zegar karty wylaczony: wlacz (dzielnik bez zmian) */
        wait_bits(SD_INFO2, 0x2000, 1, 2000000);
        WR16(SD_CLK, clk | 0x0100);
    }

    /* sektor 0 z wykryciem kolejnosci bajtow */
    int r = sd_read(0, sec);
    if (r == 0 && sec[510] == 0xAA && sec[511] == 0x55) { swapmode = 1; r = sd_read(0, sec); }
    if (r < 0) {
        color(RED); puts_("BLAD odczytu sektora 0: "); dec((uint32_t)-r);
        puts_("  kod "); hexn(last_err, 5); puts_(" E1 "); hexn(RD16(SD_ERR1), 4);
        puts_(" E2 "); hexn(RD16(SD_ERR2), 4); putch('\n');
        return;
    }
    puts_("sektor 0: "); for (int i = 0; i < 8; i++) { hexn(sec[i], 2); putch(' '); }
    puts_(".. "); hexn(sec[510], 2); hexn(sec[511], 2);
    puts_(wide ? " 32b" : " 16b"); puts_(swapmode ? " zamiana" : ""); putch('\n');

    r = fat_mount();
    if (r < 0) { color(RED); puts_("BLAD FAT "); dec((uint32_t)-r); puts_(" kod "); hexn(last_err, 5); putch('\n'); return; }
    color(GREEN);
    puts_("FAT"); dec(fat_type); puts_(blockaddr ? " SDHC" : " SDSC"); puts_(" partycja "); dec(part_lba);
    puts_(" klaster "); dec(spc * 512 / 1024); puts_(" KB\n");

    color(YEL); puts_("katalog glowny:\n");
    find_t f = { "DOOM", { {0}, 0, 0, 0 }, 0, 0, 5 };
    dir_walk(root_clus, find_cb, &f);
    if (!f.ok || !(f.found.attr & 0x10)) { color(RED); puts_("brak folderu DOOM\n"); return; }

    color(YEL); puts_("DOOM:\n");
    find_t g = { "*.WAD", { {0}, 0, 0, 0 }, 0, 0, 4 };
    dir_walk(f.found.clus, find_cb, &g);
    if (!g.ok) { color(RED); puts_("brak pliku .WAD w folderze DOOM\n"); return; }

    /* 128 KB z poczatku pliku, po klastrach, z pomiarem czasu */
    uint32_t c = g.found.clus, n = 0, t0 = cycles();
    char hdr[4] = {0, 0, 0, 0};
    while (n < 256 && c >= 2 && c < 0x0FFFFFF8u) {
        for (uint32_t s = 0; s < spc && n < 256; s++, n++) {
            if (sd_read(clus_lba(c) + s, sec) < 0) { color(RED); puts_("BLAD odczytu pliku\n"); return; }
            if (n == 0) for (int i = 0; i < 4; i++) hdr[i] = (char)sec[i];
        }
        c = fat_next(c);
    }
    uint32_t dt = cycles() - t0;
    color(hdr[0] == 'I' && hdr[1] == 'W' ? GREEN : RED);
    puts_("WAD naglowek: "); for (int i = 0; i < 4; i++) putch(hdr[i] >= 32 ? hdr[i] : '?');
    puts_("  "); dec(n / 2); puts_(" KB w "); dec(dt >> 10); puts_(" k cykli\n");
    if (dt) { puts_("predkosc przy 400 MHz: ok. "); dec(n * 200000u / (dt / 1000u + 1u));   /* KB/s = n*0.5 KB * 400e6 / dt; bez dzielenia 64-bit */ puts_(" KB/s\n"); }
    color(GREEN); puts_("KARTA SD DZIALA BEZ FABRYCZNEGO PROGRAMU\n");
}

#ifndef SDTEST_HOST
void doom_takeover(void)
{
    __asm__ volatile("cpsid if" ::: "memory");
    cycles_on();
    sdtest_run();
    color(WHITE); puts_("restart za chwile...");
    cache_clean();
    for (int round = 0; round < 40; round++) { cache_clean(); wait_long(); }
    ((void (*)(void))RESET)();
    for (;;) { }
}
#endif
