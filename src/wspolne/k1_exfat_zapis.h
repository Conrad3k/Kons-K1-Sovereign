/* K1 — writing onto the exFAT file system of a USB stick (0.30.0, ADR 0116): free clusters (the map of used ones and the FAT),
 * entries of folders, deleting. As k1_fat_zapis.h, used through k1_zapis.h; the reader is k1_exfat.h. A volume whose map or
 * table of capital letters is not as the specification says is only read.
 * Pure: host test (test_zapis.c), fuzzing (fuzz_zapis.c). */
#ifndef K1_EXFAT_ZAPIS_H
#define K1_EXFAT_ZAPIS_H

#include <stdint.h>

#include "k1_exfat.h"
#include "k1_fat_zapis.h"
#include "k1_pisak.h"

struct exfat_zapis {
    struct k1_pisak p;
    struct exfat f;
    struct k1_tablica fat;
    struct k1_tablica mapa;     /* a bit for each cluster: used */
    uint16_t wielkie[65536];    /* the volume's own capital letters: names are compared and summed with them */
    uint32_t szukaj;
    int czysty;
};

/* A folder that is written into; it grows, so its own entry in `rodzic` changes too. */
struct exfat_miejsce {
    struct exfat_plik plik;
    uint64_t polozenie;
    struct exfat_miejsce *rodzic; /* NULL: this is the root (plik, polozenie: nothing) */
};

int exfat_z_otworz(struct exfat_zapis *z, const struct k1_pisak *p, uint64_t start); /* NOSNIK_BLAD_TYLKO: only read */
int exfat_z_trwa(struct exfat_zapis *z, int trwa); /* as fat_z_trwa */
int exfat_z_przydziel(struct exfat_zapis *z, uint32_t ile, uint32_t *pierwszy); /* a chain in the FAT, as fat_z_przydziel */
int exfat_z_zwolnij(struct exfat_zapis *z, const struct exfat_plik *p);
int exfat_z_zajeta(struct exfat_zapis *z, const struct exfat_miejsce *folder, const char *nazwa, uint64_t oprocz);
int exfat_z_pusty_folder(struct exfat_zapis *z, uint32_t klaster);
int exfat_z_wpisz(struct exfat_zapis *z, struct exfat_miejsce *folder, const char *nazwa, int jest_folder, uint32_t klaster,
                  uint64_t rozmiar, const struct k1_zap_czas *c, uint64_t *polozenie);
int exfat_z_nazwij(struct exfat_zapis *z, struct exfat_miejsce *folder, uint64_t polozenie, const char *nazwa, uint64_t *nowe);
int exfat_z_usun(struct exfat_zapis *z, const struct exfat_miejsce *folder, uint64_t polozenie);

#endif
