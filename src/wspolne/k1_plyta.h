/* K1 — the whole system on K1's disc (0.33.6, ADR 0136): where the parts of the K1-EFI partition lie in the ISO.
 *
 * The ISO holds the same K1-EFI as the stick's image, but a partition of 1600 MiB is mostly zeros and a disc has no
 * partitions. So the ISO carries only what is not zero — slot A as the file /k1/a.img (GRUB starts K1 from it), everything else
 * as /k1/reszta.img — and this block says which bytes of K1-EFI they are. nadzorca puts the partition together again with
 * device-mapper (src/nadzorca/plyta.c: "linear" over the parts, "zero" between) and reads it like the one of a stick: the
 * Instalator copies it, the drivers and the zone images come from it, each checked as always (signature, digests, dm-verity):
 * the block itself is no trust. It is the same for a disc, a virtual one and the ISO written onto a stick.
 * At K1_PLYTA_OFF of the medium (the ISO's system area, behind the partition table and its entries), 512 bytes, little-endian:
 *    0 "K1P1"   4 how many parts   8 bytes of K1-EFI   16 + 24 i: part i — its first byte in K1-EFI, on the medium, its length
 *   496 BLAKE2b-128 of bytes 0..495 (damage, not attacks); unused parts are zeros
 * Pure functions (host test + fuzzing). */
#ifndef K1_PLYTA_H
#define K1_PLYTA_H

#include <stdint.h>

#define K1_PLYTA_OFF 28672u /* 28 KiB: GPT with 128 entries ends at 17 KiB, the ISO file system starts at 32 KiB */
#define K1_PLYTA_BAJTY 512u
#define K1_PLYTA_CZESCI 20
#define K1_PLYTA_SEKTOR 2048u /* every number is a multiple of a disc's sector */
#define K1_PLYTA_EFI_MIN (256ull << 20)
#define K1_PLYTA_EFI_MAKS (4096ull << 20)

struct k1_plyta {
    uint64_t bajty; /* of K1-EFI */
    uint32_t n, zero;
    struct k1_plyta_czesc {
        uint64_t od, poz, dl; /* in K1-EFI, on the medium, length */
    } c[K1_PLYTA_CZESCI];
};

/* 1: whole sectors, K1-EFI of a sensible size, the parts in the order of K1-EFI, inside it and apart from each other, on the
 * medium of `nosnik` bytes behind the system area; the rest zeros. */
int k1_plyta_dobra(const struct k1_plyta *p, uint64_t nosnik);
/* The block read from a medium of `nosnik` bytes, checked. 0 or -1 (then *p is zeros). */
int k1_plyta_czytaj(const uint8_t *b, uint64_t nosnik, struct k1_plyta *p);
void k1_plyta_zbuduj(const struct k1_plyta *p, uint8_t *b);

#endif
