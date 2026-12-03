/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Mala biblioteka standardowa dla Dooma na IC-705 (bez systemu operacyjnego).
 * Pliki: tylko odczyt z karty SD (fat.c); stdout/stderr -> konsola na ekranie. */
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <sys/stat.h>
#include "plat.h"

int errno = 0;

/* ------------------------------------------------------------------ pamiec */
void *memcpy(void *d, const void *s, size_t n)
{
    uint8_t *dd = d; const uint8_t *ss = s;
    if ((((uintptr_t)dd | (uintptr_t)ss) & 3) == 0) {
        while (n >= 16) { uint32_t *a = (uint32_t *)dd; const uint32_t *b = (const uint32_t *)ss;
            a[0] = b[0]; a[1] = b[1]; a[2] = b[2]; a[3] = b[3]; dd += 16; ss += 16; n -= 16; }
        while (n >= 4) { *(uint32_t *)dd = *(const uint32_t *)ss; dd += 4; ss += 4; n -= 4; }
    }
    while (n--) *dd++ = *ss++;
    return d;
}
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *dd = d; const uint8_t *ss = s;
    if (dd == ss || n == 0) return d;
    if (dd < ss || dd >= ss + n) return memcpy(d, s, n);
    while (n--) dd[n] = ss[n];
    return d;
}
void *memset(void *d, int c, size_t n)
{
    uint8_t *p = d; uint8_t v = (uint8_t)c;
    while (n && ((uintptr_t)p & 3)) { *p++ = v; n--; }
    uint32_t w = v * 0x01010101u;
    while (n >= 16) { uint32_t *q = (uint32_t *)p; q[0] = w; q[1] = w; q[2] = w; q[3] = w; p += 16; n -= 16; }
    while (n >= 4) { *(uint32_t *)p = w; p += 4; n -= 4; }
    while (n--) *p++ = v;
    return d;
}
int memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    for (; n; n--, x++, y++) if (*x != *y) return *x - *y;
    return 0;
}
void *memchr(const void *s, int c, size_t n)
{
    const uint8_t *p = s;
    for (; n; n--, p++) if (*p == (uint8_t)c) return (void *)p;
    return NULL;
}
/* nazwy, ktore kompilator ARM wstawia sam */
void __aeabi_memcpy(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void __aeabi_memcpy4(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void __aeabi_memcpy8(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void __aeabi_memmove(void *d, const void *s, size_t n) { memmove(d, s, n); }
void __aeabi_memmove4(void *d, const void *s, size_t n) { memmove(d, s, n); }
void __aeabi_memmove8(void *d, const void *s, size_t n) { memmove(d, s, n); }
void __aeabi_memset(void *d, size_t n, int c) { memset(d, c, n); }
void __aeabi_memset4(void *d, size_t n, int c) { memset(d, c, n); }
void __aeabi_memset8(void *d, size_t n, int c) { memset(d, c, n); }
void __aeabi_memclr(void *d, size_t n) { memset(d, 0, n); }
void __aeabi_memclr4(void *d, size_t n) { memset(d, 0, n); }
void __aeabi_memclr8(void *d, size_t n) { memset(d, 0, n); }

/* ------------------------------------------------------------------ napisy */
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) { } return r; }
char *strncpy(char *d, const char *s, size_t n)
{
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncat(char *d, const char *s, size_t n)
{
    char *e = d + strlen(d);
    while (n-- && *s) *e++ = *s++;
    *e = 0;
    return d;
}
int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}
int strncmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) { if (*a != *b) return (unsigned char)*a - (unsigned char)*b; if (!*a) return 0; }
    return 0;
}
int strcasecmp(const char *a, const char *b)
{
    while (*a && toupper((unsigned char)*a) == toupper((unsigned char)*b)) { a++; b++; }
    return toupper((unsigned char)*a) - toupper((unsigned char)*b);
}
int strncasecmp(const char *a, const char *b, size_t n)
{
    for (; n; n--, a++, b++) {
        int x = toupper((unsigned char)*a), y = toupper((unsigned char)*b);
        if (x != y) return x - y;
        if (!x) return 0;
    }
    return 0;
}
char *strchr(const char *s, int c)
{
    for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return NULL; }
}
char *strrchr(const char *s, int c)
{
    const char *r = NULL;
    for (;; s++) { if (*s == (char)c) r = s; if (!*s) return (char *)r; }
}
char *strstr(const char *h, const char *n)
{
    size_t l = strlen(n);
    if (!l) return (char *)h;
    for (; *h; h++) if (*h == *n && !strncmp(h, n, l)) return (char *)h;
    return NULL;
}
size_t strspn(const char *s, const char *a) { size_t n = 0; while (s[n] && strchr(a, s[n])) n++; return n; }
size_t strcspn(const char *s, const char *r) { size_t n = 0; while (s[n] && !strchr(r, s[n])) n++; return n; }
char *strpbrk(const char *s, const char *a) { s += strcspn(s, a); return *s ? (char *)s : NULL; }
char *strtok(char *s, const char *d)
{
    static char *last;
    if (s) last = s;
    if (!last) return NULL;
    last += strspn(last, d);
    if (!*last) { last = NULL; return NULL; }
    char *t = last;
    last += strcspn(last, d);
    if (*last) *last++ = 0; else last = NULL;
    return t;
}
char *strdup(const char *s) { size_t n = strlen(s) + 1; char *d = malloc(n); if (d) memcpy(d, s, n); return d; }
char *strerror(int e) { (void)e; return "error"; }

