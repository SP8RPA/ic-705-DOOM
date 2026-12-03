/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Doom na IC-705: polaczenie doomgeneric z radiem (ekran, czas, wyjscie).
 * Ekran 320x200 Dooma skalowany do 435x272 (proporcje zachowane), RGB565.
 * Sterowania jeszcze nie ma: gra pokazuje swoje dema z ekranu tytulowego. */
#include "doomgeneric.h"
#include "doomkeys.h"
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef IC_RUN_MINUTES
#define IC_RUN_MINUTES 3                 /* bez klawiszy: po tylu minutach restart radia */
#endif

size_t ic_heap_free(void);

static uint16_t pal565[256];
static int first = 1;
static int autopilot = 0;
static uint32_t frames = 0, t_start = 0;

void DG_Init(void) { }
void ic_sound_pump(void);
void ic_sound_start(void);

void DG_DrawFrame(void)
{
    ic_sound_pump();
    const int ow = 435, oh = 272, ox = (LCD_W - ow) / 2;
    static uint16_t xs[435];
    static int ys[272];
    if (first) {
        for (int i = 0; i < LCD_W * LCD_H; i++) { plat_fb[0][i] = 0; plat_fb[1][i] = 0; }
        for (int x = 0; x < ow; x++) xs[x] = (uint16_t)(x * DOOMGENERIC_RESX / ow);
        for (int y = 0; y < oh; y++) ys[y] = y * DOOMGENERIC_RESY / oh;
        first = 0; t_start = plat_ms();
        extern int con_visible; con_visible = 0;     /* komunikaty Dooma nie zamazuja gry */
    }
    /* obraz gry 8-bit (CMAP256, 64 KB zamiast 256 KB) + paleta przeliczana na RGB565 */
    {
        struct ic_color { uint8_t b, g, r, a; };
        extern int palette_changed;            /* boolean silnika (enum = int) */
        extern struct ic_color colors[256];
        if (palette_changed) {
            for (int i = 0; i < 256; i++)
                pal565[i] = (uint16_t)(((colors[i].r & 0xF8) << 8) | ((colors[i].g & 0xFC) << 3) | (colors[i].b >> 3));
            palette_changed = 0;
        }
    }
    void ic_input_sample(void);
    for (int y = 0; y < oh; y++) {
        if (!(y & 7)) ic_input_sample();                 /* pokretla probkowane tez przy kopiowaniu */
        const uint8_t *src = DG_ScreenBuffer + ys[y] * DOOMGENERIC_RESX;
        volatile uint16_t *d0 = plat_fb[0] + y * LCD_W + ox, *d1 = plat_fb[1] + y * LCD_W + ox;
        for (int x = 0; x < ow; x++) {
            uint16_t c = pal565[src[xs[x]]];
            d0[x] = c; d1[x] = c;
        }
    }
    plat_flush_fb();
    frames++;
    if (autopilot && plat_ms() - t_start > IC_RUN_MINUTES * 60000u) {
        char b[96];
        uint32_t s = (plat_ms() - t_start) / 1000;
        snprintf(b, sizeof b, "demo end: %u frames in %u s (%u fps)", (unsigned)frames, (unsigned)s,
                 (unsigned)(s ? frames / s : 0));
        void ic_halt(const char *why) __attribute__((noreturn));
        ic_halt(b);
    }
}

void DG_SleepMs(uint32_t ms)
{
    uint32_t t = plat_ms();
    do ic_sound_pump(); while (plat_ms() - t < ms);
}
uint32_t DG_GetTicksMs(void) { return plat_ms(); }
/* Autopilot zamiast klawiszy (sterowania jeszcze nie ma): Freedoom nie ma dem zgodnych
 * z oryginalnym silnikiem, wiec gra startuje od razu na mapie E1M1, a "gracz" chodzi sam:
 * naprzod, skret, strzal, uzyj (drzwi i odrodzenie po smierci). */
