/* K1 strefa — one request of virtio-blk (virtio 1.2, section 5.2.6), checked field by field (invariant 6): the same for
 * every disk of a zone — its images (blk.c), an application's layer from skarbiec (warstwa_skarb.c), the disk of a
 * session (dane.c). The disk only gives its bytes (struct blk_dysk). A request no honest driver sends — without its
 * header or a place for the status, longer than BLK_ZADANIE_MAKS, a write to a read-only disk (the guest's block layer
 * refuses it first) — ends the machine. Pure, tested on the host (testy/host/test_blk.c). */
#ifndef K1_STREFA_BLK_PROSBA_H
#define K1_STREFA_BLK_PROSBA_H

#include <stdint.h>

#include "virtq.h"

#define BLK_SEKTOR 512u
#define BLK_ZADANIE_MAKS (4u << 20) /* bytes of one request (Linux: max_sectors × 512 ≤ 1280 KiB by default) */

#define BLK_ZWOLNIENIA 16u          /* ranges in one DISCARD (the config's max_discard_seg) */

#define BLK_BLAD (-1)   /* the guest gets an I/O error */
#define BLK_KONIEC (-2) /* the machine must end (*powod: why) */

struct blk_dysk {
    const char *id;     /* what the guest reads with GET_ID (at most 20 bytes) */
    uint64_t sektory;   /* its size */
    /* `dl` bytes from sector `sektor` into the writable part of the chain / out of its readable part after the header;
     * both are inside the disk and whole sectors. 0, BLK_BLAD or BLK_KONIEC. No `pisz`: the disk is read only. */
    int (*czytaj)(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl, const char **powod);
    int (*pisz)(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl);
    int (*oproznij)(void *ctx); /* what the guest wrote is kept before it hears "done"; NULL: nothing to do */
    /* `n` sectors from `sektor` (inside the disk) hold nothing the guest needs: 0 or BLK_BLAD; NULL: not offered */
    int (*zwolnij)(void *ctx, uint64_t sektor, uint64_t n);
    void *ctx;
};

#define BLK_NAGLOWEK 16u /* struct virtio_blk_outhdr: type, reserved, sector */

/* Does request `l` and writes its status; *zapisane = the bytes written, for vq_oddaj. 0, or -1: the machine must end
 * (*powod says why). */
int blk_prosba(const struct blk_dysk *d, const struct vq_lancuch *l, uint32_t *zapisane, const char **powod);

#endif
