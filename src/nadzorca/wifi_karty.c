/* K1 nadzorca — which Wi-Fi card K1 uses (0.32.3, ADR 0130; before, the first one of wifi.c). Part of nadzorca.
 *
 * One card at a time: of the cards with a driver that join networks (sysfs class/net/<card>/phy80211, nl80211: a station)
 * the one k1_wifi_wybor() names — a card on USB before the built-in one. A card on USB plugged into a working K1 waits for
 * the owner's consent first, like a wired one (zgoda_usb.c, RYZYKA R66): until then it is not switched on, so its radio is
 * silent and nothing from the air reaches its driver. All of them go to the list in Ustawienia → Sieć. */
#include "nadzorca.h"

#include "k1_urz_wejscia.h"

#include <net/if.h>

#include "k1_usb_siec.h"

#define KLASA SYS "/class/net"
#define KART_MAKS 4

static struct karta_wifi {
    struct k1_wifi_kandydat k;
    uint32_t id;
    char slot[32];
} karty[KART_MAKS]; /* as at the last look */
static int n_kart, wybrana = -1;

/* 1: card `nr` was allowed at the last look — the question is asked once, not when another card takes over. */
static int dozwolona(int nr)
{
    for (int i = 0; i < n_kart; i++)
        if (karty[i].k.nr == nr)
            return karty[i].k.zgoda;
    return 0;
}

/* The entry `nazwa` of class/net as a Wi-Fi card that joins networks → its ifindex, or 0. */
static int stacja(int kat, const char *nazwa)
{
    char p[64], v[32];
    struct stat st;
    long nr;
    if (nazwa[0] == '.' || strlen(nazwa) >= IFNAMSIZ)
        return 0;
    snprintf(p, sizeof p, "%s/phy80211", nazwa);
    if (fstatat(kat, p, &st, 0) != 0)
        return 0;
    snprintf(p, sizeof p, "%s/ifindex", nazwa);
    if (k1_czytaj_plik(kat, p, v, sizeof v) < 0 || (nr = strtol(v, NULL, 10)) <= 0 || nr > K1_SIEC_KARTA_MAKS)
        return 0;
    return wifi_nl_stacja((int)nr) ? (int)nr : 0;
}

/* May the USB card `nr` work? */
static int zgoda(int kat, const char *nazwa, int nr, uint32_t id)
{
    char p[64], v[32];
    uint8_t mac[6];
    if (dozwolona(nr))
        return 1;
    snprintf(p, sizeof p, "%s/address", nazwa);
    if (k1_czytaj_plik(kat, p, v, sizeof v) < 0 || k1_siec_mac_z_tekstu(v, mac) != 0)
        return 0;
    return zgoda_usb(K1_URZ_KARTA_SIECI, nazwa, id, mac);
}

int wifi_karta_wybrana(int kat, char *nazwa)
{
    struct karta_wifi nowe[KART_MAKS];
    struct k1_wifi_kandydat k[KART_MAKS];
    char nazwy[KART_MAKS][IFNAMSIZ];
    int n = 0;
    DIR *d = opendir(KLASA);
    struct dirent *e;
    memset(nowe, 0, sizeof nowe);
    while (d != NULL && n < KART_MAKS && (e = readdir(d)) != NULL) {
        struct karta_wifi *x = &nowe[n];
        if ((x->k.nr = stacja(kat, e->d_name)) == 0)
            continue;
        siec_identyfikuj(kat, e->d_name, &x->id, &x->k.usb, x->slot, sizeof x->slot);
        x->k.zgoda = !x->k.usb || zgoda(kat, e->d_name, x->k.nr, x->id);
        k[n] = x->k;
        snprintf(nazwy[n++], IFNAMSIZ, "%s", e->d_name);
    }
    if (d != NULL)
        closedir(d);
    memcpy(karty, nowe, sizeof karty);
    n_kart = n;
    wybrana = k1_wifi_wybor(k, n_kart);
    if (wybrana < 0)
        return 0;
    snprintf(nazwa, IFNAMSIZ, "%s", nazwy[wybrana]);
    return karty[wybrana].k.nr;
}

int wifi_karty(struct siec_karta *t, int maks)
{
    int n = 0;
    for (int i = 0; i < n_kart && n < maks; i++, n++) {
        memset(&t[n], 0, sizeof t[n]); /* compared byte by byte (siec_stan.c) */
        t[n].id = karty[i].id;
        t[n].rodzaj = K1_SIEC_WIFI;
        t[n].flagi = K1_SIEC_KF_STEROWNIK | (i == wybrana ? K1_SIEC_KF_AKTYWNA : 0) |
                     (karty[i].k.usb ? K1_SIEC_KF_USB : 0) | (karty[i].k.zgoda ? 0 : K1_SIEC_KF_BEZ_ZGODY);
        snprintf(t[n].slot, sizeof t[n].slot, "%s", karty[i].slot);
    }
    return n;
}
