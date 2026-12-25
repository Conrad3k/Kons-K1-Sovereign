/* K1 strefa — the start screen of a session's window (0.30.0, ADR 0113; the owner's wish of 2026-12-25): the sign of the
 * application in its circle, a ring that turns around it (while its package downloads: the part that came), its name
 * and what happens. Only drawing — no state, no calls to the system (the preview on the host: podglad_startu). */
#ifndef K1_STREFA_EKRAN_STARTU_H
#define K1_STREFA_EKRAN_STARTU_H

#include <stdint.h>

#include "k1_grafika.h"

struct ekran_startu {
    int ciemny;          /* K1's theme */
    int ikona;           /* K1_IK_* */
    uint32_t kolor;      /* the zone's */
    const char *tytul;   /* the application */
    const char *sesja;   /* the session's name, "" none */
    int pobieranie;      /* 0..99 % of its package, -1: it starts */
    int bez_sieci;       /* its first start without the network: nothing turns */
    double t;            /* seconds since the start */
    int skala;           /* ekran's scale in force, % */
};

/* Into o, the whole window, at the scale. caly=0: only the ring and what is inside it — *zm (x, y, w, h in px of o) is
 * what changed since the last one drawn whole. */
void ekran_startu_rysuj(struct k1_obraz *o, const struct ekran_startu *e, int caly, int32_t zm[4]);

#endif
