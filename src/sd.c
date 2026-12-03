/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* Karta SD przez SDHI0, odpytywanie, tylko odczyt.  Przeniesione z ic705d04 (sdtest.c),
 * OWNER_REPORTED 2026-11-30: dziala na radiu (HOST_MODE=1 -> 32-bit, SDHC, FAT32). */
#include "plat.h"

enum { SD_CMD = 0x00, SD_ARG0 = 0x04, SD_ARG1 = 0x06, SD_STOP = 0x08, SD_SECCNT = 0x0A,
       SD_INFO1 = 0x1C, SD_INFO2 = 0x1E, SD_CLK = 0x24, SD_SIZE = 0x26,
       SD_BUF0 = 0x30, CC_EXT = 0xD8, HOST_MODE = 0xE4 };

static int wide = 0, swapmode = 0, blockaddr = 1;
uint32_t sd_last_err = 0;

static int wait_bits(uint32_t reg, uint16_t mask, int want_set, uint32_t spins)
{
    while (spins--) {
        uint16_t v = plat_sd_rd16(reg);
        if (reg == SD_INFO2 && (v & 0x807F)) { sd_last_err = 0x20000u | v; return -2; }
        if (want_set ? (v & mask) : !(v & mask)) return 0;
    }
    sd_last_err = 0x10000u | reg;
    return -1;
}

static int read_raw(uint32_t arg, uint8_t *dst)
{
    plat_sd_wr16(SD_INFO1, 0);
    plat_sd_wr16(SD_INFO2, 0);
    for (uint32_t n = 2000000; plat_sd_rd16(SD_INFO2) & 0x4000; )
        if (!--n) { sd_last_err = 0x14000u; return -1; }
    plat_sd_wr16(SD_STOP, 0);
    plat_sd_wr16(SD_SIZE, 512);
    plat_sd_wr16(SD_ARG0, arg & 0xFFFF);
    plat_sd_wr16(SD_ARG1, arg >> 16);
    plat_sd_wr16(SD_CMD, 17);
    if (wait_bits(SD_INFO1, 0x0001, 1, 2000000) < 0) return -2;
    plat_sd_wr16(SD_INFO1, (uint16_t)~0x0001u);
    if (wait_bits(SD_INFO2, 0x0100, 1, 4000000) < 0) return -3;
    plat_sd_wr16(SD_INFO2, (uint16_t)~0x0100u);
    if (wide) {
        for (int i = 0; i < 512; i += 4) {
            uint32_t v = plat_sd_rd32(SD_BUF0);
            dst[i] = (uint8_t)v; dst[i + 1] = (uint8_t)(v >> 8);
            dst[i + 2] = (uint8_t)(v >> 16); dst[i + 3] = (uint8_t)(v >> 24);
        }
    } else {
        for (int i = 0; i < 512; i += 2) {
            uint16_t v = plat_sd_rd16(SD_BUF0);
            dst[i] = (uint8_t)v; dst[i + 1] = (uint8_t)(v >> 8);
        }
    }
    if (wait_bits(SD_INFO1, 0x0004, 1, 2000000) < 0) return -4;
    plat_sd_wr16(SD_INFO1, (uint16_t)~0x0004u);
    if (swapmode)
        for (int i = 0; i < 512; i += 2) { uint8_t t = dst[i]; dst[i] = dst[i + 1]; dst[i + 1] = t; }
    return 0;
}

int sd_read(uint32_t lba, void *dst)
{
    int r = -1;
    for (int tries = 0; tries < 3 && r < 0; tries++)
        r = read_raw(blockaddr ? lba : lba << 9, dst);
    return r;
}

int sd_init(void)
{
    uint16_t hm = plat_sd_rd16(HOST_MODE), clk = plat_sd_rd16(SD_CLK), cc = plat_sd_rd16(CC_EXT);
    plat_sd_wr16(CC_EXT, cc & ~2u);                  /* bez DMA */
    wide = (hm & 1) ? 1 : 0;
    if (!(clk & 0x0100)) {                           /* zegar karty wlaczony (na radiu byl wylaczony) */
        wait_bits(SD_INFO2, 0x2000, 1, 2000000);
        plat_sd_wr16(SD_CLK, clk | 0x0100);
    }
    static uint8_t s[512];
    blockaddr = 1;
    if (sd_read(0, s) < 0) return -1;
    if (s[510] == 0xAA && s[511] == 0x55) swapmode = 1;
    return 0;
}

/* do fat.c: karta SDSC (adres w bajtach) -- przelacz, jesli SDHC nie daje sensu */
void sd_set_blockaddr(int b) { blockaddr = b; }
int sd_get_blockaddr(void) { return blockaddr; }
