/* K1 Instalator (window) — what K1 can do on each disk (0.28.0, ADR 0102): one line in the disk's card, said before the
 * user chooses, and the disk chosen at first. Until 0.27 a disk on which K1 did not fit beside the other system only
 * offered "the whole disk", without a word why. Pure: only the map from nadzorca (obok.c); podglad_instalatora checks it. */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_okno_zapisu.h"
#include "instalacja.h"

/* Why K1 cannot go beside what is on disk `i`, whose place is only the whole disk; NULL: there is nothing beside. */
static const char *powod(int i)
{
    const struct dysk *d = &dyski[i];
    if (d->mapa != K1_MAPA_GPT || !inne_systemy(i))
        return NULL;
    if (d->mapa_flagi & (int32_t)K1_MAPA_FL_KOPIA)
        return T("Tylko cały dysk: jedna z dwóch kopii tablicy partycji jest uszkodzona.");
    if (d->mapa_flagi & (int32_t)K1_MAPA_FL_WIECEJ)
        return T("Tylko cały dysk: jest na nim za dużo partycji.");
    return T("Tylko cały dysk: partycje K1 nie leżą obok siebie.");
}

int ocena_dysku(int i, char *b, size_t n)
{
    int32_t od = 0, mib = 0;
    int r = miejsce_dysku(i, &od, &mib), p;
    char s[24];
    const char *t;
    b[0] = '\0';
    mapa_rozmiar(mib, s, sizeof s);
    if (r == MIEJSCE_K1) {
        if (!resztka_k1(i))
            return OCENA_K1; /* the card says it already */
        snprintf(b, n, "%s", T("Została na nim część K1. Można zainstalować go w jej miejscu albo ją usunąć."));
        return OCENA_RESZTKA;
    }
    if (r == MIEJSCE_WOLNE) {
        if (mib >= (int32_t)K1_OKNO_MIN_MIB) {
            snprintf(b, n, T("K1 zmieści się obok: %s wolnego miejsca."), s);
            return OCENA_OBOK;
        }
        if ((p = partycja_dla_k1(i)) >= 0) {
            mapa_rozmiar(dyski[i].czesci[p].mib, s, sizeof s);
            snprintf(b, n, T("K1 może zająć partycję %s, resztę dysku zostawi."), s);
            return OCENA_PARTYCJA;
        }
        if (mib == 0)
            snprintf(b, n, "%s", T("Obok się nie zmieści: nie ma wolnego miejsca, potrzeba 16 GB."));
        else
            snprintf(b, n, T("Obok się nie zmieści: %s wolnego miejsca, potrzeba 16 GB."), s);
        return OCENA_CIASNO;
    }
    if (dyski[i].mapa == K1_MAPA_PUSTY)
        return OCENA_PUSTY; /* "Pusty dysk" is in the card */
    if ((t = powod(i)) != NULL)
        snprintf(b, n, "%s", t);
    return OCENA_CALY;
}

/* The disk chosen when the list comes: the only one; of several, the one where K1 takes nothing away — beside another
 * system or an empty disk, the larger room first. -1: the user chooses. */
int najlepszy_dysk(void)
{
    int32_t najwiecej = 0;
    int w = -1;
    if (n_dyskow == 1)
        return 0;
    for (int i = 0; i < n_dyskow; i++) {
        char b[120];
        int32_t od, mib = 0;
        int o = ocena_dysku(i, b, sizeof b);
        if (o == OCENA_PUSTY)
            mib = dyski[i].mib;
        else if (o == OCENA_OBOK)
            miejsce_dysku(i, &od, &mib);
        if (mib > najwiecej)
            najwiecej = mib, w = i;
    }
    return w;
}
