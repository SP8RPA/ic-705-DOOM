/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Sterowanie Dooma na IC-705: klawisze panelu (ramki FC 33 b1 b2 FE od procesora panelu
 * przedniego, OWNER_REPORTED 2026-11-30 film 17168) i trzy pokretla.
 *
 * Bity klawiszy (b1 = starszy bajt, b2 = mlodszy), z filmu -- polozenie palca w chwili ramki:
 *   b1 08 MENU      b1 80 FUNCTION   b2 01 M.SCOPE  b2 02 QUICK   b2 04 EXIT
 *   b2 10 AUTO TUNE b2 08 SPEECH     b1 20 VOX/BK-IN  b1 40 CALL/DR
 *   b1 04 RIT, b2 40 / 80 / 20 = XFC / MPAD / SCAN (kolejnosc prawej kolumny: HYPOTHESIS)
 * Pokretla: strojenie = MTU1 TCNT (0xFCFF0386), MULTI = P8.10/11, PBT = P8.0/1 (kwadratura).
 * Wlasciciel 2026-11-30 (po pierwszej grze): "zamien pbt z multi" -- PBT chodzi, MULTI krok w bok.
 *
 * Przypisanie w grze:
 *   strojenie  -> obrot w lewo/prawo        PBT -> naprzod/wstecz (w menu: gora/dol)
 *   MULTI      -> krok w bok                FUNCTION -> strzal     M.SCOPE -> otworz/uzyj
 *   MENU, EXIT -> menu gry (Esc)            QUICK -> Enter i 'y' (wybor, potwierdzenie)
 *   XFC -> naprzod, MPAD -> wstecz, SCAN -> uzyj, RIT -> strzal (prawa kolumna, trzymanie)
 *   AUTO TUNE / SPEECH -> poprzednia / nastepna bron     VOX -> mapa   CALL -> bieg
 */
#include "plat.h"
#include "doomkeys.h"
#include <string.h>

#define R16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define R8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define W32(a, v) (*(volatile uint32_t *)(uintptr_t)(a) = (v))
#define SCIF3 0xE8008800u

static void fdelay(unsigned n) { while (n--) for (volatile unsigned k = 64; k; k--) { } }
static int p54(void) { return (R16(0xFCFE3214u) >> 4) & 1; }

