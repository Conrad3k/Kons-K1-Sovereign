/* K1 czytnik — reading the FAT file system of a USB stick (0.8.0 step 3, ADR 0031): FAT12, FAT16 and FAT32 with long
 * names (VFAT), on the whole stick or in a partition of an MBR or GPT table. Read only here (writing: k1_fat_zapis.h);
 * nothing on the stick is trusted:
 * every number is checked before it is used (sizes, cluster numbers, chains — a loop or a chain that ends too early
 * is an error, never an endless loop), every name becomes a valid K1 name (k1_dok_nazwa_poprawna).
 * Pure: every byte comes through `czytaj` (the stick in czytnik, memory in the host test and fuzzing). */
#ifndef K1_FAT_H
#define K1_FAT_H

#include <stdint.h>

#include "k1_dokument.h"
#include "k1_partycje.h"

/* Results besides 0 (k1_partycje.h) */
#define FAT_BLAD_FORMAT NOSNIK_BLAD_FORMAT
#define FAT_BLAD_ODCZYT NOSNIK_BLAD_ODCZYT
#define FAT_BLAD_USZKODZONY NOSNIK_BLAD_USZKODZONY

#define FAT_SEKTOR_MAKS 4096
#define FAT_KLASTER_MAKS (256u << 10)
#define FAT_FOLDER_MAKS 65536 /* entries of one folder at most (as the FAT specification) */
#define FAT_WPIS 32           /* bytes of an entry */
#define FAT_ATR_UKRYTY 0x02
#define FAT_ATR_SYSTEMOWY 0x04
#define FAT_ATR_ETYKIETA 0x08
#define FAT_ATR_FOLDER 0x10
#define FAT_ATR_ARCHIWUM 0x20
#define FAT_ATR_DLUGA 0x0f /* a part of a long name */
#define FAT_USUNIETY 0xe5  /* the first byte of a deleted entry */

struct fat {
    struct k1_nosnik n;
    uint64_t start;          /* the volume (partition) on the stick, bytes */
    uint32_t sektor, klaster; /* bytes per sector, per cluster */
    int typ;                 /* 12, 16, 32 */
    uint64_t fat_od;         /* the first FAT, from the volume start */
    uint64_t korzen_od;      /* FAT12/16: the root folder (fixed place) */
    uint32_t korzen_wpisow;  /* FAT12/16: its entries */
    uint32_t korzen_klaster; /* FAT32: the root folder's first cluster */
    uint64_t dane_od;        /* cluster 2 */
    uint32_t klastrow;       /* data clusters: valid numbers 2..klastrow+1 */
    uint32_t n_fat;          /* copies of the FAT (0.13.0 step 3: the report's writer, src/instalator/raport.c) */
    uint64_t fat_bajty;      /* bytes of one copy */
    uint32_t fsinfo;         /* FAT32: the FSInfo sector (0: none) */
    uint8_t bufor[FAT_SEKTOR_MAKS]; /* one block of the FAT */
    uint64_t bufor_od;
    int bufor_jest;
    uint8_t etykieta[11];    /* 0.30.0: the volume's label, once its entry in the root folder was seen */
    int etykieta_jest;
};

/* An entry of a folder. `polozenie` (where its short entry is, bytes from the volume start) is what tells it apart. */
struct fat_wpis {
    uint64_t polozenie;
    int folder;
    uint32_t klaster; /* first cluster (0: an empty file) */
    uint32_t rozmiar;
    int64_t czas;     /* last change as written on the stick (local time read as UTC), 0 when none */
    char nazwa[K1_DOK_NAZWA];
};

/* Finds the file system: at the start of the stick, else in the first partition (MBR, or GPT) that holds one.
 * 0, FAT_BLAD_FORMAT or FAT_BLAD_ODCZYT. */
int fat_otworz(struct fat *f, const struct k1_nosnik *n);
/* The same at one place only: the volume that starts at byte `start` (0.30.0: k1_wolumin.h looks for every kind there). */
int fat_otworz_w(struct fat *f, const struct k1_nosnik *n, uint64_t start);

/* Calls `kazdy` for every entry of the folder whose first cluster is `klaster` (0: the root), in the order on the
 * stick; skips ".", "..", deleted ones, the volume label and hidden or system entries (as Windows shows them).
 * `kazdy` returns 0 to go on, 1 to stop. 0, or FAT_BLAD_*. */