static const struct { uint16_t ms; uint8_t key; } pilot[] = {
    {2200, KEY_UPARROW}, {450, KEY_RIGHTARROW}, {120, KEY_FIRE}, {300, 0}, {120, KEY_FIRE},
    {1600, KEY_UPARROW}, {150, KEY_USE}, {700, KEY_LEFTARROW}, {1800, KEY_UPARROW},
    {120, KEY_FIRE}, {250, 0}, {120, KEY_FIRE}, {150, KEY_USE}, {900, KEY_RIGHTARROW},
    {2500, KEY_UPARROW}, {150, KEY_USE}, {350, KEY_LEFTARROW}, {120, KEY_FIRE},
};
#ifndef IC_HOST
int ic_input_get(int *pressed, unsigned char *key);
void ic_input_init(void);
#endif
#ifdef IC_HOST_TITLE
/* komputer: skrypt menu jak u wlasciciela -- Esc, Enter, w dol/gore, Enter */
static const struct { uint32_t t; uint8_t k; uint8_t p; } menu_script[] = {
    {3000, KEY_ESCAPE, 1}, {3100, KEY_ESCAPE, 0}, {4000, KEY_DOWNARROW, 1}, {4100, KEY_DOWNARROW, 0},
    {4600, KEY_DOWNARROW, 1}, {4700, KEY_DOWNARROW, 0}, {5200, KEY_UPARROW, 1}, {5300, KEY_UPARROW, 0},
    {5800, KEY_UPARROW, 1}, {5900, KEY_UPARROW, 0}, {6500, KEY_ENTER, 1}, {6600, KEY_ENTER, 0},
    {7500, KEY_DOWNARROW, 1}, {7600, KEY_DOWNARROW, 0}, {8200, KEY_ENTER, 1}, {8300, KEY_ENTER, 0},
    {9200, KEY_DOWNARROW, 1}, {9300, KEY_DOWNARROW, 0}, {9800, KEY_DOWNARROW, 1}, {9900, KEY_DOWNARROW, 0},
    {0, 0, 0}};
#endif
int DG_GetKey(int *pressed, unsigned char *key)
{
    ic_sound_pump();
#ifdef IC_HOST_TITLE
    static int ms = 0;
    if (menu_script[ms].t && t_start && plat_ms() - t_start >= menu_script[ms].t) {
        *pressed = menu_script[ms].p; *key = menu_script[ms].k; ms++; return 1;
    }
    return 0;
#endif
#ifndef IC_HOST
    if (!autopilot) return ic_input_get(pressed, key);
#endif
    if (!autopilot) return 0;
    static unsigned step = 0; static uint32_t until = 0; static int down = 0; static uint8_t cur = 0;
    uint32_t now = plat_ms();
    if (!t_start) return 0;                       /* najpierw pierwsza klatka */
    if (down && now >= until) { down = 0; if (cur) { *pressed = 0; *key = cur; return 1; } }
    if (!down) {
        const unsigned n = sizeof pilot / sizeof pilot[0];
        cur = pilot[step % n].key; until = now + pilot[step % n].ms; step++; down = 1;
        if (cur) { *pressed = 1; *key = cur; return 1; }
    }
    return 0;
}
void DG_SetWindowTitle(const char *t) { (void)t; }

