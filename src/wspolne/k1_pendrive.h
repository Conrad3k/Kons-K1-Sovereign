/* K1 — the list of a folder on a USB stick (0.8.0 step 3, ADR 0031): czytnik writes it, Pliki checks it entry by
 * entry. Fixed byte layout (little-endian), in a sealed memfd (K1_KOM_PEN_LISTA):
 *   header (16 B): "K1P2", entries (u32), the folder listed (u32), flags (u32: bit 0 = the folder has more entries
 *                  than the list holds)
 *   entry (160 B): id 0 (u32, K1_DOK_PIERWSZY..K1_PEN_ID_MAKS), kind 4 (K1_DOK_PLIK/FOLDER), type 5 (files: K1_TYP_*;
 *                  folders 0), 0 at 6..7, size 8 (u64, ≤ INT64_MAX; folders 0), time 16 (i64 ≥ 0, seconds since 1970),
 *                  place 24 (u64: tells it apart on the stick, for the program that writes there), name 32..159 (a valid
 *                  K1 name, NUL-padded)
 * Pure functions: host test (test_pendrive.c) and fuzzing (fuzz_pendrive.c). */
#ifndef K1_PENDRIVE_H
#define K1_PENDRIVE_H

#include <stddef.h>
#include <stdint.h>

#include "k1_dokument.h"

#define K1_PENDRIVE_MAKS 4 /* sticks K1 shows at once (0.30.0, ADR 0116): a czytnik each */
#define K1_PEN_KLIENTOW 6  /* clients of one czytnik: Pliki, nadzorca (for the zones), the applications that show its files */
#define K1_PEN_WPIS_BAJTY 160
#define K1_PEN_LISTA_NAGL 16
#define K1_PEN_WPISOW 1024 /* entries in one list at most */
#define K1_PEN_FOLDER_MAKS 16384 /* entries of one folder Pliki take, list after list (0.8.2 step 2; = K1_DOK_MAKS) */
#define K1_PEN_LISTA_MAKS (K1_PEN_LISTA_NAGL + K1_PEN_WPISOW * K1_PEN_WPIS_BAJTY)
#define K1_PEN_ID_MAKS 0x7fffffff
#define K1_PEN_GLEBOKOSC 32 /* folders inside folders Pliki follows on a stick */
_Static_assert(32 + K1_DOK_NAZWA == K1_PEN_WPIS_BAJTY, "k1_pendrive: layout");
_Static_assert(K1_PEN_FOLDER_MAKS == K1_DOK_MAKS && K1_PEN_FOLDER_MAKS % K1_PEN_WPISOW == 0, "k1_pendrive: whole lists");

/* The file system of a stick (PEN_STAN a): FAT — its own number 12 / 16 / 32 — or one of these; its name for the window and
 * the log ("FAT32", "exFAT", "NTFS"). */
#define K1_WOL_EXFAT 64
#define K1_WOL_NTFS 65
const char *k1_pen_system(int rodzaj);

/* Whether K1 writes on a file system (PEN_STAN a). */
static inline int k1_pen_zapisywalny(int rodzaj)
{
    return rodzaj == 16 || rodzaj == 32 || rodzaj == K1_WOL_EXFAT;
}

/* Results of czytnik (K1_KOM_PEN_STAN b, K1_KOM_PEN_WYNIK b) and of pisarz (K1_KOM_PISZ_STAN b, K1_KOM_PISZ_WYNIK b); the
 * same numbers as NOSNIK_BLAD_* (k1_partycje.h, k1_pisak.h) */
#define K1_PEN_BLAD_FORMAT (-30)     /* neither FAT, exFAT nor NTFS: K1 cannot read it */
#define K1_PEN_BLAD_ODCZYT (-31)     /* the stick gave no data (removed?) */
#define K1_PEN_BLAD_BRAK (-32)       /* no such entry (an old list) */
#define K1_PEN_BLAD_DUZY (-33)       /* the file is over K1_DOK_MAKS_BAJTY */
#define K1_PEN_BLAD_USZKODZONY (-34) /* the file system on the stick is damaged */
#define K1_PEN_BLAD_PAMIEC (-35)
#define K1_PEN_BLAD_WINDOWS (-36)    /* NTFS: the file is compressed or encrypted by Windows (0.30.0) */
#define K1_PEN_BLAD_MIEJSCE (-37)    /* no room on the stick (0.30.0: from pisarz, as the ones below) */
#define K1_PEN_BLAD_ZAPIS (-38)      /* the stick did not take the data (removed, a card locked with its switch) */
#define K1_PEN_BLAD_TYLKO (-39)      /* a file system K1 only reads: NTFS, FAT12 */
#define K1_PEN_BLAD_ZAJETA (-40)     /* a new name another entry of the folder has */
#define K1_PEN_BLAD_MIN (-40)

struct k1_pen_wpis {
    uint32_t id;
    uint8_t rodzaj, typ;
    uint64_t rozmiar;
    int64_t czas;
    uint64_t polozenie;
    char nazwa[K1_DOK_NAZWA];
};

/* Writes the list of `n` entries of folder `folder` into `buf` (at least K1_PEN_LISTA_NAGL + n * K1_PEN_WPIS_BAJTY);
 * returns its length. */
size_t k1_pen_lista_zapisz(const struct k1_pen_wpis *w, int n, uint32_t folder, int wiecej, uint8_t *buf);

/* Reads a list of `dl` bytes that must be of folder `folder` into `w` (room for `maks`) as entries Pliki shows
 * (rodzic = folder, pochodzenie = pendrive), their places on the stick into `polozenia` (NULL: not wanted): every field
 * checked, ids unique. The count, or -1. *wiecej = bit 0. */
int k1_pen_lista_czytaj(const uint8_t *buf, size_t dl, uint32_t folder, struct k1_dok_wpis *w, uint64_t *polozenia, int maks,
                        int *wiecej);

#endif