/* ------------------------------------------------------------------ sterta
 * Prosta sterta pierwszego dopasowania z laczeniem wolnych blokow.  Doom bierze jeden
 * duzy blok na swoja strefe (Z_Init) i kilka malych -- to wystarcza. */
extern char __heap_start[], __heap_end[];      /* glowna sterta (strefa Dooma) */
extern char __heap2_start[], __heap2_end[];    /* druga, mniejsza: drobne malloc() */
typedef struct blk { size_t size; struct blk *next; int free; int pad; } blk_t;
static blk_t *heap = NULL;                     /* lista: najpierw druga sterta, potem glowna */
static blk_t *main_arena = NULL;

static blk_t *arena(char *b, char *e)
{
    blk_t *h = (blk_t *)(((uintptr_t)b + 15) & ~15u);
    if ((char *)(h + 2) >= e) return NULL;
    h->size = (size_t)((uintptr_t)e - (uintptr_t)h) - sizeof(blk_t);
    h->next = NULL; h->free = 1;
    return h;
}
static void heap_init(void)
{
    main_arena = arena(__heap_start, __heap_end);
    blk_t *h2 = arena(__heap2_start, __heap2_end);
    if (h2) { h2->next = main_arena; heap = h2; } else heap = main_arena;
}
size_t ic_heap_free(void)
{
    size_t t = 0;
    if (!heap) heap_init();
    for (blk_t *b = heap; b; b = b->next) if (b->free) t += b->size;
    return t;
}
static void *take(blk_t *b, size_t n)
{
    if (b->size >= n + sizeof(blk_t) + 16) {
        blk_t *r = (blk_t *)((char *)(b + 1) + n);
        r->size = b->size - n - sizeof(blk_t); r->next = b->next; r->free = 1;
        b->size = n; b->next = r;
    }
    b->free = 0;
    return b + 1;
}
void *malloc(size_t n)
{
    if (!heap) heap_init();
    n = (n + 15) & ~(size_t)15;
    for (blk_t *b = heap; b; b = b->next)
        if (b->free && b->size >= n) return take(b, n);
    return NULL;
}
void free(void *p)
{
    if (!p) return;
    blk_t *b = (blk_t *)p - 1;
    b->free = 1;
    /* laczymy tylko bloki lezace w pamieci tuz obok siebie (dwie sterty nie sa ciagle) */
    for (blk_t *x = heap; x; x = x->next)
        while (x->free && x->next && x->next->free && (char *)(x + 1) + x->size == (char *)x->next) {
            x->size += sizeof(blk_t) + x->next->size; x->next = x->next->next; }
}
/* Strefa Dooma (I_ZoneBase): najwiekszy wolny blok minus zapas na pozniejsze malloc().
 * ic_zone_kb > 0 wymusza rozmiar (testy na komputerze). */
