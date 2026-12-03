/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Funkcje pomocnicze, ktore kompilator ARM wola sam (zamiast libgcc / compiler-rt,
 * ktorych tu nie ma): dzielenie 32- i 64-bitowe. */
#include <stdint.h>

typedef struct { uint32_t q, r; } qr32_t;
typedef struct { uint64_t q, r; } qr64_t;

static qr32_t udiv32(uint32_t n, uint32_t d)
{
    qr32_t o = { 0, 0 };
    if (!d) return o;
    for (int i = 31; i >= 0; i--) {
        o.r = (o.r << 1) | ((n >> i) & 1u);
        if (o.r >= d) { o.r -= d; o.q |= 1u << i; }
    }
    return o;
}
static qr64_t udiv64(uint64_t n, uint64_t d)
{
    qr64_t o = { 0, 0 };
    if (!d) return o;
    if (!(n >> 32) && !(d >> 32)) { qr32_t s = udiv32((uint32_t)n, (uint32_t)d); o.q = s.q; o.r = s.r; return o; }
    for (int i = 63; i >= 0; i--) {
        o.r = (o.r << 1) | ((n >> i) & 1u);
        if (o.r >= d) { o.r -= d; o.q |= 1ull << i; }
    }
    return o;
}

uint32_t __aeabi_uidiv(uint32_t n, uint32_t d) { return udiv32(n, d).q; }
int32_t __aeabi_idiv(int32_t n, int32_t d)
{
    uint32_t q = udiv32(n < 0 ? -(uint32_t)n : (uint32_t)n, d < 0 ? -(uint32_t)d : (uint32_t)d).q;
    return (n < 0) != (d < 0) ? -(int32_t)q : (int32_t)q;
}
/* iloraz w r0, reszta w r1: 64-bitowy zwrot trafia wlasnie do r0:r1 */
uint64_t __aeabi_uidivmod(uint32_t n, uint32_t d)
{
    qr32_t o = udiv32(n, d);
    return (uint64_t)o.r << 32 | o.q;
}
uint64_t __aeabi_idivmod(int32_t n, int32_t d)
{
    qr32_t o = udiv32(n < 0 ? -(uint32_t)n : (uint32_t)n, d < 0 ? -(uint32_t)d : (uint32_t)d);
    int32_t q = (n < 0) != (d < 0) ? -(int32_t)o.q : (int32_t)o.q;
    int32_t r = n < 0 ? -(int32_t)o.r : (int32_t)o.r;
    return (uint64_t)(uint32_t)r << 32 | (uint32_t)q;
}

/* 64-bit: iloraz w r0:r1, reszta w r2:r3 -- zwrot struktury tego nie da, wiec asembler */
uint64_t ic_uldiv_q(uint64_t n, uint64_t d, uint64_t *r) { qr64_t o = udiv64(n, d); *r = o.r; return o.q; }
int64_t ic_ldiv_q(int64_t n, int64_t d, int64_t *r)
{
    qr64_t o = udiv64(n < 0 ? -(uint64_t)n : (uint64_t)n, d < 0 ? -(uint64_t)d : (uint64_t)d);
    int64_t q = (n < 0) != (d < 0) ? -(int64_t)o.q : (int64_t)o.q;
    *r = n < 0 ? -(int64_t)o.r : (int64_t)o.r;
    return q;
}
__asm__(
    ".global __aeabi_uldivmod\n"
    "__aeabi_uldivmod:\n"
    "  push {r4, lr}\n  sub sp, sp, #16\n  add r4, sp, #8\n  str r4, [sp]\n"
    "  bl ic_uldiv_q\n  ldr r2, [sp, #8]\n  ldr r3, [sp, #12]\n  add sp, sp, #16\n  pop {r4, pc}\n"
    ".global __aeabi_ldivmod\n"
    "__aeabi_ldivmod:\n"
    "  push {r4, lr}\n  sub sp, sp, #16\n  add r4, sp, #8\n  str r4, [sp]\n"
    "  bl ic_ldiv_q\n  ldr r2, [sp, #8]\n  ldr r3, [sp, #12]\n  add sp, sp, #16\n  pop {r4, pc}\n");

/* liczby 64-bit <-> float (uzywa ich kolejka wywolan OPL: OPL_Queue_AdjustCallbacks) */
float __aeabi_l2f(int64_t v)
{
    int32_t hi = (int32_t)(v >> 32); uint32_t lo = (uint32_t)v;
    double d = (double)hi * 4294967296.0 + (double)lo;
    return (float)d;
}
uint64_t __aeabi_f2ulz(float f)
{
    double d = f;
    if (!(d > 0)) return 0;
    if (d >= 18446744073709551616.0) return ~0ull;
    uint32_t hi = (uint32_t)(d / 4294967296.0);
    uint32_t lo = (uint32_t)(d - (double)hi * 4294967296.0);
    return (uint64_t)hi << 32 | lo;
}
