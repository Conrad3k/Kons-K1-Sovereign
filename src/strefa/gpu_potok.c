/* K1 strefa — the pipeline of requests to the graphics broker (gpu_potok.h). */
#include "gpu_potok.h"

#include <string.h>

static const struct potok_prosba *ostatnia(const struct potok *k)
{
    return &k->p[(k->od + k->n - 1) % POTOK_MAKS];
}

int64_t potok_miejsce(const struct potok *k, uint32_t dl, uint32_t rozmiar)
{
    uint32_t pierwszy, koniec;
    if (dl == 0 || dl > rozmiar || k->n == POTOK_MAKS)
        return -1;
    if (k->n == 0)
        return 0;
    pierwszy = k->p[k->od].od;
    koniec = (ostatnia(k)->od + ostatnia(k)->dl + POTOK_WYROWNANIE - 1) / POTOK_WYROWNANIE * POTOK_WYROWNANIE;
    if (ostatnia(k)->od >= pierwszy) { /* the taken places are one piece: behind it, or before it */
        if (koniec <= rozmiar && dl <= rozmiar - koniec)
            return koniec;
        return dl <= pierwszy ? 0 : -1;
    }
    return koniec <= pierwszy && dl <= pierwszy - koniec ? (int64_t)koniec : -1; /* they go around the end */
}

struct potok_prosba *potok_dodaj(struct potok *k, uint32_t od, uint32_t dl)
{
    struct potok_prosba *p = &k->p[(k->od + k->n) % POTOK_MAKS];
    memset(p, 0, sizeof *p);
    p->od = od, p->dl = dl, p->czeka = -1;
    k->n++;
    return p;
}

int potok_zdejmij(struct potok *k, struct potok_prosba *p)
{
    if (k->n == 0)
        return 0;
    *p = k->p[k->od];
    k->od = (k->od + 1) % POTOK_MAKS;
    k->n--;
    return 1;
}
