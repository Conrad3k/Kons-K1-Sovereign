/* K1 gui — the list of notifications (0.32.0): see powiad_lista.h. */
#include "powiad_lista.h"

#include <string.h>

int powiad_szukaj(const struct powiad_lista *l, int skad, uint32_t nr)
{
    for (int i = 0; i < l->n; i++)
        if (l->p[i].skad == skad && l->p[i].nr == nr)
            return i;
    return -1;
}

void powiad_usun(struct powiad_lista *l, int i)
{
    if (i < 0 || i >= l->n)
        return;
    memmove(&l->p[i], &l->p[i + 1], (size_t)(l->n - i - 1) * sizeof l->p[0]);
    l->n--;
}

/* The oldest one of `skad` (-1: of any zone), how many there are in *ile. */
static int najstarsze(const struct powiad_lista *l, int skad, int *ile)
{
    int o = -1;
    *ile = 0;
    for (int i = 0; i < l->n; i++)
        if (skad < 0 ? l->p[i].skad != POWIAD_OD_K1 : l->p[i].skad == skad) {
            o = i;
            ++*ile;
        }
    return o;
}

void powiad_dodaj(struct powiad_lista *l, const struct powiad *p, struct powiad_wypadlo *w)
{
    int ile, o, idx[POWIAD_PIGULEK], n;
    *w = (struct powiad_wypadlo){ 0, 0 };
    if (p->nr != 0)
        powiad_usun(l, powiad_szukaj(l, p->skad, p->nr));
    o = najstarsze(l, p->skad, &ile);
    if (p->skad == POWIAD_OD_K1 || ile < POWIAD_ZE_STREFY)
        o = l->n < POWIAD_MAKS ? -1 : najstarsze(l, -1, &ile);
    if (o >= 0) {
        *w = (struct powiad_wypadlo){ l->p[o].skad, l->p[o].nr };
        powiad_usun(l, o);
    }
    if (p->do_kiedy > 0 && (n = powiad_na_ekranie(l, idx)) == POWIAD_PIGULEK) { /* room on the screen: the oldest of a zone */
        while (n > 1 && l->p[idx[n - 1]].skad == POWIAD_OD_K1)
            n--;
        l->p[idx[n - 1]].do_kiedy = 0;
    }
    memmove(&l->p[1], &l->p[0], (size_t)l->n * sizeof l->p[0]);
    l->p[0] = *p;
    l->n++;
}

int powiad_na_ekranie(const struct powiad_lista *l, int idx[POWIAD_PIGULEK])
{
    int n = 0;
    for (int i = 0; i < l->n && n < POWIAD_PIGULEK; i++)
        if (l->p[i].do_kiedy > 0)
            idx[n++] = i;
    return n;
}

int powiad_po_czasie(struct powiad_lista *l, double teraz)
{
    int zmiana = 0;
    for (int i = 0; i < l->n; i++)
        if (l->p[i].do_kiedy > 0 && l->p[i].do_kiedy <= teraz) {
            l->p[i].do_kiedy = 0;
            zmiana = 1;
        }
    return zmiana;
}

double powiad_nastepny(const struct powiad_lista *l)
{
    double d = 0;
    for (int i = 0; i < l->n; i++)
        if (l->p[i].do_kiedy > 0 && (d <= 0 || l->p[i].do_kiedy < d))
            d = l->p[i].do_kiedy;
    return d;
}

void powiad_przedluz(struct powiad_lista *l, double do_kiedy)
{
    for (int i = 0; i < l->n; i++)
        if (l->p[i].do_kiedy > 0 && l->p[i].do_kiedy < do_kiedy)
            l->p[i].do_kiedy = do_kiedy;
}

void powiad_zdejmij(struct powiad_lista *l)
{
    for (int i = 0; i < l->n; i++)
        l->p[i].do_kiedy = 0;
}

int powiad_nowych(const struct powiad_lista *l)
{
    int n = 0;
    for (int i = 0; i < l->n; i++)
        n += l->p[i].nowe;
    return n;
}

void powiad_widziane(struct powiad_lista *l)
{
    for (int i = 0; i < l->n; i++)
        l->p[i].nowe = 0;
}

void powiad_koniec_strefy(struct powiad_lista *l, int skad, int zapomnij)
{
    for (int i = l->n - 1; i >= 0; i--)
        if (l->p[i].skad == skad) {
            l->p[i].nr = 0;
            if (zapomnij)
                powiad_usun(l, i);
        }
}