/* wspolny start: radio (crt0.S) i komputer (plat_host.c) wolaja ic_main() */
void ic_main(void)
{
    con_init();
    con_color(0xFFE0);
    con_puts("IC-705 DOOM  (doomgeneric + Freedoom)\n");
    con_puts("Modified firmware by SP8RPA\n");
    con_puts("Version 0.6 (2026-12-03): bigger maps, safe memory\n");
    con_color(0xFFFF);
    con_show();
    if (sd_init() < 0) { printf("SD card ERROR (code %x)\n", (unsigned)sd_last_err); exit(1); }
    if (fat_mount() < 0) { printf("FAT ERROR (code %x)\n", (unsigned)sd_last_err); exit(2); }
    /* najpierw klasyczny Doom (pelny, potem shareware), Freedoom na koncu */
    static const char *const names[] = { "DOOM/DOOM.WAD", "DOOM/DOOM1.WAD", "DOOM/DOOM2.WAD", "DOOM/FREEDOOM1.WAD", "DOOM/FREEDOOM2.WAD" };
    const char *iwad = NULL;
    for (unsigned i = 0; i < sizeof names / sizeof names[0] && !iwad; i++) {
        FILE *f = fopen(names[i], "rb");
        if (f) { iwad = names[i]; fclose(f); }
    }
    if (!iwad) { printf("no game file (WAD) in the DOOM folder\n"); exit(3); }
    size_t freeb = ic_heap_free();
    static char mbs[8] = "0";                           /* -mb nieuzywane: strefa = ic_zone_alloc() */
    printf("game file: %s, free memory %u KB\n", iwad, (unsigned)(freeb / 1024));
    ic_sound_start();
    static char *argv[] = { "doom", "-iwad", NULL, "-mb", NULL, "-warp", "1", "1", "-skill", "2", NULL };
    argv[2] = (char *)iwad;
    argv[4] = mbs;
    /* klasyczny Doom: ekran tytulowy i jego wlasne dema (zgodne z tym silnikiem);
       Freedoom: jego dema sa z innej wersji, wiec od razu mapa E1M1 i autopilot */
#ifdef IC_HOST_TITLE
    autopilot = 0; doomgeneric_Create(5, argv);         /* komputer: ekran tytulowy jak na radiu */
#elif defined(IC_HOST)
    autopilot = strstr(iwad, "FREEDOOM") != NULL;      /* komputer: bez klawiszy, autopilot */
    doomgeneric_Create(autopilot ? 10 : 5, argv);
#else
    autopilot = 0;                                      /* radio: sterowanie z panelu */
    ic_input_init();
    con_color(0x07FF);
    printf("CONTROLS:\n MAIN DIAL = turn   PBT = forward/back (menu: up/down)\n"
           " MULTI = strafe   FUNCTION = fire   M.SCOPE = open/use\n"
           " MENU/EXIT = game menu   QUICK = select/confirm\n"
           " XFC/MPAD = forward/back   SCAN = use   RIT = fire\n"
           " AUTO TUNE/SPEECH = weapon   VOX = map   CALL = run\n"
           " quit: MENU -> Quit Game -> QUICK (the radio restarts)\n");
    con_color(0xFFFF);
    plat_idle_ms(6000);
    doomgeneric_Create(5, argv);                        /* ekran tytulowy, gra z menu */
    { extern int key_prevweapon, key_nextweapon; key_prevweapon = '['; key_nextweapon = ']'; }
#endif
    for (;;) doomgeneric_Tick();
}

void ic_halt(const char *why)
{
    extern int con_visible; con_visible = 1;
    con_color(0xF800);                   /* tekst konsoli zostal w pamieci: bledy Dooma widac nad nim */
    con_putc('\n');
    con_puts(why);
    con_color(0xFFFF);
    con_puts("\n\nradio restarts in about 15 s...\n");
    con_show();
    plat_idle_ms(15000);
    plat_reset();
}

/* wolane z crt0.S przy bledzie procesora (tryb ABT/UND, przerwania wylaczone) */
void ic_fault(uint32_t kind, uint32_t lr, uint32_t dfar, uint32_t dfsr)
{
    static const char *const names[8] = { "reset", "undefined instruction", "SVC", "prefetch abort",
                                           "data abort", "?", "IRQ", "FIQ" };
    char b[160];
    snprintf(b, sizeof b, "CPU FAULT: %s\nLR %08X  DFAR %08X  DFSR %08X", names[kind & 7],
             (unsigned)lr, (unsigned)dfar, (unsigned)dfsr);
    ic_halt(b);
}