int ic_zone_kb = 0;
void *ic_zone_alloc(int *size)
{
    if (!heap) heap_init();
    blk_t *best = NULL;
    for (blk_t *b = heap; b; b = b->next) if (b->free && (!best || b->size > best->size)) best = b;
    if (!best) return NULL;
    size_t n = best->size > 512 * 1024 ? best->size - 256 * 1024 : best->size / 2;
    if (ic_zone_kb > 0 && (size_t)ic_zone_kb * 1024 < n) n = (size_t)ic_zone_kb * 1024;
    n &= ~(size_t)15;
    *size = (int)n;
    return take(best, n);
}
void *calloc(size_t a, size_t b) { void *p = malloc(a * b); if (p) memset(p, 0, a * b); return p; }
/* realloc z zapasem 25%: midifile.c powieksza tablice zdarzen o JEDEN element naraz,
 * a bez zapasu kazde powiekszenie zostawialo dziure i druga sterta sie konczyla
 * ("I_Realloc: out of memory" na E1M3).  Najpierw probujemy dolaczyc wolny blok obok. */
void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    blk_t *b = (blk_t *)p - 1;
    if (b->size >= n) return p;
    blk_t *x = b->next;
    if (x && x->free && (char *)(b + 1) + b->size == (char *)x && b->size + sizeof(blk_t) + x->size >= n) {
        b->size += sizeof(blk_t) + x->size; b->next = x->next;
        return p;
    }
    size_t want = n + n / 4 + 64;
    void *q = malloc(want);
    if (!q) q = malloc(n);
    if (q) { memcpy(q, p, b->size); free(p); }
    return q;
}

/* ------------------------------------------------------------------ liczby */
int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
unsigned long strtoul(const char *s, char **e, int b)
{
    unsigned long v = 0;
    while (isspace((unsigned char)*s)) s++;
    if ((b == 0 || b == 16) && s[0] == '0' && (s[1] | 32) == 'x') { s += 2; b = 16; }
    else if (b == 0 && s[0] == '0' && s[1]) { s++; b = 8; }
    else if (b == 0) b = 10;
    for (;; s++) {
        int d;
        if (isdigit((unsigned char)*s)) d = *s - '0';
        else if (isalpha((unsigned char)*s)) d = (*s | 32) - 'a' + 10;
        else break;
        if (d >= b) break;
        v = v * (unsigned long)b + (unsigned long)d;
    }
    if (e) *e = (char *)s;
    return v;
}
long strtol(const char *s, char **e, int b)
{
    while (isspace((unsigned char)*s)) s++;
    int neg = 0;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    long v = (long)strtoul(s, e, b);
    return neg ? -v : v;
}
int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
double strtod(const char *s, char **e)
{
    while (isspace((unsigned char)*s)) s++;
    int neg = 0;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    double v = 0, f = 0.1;
    while (isdigit((unsigned char)*s)) v = v * 10 + (*s++ - '0');
    if (*s == '.') { s++; while (isdigit((unsigned char)*s)) { v += (*s++ - '0') * f; f *= 0.1; } }
    if (e) *e = (char *)s;
    return neg ? -v : v;
}
double atof(const char *s) { return strtod(s, NULL); }
static unsigned long rnd = 1;
int rand(void) { rnd = rnd * 1103515245u + 12345u; return (int)((rnd >> 16) & 32767); }
void srand(unsigned s) { rnd = s; }
void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void *, const void *))
{
    char *a = base, t;
    for (size_t i = 1; i < n; i++)
        for (size_t j = i; j > 0 && cmp(a + (j - 1) * sz, a + j * sz) > 0; j--)
            for (size_t k = 0; k < sz; k++) { t = a[(j - 1) * sz + k]; a[(j - 1) * sz + k] = a[j * sz + k]; a[j * sz + k] = t; }
}
char *getenv(const char *n) { (void)n; return NULL; }
int system(const char *c) { (void)c; return -1; }