int fat_folder(struct fat *f, uint32_t klaster, int (*kazdy)(void *ctx, const struct fat_wpis *w), void *ctx);

/* The first `ile` bytes (at most the file) of the file starting at `klaster` with `rozmiar` bytes, piece after piece
 * (at most 64 KiB each) to `pisz`, which returns 0 or -1. 0, or FAT_BLAD_* (-1 from `pisz`: FAT_BLAD_ODCZYT). */
int fat_czytaj(struct fat *f, uint32_t klaster, uint32_t rozmiar, uint32_t ile,
               int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx);
/* The same from byte `od` of the file (0.8.1 step 4: a file in pieces of 1 MiB). `k` remembers where in the chain of
 * clusters the reading stopped: the next piece of the same file goes on from there, not from the first cluster
 * (a 4 GB file has a million clusters). `k` may be NULL; a `k` of another file is not used. `od` past the end:
 * nothing is read. */
struct fat_kursor {
    uint32_t pierwszy, nr, klaster; /* the file (its first cluster), the cluster's place in the chain, the cluster */
};
int fat_czytaj_od(struct fat *f, struct fat_kursor *k, uint32_t klaster, uint32_t rozmiar, uint32_t od, uint32_t ile,
                  int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx);

/* The cluster after `k` in its chain: *nast = the next one, or 0 at its end. 0, or FAT_BLAD_* (0.13.0 step 3). */
int fat_nastepny(struct fat *f, uint32_t k, uint32_t *nast);

/* For the writer too (0.30.0, k1_fat_zapis.c): where a cluster is (from the volume's start), a walk through the entries of a
 * folder, a long name from its parts. */
uint64_t fat_gdzie(const struct fat *f, uint32_t k);
struct fat_spacer {
    int staly;         /* the fixed root folder of FAT12/16 */
    uint32_t klaster;  /* the cluster of the next entry (0: the end) */
    uint32_t ostatni;  /* the last one an entry came from */
    uint32_t w;        /* the entry's place in the cluster, or in the fixed root folder */
    uint32_t wpisow, krokow;
    int blad;
    uint8_t blok[FAT_SEKTOR_MAKS];
    uint64_t blok_od; /* from the volume's start */
    int blok_jest;
};
void fat_spacer_od(const struct fat *f, struct fat_spacer *s, uint32_t klaster); /* 0: the root */
/* The next entry (copied to `e`, its place from the volume's start in *polozenie): 1, 0 at the end of the folder's space (an
 * entry that starts with 0 is returned as any other), or FAT_BLAD_*. */
int fat_spacer_wpis(struct fat *f, struct fat_spacer *s, uint8_t e[FAT_WPIS], uint64_t *polozenie);
struct fat_dluga {
    uint16_t z[20 * 13];
    int czeka;   /* the next part expected (20..1), 0: none */
    int gotowa;  /* all parts read */
    uint8_t suma;
};
extern const uint8_t fat_dluga_miejsca[13]; /* where the 13 characters of a part are */
void fat_dluga_czesc(struct fat_dluga *d, const uint8_t e[FAT_WPIS]);
uint8_t fat_suma_krotkiej(const uint8_t n[11]);
void fat_wpis_nazwa(const struct fat_dluga *d, const uint8_t e[FAT_WPIS], char out[K1_DOK_NAZWA]); /* long, else short */
uint32_t fat_wpis_klaster(const struct fat *f, const uint8_t e[FAT_WPIS]);

/* The volume's label (0.30.0): the entry in the root folder, else the boot sector; "" when it has none. 0, or FAT_BLAD_*. */
int fat_etykieta(struct fat *f, char out[K1_DOK_NAZWA]);

/* Names (exposed for the host test): a short name 8.3 (11 bytes, flags of entry byte 12) and a long name (UTF-16,
 * up to 0 or the end) into a valid K1 name; "Plik" when nothing usable is left. */
void fat_nazwa_krotka(const uint8_t n[11], uint8_t flagi, char out[K1_DOK_NAZWA]);
void fat_nazwa_dluga(const uint16_t *z, int n, char out[K1_DOK_NAZWA]); /* also the names of exFAT and NTFS (0.30.0) */
/* A date and time in the DOS form (`d`: year from 1980, month, day; `t`: hour, minute, 2 s) as seconds since 1970 (local
 * time read as UTC); 0 when it is not a date. */
int64_t fat_czas(uint16_t t, uint16_t d);

#endif
