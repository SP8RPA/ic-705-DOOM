/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Warstwa sprzetu dla Dooma na IC-705: radio (domyslnie) albo komputer (-DIC_HOST). */
#ifndef IC_PLAT_H
#define IC_PLAT_H
#include <stdint.h>

#define LCD_W 480
#define LCD_H 272

/* ekran: dwa bufory, ktore uklad VDC5 pokazuje na zmiane (OWNER_REPORTED ic705d02/d03) */
extern volatile uint16_t *const plat_fb[2];

uint16_t plat_sd_rd16(uint32_t off);
uint32_t plat_sd_rd32(uint32_t off);
void plat_sd_wr16(uint32_t off, uint16_t v);

uint32_t plat_ms(void);              /* milisekundy od startu */
void plat_flush_fb(void);            /* pamiec podreczna -> ekran */
void plat_reset(void) __attribute__((noreturn));   /* fabryczny restart radia */
void plat_idle_ms(uint32_t ms);

/* sterownik karty (sd.c) */
int sd_init(void);
int sd_read(uint32_t lba, void *dst);
extern uint32_t sd_last_err;

/* FAT (fat.c), tylko odczyt */
typedef struct {
    uint32_t size, pos;
    uint32_t nclus;
    uint32_t *clus;                  /* lista klastrow pliku */
} fat_file_t;
int fat_mount(void);
int fat_open(const char *path, fat_file_t *f);     /* sciezka np. "DOOM/FREEDOOM1.WAD" */
uint32_t fat_read(fat_file_t *f, void *dst, uint32_t n);
extern uint32_t fat_cluster_bytes;

/* konsola tekstowa (console.c) */
void con_init(void);
void con_putc(char c);
void con_puts(const char *s);
void con_color(uint16_t c);
void con_show(void);                 /* przerysuj na ekran (oba bufory) */

#endif