/* ------------------------------------------------------------------ matematyka */
double fabs(double x) { return x < 0 ? -x : x; }
double floor(double x) { long i = (long)x; return (double)(i > x ? i - 1 : i); }
double ceil(double x) { long i = (long)x; return (double)(i < x ? i + 1 : i); }
double sin(double x)
{
    while (x > M_PI) x -= 2 * M_PI;
    while (x < -M_PI) x += 2 * M_PI;
    double x2 = x * x, t = x, s = x;
    for (int k = 1; k < 10; k++) { t *= -x2 / ((2 * k) * (2 * k + 1)); s += t; }
    return s;
}
double cos(double x) { return sin(x + M_PI / 2); }
float sinf(float x) { return (float)sin(x); }
float cosf(float x) { return (float)cos(x); }
double sqrt(double x)
{
    if (x <= 0) return 0;
    double r = x > 1 ? x : 1;
    for (int i = 0; i < 40; i++) r = 0.5 * (r + x / r);
    return r;
}
/* log/exp/pow/log10 -- potrzebne tylko do jednorazowego liczenia tablic emulatora OPL (dbopl.c) */
typedef union { double d; uint64_t u; } dbits_t;
static double ic_ldexp(double x, int e)
{
    while (e > 1000) { x *= 0x1p1000; e -= 1000; }
    while (e < -1000) { x *= 0x1p-1000; e += 1000; }
    dbits_t b = { .u = (uint64_t)(e + 1023) << 52 };
    return x * b.d;
}
double log(double x)
{
    if (x <= 0) return -1e308;
    dbits_t b = { .d = x };
    int e = (int)((b.u >> 52) & 0x7FF) - 1023;
    b.u = (b.u & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull;   /* m w [1,2) */
    double m = b.d;
    if (m > 1.4142135623730951) { m *= 0.5; e++; }
    double t = (m - 1) / (m + 1), t2 = t * t, term = t, s = 0;
    for (int k = 1; k < 40; k += 2) { s += term / k; term *= t2; }
    return 2 * s + e * 0.6931471805599453;
}
double exp(double x)
{
    if (x > 709) return 1e308;
    if (x < -745) return 0;
    double kf = x / 0.6931471805599453;
    int k = (int)(kf < 0 ? kf - 0.5 : kf + 0.5);
    double r = x - k * 0.6931471805599453, t = 1, s = 1;
    for (int i = 1; i < 25; i++) { t *= r / i; s += t; }
    return ic_ldexp(s, k);
}
double log10(double x) { return log(x) / 2.302585092994046; }
double pow(double a, double b)
{
    long bi = (long)b;
    if ((double)bi == b && bi >= 0 && bi < 64) { double r = 1; for (long i = bi; i > 0; i--) r *= a; return r; }
    if (a <= 0) return 0;
    return exp(b * log(a));
}
double atan2(double y, double x) { (void)y; (void)x; return 0; }

/* ------------------------------------------------------------------ printf */
typedef struct { char *b; size_t n, i; } out_t;
static void out_c(out_t *o, char c) { if (o->i + 1 < o->n) o->b[o->i] = c; o->i++; }

int vsnprintf(char *buf, size_t n, const char *f, va_list ap)
{
    out_t o = { buf, n, 0 };
    for (; *f; f++) {
        if (*f != '%') { out_c(&o, *f); continue; }
        f++;
        int left = 0, zero = 0, plus = 0, space = 0, width = 0, prec = -1, lng = 0;
        for (;; f++) {
            if (*f == '-') left = 1; else if (*f == '0') zero = 1;
            else if (*f == '+') plus = 1; else if (*f == ' ') space = 1; else if (*f == '#') { }
            else break;
        }
        if (*f == '*') { width = va_arg(ap, int); f++; } else while (isdigit((unsigned char)*f)) width = width * 10 + (*f++ - '0');
        if (*f == '.') { f++; prec = 0; if (*f == '*') { prec = va_arg(ap, int); f++; } else while (isdigit((unsigned char)*f)) prec = prec * 10 + (*f++ - '0'); }
        while (*f == 'l' || *f == 'h' || *f == 'z') { if (*f == 'l') lng++; f++; }
        char tmp[40]; const char *s = tmp; int len = 0, neg = 0;
        unsigned long long u = 0; int base = 10, upper = 0;
        switch (*f) {
        case 'd': case 'i': {
            long long v = lng >= 2 ? va_arg(ap, long long) : lng ? va_arg(ap, long) : va_arg(ap, int);
            if (v < 0) { neg = 1; u = (unsigned long long)-v; } else u = (unsigned long long)v;
            goto num; }
        case 'u': u = lng >= 2 ? va_arg(ap, unsigned long long) : lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned); goto num;
        case 'x': base = 16; u = lng >= 2 ? va_arg(ap, unsigned long long) : lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned); goto num;
        case 'X': base = 16; upper = 1; u = lng >= 2 ? va_arg(ap, unsigned long long) : lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned); goto num;
        case 'o': base = 8; u = va_arg(ap, unsigned); goto num;
        case 'p': base = 16; u = (uintptr_t)va_arg(ap, void *); tmp[0] = '0'; tmp[1] = 'x'; len = 2; goto num2;
        num: len = 0;
        num2: {
            char r[24]; int k = 0;
            do { int d = (int)(u % (unsigned)base); r[k++] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10); u /= (unsigned)base; } while (u);
            while (k < prec) r[k++] = '0';
            if (neg) tmp[len++] = '-'; else if (plus) tmp[len++] = '+'; else if (space) tmp[len++] = ' ';
            if (zero && !left && prec < 0) while (len + k < width) r[k++] = '0';
            while (k) tmp[len++] = r[--k];
            break; }
        case 'c': tmp[0] = (char)va_arg(ap, int); len = 1; break;
        case 's': s = va_arg(ap, const char *); if (!s) s = "(null)"; len = (int)strlen(s); if (prec >= 0 && len > prec) len = prec; break;
        case 'f': case 'g': case 'e': {
            double v = va_arg(ap, double);
            if (v < 0) { tmp[len++] = '-'; v = -v; }
            unsigned long ip = (unsigned long)v; char r[24]; int k = 0;
            do { r[k++] = (char)('0' + ip % 10); ip /= 10; } while (ip);
            while (k) tmp[len++] = r[--k];
            int pp = prec < 0 ? 6 : prec;
            if (pp) { tmp[len++] = '.'; double fr = v - (double)(unsigned long)v; while (pp-- && len < 38) { fr *= 10; int d = (int)fr; tmp[len++] = (char)('0' + d); fr -= d; } }
            break; }
        case '%': tmp[0] = '%'; len = 1; break;
        default: tmp[0] = '%'; tmp[1] = *f; len = 2; if (!*f) f--; break;
        }
        int pad = width > len ? width - len : 0;
        if (!left) while (pad--) out_c(&o, ' ');
        for (int k = 0; k < len; k++) out_c(&o, s[k]);
        if (left) while (pad--) out_c(&o, ' ');
    }
    if (o.n) o.b[o.i < o.n ? o.i : o.n - 1] = 0;
    return (int)o.i;
}
int snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
int vsprintf(char *b, const char *f, va_list ap) { return vsnprintf(b, 4096, f, ap); }
int sprintf(char *b, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, 4096, f, a); va_end(a); return r; }

