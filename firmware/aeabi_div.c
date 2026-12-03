/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Dzielenie calkowite dla Cortex-A9 (brak sprzetowego udiv) -- zamiast libgcc,
 * ktorego w obrazie nie linkujemy.  Zwykle dzielenie przesuwajace. */
#include <stdint.h>

static uint64_t udivmod32(uint32_t n, uint32_t d)
{
    uint32_t q = 0, r = 0;
    if (d == 0) return 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return (uint64_t)r << 32 | q;
}

uint32_t __aeabi_uidiv(uint32_t n, uint32_t d) { return (uint32_t)udivmod32(n, d); }

/* ABI: iloraz w r0, reszta w r1 -- zwrot 64-bit wlasnie tak trafia do r0:r1 */
uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d) { return udivmod32(n, d); }

int32_t __aeabi_idiv(int32_t n, int32_t d)
{
    uint32_t un = n < 0 ? -(uint32_t)n : (uint32_t)n, ud = d < 0 ? -(uint32_t)d : (uint32_t)d;
    uint32_t q = (uint32_t)udivmod32(un, ud);
    return (n < 0) != (d < 0) ? -(int32_t)q : (int32_t)q;
}
