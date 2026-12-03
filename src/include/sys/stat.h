/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
#ifndef _IC_SYS_STAT_H
#define _IC_SYS_STAT_H
#include <sys/types.h>
struct stat { long st_size; unsigned st_mode; };
int mkdir(const char *p, mode_t m);
int stat(const char *p, struct stat *s);
#define S_ISDIR(m) (((m) & 0170000) == 0040000)
#endif
