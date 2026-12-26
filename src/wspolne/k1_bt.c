/* K1 — Bluetooth: the table of the service's clients and the words of the log (k1_bt.h). */
#include "k1_bt.h"

#include <stddef.h>

#include "k1_uslugi.h"

static const struct {
    const char *nazwa;
    int uid, paruje;
} klienci[K1_BT_KLIENT_MAKS + 1] = {
#define K1_X_BT_OPIS(n, nr, uid, nazwa, paruje) [nr] = { nazwa, uid, paruje },
    K1_BT_KLIENCI(K1_X_BT_OPIS)
#undef K1_X_BT_OPIS
};

static int jest(int nr)
{
    return nr >= 1 && nr <= K1_BT_KLIENT_MAKS;
}

const char *k1_bt_klient_nazwa(int nr)
{
    return jest(nr) ? klienci[nr].nazwa : NULL;
}

int k1_bt_klient_uid(int nr)
{
    return jest(nr) ? klienci[nr].uid : -1;
}

int k1_bt_klient_paruje(int nr)
{
    return jest(nr) && klienci[nr].paruje;
}

const char *k1_bt_stan_nazwa(int stan)
{
    /* k1: napis do logu */
    static const char *const nazwy[K1_BT_STAN_MAKS + 1] = { "brak karty", "wyłączony", "włączam", "włączony",
                                                            "wyłączony przełącznikiem komputera", "awaria karty" };
    return stan >= 0 && stan <= K1_BT_STAN_MAKS ? nazwy[stan] : "?";
}
