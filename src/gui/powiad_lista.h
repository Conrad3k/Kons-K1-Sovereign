/* K1 gui — the list of notifications (0.32.0, ADR 0128), without drawing and channels: what waits under the bell, which of
 * them show on the screen now, what goes when there are too many. A zone can fill neither the list nor the screen: its own
 * oldest one goes, never K1's. In memory only. Pure: host test test_powiad_lista.c. */
#ifndef K1_POWIAD_LISTA_H
#define K1_POWIAD_LISTA_H

#include <stdint.h>

#include "k1_powiad.h"

#define POWIAD_MAKS 24    /* on the list */
#define POWIAD_ZE_STREFY 12 /* of one zone */
#define POWIAD_PIGULEK 3  /* on the screen at once */
#define POWIAD_OD_K1 0    /* `skad`: K1 itself (a new version); else the zone's number */

struct powiad {
    int skad;
    uint32_t nr;       /* the number the zone knows it by; 0: the zone it came from ended */
    int64_t czas;      /* when it came (CLOCK_REALTIME, s) */
    double do_kiedy;   /* on the screen until then (k1_teraz); 0: only under the bell */
    int nowe;          /* the user has not seen the list since */
    int karta;         /* on the screen as the whole card: the pointer was on it */
    struct k1_powiad t; /* of a zone; of K1: empty (its words are in gui's own language) */
};

struct powiad_lista {
    struct powiad p[POWIAD_MAKS]; /* the newest first */
    int n;
};

/* What fell out of the list with a new one: its zone hears that it is over (skad, nr; nr 0: nothing). */
struct powiad_wypadlo {
    int skad;
    uint32_t nr;
};

int powiad_szukaj(const struct powiad_lista *l, int skad, uint32_t nr); /* its place, -1 */
/* A new one on top; the same (skad, nr) takes the old one's place in the world. do_kiedy 0: not on the screen. */
void powiad_dodaj(struct powiad_lista *l, const struct powiad *p, struct powiad_wypadlo *w);
void powiad_usun(struct powiad_lista *l, int i);
/* The places of those on the screen, the newest first; how many (at most POWIAD_PIGULEK). */
int powiad_na_ekranie(const struct powiad_lista *l, int idx[POWIAD_PIGULEK]);
/* Their time: the ones that are over leave the screen (1: something did); the nearest end after `teraz`, 0: none. */
int powiad_po_czasie(struct powiad_lista *l, double teraz);
double powiad_nastepny(const struct powiad_lista *l);
/* The pointer left them, or they were hidden meanwhile: each stays at least until `do_kiedy`. */
void powiad_przedluz(struct powiad_lista *l, double do_kiedy);
void powiad_zdejmij(struct powiad_lista *l);         /* all from the screen (they stay under the bell) */
int powiad_nowych(const struct powiad_lista *l);     /* not seen yet */
void powiad_widziane(struct powiad_lista *l);        /* the user opened the list */
/* Zone `skad` ended: nobody hears of them (nr 0); zapomnij: the session forgets everything — so does the list. */
void powiad_koniec_strefy(struct powiad_lista *l, int skad, int zapomnij);

#endif
