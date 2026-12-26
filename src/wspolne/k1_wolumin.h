/* K1 — the file system of a USB stick, whichever it has (0.30.0, ADR 0116): FAT12/16/32 (k1_fat.h), exFAT (k1_exfat.h) or
 * NTFS (k1_ntfs.h), at the start of the stick or in the first partition that holds one. One set of functions for czytnik and
 * for the tests; a further file system is a further row here. Read only. Times come out in UTC. */
#ifndef K1_WOLUMIN_H
#define K1_WOLUMIN_H

#include <stdint.h>

#include "k1_dokument.h"
#include "k1_exfat.h"
#include "k1_fat.h"
#include "k1_ntfs.h"
#include "k1_pendrive.h"

struct k1_wolumin {
    int rodzaj; /* 12, 16, 32, K1_WOL_EXFAT, K1_WOL_NTFS (k1_pendrive.h: k1_pen_system); 0: none */
    union {
        struct fat fat;
        struct exfat exfat;
        struct ntfs ntfs;
    } u;
    union {
        struct fat_kursor fat;
        struct exfat_kursor exfat;
    } kursor; /* where the last reading of a file stopped (NTFS: inside) */
};

/* What a file or a folder is on its volume: only k1_wolumin.c looks inside. All zeros: the root folder. */
struct k1_wol_plik {
    uint64_t poczatek; /* the first cluster, or the record (NTFS) */
    uint64_t rozmiar;
    uint64_t zapisane; /* exFAT */
    int ciagly;        /* exFAT */
};

struct k1_wol_wpis {
    uint64_t polozenie; /* tells it apart on this volume */
    int folder;
    struct k1_wol_plik plik; /* plik.rozmiar of a folder: not a size to show */
    int64_t czas;       /* last change, seconds since 1970 (UTC), 0 when none */
    char nazwa[K1_DOK_NAZWA];
};

/* 0, or NOSNIK_BLAD_* (FORMAT: none of these file systems). */
int k1_wolumin_otworz(struct k1_wolumin *v, const struct k1_nosnik *n);
uint32_t k1_wolumin_klaster(const struct k1_wolumin *v); /* bytes per cluster */
/* The volume's label as a K1 name; "" when it has none. */
int k1_wolumin_etykieta(struct k1_wolumin *v, char out[K1_DOK_NAZWA]);
/* Calls `kazdy` for every entry of a folder that is to be shown (`folder` NULL: the root); it returns 0 to go on. */
int k1_wolumin_folder(struct k1_wolumin *v, const struct k1_wol_plik *folder,
                      int (*kazdy)(void *ctx, const struct k1_wol_wpis *w), void *ctx);
/* At most `ile` bytes from byte `od` of a file, piece after piece (at most 64 KiB) to `pisz`. */
int k1_wolumin_czytaj(struct k1_wolumin *v, const struct k1_wol_plik *p, uint64_t od, uint32_t ile,
                      int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx);
/* Something else wrote to the stick: nothing read before is kept. */
void k1_wolumin_zapomnij(struct k1_wolumin *v);

#endif