static int front_frame(uint8_t *out, int max)
{
    int t = 20;
    while (p54() && t) { fdelay(10); t--; }
    if (!t) return 0;
    W32(0xFCFE3114u, 0x00080000u);
    fdelay(50);
    R16(SCIF3 + 0x08) = 0x10;
    int n = 0;
    uint32_t idle = 0;
    while (n < max && idle < 3000000u) {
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
    W32(0xFCFE3114u, 0x00080008u);
    return n ? n : -1;
}

/* wirtualne klawisze Dooma: stan "trzymany do" (ms) albo trzymany przez klawisz panelu */
enum { V_FWD, V_BACK, V_LEFT, V_RIGHT, V_SLEFT, V_SRIGHT, V_FIRE, V_USE, V_ESC, V_ENTER,
       V_WPREV, V_WNEXT, V_MAP, V_RUN, V_YES, V_N };
static const unsigned char vkey[V_N] = { KEY_UPARROW, KEY_DOWNARROW, KEY_LEFTARROW, KEY_RIGHTARROW,
    KEY_STRAFE_L, KEY_STRAFE_R, KEY_FIRE, KEY_USE, KEY_ESCAPE, KEY_ENTER, '[', ']', KEY_TAB, KEY_RSHIFT, 'y' };
static uint32_t until[V_N];
static uint8_t held[V_N], sent[V_N];
static uint16_t panel = 0;
static uint16_t m1_last;
static unsigned q_multi, q_pbt;
static int acc_turn = 0, acc_multi = 0, acc_pbt = 0;

static const struct { uint16_t bit; uint8_t v; } keymap[] = {
    { 0x8000, V_FIRE }, { 0x0001, V_USE }, { 0x0800, V_ESC }, { 0x0004, V_ESC }, { 0x0002, V_ENTER }, { 0x0002, V_YES },
    { 0x0040, V_FWD }, { 0x0080, V_BACK }, { 0x0020, V_USE }, { 0x0400, V_FIRE },
    { 0x0010, V_WPREV }, { 0x0008, V_WNEXT }, { 0x2000, V_MAP }, { 0x4000, V_RUN },
};

void ic_input_init(void)
{
    static const uint32_t regs[] = { 0xFCFE3314u, 0xFCFE3414u, 0xFCFE7114u, 0xFCFE3514u,
                                     0xFCFE3614u, 0xFCFE3A14u, 0xFCFE7214u };
    for (unsigned i = 0; i < sizeof regs / sizeof regs[0]; i++) R16(regs[i]) = (uint16_t)(R16(regs[i]) & ~8u);
    W32(0xFCFE3114u, 0x00080008u);
    m1_last = R16(0xFCFF0386u);
    uint16_t p8 = R16(0xFCFE3220u);
    q_pbt = p8 & 3; q_multi = (p8 >> 10) & 3;
}

static const int8_t qd[16] = { 0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0 };
static int dir_multi = 1, dir_pbt = 1;   /* ostatni kierunek: przy przeskoku o 2 stany liczymy 2 kroki */

static int quad_step(unsigned *q, unsigned n, int *dir)
{
    unsigned o = *q;
    if (o == n) return 0;
    *q = n;
    int d = qd[o << 2 | n];
    if (d) { *dir = d; return d; }
    return 2 * *dir;                     /* 00<->11 albo 01<->10: zgubiony stan, ten sam kierunek */
}

/* Probkowanie pokretel PBT i MULTI (wejscia P8, bez przerwan).  Wolane bardzo czesto:
 * z petli rysowania silnika (r_segs/r_plane/r_things), z kopiowania ekranu i z miksera
 * dzwieku -- wczesniej tylko raz na klatke, przez co szybkie krecenie gubilo kroki
 * (zgloszenie wlasciciela 03.12: "pbt gubi kroki"). */
void ic_input_sample(void)
{
    uint16_t p8 = R16(0xFCFE3220u);
    /* zamiana wg wlasciciela: PBT -> ruch (acc_multi), MULTI -> krok w bok (acc_pbt) */
    acc_pbt += quad_step(&q_multi, (p8 >> 10) & 3, &dir_multi);
    acc_multi += quad_step(&q_pbt, p8 & 3, &dir_pbt);
}

static void hold_steps(int *acc, int vplus, int vminus, uint32_t ms_per_step, uint32_t max_ms, uint32_t now)
{
    int a = *acc;
    if (!a) return;
    *acc = 0;
    int v = a > 0 ? vplus : vminus, o = a > 0 ? vminus : vplus;
    uint32_t base = until[v] > now ? until[v] : now;
    uint32_t t = base + ms_per_step * (uint32_t)(a > 0 ? a : -a);
    if (t > now + max_ms) t = now + max_ms;
    until[v] = t; until[o] = 0;
}

static void poll(void)
{
    uint8_t fr[16];
    int n = front_frame(fr, 16);
    if (n >= 5 && fr[0] == 0xFC && fr[1] == 0x33 && fr[4] == 0xFE) panel = (uint16_t)(fr[2] << 8 | fr[3]);
    uint16_t m1 = R16(0xFCFF0386u);
    acc_turn += (int16_t)(m1 - m1_last); m1_last = m1;
    ic_input_sample();

    uint32_t now = plat_ms();
    /* pokretla -> czas trzymania klawisza (kierunki: do sprawdzenia, latwo odwrocic) */
    if (acc_turn >= 4)  { until[V_RIGHT] = now + 40u * (uint32_t)(acc_turn / 4); until[V_LEFT] = 0; acc_turn %= 4; }
    if (acc_turn <= -4) { until[V_LEFT] = now + 40u * (uint32_t)(-acc_turn / 4); until[V_RIGHT] = 0; acc_turn = -(-acc_turn % 4); }
    if (until[V_RIGHT] > now + 400) until[V_RIGHT] = now + 400;
    if (until[V_LEFT] > now + 400) until[V_LEFT] = now + 400;
    /* kazdy krok pokretla przedluza ruch (zamiast 250 ms co 2 kroki): ciagle krecenie =
     * ciagly marsz, zmiana kierunku od razu przerywa ruch w druga strone */
    hold_steps(&acc_multi, V_FWD, V_BACK, 70, 400, now);
    hold_steps(&acc_pbt, V_SRIGHT, V_SLEFT, 60, 350, now);

    memset(held, 0, sizeof held);
    for (unsigned i = 0; i < sizeof keymap / sizeof keymap[0]; i++) if (panel & keymap[i].bit) held[keymap[i].v] = 1;
    for (int v = 0; v < V_N; v++) if (until[v] > now) held[v] = 1;
}

/* jeden ruch klawisza na wywolanie, jak chce doomgeneric */
int ic_input_get(int *pressed, unsigned char *key)
{
    static uint32_t lastpoll = 0;
    uint32_t now = plat_ms();
    if (now != lastpoll) { poll(); lastpoll = now; }
    for (int v = 0; v < V_N; v++) {
        if (held[v] != sent[v]) {
            sent[v] = held[v];
            *pressed = held[v]; *key = vkey[v];
            return 1;
        }
    }
    return 0;
}
