/* K1 — checking the messages of the zone's connector (0.31.0, ADR 0124): the VMM ↔ lacznik. One of the groups of
 * k1_komunikat_sprawdz (k1_kom_wew.h). */
#include "k1_kom_wew.h"

#include "k1_lacznik.h"
#include "k1_siec.h"

static int polaczenie(const struct k1_komunikat *k)
{
    return k->obiekt >= 1 && k->obiekt <= K1_STREFA_POLACZENIA_MAKS && k->a >= 1;
}

static int odpowiedz(const struct k1_komunikat *k)
{
    int zuzyte = w(k->c, 1, K1_LACZNIK_BAJTY);
    if (!polaczenie(k))
        return 0;
    switch (k->b) {
    case K1_LACZ_WIECEJ:
    case K1_LACZ_ZLE_POWITANIE:
    case K1_LACZ_POZA_LISTA:
        return zera(k, 2);
    case K1_LACZ_POWITANIE:
    case K1_LACZ_POBRANE:
        return zuzyte && zera(k, 3);
    case K1_LACZ_ADRES:
    case K1_LACZ_NAZWA:
        return zuzyte && k1_siec_serwer_dobry((uint32_t)k->d) && w(k->e, 1, 65535);
    case K1_LACZ_ODMOWA:
        return k->c == 0 && k->d == 0 && w(k->e, 1, 8);
    default:
        return 0;
    }
}

int k1_kom_sprawdz_lacznik(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_LACZNIK_OKNO:
    case K1_KOM_LACZNIK_DNS:
    case K1_KOM_LACZNIK_BEZ_DNS:
        return kier == K1_KIER_DO_LACZNIKA && k->obiekt == 0 && zera(k, 0);
    case K1_KOM_LACZNIK_BAJTY:
        return kier == K1_KIER_DO_LACZNIKA && polaczenie(k) && w(k->b, 1, K1_LACZNIK_BAJTY) &&
               w(k->c, K1_LACZ_ETAP_POWITANIE, K1_LACZ_ETAP_PROSBA) && zera(k, 3);
    case K1_KOM_LACZNIK_ODP:
        return kier == K1_KIER_OD_LACZNIKA && odpowiedz(k);
    case K1_KOM_LACZNIK_POTRZEBA:
        return kier == K1_KIER_OD_LACZNIKA && k->obiekt == 0 && w(k->a, 0, 1) && zera(k, 1);
    default:
        return 0;
    }
}
