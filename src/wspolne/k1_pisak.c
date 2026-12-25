/* K1 — writing onto a USB stick. See k1_pisak.h. */
#include "k1_pisak.h"

#include <string.h>

int k1_pisak_pisz(const struct k1_pisak *p, uint64_t od, const void *buf, uint32_t n)
{
    if (od > p->n.rozmiar || n > p->n.rozmiar - od)
        return NOSNIK_BLAD_USZKODZONY;
    return p->pisz(p->n.ctx, od, buf, n) == 0 ? 0 : NOSNIK_BLAD_ZAPIS;
}

int k1_pisak_zera(const struct k1_pisak *p, uint64_t od, uint64_t n)
{
    static const uint8_t zera[K1_TABLICA_OKNO];
    while (n > 0) {
        uint32_t ile = n < sizeof zera ? (uint32_t)n : (uint32_t)sizeof zera;
        int r = k1_pisak_pisz(p, od, zera, ile);
        if (r != 0)
            return r;
        od += ile;
        n -= ile;
    }
    return 0;
}

int k1_pisak_synchronizuj(const struct k1_pisak *p)
{
    return p->synchronizuj(p->n.ctx) == 0 ? 0 : NOSNIK_BLAD_ZAPIS;
}

int k1_tablica_oproznij(const struct k1_pisak *p, struct k1_tablica *t)
{
    if (!t->jest || !t->zmienione)
        return 0;
    for (int i = 0; i < t->kopii; i++) {
        int r = k1_pisak_pisz(p, t->od + (uint64_t)i * t->bajty + t->okno + t->zm_od, t->b + t->zm_od, t->zm_do - t->zm_od);
        if (r != 0)
            return r;
    }
    t->zmienione = 0;
    return 0;
}

int k1_tablica_daj(const struct k1_pisak *p, struct k1_tablica *t, uint64_t od, uint32_t n, int zmiana, uint8_t **w)
{
    if (od >= t->bajty || n > t->bajty - od || od % n != 0)
        return NOSNIK_BLAD_USZKODZONY;
    if (!t->jest || od < t->okno || od + n > t->okno + t->dl) {
        int r = k1_tablica_oproznij(p, t);
        if (r != 0)
            return r;
        t->jest = 0;
        t->okno = od - od % K1_TABLICA_OKNO;
        t->dl = t->bajty - t->okno < K1_TABLICA_OKNO ? (uint32_t)(t->bajty - t->okno) : K1_TABLICA_OKNO;
        if ((r = k1_nosnik_czytaj(&p->n, t->od + t->okno, t->b, t->dl)) != 0)
            return r;
        t->jest = 1;
    }
    if (zmiana) {
        uint32_t o = (uint32_t)(od - t->okno);
        t->zm_od = !t->zmienione || o < t->zm_od ? o : t->zm_od;
        t->zm_do = !t->zmienione || o + n > t->zm_do ? o + n : t->zm_do;
        t->zmienione = 1;
    }
    *w = t->b + (od - t->okno);
    return 0;
}