/* ------------------------------------------------------------------ sscanf (%d %i %x %s, spacje, stale znaki) */
int sscanf(const char *s, const char *f, ...)
{
    va_list ap; va_start(ap, f);
    int n = 0;
    for (; *f; f++) {
        if (isspace((unsigned char)*f)) { while (isspace((unsigned char)*s)) s++; continue; }
        if (*f != '%') { if (*s != *f) break; s++; continue; }
        f++;
        while (isspace((unsigned char)*s)) s++;
        char *e;
        if (*f == 'd' || *f == 'i' || *f == 'x' || *f == 'u') {
            long v = *f == 'x' ? (long)strtoul(s, &e, 16) : strtol(s, &e, *f == 'i' ? 0 : 10);
            if (e == s) break;
            *va_arg(ap, int *) = (int)v; s = e; n++;
        } else if (*f == 's') {
            char *d = va_arg(ap, char *);
            if (!*s) break;
            while (*s && !isspace((unsigned char)*s)) *d++ = *s++;
            *d = 0; n++;
        } else break;
    }
    va_end(ap);
    return n;
}

/* ------------------------------------------------------------------ pliki */
struct ic_file { int kind; fat_file_t f; int eof; const uint8_t *mem; };  /* 1 konsola, 2 karta, 3 pamiec */
static struct ic_file con_file = { 1, { 0, 0, 0, NULL }, 0, NULL };

