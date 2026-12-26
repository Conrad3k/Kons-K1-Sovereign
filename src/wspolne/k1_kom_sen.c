/* K1 — checking the messages of sleep (0.29.0, ADR 0109): nadzorca ↔ ekran, skarbiec → nadzorca, nadzorca → gui,
 * Ustawienia and the zones' VMMs. One of the groups of k1_komunikat_sprawdz (k1_kom_wew.h). */
#include "k1_kom_wew.h"

/* SEN_STAN: the numbers belong to a sleep that worked, and to nothing else. */
static int stan(const struct k1_komunikat *k)
{
    if (!w(k->a, 0, 1) || !w(k->b, K1_SEN_NIE_BYLO, K1_SEN_NIEUDANE))
        return 0;
    if (k->b != K1_SEN_UDANE)
        return zera(k, 2);
    return w(k->c, 0, K1_SEN_MAKS_S) && w(k->d, -1, 1000) && w(k->e, -1, 100);
}

int k1_kom_sprawdz_sen(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    if (k->obiekt != 0)
        return 0;
    switch (k->typ) {
    case K1_KOM_SEN:
        return kier == K1_KIER_STEROWANIE && w(k->a, 0, 1) && w(k->b, 0, k->a ? 0 : 1) && zera(k, 2);
    case K1_KOM_SEN_EKRAN:
        return kier == K1_KIER_DO_NADZORCY && w(k->a, K1_SEN_EKRAN_ZGASZONY, K1_SEN_EKRAN_DOTYK) && zera(k, 1);
    case K1_KOM_BLOKADA:
        return ((kier == K1_KIER_STEROWANIE && w(k->a, 0, 1)) || (kier == K1_KIER_DO_NADZORCY && k->a == 0)) && zera(k, 1);
    case K1_KOM_SEN_STAN:
        return kier == K1_KIER_OD_NADZORCY && stan(k);
    case K1_KOM_SKARB_KLUCZ:
        return ((kier == K1_KIER_STEROWANIE && k->a == 1) || (kier == K1_KIER_DO_NADZORCY && w(k->a, 0, 1))) && zera(k, 1);
    case K1_KOM_STREFA_KLUCZ:
        return kier == K1_KIER_OD_NADZORCY && w(k->a, 0, 1) && zera(k, 1);
    case K1_KOM_STREFA_POBUDKA:
        return kier == K1_KIER_OD_NADZORCY && w(k->a, 1, K1_SEN_MAKS_S) && zera(k, 1);
    default:
        return 0;
    }
}
