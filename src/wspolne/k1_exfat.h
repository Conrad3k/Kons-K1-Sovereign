/* K1 — reading the exFAT file system of a USB stick (0.30.0, ADR 0116): what sticks and cards over 32 GB come with. Read
 * only here (writing: k1_exfat_zapis.h); nothing on the stick is trusted: every number is checked before it is used, a
 * loop or a chain that ends too early is an error, every name becomes a valid K1 name.
 * Pure: every byte comes through `czytaj` of the stick (k1_partycje.h). */
#ifndef K1_EXFAT_H
#define K1_EXFAT_H

#include <stdint.h>

#include "k1_dokument.h"
#include "k1_partycje.h"

#define EXFAT_SEKTOR_MAKS 4096
#define EXFAT_FOLDER_MAKS (256u << 20) /* bytes of one folder at most (the specification) */
#define EXFAT_WPIS 32
#define EXFAT_ZESTAW_MAKS 19 /* the entries of one file: itself, its stream, up to 17 parts of the name */

struct exfat {
    struct k1_nosnik n;
    uint64_t start;    /* the volume on the stick, bytes */
    uint32_t sektor;   /* bytes per sector */
    uint32_t klaster;  /* bytes per cluster (up to 32 MiB) */
    uint64_t fat_od;   /* the active FAT, from the volume's start */
    uint64_t dane_od;  /* cluster 2 */
    uint32_t klastrow; /* valid numbers 2..klastrow+1 */
    uint32_t korzen;   /* the root folder's first cluster */
    uint8_t bufor[EXFAT_SEKTOR_MAKS]; /* one sector of the FAT */
    uint64_t bufor_od;
    int bufor_jest;
};

/* What a file or a folder is made of. */
struct exfat_plik {
    uint32_t klaster;   /* first cluster (0: empty) */
    int ciagly;         /* 1: its clusters follow one another, the FAT says nothing about them (NoFatChain) */
    uint64_t rozmiar;   /* bytes (a folder: of its entries; 0 for the root: as long as its chain) */
    uint64_t zapisane;  /* the first bytes really written; the rest reads as zeros */
};

struct exfat_wpis {
    uint64_t polozenie; /* its first entry, bytes from the volume's start: tells it apart */
    int folder;
    struct exfat_plik plik;
    int64_t czas;       /* last change (local time read as UTC, unless czas_utc), 0 when none */
    int czas_utc;       /* the stick says the offset from UTC: `czas` is in UTC already */
    char nazwa[K1_DOK_NAZWA];
};

/* A walk through the entries of a folder (32 bytes each), also for the writer (k1_exfat_zapis.c). */
struct exfat_spacer {
    struct exfat_plik folder;
    uint32_t klaster; /* the cluster of the next entry (0: the end) */
    uint32_t ostatni; /* the last one an entry came from */
    uint32_t w;       /* its place in the cluster */
    uint32_t krokow;
    uint64_t od;      /* bytes of the folder passed */
    uint8_t blok[EXFAT_SEKTOR_MAKS];
    uint64_t blok_od; /* from the volume's start */
    int blok_jest;
};

int exfat_otworz_w(struct exfat *f, const struct k1_nosnik *n, uint64_t start);
int exfat_etykieta(struct exfat *f, char out[K1_DOK_NAZWA]); /* "" when it has none */
/* As fat_folder; `folder` NULL: the root. */
int exfat_folder(struct exfat *f, const struct exfat_plik *folder, int (*kazdy)(void *ctx, const struct exfat_wpis *w), void *ctx);

struct exfat_kursor {
    uint32_t pierwszy, nr, klaster; /* as fat_kursor */
};
/* As fat_czytaj_od, with 64-bit sizes. */
int exfat_czytaj_od(struct exfat *f, struct exfat_kursor *k, const struct exfat_plik *p, uint64_t od, uint32_t ile,
                    int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx);

/* The entries of one file as they come (the first says how many follow), and where each of them is. */
#define EXFAT_T_PLIK 0x85
#define EXFAT_T_STRUMIEN 0xc0
#define EXFAT_T_NAZWA 0xc1
#define EXFAT_ATR_FOLDER 0x10
#define EXFAT_CIAGLY 0x02 /* NoFatChain, in the stream's flags */
struct exfat_zestaw {
    uint8_t e[EXFAT_ZESTAW_MAKS][EXFAT_WPIS];
    uint64_t gdzie[EXFAT_ZESTAW_MAKS];
    int n, ile; /* read, all of them (0: none started) */
};
int exfat_zestaw_dodaj(struct exfat_zestaw *z, const uint8_t e[EXFAT_WPIS], uint64_t polozenie); /* 1: the set is whole */
int exfat_zestaw_nazwa(const struct exfat_zestaw *z, uint16_t nazwa[255]); /* how many units, -1: not a file's set */
struct exfat_plik exfat_zestaw_plik(const struct exfat_zestaw *z);         /* what its stream says (not checked) */

/* For the writer: the cluster after `k` (0 at the end), where a cluster is (from the volume's start), the walk. */
int exfat_nastepny(struct exfat *f, uint32_t k, uint32_t *nast);
uint64_t exfat_gdzie(const struct exfat *f, uint32_t k);
void exfat_spacer_od(struct exfat *f, struct exfat_spacer *s, const struct exfat_plik *folder);
/* The next entry (copied to `e`, its place from the volume's start in *polozenie): 1, 0 at the end of the folder (its
 * space ends — an entry of type 0 is returned as any other), or NOSNIK_BLAD_*. */
int exfat_spacer_wpis(struct exfat *f, struct exfat_spacer *s, uint8_t e[EXFAT_WPIS], uint64_t *polozenie);

#endif
