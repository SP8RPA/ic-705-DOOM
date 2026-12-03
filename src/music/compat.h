/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* zgodnosc kodu muzyki z chocolate-doom z naglowkami doomgeneric */
#include "doomtype.h"
#ifndef PACKED_STRUCT
#define PACKED_STRUCT(...) struct __VA_ARGS__ PACKEDATTR
#endif
#include <stdio.h>
#include <stdlib.h>
typedef enum { opl_doom1_1_666, opl_doom2_1_666, opl_doom_1_9 } opl_driver_ver_t;
#define SDL_SwapBE32(x) __builtin_bswap32(x)
#define SDL_SwapBE16(x) __builtin_bswap16(x)
#define M_fopen ic_mus_fopen
#define M_remove ic_mus_remove
#define M_TempFile ic_mus_tempfile
#define M_WriteFile ic_mus_writefile
FILE *ic_mus_fopen(const char *name, const char *mode);
int ic_mus_remove(const char *name);
static inline void *I_Realloc(void *p, size_t n) { void *q = realloc(p, n); if (!q && n) { extern void I_Error(char *, ...); I_Error("I_Realloc: out of memory"); } return q; }
