/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
#ifndef _IC_UNISTD_H
#define _IC_UNISTD_H
#include <stddef.h>
typedef long ssize_t;
int close(int fd);
ssize_t read(int fd, void *b, size_t n);
ssize_t write(int fd, const void *b, size_t n);
long lseek(int fd, long off, int wh);
int access(const char *p, int m);
int usleep(unsigned us);
#define F_OK 0
#define R_OK 4
#endif
