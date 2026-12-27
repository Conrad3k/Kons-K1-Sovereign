/* K1 — network cards on USB (k1_usb_siec.h). */
#include "k1_usb_siec.h"

#include <string.h>

#include "k1_siec.h"

#define KLASA_KOMUNIKACJA 0x02
#define KLASA_HUB 0x09
#define KLASA_BEZPRZEWODOWA 0xe0
#define KLASA_PRODUCENTA 0xff

/* What the makers of Wi-Fi and Ethernet cards write in the product text. "Wireless" alone is not here: mice, keyboards and
 * game pads say it too. */
static const char *const WIFI[] = { "802.11", "wlan", "wi-fi", "wifi", "wireless lan", "wireless network", "wireless usb adapter" };
static const char *const KABEL[] = { "ethernet", "gigabit", "10/100", "usb lan", "usb 2.0 lan", "usb 3.0 lan" };

static int litera(int c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static int zawiera(const char *t, const char *s)
{
    for (; t != NULL && *t != '\0'; t++) {
        size_t i = 0;
        while (s[i] != '\0' && litera((unsigned char)t[i]) == s[i])
            i++;
        if (s[i] == '\0')
            return 1;
    }
    return 0;
}

#define KTORYS(t, tab) ktorys(t, tab, sizeof(tab) / sizeof(tab)[0])
static int ktorys(const char *t, const char *const *tab, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (zawiera(t, tab[i]))
            return 1;
    return 0;
}

int k1_usb_siec_bez_sterownika(const struct k1_usb_urzadzenie *u)
{
    int wolny = 0, kabel = 0;
    if (u == NULL || u->klasa == KLASA_HUB)
        return 0;
    for (int i = 0; i < u->n && i < K1_USB_INTERFEJSY_MAKS; i++) {
        int k = u->i[i].klasa, p = u->i[i].podklasa;
        if (u->i[i].siec)
            return 0;
        if (u->i[i].sterownik)
            continue;
        wolny |= k == KLASA_PRODUCENTA;
        /* CDC: Ethernet (ECM 06, NCM 0d); RNDIS (e0/01/03, 02/02/ff) */
        kabel |= (k == KLASA_KOMUNIKACJA && (p == 0x06 || p == 0x0d || (p == 0x02 && u->i[i].protokol == 0xff))) ||
                 (k == KLASA_BEZPRZEWODOWA && p == 0x01 && u->i[i].protokol == 0x03);
    }
    if (wolny && KTORYS(u->produkt, WIFI))
        return K1_SIEC_WIFI;
    return kabel || (wolny && KTORYS(u->produkt, KABEL)) ? K1_SIEC_PRZEWODOWA : 0;
}

int k1_usb_plyta(uint32_t id)
{
    static const uint32_t PLYTY[] = {
        0x0bda1a2bu, /* Realtek: RTL8811CU / 8821CU, 8831AU, 8832BU… */
        0x0bdaa192u, /* Realtek RTL8192FU */
        0x0e8d2870u, /* MediaTek MT7612U */
        0x148f2878u, /* MediaTek (Ralink) MT7601U */
    };
    for (size_t i = 0; i < sizeof PLYTY / sizeof PLYTY[0]; i++)
        if (PLYTY[i] == id)
            return 1;
    return 0;
}

void k1_usb_plyta_polecenie(int krok, uint8_t b[K1_USB_POLECENIE])
{
    static const uint8_t PODPIS[4] = { 0x55, 0x53, 0x42, 0x43 }; /* "USBC" */
    memset(b, 0, K1_USB_POLECENIE);
    memcpy(b, PODPIS, sizeof PODPIS);
    b[4] = (uint8_t)(krok + 1); /* the tag: comes back in the answer */
    b[14] = 6;                  /* the command's length; no data, unit 0 */
    if (krok == 0) {
        b[15] = 0x1e; /* PREVENT ALLOW MEDIUM REMOVAL: allow */
    } else {
        b[15] = 0x1b; /* START STOP UNIT */
        b[19] = 0x02; /* LoEj: eject */
    }
}

int k1_wifi_wybor(const struct k1_wifi_kandydat *k, int n)
{
    int j = -1;
    for (int i = 0; k != NULL && i < n; i++) {
        if (!k[i].zgoda || k[i].nr <= 0)
            continue;
        if (j < 0 || (k[i].usb && !k[j].usb) || (!k[i].usb == !k[j].usb && k[i].nr < k[j].nr))
            j = i;
    }
    return j;
}
