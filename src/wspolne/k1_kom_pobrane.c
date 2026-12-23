/* K1 — checking the messages of a file from a zone into Pliki (0.11.0 step 2, ADR 0052): a zone's VMM ↔ nadzorca, nadzorca
 * ↔ gui (the window that asks the user). The VMM speaks for a hostile zone: every field here, the memfd (sealed, its
 * size, a name of K1) at nadzorca, the content at skarbiec. */
#include "k1_kom_wew.h"

static int plik(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= K1_PS_NR_MAKS;
}

static int strefa(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= K1_STREFY_MAKS;
}

static int rozmiar(int32_t niskie, int32_t wysokie)
{
    return k1_kom_u64(niskie, wysokie) <= K1_PS_ROZMIAR_MAKS;
}

/* 0.28.5 (ADR 0105): K1's window of files for a program in a zone; 0 also for another type. */
static int okno(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_STREFA_OKNO:
    case K1_KOM_OKNO_PLIKOW:
        return (k->typ == K1_KOM_STREFA_OKNO ? kier == K1_KIER_DO_NADZORCY && plik(k->obiekt)
                                             : kier == K1_KIER_OD_NADZORCY && strefa(k->obiekt)) &&
               (k->a == K1_OKNO_OTWORZ ? k->b == 0 : k->a == K1_OKNO_ZAPISZ && w(k->b, 1, K1_DOK_NAZWA - 1)) && zera(k, 2);
    case K1_KOM_STREFA_OKNO_ODP:
        return kier == K1_KIER_OD_NADZORCY && plik(k->obiekt) && w(k->a, K1_OKNO_ANULOWANE, K1_OKNO_MIEJSCE) &&
               (k->a == K1_OKNO_MIEJSCE ? k->b > 0 && w(k->c, 1, K1_DOK_NAZWA - 1) : k->b == 0 && k->c == 0) && zera(k, 3);
    case K1_KOM_STREFA_POKAZ:
        return kier == K1_KIER_OD_NADZORCY && strefa(k->obiekt) && zera(k, 0);
    case K1_KOM_OKNO_PLIKOW_ODP:
        return kier == K1_KIER_DO_NADZORCY && strefa(k->obiekt) && w(k->a, K1_OKNO_ANULOWANE, K1_OKNO_ODMOWA) && zera(k, 1);
    case K1_KOM_SKARB_ZAPIS_STREFY:
        return kier == K1_KIER_DO_NADZORCY && k->obiekt >= 1 && k->obiekt <= K1_DOK_ID_MAKS && w(k->a, 1, K1_STREFY_MAKS) &&
               w(k->b, 1, K1_DOK_NAZWA - 1) && zera(k, 2);
    default:
        return 0;
    }
}

/* 1 for a valid message of this group, 0 for an invalid one and for a type of another group. */
int k1_kom_sprawdz_pobrane(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_STREFA_PLIK:
        return kier == K1_KIER_DO_NADZORCY && plik(k->obiekt) && rozmiar(k->a, k->b) && w(k->c, 1, K1_DOK_NAZWA - 1) &&
               (k->d == 0 || plik((uint32_t)k->d)) && k->e == 0;
    case K1_KOM_STREFA_PLIK_KAWALEK:
        return kier == K1_KIER_DO_NADZORCY && plik(k->obiekt) && w(k->a, 1, (int32_t)K1_DOK_KAWALEK) &&
               w(k->b, 0, (int32_t)K1_DOK_KAWALKI_MAKS - 1) && w(k->c, 0, 1) && (k->c == 1 || k->a == (int32_t)K1_DOK_KAWALEK) &&
               zera(k, 3);
    case K1_KOM_STREFA_PLIK_KONIEC:
        return kier == K1_KIER_DO_NADZORCY && plik(k->obiekt) && (k->a == K1_PS_W_BLAD || k->a == K1_PS_W_ZOSTAWIONY) &&
               zera(k, 1);
    case K1_KOM_STREFA_PLIK_ODP:
        return kier == K1_KIER_OD_NADZORCY && plik(k->obiekt) && w(k->a, K1_PLIK_WYSLIJ, K1_PLIK_GOTOWE) &&
               w(k->b, 0, k->a == K1_PLIK_GOTOWE ? K1_PS_W_MAKS : 0) && zera(k, 2);
    case K1_KOM_POBRANIE:
        return kier == K1_KIER_OD_NADZORCY && w((int32_t)k->obiekt, 1, K1_STREFY_MAKS) && plik((uint32_t)k->a) &&
               k->a > 0 && rozmiar(k->b, k->c) && w(k->d, 1, K1_DOK_NAZWA - 1) && w(k->e, 0, K1_POB_ROD_ZMIANA);
    case K1_KOM_POBRANIE_DECYZJA:
        return kier == K1_KIER_DO_NADZORCY && w((int32_t)k->obiekt, 1, K1_STREFY_MAKS) && k->a > 0 &&
               w(k->b, K1_POB_ZOSTAW, K1_POB_ZAPISZ) && zera(k, 2);
    case K1_KOM_DOK_DO_STREFY:
        return kier == K1_KIER_DO_SKARBCA && k->obiekt >= K1_DOK_PIERWSZY && k->obiekt <= K1_DOK_ID_MAKS &&
               w(k->a, 1, K1_STREFY_MAKS) && w(k->b, 0, K1_PS_TRYB_MAKS) && zera(k, 2);
    case K1_KOM_SKARB_DO_STREFY:
        return kier == K1_KIER_DO_NADZORCY && k->obiekt >= K1_DOK_PIERWSZY && k->obiekt <= K1_DOK_ID_MAKS &&
               w(k->a, 1, K1_STREFY_MAKS) && w(k->b, 0, K1_PS_TRYB_ZAPISZ) && zera(k, 2);
    case K1_KOM_STREFA_DO_PLIK:
        return kier == K1_KIER_OD_NADZORCY && plik(k->obiekt) && k1_kom_u64(k->a, k->b) <= K1_DOK_MAKS_BAJTY &&
               w(k->c, 1, K1_DOK_NAZWA - 1) && w(k->d, 0, K1_PS_TRYB_MAKS) && k->e == 0;
    case K1_KOM_STREFA_DO_KAWALEK:
        return kier == K1_KIER_OD_NADZORCY && plik(k->obiekt) && w(k->a, 1, (int32_t)K1_DOK_KAWALEK) &&
               w(k->b, 0, (int32_t)K1_DOK_KAWALKI_MAKS - 1) && zera(k, 2);
    case K1_KOM_STREFA_DO_ODP:
        return kier == K1_KIER_DO_NADZORCY && plik(k->obiekt) && w(k->a, K1_PLIK_DALEJ, K1_PLIK_GOTOWE) &&
               w(k->b, 0, k->a == K1_PLIK_GOTOWE ? 1 : 0) && zera(k, 2);
    case K1_KOM_POBRANIE_WYNIK:
        return kier == K1_KIER_OD_NADZORCY && w((int32_t)k->obiekt, 1, K1_STREFY_MAKS) && k->a > 0 &&
               w(k->b, 0, K1_PS_W_MAKS) &&
               (k->b == K1_PS_W_ZAPISANY ? w(k->c, K1_POB_GDZIE_POBRANE, K1_POB_GDZIE_WYBRANE) &&
                                               k->d >= (int32_t)K1_DOK_PIERWSZY && w(k->e, 1, K1_TYPY_MAKS)
                                         : zera(k, 2));
    default:
        return okno(k, kier);
    }
}
