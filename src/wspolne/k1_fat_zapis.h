/* K1 — writing onto the FAT16 and FAT32 file systems of a USB stick (0.30.0, ADR 0116): free clusters, entries of folders with
 * their long names, deleting. The reader (k1_fat.h) finds the volume and walks its folders; this adds what changes it. Used
 * through k1_zapis.h (one set of functions for FAT and exFAT). FAT12 — sticks under 16 MB — stays read only.
 * Everything on the stick is checked as when reading; every call leaves the changed FAT on the way to the stick
 * (k1_tablica_oproznij), so that the reader's functions see it. Pure: host test (test_zapis.c), fuzzing (fuzz_zapis.c). */
#ifndef K1_FAT_ZAPIS_H
#define K1_FAT_ZAPIS_H

#include <stdint.h>

#include "k1_fat.h"
#include "k1_pisak.h"

struct k1_zap_czas {
    uint16_t t, d;   /* local time in the DOS form (fat_czas) */
    uint8_t strefa;  /* exFAT: the offset from UTC, quarters of an hour | 0x80 */
};

struct fat_zapis {
    struct k1_pisak p;
    struct fat f;
    struct k1_tablica t;  /* the FAT, all its copies */
    uint32_t szukaj;      /* the next free cluster is looked for from here */
    int64_t zajete;       /* clusters taken (less those freed) since the start: for FSInfo */
    int czysty;           /* the volume said "nothing half done" when it was opened */
};

int fat_z_otworz(struct fat_zapis *z, const struct k1_pisak *p, uint64_t start); /* NOSNIK_BLAD_TYLKO: only read */
/* 1: the volume is being changed (Windows offers to check it when it stays so), 0: all is written, with FSInfo. */
int fat_z_trwa(struct fat_zapis *z, int trwa);
/* A chain of `ile` free clusters (≥ 1), its first one in *pierwszy; NOSNIK_BLAD_MIEJSCE when there are fewer: nothing taken. */
int fat_z_przydziel(struct fat_zapis *z, uint32_t ile, uint32_t *pierwszy);
int fat_z_zwolnij(struct fat_zapis *z, uint32_t pierwszy);
/* 1 when an entry of the folder other than the one at `oprocz` (0: any) has this name, 0, or an error. */
int fat_z_zajeta(struct fat_zapis *z, uint32_t folder, const char *nazwa, uint64_t oprocz);
/* A new folder's first cluster made ready: "." and "..". */
int fat_z_pusty_folder(struct fat_zapis *z, uint32_t klaster, uint32_t rodzic, const struct k1_zap_czas *c);
/* The entry of a new file or folder (its name must not be there yet); its place in *polozenie, as the reader tells it. */
int fat_z_wpisz(struct fat_zapis *z, uint32_t folder, const char *nazwa, int jest_folder, uint32_t klaster, uint32_t rozmiar,
                const struct k1_zap_czas *c, uint64_t *polozenie);
/* Another name for the entry at `polozenie` (not taken); its new place in *nowe. */
int fat_z_nazwij(struct fat_zapis *z, uint32_t folder, uint64_t polozenie, const char *nazwa, uint64_t *nowe);
/* Deletes the entry at `polozenie` of `folder` — a folder with all it holds. */
int fat_z_usun(struct fat_zapis *z, uint32_t folder, uint64_t polozenie);

/* A name in UTF-16 (at most `maks` units); how many. For k1_exfat_zapis.c too. */
int k1_zap_utf16(const char *nazwa, uint16_t *z, int maks);

#endif