/* plik w pamieci (tylko odczyt) -- muzyka MIDI zamiast pliku tymczasowego */
FILE *ic_fmemopen(const void *buf, size_t len)
{
    struct ic_file *f = malloc(sizeof *f);
    if (!f) return NULL;
    f->kind = 3; f->eof = 0; f->mem = buf;
    f->f.size = (uint32_t)len; f->f.pos = 0; f->f.clus = NULL; f->f.nclus = 0;
    return f;
}
FILE *stdin = &con_file, *stdout = &con_file, *stderr = &con_file;

static void con_write(const char *s, size_t n)
{
    for (size_t i = 0; i < n; i++) { con_putc(s[i]); if (s[i] == '\n') con_show(); }
}
int vfprintf(FILE *st, const char *f, va_list ap)
{
    char b[512];
    int r = vsnprintf(b, sizeof b, f, ap);
    if (st && st->kind == 1) con_write(b, strlen(b));
    return r;
}
int fprintf(FILE *s, const char *f, ...) { va_list a; va_start(a, f); int r = vfprintf(s, f, a); va_end(a); return r; }
int vprintf(const char *f, va_list ap) { return vfprintf(stdout, f, ap); }
int printf(const char *f, ...) { va_list a; va_start(a, f); int r = vfprintf(stdout, f, a); va_end(a); return r; }
int puts(const char *s) { con_write(s, strlen(s)); con_write("\n", 1); return 0; }
int putchar(int c) { char ch = (char)c; con_write(&ch, 1); return c; }
int fputs(const char *s, FILE *f) { if (f && f->kind == 1) con_write(s, strlen(s)); return 0; }
int fputc(int c, FILE *f) { if (f && f->kind == 1) { char ch = (char)c; con_write(&ch, 1); } return c; }
int fflush(FILE *f) { (void)f; con_show(); return 0; }
void setbuf(FILE *f, char *b) { (void)f; (void)b; }
int setvbuf(FILE *f, char *b, int m, size_t s) { (void)f; (void)b; (void)m; (void)s; return 0; }

