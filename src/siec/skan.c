/* K1 siec — what the kernel says a Wi-Fi card heard (0.31.0, ADR 0122; before: in nadzorca). Nadzorca hands over nl80211's answers
 * as they are; here, in the cage, each becomes a record: the kernel's numbers and the description from the air, which only
 * wifi.c reads. Pure (test_wifi, fuzz_wifi). */
#include "wifi.h"

#include <string.h>

#include <linux/nl80211.h>

#include "k1_nl.h"

/* The attributes of one answer (NL80211_CMD_NEW_SCAN_RESULTS) → a record at the end of *r, or counted as left out. */
static void punkt(const uint8_t *atr, size_t dl, struct k1_wifi_rekordy *r)
{
    const struct nlattr *t[NL80211_ATTR_BSS + 1], *b[NL80211_BSS_MAX + 1], *ie;
    struct k1_wifi_rekord p;
    if (k1_nl_atrybuty(atr, dl, t, NL80211_ATTR_BSS) != 0 || t[NL80211_ATTR_BSS] == NULL ||
        k1_nl_atrybuty(k1_nl_dane(t[NL80211_ATTR_BSS]), k1_nl_dl(t[NL80211_ATTR_BSS]), b, NL80211_BSS_MAX) != 0 ||
        b[NL80211_BSS_BSSID] == NULL || k1_nl_dl(b[NL80211_BSS_BSSID]) != 6 || b[NL80211_BSS_FREQUENCY] == NULL) {
        r->pominiete++;
        return;
    }
    ie = b[NL80211_BSS_INFORMATION_ELEMENTS];
    if ((ie != NULL && k1_nl_dl(ie) > K1_WIFI_IE_MAKS) || r->n >= K1_WIFI_REKORDY_MAKS) {
        r->pominiete++;
        return;
    }
    memset(&p, 0, sizeof p);
    memcpy(p.bssid, k1_nl_dane(b[NL80211_BSS_BSSID]), 6);
    p.dl_ie = ie != NULL ? (uint16_t)k1_nl_dl(ie) : 0;
    p.sygnal_mbm = b[NL80211_BSS_SIGNAL_MBM] != NULL ? (int32_t)k1_nl_u32(b[NL80211_BSS_SIGNAL_MBM]) : -10000;
    p.mhz = k1_nl_u32(b[NL80211_BSS_FREQUENCY]);
    p.mozliwosci = k1_nl_u16(b[NL80211_BSS_CAPABILITY]);
    memcpy(r->b + r->dl, &p, sizeof p); /* it fits: K1_WIFI_WYNIKI_MAKS holds REKORDY_MAKS of the longest */
    if (p.dl_ie > 0)
        memcpy(r->b + r->dl + sizeof p, k1_nl_dane(ie), p.dl_ie);
    r->dl += sizeof p + p.dl_ie;
    r->n++;
}

int k1_wifi_z_jadra(const uint8_t *buf, size_t n, int odpowiedzi, struct k1_wifi_rekordy *r)
{
    size_t p = 0;
    int i;
    r->dl = 0;
    r->n = r->pominiete = 0;
    for (i = 0; i < odpowiedzi; i++) {
        uint32_t dl;
        if (n - p < sizeof dl)
            return -1;
        memcpy(&dl, buf + p, sizeof dl);
        p += sizeof dl;
        if (dl > n - p || k1_wifi_wyrownaj(dl) > n - p)
            return -1;
        punkt(buf + p, dl, r);
        p += k1_wifi_wyrownaj(dl);
    }
    return p == n ? 0 : -1;
}
