/* IC-705 DOOM -- Modified firmware by SP8RPA
 * Copyright (C) 2026 SP8RPA
 * SPDX-License-Identifier: GPL-3.0-or-later, with an additional term under section 7(b):
 * see LICENSE and ADDITIONAL_TERMS.md in the repository root. */
/* FAT16/FAT32, tylko odczyt, z dlugimi nazwami (LFN).  Rozwiniecie testu ic705d04. */
#include "plat.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

void sd_set_blockaddr(int b);
int sd_get_blockaddr(void);

static uint8_t sec[512], fatsec[512];
static uint32_t part_lba, fat_lba, data_lba, root_clus, root_lba, root_cnt, spc, fat_type;
static uint32_t fat_cached = 0xFFFFFFFFu;
uint32_t fat_cluster_bytes = 0;

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static int is_bpb(const uint8_t *s)
{
    return s[510] == 0x55 && s[511] == 0xAA && le16(s + 11) == 512 && s[13] && (s[0] == 0xEB || s[0] == 0xE9);
}

int fat_mount(void)
{
    if (sd_read(0, sec) < 0) return -1;
    if (sec[510] != 0x55 || sec[511] != 0xAA) return -2;
    part_lba = 0;
    if (!is_bpb(sec)) {
        part_lba = le32(sec + 446 + 8);
        int ok = sd_read(part_lba, sec) == 0 && is_bpb(sec);
        if (!ok) { sd_set_blockaddr(!sd_get_blockaddr()); ok = sd_read(part_lba, sec) == 0 && is_bpb(sec); }
        if (!ok) return -3;
    }
    uint32_t rsvd = le16(sec + 14), nfat = sec[16], rootent = le16(sec + 17);
    uint32_t fatsz = le16(sec + 22) ? le16(sec + 22) : le32(sec + 36);
    spc = sec[13];
    fat_cluster_bytes = spc * 512;
    fat_lba = part_lba + rsvd;
    root_lba = fat_lba + nfat * fatsz;
    root_cnt = (rootent * 32 + 511) / 512;
    data_lba = root_lba + root_cnt;
    fat_type = rootent ? 16 : 32;
    root_clus = fat_type == 32 ? le32(sec + 44) : 0;
    return 0;
}

static uint32_t clus_lba(uint32_t c) { return data_lba + (c - 2) * spc; }

static uint32_t fat_next(uint32_t c)
{
    uint32_t off = fat_type == 32 ? c * 4 : c * 2;
    uint32_t l = fat_lba + off / 512;
    if (l != fat_cached) { if (sd_read(l, fatsec) < 0) return 0x0FFFFFFFu; fat_cached = l; }
    if (fat_type == 32) return le32(fatsec + off % 512) & 0x0FFFFFFFu;
    uint32_t v = le16(fatsec + off % 512);
    return v >= 0xFFF8 ? 0x0FFFFFFFu : v;
}

static int eq_ci(const char *a, const char *b, int n)
{
    for (int i = 0; i < n; i++) if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i])) return 0;
    return b[n] == 0;   /* a ma dlugosc n, b musi sie konczyc */
}

