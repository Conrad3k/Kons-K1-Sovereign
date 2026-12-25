/* K1 — reading the NTFS file system of a USB disk (0.30.0, ADR 0116): folders with their names and times, files, the
 * volume's label. Read only and only here: K1 never writes NTFS. Nothing on the disk is trusted: every offset and length is
 * checked against the record it lies in before it is used, no list is followed without an end, every name becomes a valid
 * K1 name. Files compressed or encrypted by Windows are an error (NOSNIK_BLAD_WINDOWS), never wrong content.
 * Pure: every byte comes through `czytaj` of the stick (k1_partycje.h). */
#ifndef K1_NTFS_H
#define K1_NTFS_H

#include <stdint.h>

#include "k1_dokument.h"
#include "k1_partycje.h"

#define NTFS_REKORD_MAKS 4096      /* a record of the MFT: 1 KiB, or 4 KiB on disks with such sectors */
#define NTFS_BLOK_MAKS (64u << 10) /* a block of a folder's index: 4 KiB as a rule */
#define NTFS_LISTA_MAKS (64u << 10) /* the list of a file's parts ($ATTRIBUTE_LIST), when one record does not hold them */
#define NTFS_PRZEBIEGOW 512        /* runs of clusters known at once; further ones are read when needed */
#define NTFS_KORZEN 5              /* the root folder's record */

/* Clusters one after another: `ile` from `vcn` of the file on, at `lcn` of the volume (NTFS_DZIURA: zeros, never written). */
struct ntfs_przebieg {
    uint64_t vcn, ile, lcn;
};
#define NTFS_DZIURA UINT64_MAX

/* One attribute of a file as a stream of bytes: its content ($DATA), a folder's index, a label… */
struct ntfs_strumien {
    uint64_t rekord;   /* the file's record */
    uint32_t typ;      /* the attribute's type */
    int indeks;        /* 1: the attribute named "$I30" (a folder's index), 0: the one without a name */
    uint64_t rozmiar, zapisane; /* bytes; the first ones really written, the rest reads as zeros */
    int maly;          /* 1: the bytes are in the record itself (in `b`) */
    int windows;       /* 1: compressed or encrypted */
    uint8_t b[NTFS_REKORD_MAKS];
    struct ntfs_przebieg p[NTFS_PRZEBIEGOW];
    int n;
    uint64_t od, do_;  /* the clusters of the file p[] covers: od..do_-1 */
};

struct ntfs {
    struct k1_nosnik n;
    uint64_t start;    /* the volume on the stick, bytes */
    uint32_t klaster;  /* bytes per cluster */
    uint64_t klastrow; /* of the volume */
    uint32_t rekord;   /* bytes per record */
    struct ntfs_strumien mft; /* the records themselves */
    struct ntfs_strumien dane; /* the file read last (the next piece of it goes on from here) */
    int dane_jest;
};

struct ntfs_wpis {
    uint64_t polozenie; /* the folder and the place in its index: tells it apart (a file may have two names) */
    uint64_t rekord;    /* its record: what is read */
    int folder;
    uint64_t rozmiar;
    int64_t czas;       /* last change, seconds since 1970, UTC; 0 when none */
    char nazwa[K1_DOK_NAZWA];
};

int ntfs_otworz_w(struct ntfs *f, const struct k1_nosnik *n, uint64_t start);
int ntfs_etykieta(struct ntfs *f, char out[K1_DOK_NAZWA]); /* "" when it has none */
/* As fat_folder; `rekord`: the folder (NTFS_KORZEN: the root). Hidden and system files, and links are left out. */
int ntfs_folder(struct ntfs *f, uint64_t rekord, int (*kazdy)(void *ctx, const struct ntfs_wpis *w), void *ctx);
/* At most `ile` bytes from byte `od` of the file, piece after piece to `pisz`. 0, or NOSNIK_BLAD_*. */
int ntfs_czytaj_od(struct ntfs *f, uint64_t rekord, uint64_t od, uint32_t ile,
                   int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx);

/* k1_ntfs_rekord.c: the records and their attributes, for k1_ntfs.c. */
int ntfs_poprawki(uint8_t *b, uint32_t n, const char znak[4]); /* the fixups of a block just read */
int ntfs_rekord(struct ntfs *f, uint64_t nr, uint8_t *b);      /* a record in use, checked */
int ntfs_mft_otworz(struct ntfs *f, uint64_t lcn);             /* the stream of the records, from the first of them */
/* The stream of an attribute: 0, NOSNIK_BLAD_FORMAT when the file has none, or another NOSNIK_BLAD_*. */
int ntfs_strumien_otworz(struct ntfs *f, struct ntfs_strumien *s, uint64_t rekord, uint32_t typ, int indeks);
int ntfs_strumien_czytaj(struct ntfs *f, struct ntfs_strumien *s, uint64_t od, void *buf, uint32_t n);
/* The value of an attribute kept in record `b` itself: its bytes and *dl, or NULL. */
const uint8_t *ntfs_wartosc(const struct ntfs *f, const uint8_t *b, uint32_t typ, uint32_t *dl);

#endif
