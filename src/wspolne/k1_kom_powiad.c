/* K1 — checking the messages of a zone's notifications (0.32.0, ADR 0128): a zone's VMM ↔ nadzorca ↔ gui. The VMM speaks for
 * hostile pages: the numbers here, the text in the memfd (k1_powiad_czytaj) at nadzorca and once more at gui. */
#include "k1_kom_wew.h"
#include "k1_powiad.h"

static int numer(int32_t nr)
{
    return nr >= 1 && (uint32_t)nr <= K1_PS_NR_MAKS;
}

static int strefa(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= K1_STREFY_MAKS;
}

static int dlugosc(int32_t n)
{
    return n == 0 || w(n, K1_POWIAD_MIN, K1_POWIAD_MAKS);
}

/* 1 for a valid message of this group, 0 for an invalid one and for a type of another group. */
int k1_kom_sprawdz_powiad(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_STREFA_POWIAD:
        return kier == K1_KIER_DO_NADZORCY && numer((int32_t)k->obiekt) && dlugosc(k->a) && zera(k, 1);
    case K1_KOM_POWIADOMIENIE:
        return kier == K1_KIER_OD_NADZORCY && strefa(k->obiekt) && numer(k->a) && dlugosc(k->b) && zera(k, 2);
    case K1_KOM_POWIADOMIENIE_ODP:
        return kier == K1_KIER_DO_NADZORCY && strefa(k->obiekt) && numer(k->a) && w(k->b, K1_POWIAD_ZAMKNIETE, K1_POWIAD_KLIK) &&
               zera(k, 2);
    case K1_KOM_STREFA_POWIAD_ODP:
        return kier == K1_KIER_OD_NADZORCY && numer((int32_t)k->obiekt) && w(k->a, K1_POWIAD_ZAMKNIETE, K1_POWIAD_KLIK) && zera(k, 1);
    default:
        return 0;
    }
}