FILE *fopen(const char *p, const char *m)
{
    if (strchr(m, 'w') || strchr(m, 'a') || strchr(m, '+')) { errno = EINVAL; return NULL; }  /* karta tylko do odczytu */
    struct ic_file *f = malloc(sizeof *f);
    if (!f) return NULL;
    f->kind = 2; f->eof = 0;
    if (fat_open(p, &f->f) < 0) { free(f); errno = ENOENT; return NULL; }
    return f;
}
int fclose(FILE *f)
{
    if (!f || (f->kind != 2 && f->kind != 3)) return 0;
    if (f->kind == 2) free(f->f.clus);
    free(f);
    return 0;
}
size_t fread(void *p, size_t sz, size_t n, FILE *f)
{
    if (!f || (f->kind != 2 && f->kind != 3) || !sz) return 0;
    uint32_t got;
    if (f->kind == 3) {
        uint32_t want = (uint32_t)(sz * n), left = f->f.pos < f->f.size ? f->f.size - f->f.pos : 0;
        got = want < left ? want : left;
        memcpy(p, f->mem + f->f.pos, got); f->f.pos += got;
    } else got = fat_read(&f->f, p, (uint32_t)(sz * n));
    if (got < sz * n) f->eof = 1;
    return got / sz;
}
size_t fwrite(const void *p, size_t sz, size_t n, FILE *f)
{
    if (f && f->kind == 1) { con_write(p, sz * n); return n; }
    return 0;
}
int fseek(FILE *f, long off, int wh)
{
    if (!f || (f->kind != 2 && f->kind != 3)) return -1;
    long b = wh == SEEK_SET ? 0 : wh == SEEK_CUR ? (long)f->f.pos : (long)f->f.size;
    if (b + off < 0) return -1;
    f->f.pos = (uint32_t)(b + off); f->eof = 0;
    return 0;
}
long ftell(FILE *f) { return f && (f->kind == 2 || f->kind == 3) ? (long)f->f.pos : -1; }
int feof(FILE *f) { return f ? f->eof : 1; }
int ferror(FILE *f) { (void)f; return 0; }
int fgetc(FILE *f) { unsigned char c; return fread(&c, 1, 1, f) == 1 ? c : EOF; }
char *fgets(char *b, int n, FILE *f)
{
    int i = 0, c = 0;
    while (i < n - 1 && (c = fgetc(f)) != EOF) { b[i++] = (char)c; if (c == '\n') break; }
    if (!i) return NULL;
    b[i] = 0;
    return b;
}
int remove(const char *p) { (void)p; return -1; }
int rename(const char *a, const char *b) { (void)a; (void)b; return -1; }
int mkdir(const char *p, mode_t m) { (void)p; (void)m; return -1; }
int stat(const char *p, struct stat *s)
{
    fat_file_t f;
    if (fat_open(p, &f) < 0) return -1;
    s->st_size = (long)f.size; s->st_mode = 0100000;
    free(f.clus);
    return 0;
}
int access(const char *p, int m) { struct stat s; (void)m; return stat(p, &s); }
int open(const char *p, int fl, ...) { (void)p; (void)fl; return -1; }
int close(int fd) { (void)fd; return -1; }
long read(int fd, void *b, size_t n) { (void)fd; (void)b; (void)n; return -1; }
long write(int fd, const void *b, size_t n) { (void)fd; (void)b; (void)n; return -1; }
long lseek(int fd, long off, int wh) { (void)fd; (void)off; (void)wh; return -1; }
int usleep(unsigned us) { plat_idle_ms(us / 1000); return 0; }

/* ------------------------------------------------------------------ koniec programu */
void ic_halt(const char *why) __attribute__((noreturn));
void exit(int c) { char b[48]; snprintf(b, sizeof b, "program ended (code %d)", c); ic_halt(b); }
void abort(void) { ic_halt("abort"); }
void ic_assert_fail(const char *e, const char *f, int l)
{
    char b[160]; snprintf(b, sizeof b, "assert %s (%s:%d)", e, f, l); ic_halt(b);
}
