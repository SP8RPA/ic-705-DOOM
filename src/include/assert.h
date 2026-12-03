/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
#ifndef _IC_ASSERT_H
#define _IC_ASSERT_H
void ic_assert_fail(const char *e, const char *f, int l) __attribute__((noreturn));
#define assert(e) ((e) ? (void)0 : ic_assert_fail(#e, __FILE__, __LINE__))
#endif
