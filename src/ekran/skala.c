/* K1 ekran — the interface scale on this screen (ADR 0089; 0.21.0 step 3): the scale in force and how the clients learn
 * it. ekran itself still draws at 100 % (step 6 of the plan). A client converts with the scale that came just before
 * its WITAJ (src/przybornik/k1_klient.c), so K1_UST_SKALA_EKRANU always goes first and a new scale goes out as a new
 * WITAJ; an application then gives its window again in the new size (zamiana, powierzchnie.c). */
#include "ekran.h"

#include "k1_log.h"

/* The scale in force: the user's choice (K1_UST_SKALA, 0 automatic). Until step 8 of the plan the automat only logs
 * (skala_loguj) and "automatic" is 100 %. */
static int32_t obowiazujaca(void)
{
    return s.ust[K1_UST_SKALA] != 0 ? s.ust[K1_UST_SKALA] : 100;
}

void skala_przestaw(void)
{
    int32_t nowa = obowiazujaca();
    int i;
    if (nowa == s.ust[K1_UST_SKALA_EKRANU])
        return;
    s.ust[K1_UST_SKALA_EKRANU] = nowa;
    k1_log(TAG, "skala interfejsu: %d %%", (int)nowa);
    for (i = 0; i < MAKS_POW; i++) /* an application's window comes again, in its size at the new scale */
        if (s.p[i].uzyta && s.p[i].rodzaj == K1_POW_OKNO && s.kl[s.p[i].kl].rola == K1_ROLA_APLIKACJA)
            s.p[i].po_skali = 1;
    for (i = 0; i < MAKS_KLIENTOW; i++)
        if (s.kl[i].fd >= 0 && s.kl[i].rola != K1_ROLA_WEJSCIE)
            witaj(i);
}
