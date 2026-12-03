/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root.
 *
 * Interfejs miedzy silnikiem Dooma a platforma (radiem). Napisany od nowa dla tego
 * projektu; zastepuje plik doomgeneric.h z repozytorium doomgeneric. */
#ifndef IC705_DOOMGENERIC_H
#define IC705_DOOMGENERIC_H
#include <stdint.h>
#include <stdlib.h>

#ifndef DOOMGENERIC_RESX
#define DOOMGENERIC_RESX 320
#endif
#ifndef DOOMGENERIC_RESY
#define DOOMGENERIC_RESY 200
#endif

#ifdef CMAP256
typedef uint8_t pixel_t;
#else
typedef uint32_t pixel_t;           /* 0x00RRGGBB */
#endif

extern pixel_t *DG_ScreenBuffer;    /* klatka gry, DOOMGENERIC_RESX x DOOMGENERIC_RESY */

void doomgeneric_Create(int argc, char **argv);   /* start silnika (w d_main.c dalej) */
void doomgeneric_Tick(void);                      /* jedna klatka gry (d_main.c) */

/* dostarcza platforma (doomgeneric_ic705.c) */
void DG_Init(void);
void DG_DrawFrame(void);
void DG_SleepMs(uint32_t ms);
uint32_t DG_GetTicksMs(void);
int DG_GetKey(int *pressed, unsigned char *key);
void DG_SetWindowTitle(const char *title);
#endif
