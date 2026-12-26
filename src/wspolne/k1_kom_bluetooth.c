/* K1 — checking the Bluetooth messages (0.31.5, ADR 0127): nadzorca ↔ bluetooth, bluetooth ↔ gui, Ustawienia. */
#include "k1_kom_wew.h"

#include "k1_bt.h"

#define ERRNO_MAKS 4095

static int adres(const int32_t p1, const int32_t p2, struct k1_bt_adres *a)
{
    return k1_bt_adres_z_pol(p1, p2, a) == 0;
}

static int prosba(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= K1_BT_PROSBA_MAKS;
}

static int gniazdo(const struct k1_komunikat *k)
{
    if (!w(k->a, 1, K1_BT_GN_MAKS) || !zera(k, 2))
        return 0;
    switch (k->a) {
    case K1_BT_GN_NASLUCH:
        return k->obiekt == 0 && (k->b == K1_BT_PSM_HID_STER || k->b == K1_BT_PSM_HID_PRZER || k->b == K1_BT_PSM_AVDTP);
    case K1_BT_GN_POLACZENIE:
        return prosba(k->obiekt) && (k1_bt_psm_dobry(k->b, K1_BT_ADR_KLASYCZNY) || k->b == K1_BT_PSM_ATT);
    case K1_BT_GN_HID:
        return prosba(k->obiekt) && k->b == 0;
    default:
        return k->obiekt == 0 && k->b == 0;
    }
}

static int do_nadzorcy(const struct k1_komunikat *k)
{
    struct k1_bt_adres a;
    if (!prosba(k->obiekt) || k->e != 0)
        return 0;
    if (k->a == K1_BT_GN_HID || k->a == K1_BT_GN_RADIO)
        return zera(k, 1);
    return k->a == K1_BT_GN_POLACZENIE && adres(k->c, k->d, &a) && k1_bt_psm_dobry(k->b, a.typ);
}

static int urzadzenie(const struct k1_komunikat *k)
{
    struct k1_bt_adres a;
    return k->obiekt < K1_BT_LISTA_MAKS && adres(k->a, k->b, &a) && w(k->c, 0, K1_BT_R_MAKS) &&
           w(k->d, 0, K1_BT_W_MAKS << 8 | K1_BT_U_BITY) && (k->d & 0xFF & ~K1_BT_U_BITY) == 0 && w(k->e, -1, 100);
}

static int pytanie(const struct k1_komunikat *k)
{
    struct k1_bt_adres a;
    return prosba(k->obiekt) && adres(k->a, k->b, &a) && w(k->c, 0, K1_BT_P_MAKS) && w(k->d, 0, K1_BT_KOD_MAKS) &&
           w(k->e, 0, k->c == K1_BT_P_WPISZ ? 6 : 0) && (k->c != K1_BT_P_KONIEC || k->d == 0);
}

/* bluetooth ↔ its clients */
static int klient(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    struct k1_bt_adres a;
    switch (k->typ) {
    case K1_KOM_BT_STAN:
        return kier == K1_KIER_OD_BLUETOOTH && k->obiekt == 0 && w(k->a, 0, K1_BT_STAN_MAKS) && w(k->b, 0, 1) &&
               w(k->c, 0, K1_BT_LISTA_MAKS) && w(k->d, 0, k->c) && k->e == 0;
    case K1_KOM_BT_URZADZENIE:
        return kier == K1_KIER_OD_BLUETOOTH && urzadzenie(k);
    case K1_KOM_BT_NAZWA:
        return kier == K1_KIER_OD_BLUETOOTH && k->obiekt < 2u * K1_BT_LISTA_MAKS && ((k->obiekt & 1u) == 0 || zera(k, 3));
    case K1_KOM_BT_PYTANIE:
        return kier == K1_KIER_OD_BLUETOOTH && pytanie(k);
    case K1_KOM_BT_USTAW:
        return kier == K1_KIER_DO_BLUETOOTH && k->obiekt == 0 && w(k->a, K1_BT_CO_WLACZ, K1_BT_CO_SZUKAJ) &&
               w(k->b, 0, 1) && zera(k, 2);
    case K1_KOM_BT_DZIALAJ:
        return kier == K1_KIER_DO_BLUETOOTH && k->obiekt == 0 && adres(k->a, k->b, &a) && w(k->c, 1, K1_BT_D_MAKS) &&
               zera(k, 3);
    case K1_KOM_BT_ODPOWIEDZ:
        return kier == K1_KIER_DO_BLUETOOTH && prosba(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    default:
        return 0;
    }
}

/* Bluetooth; 0 also for a type of another group. */
int k1_kom_sprawdz_bluetooth(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_BT_GNIAZDO:
        return kier == K1_KIER_OD_NADZORCY && gniazdo(k);
    case K1_KOM_BT_ODMOWA:
        return kier == K1_KIER_OD_NADZORCY && prosba(k->obiekt) && w(k->a, K1_BT_GN_POLACZENIE, K1_BT_GN_HID) &&
               w(k->b, 1, ERRNO_MAKS) && zera(k, 2);
    case K1_KOM_BT_KLIENT:
        return kier == K1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 1, K1_BT_KLIENT_MAKS) && w(k->b, 0, 0xFFFF) &&
               zera(k, 2);
    case K1_KOM_BT_PROSBA:
        return kier == K1_KIER_DO_NADZORCY && do_nadzorcy(k);
    case K1_KOM_TEST_BLUETOOTH:
        return kier == K1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 0, K1_BT_KLIENT_MAKS) && zera(k, 1);
    case K1_KOM_BT_KANAL:
        return kier == K1_KIER_OD_NADZORCY && k->obiekt == 0 && zera(k, 0);
    default:
        return klient(k, kier);
    }
}
