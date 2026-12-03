/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Konsola tekstowa 60x17 na ekranie radia (font 8x16), z przewijaniem.
 * Wyswietla komunikaty startowe Dooma, jak DOS-owy Doom przy uruchamianiu. */
#include "plat.h"
#include "font8x16.h"

#define COLS 60
#define ROWS 17
static char txt[ROWS][COLS];
static uint16_t col[ROWS][COLS];
static int cx = 0, cy = 0;
static uint16_t fg = 0xFFFF;

void con_color(uint16_t c) { fg = c; }

static void draw_cell(int r, int c)
{
    char ch = txt[r][c];
    if (ch < 32 || ch > 126) ch = ' ';
    const unsigned char *g = font8x16[ch - 32];
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 8; x++) {
            uint16_t v = (g[y] & (0x80 >> x)) ? col[r][c] : 0;
            int o = (r * 16 + y) * LCD_W + c * 8 + x;
            plat_fb[0][o] = v; plat_fb[1][o] = v;
        }
    }
}

int con_visible = 1;          /* 0 = gra zajmuje ekran: tekst tylko w pamieci (bledy pokaze ic_halt) */

void con_show(void)
{
    if (!con_visible) return;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) draw_cell(r, c);
    plat_flush_fb();
}

void con_init(void)
{
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) { txt[r][c] = ' '; col[r][c] = fg; }
    for (int i = 0; i < LCD_W * LCD_H; i++) { plat_fb[0][i] = 0; plat_fb[1][i] = 0; }
    cx = cy = 0;
}

static void newline(void)
{
    cx = 0;
    if (++cy < ROWS) return;
    for (int r = 1; r < ROWS; r++) for (int c = 0; c < COLS; c++) { txt[r - 1][c] = txt[r][c]; col[r - 1][c] = col[r][c]; }
    for (int c = 0; c < COLS; c++) txt[ROWS - 1][c] = ' ';
    cy = ROWS - 1;
}

void con_putc(char c)
{
    if (c == '\n') { newline(); return; }
    if (c == '\r') { cx = 0; return; }
    if (c == '\t') c = ' ';
    if (cx >= COLS) newline();
    txt[cy][cx] = c; col[cy][cx] = fg; cx++;
}

void con_puts(const char *s) { while (*s) con_putc(*s++); }

void con_goto(int r) { cx = 0; cy = r < 0 ? 0 : r >= ROWS ? ROWS - 1 : r; }
