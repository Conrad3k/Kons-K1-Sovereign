/* K1 — where a file system may start on a USB stick (0.30.0, ADR 0116; the search itself: 0.8.0 step 3, ADR 0031): the
 * start of the stick, then the partitions of its MBR or GPT table. Read only, pure: every byte comes through `czytaj` (the
 * stick in czytnik, memory in the host tests and fuzzing) and nothing on the stick is trusted. The file systems themselves:
 * k1_fat.h, k1_exfat.h, k1_ntfs.h. */
#ifndef K1_PARTYCJE_H
#define K1_PARTYCJE_H

#include <stdint.h>

/* Results of the readers besides 0 (k1_pendrive.h: the same numbers travel as K1_PEN_BLAD_*) */
#define NOSNIK_BLAD_FORMAT (-30)     /* not this file system */
#define NOSNIK_BLAD_ODCZYT (-31)     /* the stick did not give the bytes (removed?) */
#define NOSNIK_BLAD_USZKODZONY (-34) /* a number in the file system is wrong (chain, cluster, size) */
#define NOSNIK_BLAD_WINDOWS (-36)    /* NTFS: the file is compressed or encrypted by Windows */

struct k1_nosnik {
    int (*czytaj)(void *ctx, uint64_t od, void *buf, uint32_t n); /* 0, or -1 */
    void *ctx;
    uint64_t rozmiar; /* bytes */
};

/* `n` bytes at `od` from the start of the stick; never beyond its end (USZKODZONY). */
int k1_nosnik_czytaj(const struct k1_nosnik *n, uint64_t od, void *buf, uint32_t ile);

/* Calls `proba` with the start (bytes) of the stick itself, then of each partition, until it returns something else than
 * NOSNIK_BLAD_FORMAT: that is the result. NOSNIK_BLAD_FORMAT when no place holds what it looks for. */
int k1_partycje_kazda(const struct k1_nosnik *n, int (*proba)(void *ctx, uint64_t start), void *ctx);

#endif
