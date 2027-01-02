/* K1 instalator — bytes onto a disk that may be failing (0.33.6, ADR 0135). One way to copy for every job of the writing
 * program (install, update from a stick, update through the network):
 *   - zapis_proba(): before anything is wiped — a pattern written at a few places of the target and read back from it, then the
 *     old bytes put back. A disk that refuses writes, drops them or is smaller than it says is refused with nothing lost;
 *   - zapis_kopiuj(): MiB by MiB, each with its digest. A read or a write that fails is tried again (ZAPIS_PROBY times, with a
 *     pause), in small pieces, so one bad moment of a USB port does not end the job. Afterwards everything is read back from
 *     the target and compared with the digests; a MiB that differs is written again. The signed content is checked against its
 *     manifest's digest on the target itself;
 *   - an interrupted job goes on: what the target holds already is not written again (only while it matches from the start).
 *   - zapis_maly(): a small piece (a table, grubenv, zeros) written, read back and compared, again when it differs.
 * Pieces end on whole MiB of the target, so a disk with sectors of 4096 bytes is written in whole sectors too.
 * Pure: the devices come as functions (src/instalator/urzadzenia.c; the host test test_zapis_dysku.c breaks them). */
#ifndef K1_INSTALATOR_ZAPIS_H
#define K1_INSTALATOR_ZAPIS_H

#include <stddef.h>
#include <stdint.h>

#define ZAPIS_KAWALEK (1024u * 1024u)
#define ZAPIS_DROBNY (64u * 1024u) /* the pieces a failed MiB is tried again in */
#define ZAPIS_PROBY 4
#define ZAPIS_ZAKRESY 5
#define ZAPIS_MIB_MAKS 1664u /* the largest job in pieces: a whole K1-EFI and the ends of its ranges */
#define ZAPIS_MIEJSCA 4      /* places of zapis_proba */

struct zapis_urz {
    void *ctx;
    /* 0, or -1 with errno; `n` at most ZAPIS_KAWALEK */
    int (*zrodlo)(void *ctx, uint64_t od, void *b, size_t n);
    int (*czytaj)(void *ctx, uint64_t od, void *b, size_t n); /* the target, from the disk itself */
    int (*pisz)(void *ctx, uint64_t od, const void *b, size_t n);
    int (*sync)(void *ctx);
    void (*pauza)(void *ctx, int proba); /* before try `proba` (2..ZAPIS_PROBY) */
};

/* One range: `n` bytes from `zr` of the source to `cel` of the target and, with `kopia` != ZAPIS_BEZ_KOPII, to `kopia` too
 * (the other slot). With `skrot`: [podpis_od, podpis_od + podpis_n) of the source has this BLAKE2b-256 — checked on the
 * target (it must lie in the range). */
#define ZAPIS_BEZ_KOPII UINT64_MAX
struct zapis_zakres {
    uint64_t zr, n, cel, kopia;
    const uint8_t *skrot;
    uint64_t podpis_od, podpis_n;
};

enum zapis_nosnik { ZAPIS_NIC = 0, ZAPIS_ZRODLO = 1, ZAPIS_CEL = 2 };

/* What went wrong, for the log, the window and the report. */
struct zapis_stan {
    enum zapis_nosnik nosnik; /* the medium of the last failure */
    uint64_t gdzie;           /* its byte there */
    int blad;                 /* errno, 0: the bytes differ */
    uint32_t ponowione;       /* reads and writes tried again that then worked */
    uint32_t pominiete;       /* MiB the target had already */
    uint32_t poprawione;      /* MiB written again after the check */
};

enum zapis_wynik {
    ZAPIS_OK = 0,
    ZAPIS_BLAD_ODCZYT = -1,  /* the source cannot be read (or gives other bytes every time) */
    ZAPIS_BLAD_ZAPIS = -2,   /* the target cannot be written or read */
    ZAPIS_BLAD_SPRAWDZ = -3, /* the target gives back other bytes than written */
    ZAPIS_BLAD_ARG = -4,     /* ranges that do not fit the limits above */
};

/* `postep`(ctx, zrobione, wszystko, sprawdzanie): bytes of both passes together. */
typedef void (*zapis_postep)(void *ctx, uint64_t zrobione, uint64_t wszystko, int sprawdzanie);

enum zapis_wynik zapis_kopiuj(const struct zapis_urz *u, const struct zapis_zakres *z, int n, zapis_postep postep, void *ctx,
                              struct zapis_stan *s);
/* `n` (1..ZAPIS_KAWALEK) bytes `b` (NULL: zeros) to byte `od` of the target, on the disk when it returns. */
enum zapis_wynik zapis_maly(const struct zapis_urz *u, uint64_t od, const void *b, size_t n, struct zapis_stan *s);
/* `gdzie`: n (1..ZAPIS_MIEJSCA) bytes of the target, whole ZAPIS_DROBNY apart. ZAPIS_BLAD_ZAPIS also when the disk took the
 * pattern but not its old bytes back; *nietkniety = 1: the target is as it was. */
enum zapis_wynik zapis_proba(const struct zapis_urz *u, const uint64_t *gdzie, int n, struct zapis_stan *s, int *nietkniety);

#endif
