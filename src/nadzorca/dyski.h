/* K1 nadzorca — disks for the installer and the data partition (ADR 0018).
 * Reads sysfs only (`sys` = its mount point; the host test passes a fake tree). */
#ifndef K1_DYSKI_H
#define K1_DYSKI_H

#include <stdint.h>

#define K1_DYSKI_MAKS 8
#define K1_ZRODLA_MAKS 4

struct k1_dysk {
    char nazwa[32];       /* sda, nvme0n1, mmcblk0, vda */
    uint64_t bajty;
    int sektor;           /* logical sector size: 512 or 4096 (others are skipped) */
    int rodzaj;           /* K1_DYSK_* */
    char efi[32], dane[32]; /* its "K1-EFI" / "K1-DANE" partitions ("" if none) */
};

struct k1_dyski {
    struct k1_dysk d[K1_DYSKI_MAKS]; /* the computer's disks (nothing removable), at least 1 GiB, in name order */
    int n;
    char zrodlo[32];      /* "K1-EFI" on a USB stick: the system the installer copies ("" none or two) */
    int zrodel;           /* how many K1 sticks (K1-EFI on USB) there are: 0, 1, 2+ */
    char zrodla[K1_ZRODLA_MAKS][32]; /* the first of them (0.28.0: with two, nadzorca picks the one with its release) */
};

/* Scans `sys`/class/block. 0, or -1 when it cannot be read. */
int k1_dyski_skanuj(const char *sys, struct k1_dyski *w);

/* A mark of the disks, sticks and their partitions as they are now (name, number in the kernel, partition name, size): it
 * differs when one of them came, went or was divided anew (0.28.0, ADR 0102). */
uint64_t k1_dyski_znak(const char *sys);

/* The USB sticks and SD cards K1 shows in Pliki (ADR 0031, 0116): whole disks with media in them and no K1 partition (K1-EFI,
 * K1-DANE: the stick K1 runs from or keeps its data on is never offered), in the order of their names. `kolejny`: the
 * kernel's number of this medium (0 when it does not say) — another stick under the same name has another one. */
struct k1_pendrive {
    char nazwa[32];
    uint64_t bajty, kolejny;
};
int k1_pendrive_spis(const char *sys, struct k1_pendrive *w, int maks); /* how many there are, at most `maks` */
/* The first of them, for the report (0.13.4): its name into `out`; 1 found, 0 none. */
int k1_pendrive_znajdz(const char *sys, char out[32]);

/* A partition as sysfs describes it (0.8.0 step 5: K1-DANE to the end of the stick): its disk, the disk's logical
 * sector size, the partition number, start and length and the disk's size — in 512-byte units, as sysfs gives them.
 * Checked: the sizes fit the disk and the sector size. 0 or -1. */
struct k1_czesc {
    char dysk[32];
    int sektor, numer;
    uint64_t od_512, dl_512, dysk_512;
};
int k1_czesc_opis(const char *sys, const char *czesc, struct k1_czesc *c);

/* Whether block device `nazwa` (a disk or a partition) is a medium the user takes out: it hangs off a USB bus (its sysfs
 * path goes through ".../usbN/...") or it is an SD card in the reader of a laptop (ADR 0129). The flash memory soldered in
 * cheap laptops (eMMC) has the same kind of name, mmcblk0, and is a disk of the computer. */
int k1_dysk_wymienny(const char *sys, const char *nazwa);

#endif
