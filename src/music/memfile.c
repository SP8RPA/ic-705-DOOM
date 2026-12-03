/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Muzyka bez zapisu na karte: "plik tymczasowy" MIDI trzymany w pamieci. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomtype.h"
FILE *ic_fmemopen(const void *buf, size_t len);
static void *mem_data = NULL;
static int mem_len = 0;

char *ic_mus_tempfile(char *s) { (void)s; char *r = malloc(16); strcpy(r, "mem:doom.mid"); return r; }
boolean ic_mus_writefile(char *name, void *src, int len)
{
    (void)name;
    free(mem_data);
    mem_data = malloc((size_t)len);
    if (!mem_data) { mem_len = 0; return false; }
    memcpy(mem_data, src, (size_t)len); mem_len = len;
    return true;
}
FILE *ic_mus_fopen(const char *name, const char *mode)
{
    if (!strncmp(name, "mem:", 4)) return mem_data ? ic_fmemopen(mem_data, (size_t)mem_len) : NULL;
    return fopen(name, mode);
}
int ic_mus_remove(const char *name)
{
    if (!strncmp(name, "mem:", 4)) { free(mem_data); mem_data = NULL; mem_len = 0; return 0; }
    return -1;
}