/* Szuka nazwy (n znakow) w katalogu; zwraca 1 i klaster/rozmiar/atrybut. */
static int dir_find(uint32_t clus, const char *name, int n, uint32_t *oc, uint32_t *os, uint8_t *oa)
{
    char lfn[260]; int lfn_ok = 0;
    uint32_t c = clus;
    for (uint32_t guard = 0; guard < 100000; guard++) {
        uint32_t base = c ? clus_lba(c) : root_lba, cnt = c ? spc : root_cnt;
        for (uint32_t s = 0; s < cnt; s++) {
            if (sd_read(base + s, sec) < 0) return 0;
            for (int e = 0; e < 512; e += 32) {
                const uint8_t *p = sec + e;
                if (p[0] == 0) return 0;
                if (p[0] == 0xE5) { lfn_ok = 0; continue; }
                if (p[11] == 0x0F) {                       /* kawalek dlugiej nazwy */
                    int seq = p[0] & 0x1F;
                    if (p[0] & 0x40) { memset(lfn, 0, sizeof lfn); lfn_ok = 1; }
                    if (seq < 1 || seq > 19) { lfn_ok = 0; continue; }
                    static const uint8_t pos[13] = {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
                    for (int k = 0; k < 13; k++) {
                        uint16_t ch = le16(p + pos[k]);
                        lfn[(seq - 1) * 13 + k] = ch == 0 || ch == 0xFFFF ? 0 : (ch < 128 ? (char)ch : '?');
                    }
                    continue;
                }
                if (p[11] & 0x08) { lfn_ok = 0; continue; }
                char sn[13]; int k = 0;
                for (int i = 0; i < 8 && p[i] != ' '; i++) sn[k++] = (char)p[i];
                if (p[8] != ' ') { sn[k++] = '.'; for (int i = 8; i < 11 && p[i] != ' '; i++) sn[k++] = (char)p[i]; }
                sn[k] = 0;
                int hit = eq_ci(name, sn, n) || (lfn_ok && eq_ci(name, lfn, n));
                lfn_ok = 0;
                if (hit) {
                    *oc = (uint32_t)le16(p + 20) << 16 | le16(p + 26);
                    *os = le32(p + 28);
                    *oa = p[11];
                    return 1;
                }
            }
        }
        if (!c) return 0;
        c = fat_next(c);
        if (c < 2 || c >= 0x0FFFFFF8u) return 0;
    }
    return 0;
}

int fat_open(const char *path, fat_file_t *f)
{
    while (*path == '/' || *path == '\\' || (path[0] == '.' && (path[1] == '/' || path[1] == '\\'))) path += (*path == '.') ? 2 : 1;
    uint32_t c = root_clus, size = 0; uint8_t attr = 0x10;
    while (*path) {
        int n = 0;
        while (path[n] && path[n] != '/' && path[n] != '\\') n++;
        if (!(attr & 0x10)) return -1;
        if (!dir_find(c, path, n, &c, &size, &attr)) return -1;
        path += n;
        while (*path == '/' || *path == '\\') path++;
    }
    if (attr & 0x10) return -2;
    f->size = size; f->pos = 0;
    f->nclus = (size + fat_cluster_bytes - 1) / fat_cluster_bytes;
    f->clus = malloc((f->nclus ? f->nclus : 1) * sizeof(uint32_t));
    if (!f->clus) return -3;
    for (uint32_t i = 0; i < f->nclus; i++) {
        if (c < 2 || c >= 0x0FFFFFF8u) { free(f->clus); return -4; }
        f->clus[i] = c;
        if (i + 1 < f->nclus) c = fat_next(c);
    }
    return 0;
}

/* odczyt n bajtow od f->pos; sektory w calosci bez posredniego bufora, gdy sie da */
uint32_t fat_read(fat_file_t *f, void *dst, uint32_t n)
{
    static uint8_t cache[512];
    static uint32_t cache_lba = 0xFFFFFFFFu;
    uint8_t *d = dst;
    uint32_t done = 0;
    if (f->pos >= f->size) return 0;
    if (n > f->size - f->pos) n = f->size - f->pos;
    while (done < n) {
        uint32_t ci = f->pos / fat_cluster_bytes, in = f->pos % fat_cluster_bytes;
        uint32_t lba = clus_lba(f->clus[ci]) + in / 512, off = in % 512;
        uint32_t take = 512 - off;
        if (take > n - done) take = n - done;
        if (off == 0 && take == 512) {
            if (sd_read(lba, d + done) < 0) break;
        } else {
            if (lba != cache_lba) { if (sd_read(lba, cache) < 0) break; cache_lba = lba; }
            memcpy(d + done, cache + off, take);
        }
        done += take; f->pos += take;
    }
    return done;
}
