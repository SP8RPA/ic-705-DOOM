/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* ic705d02 -- okno "VDC INFO" dla osobnego obrazu DOOM.
 * Ta sama nazwa funkcji co memdiag.c (memdiag_measure/count/line/title), zeby uzyc
 * bez zmian okna z mem_win.S i tytulu QUICK MENU z mem_diag.S.
 * Czyta (tylko odczyt) rejestry warstw graficznych ukladu ekranu VDC5:
 * kolejnosc warstw z fabrycznej tablicy adresow rejestrow 0x2030CB08..:
 * GR0=+0x200, GR1=+0x900, GR2=+0x300, GR3=+0x380 od bazy kanalu (0xFCFF7400 / 0xFCFF9400).
 * Dla kazdej warstwy: FLM2 (+0x0C, adres pamieci obrazu), FLM3 (+0x10), FLM6 (+0x1C,
 * format i szerokosc), AB1 (+0x20, wlaczenie warstwy).  Nic nie zapisuje, nic nie nadaje.
 */
#include <stdint.h>
#define DATA __attribute__((section(".data")))
#ifdef VDCDIAG_HOST
uint32_t host_read(uint32_t a);
#define RD(a) host_read(a)
#else
#define RD(a) (*(volatile const uint32_t *)(uintptr_t)(a))
#endif

static const uint32_t ch[2] = { 0xFCFF7400u, 0xFCFF9400u };
static const uint16_t gro[4] = { 0x200, 0x900, 0x300, 0x380 };

typedef struct { uint32_t flm2, flm3, flm6, ab1; } layer_t;
DATA static layer_t L[8] = { {0, 0, 0, 0} };
DATA static uint32_t measures = 0;
DATA static uint32_t opens = 0;

static char *hex(char *o, uint32_t v, int n)
{
    for (int i = (n - 1) * 4; i >= 0; i -= 4) *o++ = "0123456789ABCDEF"[(v >> i) & 15];
    return o;
}

void memdiag_measure(void)
{
    for (int c = 0; c < 2; c++)
        for (int g = 0; g < 4; g++) {
            uint32_t b = ch[c] + gro[g];
            layer_t *l = &L[c * 4 + g];
            l->flm2 = RD(b + 0x0C); l->flm3 = RD(b + 0x10);
            l->flm6 = RD(b + 0x1C); l->ab1 = RD(b + 0x20);
        }
    measures++;
}

uint32_t memdiag_count(void) { return measures; }

/* wiersz k (0..6): warstwa k (0..6 = C0G0..C0G3, C1G0..C1G2), <= 34 znaki:
 * "0G0 aaaaaaaa ffffffff 6666666 E3" */
int memdiag_line(int k, char *o)
{
    char *s = o;
    if (k < 0 || k > 6) return 0;
    layer_t *l = &L[k];
    *o++ = (char)('0' + k / 4); *o++ = 'G'; *o++ = (char)('0' + k % 4); *o++ = ' ';
    o = hex(o, l->flm2, 8); *o++ = ' ';
    o = hex(o, l->flm3, 8); *o++ = ' ';
    o = hex(o, l->flm6, 8); *o++ = ' ';
    *o++ = 'E'; o = hex(o, l->ab1, 1);
    *o = 0;
    return (int)(o - s);
}

/* tytul QUICK MENU: na zmiane warstwa C1G3 i pelne AB1 warstw kanalu 0 */
void memdiag_title(char *o)
{
    memdiag_measure();
    if (opens++ & 1) {
        const char *t = "1G3 "; while (*t) *o++ = *t++;
        o = hex(o, L[7].flm2, 8); *o++ = ' '; o = hex(o, L[7].flm6, 8);
    } else {
        const char *t = "AB1 "; while (*t) *o++ = *t++;
        for (int g = 0; g < 4; g++) { o = hex(o, L[g].ab1, 4); *o++ = ' '; }
    }
    *o = 0;
}
