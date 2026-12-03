/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root.
 *
 * Start silnika: zapamietuje argumenty, przydziela bufor klatki, uruchamia platforme
 * i petle gry. Napisany od nowa; zastepuje doomgeneric.c z repozytorium doomgeneric. */
#include <stdlib.h>
#include "doomgeneric.h"

extern int myargc;          /* m_argv.c */
extern char **myargv;
void M_FindResponseFile(void);
void D_DoomMain(void);

pixel_t *DG_ScreenBuffer;

void doomgeneric_Create(int argc, char **argv)
{
    myargc = argc;
    myargv = argv;
    M_FindResponseFile();
    DG_ScreenBuffer = malloc(sizeof(pixel_t) * DOOMGENERIC_RESX * DOOMGENERIC_RESY);
    DG_Init();
    D_DoomMain();
}
