/* K1 czytnik — state shared by the modules (split in 0.30.0, ADR 0116):
 *   main.c    the start, the loop, nadzorca's channel (new clients) and what Pliki ask for (PEN_*)
 *   znane.c   the stick: the entries told about so far, a folder listed, a piece of a file
 *   klienci.c the applications (and nadzorca, for the zones) that read a file where it is: DOK_* as from skarbiec */
#ifndef K1_CZYTNIK_H
#define K1_CZYTNIK_H

#include <stdint.h>

#include "k1_komunikat.h"
#include "k1_pendrive.h"
#include "k1_wolumin.h"

#define TAG "K1-CZYTNIK"
#define FD_NADZORCA 3
#define FD_NOSNIK 4

/* What the clients may ask about: the entries of the lists sent to Pliki. */
struct znany {
    uint64_t polozenie;
    struct k1_wol_plik plik;
    uint32_t folder_id; /* the folder it is in (0: the main one) */
    uint8_t folder, typ, zapomniany;
    int64_t czas;
    char nazwa[K1_DOK_NAZWA];
};

/* znane.c */
extern struct k1_wolumin wol;
extern int wol_jest;                 /* 1: the file system can be read */
int nosnik_otworz(void);             /* 0, or K1_PEN_BLAD_* */
const struct znany *znany(uint32_t id);
/* The entries of folder `id` from its entry `od` on, as the list for Pliki in `lista`: its length, or K1_PEN_BLAD_*;
 * *n: the entries in it, *wiecej: the folder has more. */
int spis_folderu(uint32_t id, uint32_t od, uint8_t *lista, int *n, int *wiecej);
/* Calls `f` for every known file of folder `folder_id`, in the order they were listed. */
void znane_folderu(uint32_t folder_id, void (*f)(void *ctx, uint32_t id, const struct znany *z), void *ctx);
/* K1 wrote on the stick: whether file `id` and the known files beside it are still there — the ones that are not are forgotten,
 * so that nobody reads what took their place. */
void sprawdz_znane(uint32_t id);
/* A sealed memfd of `przed` (dl bytes: a name, or nothing) and at most `ile` bytes of file `z` from byte `od`: the fd, or
 * K1_PEN_BLAD_*. */
int tresc_do_memfd(const struct znany *z, const char *przed, size_t dl, uint64_t od, uint32_t ile);

/* klienci.c */
struct klient {
    int fd;       /* -1: a free row */
    int apl;      /* the application; 0: nadzorca */
    uint32_t plik; /* the file it was given; 0: any (nadzorca) */
};
void klient_obsluz(const struct klient *kl, const struct k1_komunikat *k);

#endif
