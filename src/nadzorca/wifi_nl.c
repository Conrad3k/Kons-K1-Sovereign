/* K1 nadzorca — the kernel's Wi-Fi interface nl80211 (0.9.1 step 1, ADR 0041). Part of nadzorca (see main.c).
 *
 * Only nadzorca (root) talks to nl80211: a look for networks needs CAP_NET_ADMIN (net/wireless/nl80211.c:
 * GENL_UNS_ADMIN_PERM). Two sockets: one for requests (an answer at a time, k1_nl.h) and one that hears the kernel's
 * "scan" group (a look finished or aborted) — the main loop watches it. What the card heard goes to the
 * service siec as the kernel's answers came, unread (0.31.0, ADR 0122): siec takes them apart in its sandbox, the
 * descriptions from the air too (src/siec/skan.c, wifi.c). 0.9.1 step 2: joining a network (CONNECT, NEW_KEY, SET_STATION,
 * DISCONNECT — all CAP_NET_ADMIN) and the kernel's "mlme" notices (joined, failed, left). */
#include "nadzorca.h"

#include <linux/nl80211.h>

#include "k1_nl.h"
#include "k1_sha1.h"
#include "k1_siec.h"
#include "k1_wifi.h"

/* include/linux/ieee80211.h (not in the UAPI headers): the suite selectors of IEEE 802.11-2020 tables 9-149, 9-151 */
#define WLAN_CIPHER_SUITE_TKIP 0x000FAC02u
#define WLAN_CIPHER_SUITE_CCMP 0x000FAC04u
#define WLAN_CIPHER_SUITE_AES_CMAC 0x000FAC06u /* BIP-CMAC-128: protected management frames */
#define WLAN_AKM_SUITE_PSK 0x000FAC02u

int wifi_nl = -1;          /* the "scan" group: the kernel's notices (main.c) */
static int prosby = -1;    /* requests */
static uint16_t rodzina;   /* nl80211 */
static int bez_nl80211;    /* cfg80211 is a module: log ENOENT once when no Wi-Fi card is present */

int wifi_nl_otworz(void)
{
    uint32_t grupa, mlme;
    int r;
    if (prosby >= 0)
        return 0;
    prosby = k1_nl_otworz();
    wifi_nl = k1_nl_otworz();
    if (prosby < 0 || wifi_nl < 0)
        r = -errno;
    else if ((r = k1_nl_rodzina(prosby, "nl80211", &rodzina, NL80211_MULTICAST_GROUP_SCAN, &grupa)) == 0 &&
             (r = k1_nl_rodzina(prosby, "nl80211", &rodzina, NL80211_MULTICAST_GROUP_MLME, &mlme)) == 0 &&
             (setsockopt(wifi_nl, SOL_NETLINK, NETLINK_ADD_MEMBERSHIP, &grupa, sizeof grupa) != 0 ||
              setsockopt(wifi_nl, SOL_NETLINK, NETLINK_ADD_MEMBERSHIP, &mlme, sizeof mlme) != 0))
        r = -errno;
    if (r == 0 && fcntl(wifi_nl, F_SETFL, O_NONBLOCK) != 0)
        r = -errno;
    if (r != 0) {
        if (r != -ENOENT || !bez_nl80211)
            k1_log(TAG, "wifi: interfejs jądra nl80211 niedostępny: %s", strerror(-r));
        if (r == -ENOENT)
            bez_nl80211 = 1;
        if (prosby >= 0)
            close(prosby);
        if (wifi_nl >= 0)
            close(wifi_nl);
        prosby = wifi_nl = -1;
    } else {
        bez_nl80211 = 0;
    }
    return r;
}

static void typ_odp(void *ctx, uint8_t polecenie, const void *atr, size_t dl)
{
    const struct nlattr *t[NL80211_ATTR_IFTYPE + 1];
    (void)polecenie;
    if (k1_nl_atrybuty(atr, dl, t, NL80211_ATTR_IFTYPE) == 0 && t[NL80211_ATTR_IFTYPE] != NULL)
        *(int *)ctx = (int)k1_nl_u32(t[NL80211_ATTR_IFTYPE]);
}

/* 1 when card `nr` is a Wi-Fi card of a computer that joins networks (station), not one that makes a network. */
int wifi_nl_stacja(int nr)
{
    struct k1_nl_wiad w;
    int typ = -1;
    if (prosby < 0)
        return 0;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_GET_INTERFACE, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    return k1_nl_wyslij(prosby, &w, typ_odp, &typ, 2000) == 0 && typ == NL80211_IFTYPE_STATION;
}

static void szyfry_odp(void *ctx, uint8_t polecenie, const void *atr, size_t dl)
{
    const struct nlattr *t[NL80211_ATTR_CIPHER_SUITES + 1];
    const uint8_t *s;
    size_t i;
    (void)polecenie;
    if (k1_nl_atrybuty(atr, dl, t, NL80211_ATTR_CIPHER_SUITES) != 0 || t[NL80211_ATTR_CIPHER_SUITES] == NULL)
        return;
    s = k1_nl_dane(t[NL80211_ATTR_CIPHER_SUITES]);
    for (i = 0; i + 4 <= k1_nl_dl(t[NL80211_ATTR_CIPHER_SUITES]); i += 4) {
        uint32_t szyfr;
        memcpy(&szyfr, s + i, 4);
        *(int *)ctx |= szyfr == WLAN_CIPHER_SUITE_AES_CMAC;
    }
}

/* 0.31.0: 1 when card `nr` can protect management frames (its ciphers have BIP-CMAC-128; mac80211 lists it only for a
 * driver that says MFP_CAPABLE). */
int wifi_nl_ochrona(int nr)
{
    struct k1_nl_wiad w;
    int jest = 0;
    if (prosby < 0)
        return 0;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_GET_WIPHY, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    return k1_nl_wyslij(prosby, &w, szyfry_odp, &jest, 2000) == 0 && jest;
}

/* Starts a look for networks on card `nr` (active: one empty name = every network answers): 0, or -errno. */
int wifi_nl_szukaj(int nr)
{
    struct k1_nl_wiad w;
    size_t s;
    if (prosby < 0)
        return -ENODEV;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_TRIGGER_SCAN, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    s = k1_nl_zagniezdz(&w, NL80211_ATTR_SCAN_SSIDS);
    k1_nl_atr(&w, 1, NULL, 0);
    k1_nl_koniec(&w, s);
    return k1_nl_wyslij(prosby, &w, NULL, NULL, 2000);
}

/* One notice of the kernel about card `nr` into *z. */
static void zdarzenie(int nr, uint8_t polecenie, const void *atr, size_t dl, struct wifi_zdarzenia *z)
{
    const struct nlattr *t[NL80211_ATTR_MAX + 1];
    if (k1_nl_atrybuty(atr, dl, t, NL80211_ATTR_MAX) != 0 || t[NL80211_ATTR_IFINDEX] == NULL ||
        (int)k1_nl_u32(t[NL80211_ATTR_IFINDEX]) != nr)
        return;
    if (polecenie == NL80211_CMD_NEW_SCAN_RESULTS || polecenie == NL80211_CMD_SCAN_ABORTED)
        z->koniec_szukania = 1;
    else if (polecenie == NL80211_CMD_CONNECT) /* the status of the router; a timeout comes as a failure (1) */
        z->polaczenie = t[NL80211_ATTR_STATUS_CODE] != NULL ? k1_nl_u16(t[NL80211_ATTR_STATUS_CODE]) : 1;
    else if (polecenie == NL80211_CMD_UNPROT_DEAUTHENTICATE || polecenie == NL80211_CMD_UNPROT_DISASSOCIATE)
        z->podrobione++; /* 0.31.0: "you are disconnected" without the network's key: the kernel dropped it */
    else if (polecenie == NL80211_CMD_DISCONNECT)
        z->rozlaczenie = t[NL80211_ATTR_REASON_CODE] != NULL ? k1_nl_u16(t[NL80211_ATTR_REASON_CODE]) : 0;
}

/* The kernel's notices about card `nr` (everything waiting is read): a look finished, joining succeeded or failed, the
 * connection ended. */
void wifi_nl_zdarzenia(int nr, struct wifi_zdarzenia *z)
{
    char buf[8192];
    int i;
    z->koniec_szukania = z->podrobione = 0;
    z->polaczenie = z->rozlaczenie = -1;
    for (i = 0; i < 32 && wifi_nl >= 0; i++) {
        struct sockaddr_nl od;
        socklen_t dl = sizeof od;
        ssize_t n = recvfrom(wifi_nl, buf, sizeof buf, 0, (struct sockaddr *)&od, &dl);
        const struct nlmsghdr *h;
        size_t gdzie = 0;
        if (n < 0) {
            if (errno == ENOBUFS)
                z->koniec_szukania = 1; /* notices lost: read what there is */
            break;
        }
        if (od.nl_pid != 0)
            continue;
        while ((h = k1_nl_nastepna(buf, (size_t)n, &gdzie)) != NULL) {
            const struct genlmsghdr *g = NLMSG_DATA(h);
            if (h->nlmsg_type == rodzina && h->nlmsg_len >= NLMSG_LENGTH(GENL_HDRLEN))
                zdarzenie(nr, g->cmd, (const char *)g + GENL_HDRLEN, h->nlmsg_len - NLMSG_LENGTH(GENL_HDRLEN), z);
        }
    }
}

/* Join network `ssid` (n bytes, from the air — copied, never read) through router `bssid` on `mhz`: open, or WPA2
 * (tryb: K1_WIFI_TRYB_*) with our security element and the port closed until the keys are in; with protected management
 * frames when siec asks (0.31.0 — "required" towards the kernel: the router offers them, siec read it in its description,
 * so a connection without them is refused). 0, or -errno. */
int wifi_nl_polacz(int nr, const uint8_t bssid[6], int mhz, const uint8_t *ssid, size_t n, int tryb)
{
    struct k1_nl_wiad w;
    if (prosby < 0)
        return -ENODEV;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_CONNECT, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    k1_nl_atr(&w, NL80211_ATTR_MAC, bssid, 6);
    k1_nl_atr32(&w, NL80211_ATTR_WIPHY_FREQ, (uint32_t)mhz);
    k1_nl_atr(&w, NL80211_ATTR_SSID, ssid, n);
    k1_nl_atr32(&w, NL80211_ATTR_AUTH_TYPE, NL80211_AUTHTYPE_OPEN_SYSTEM);
    if (tryb != K1_WIFI_TRYB_OTWARTA) {
        uint8_t rsn[K1_WIFI_RSN_NASZ];
        uint32_t para = WLAN_CIPHER_SUITE_CCMP, akm = WLAN_AKM_SUITE_PSK;
        size_t dl_rsn = k1_wifi_rsn_nasz(tryb, rsn);
        if (tryb == K1_WIFI_TRYB_WPA2_PMF)
            k1_nl_atr32(&w, NL80211_ATTR_USE_MFP, NL80211_MFP_REQUIRED);
        k1_nl_atr(&w, NL80211_ATTR_PRIVACY, NULL, 0);
        k1_nl_atr32(&w, NL80211_ATTR_WPA_VERSIONS, NL80211_WPA_VERSION_2);
        k1_nl_atr(&w, NL80211_ATTR_CIPHER_SUITES_PAIRWISE, &para, sizeof para);
        k1_nl_atr32(&w, NL80211_ATTR_CIPHER_SUITE_GROUP,
                    tryb == K1_WIFI_TRYB_WPA2_TKIP ? WLAN_CIPHER_SUITE_TKIP : WLAN_CIPHER_SUITE_CCMP);
        k1_nl_atr(&w, NL80211_ATTR_AKM_SUITES, &akm, sizeof akm);
        k1_nl_atr(&w, NL80211_ATTR_CONTROL_PORT, NULL, 0);
        k1_nl_atr(&w, NL80211_ATTR_IE, rsn, dl_rsn);
    }
    return k1_nl_wyslij(prosby, &w, NULL, NULL, 2000);
}

/* A key of the connection (bssid != NULL: pairwise, id 0; else group key `id`, its receive counter rsc[6]; id 4, 5 with
 * K1_WIFI_SZYFR_BIP: the key of protected management frames). */
int wifi_nl_klucz(int nr, const uint8_t *bssid, int id, int szyfr, const uint8_t *klucz, size_t n, const uint8_t *rsc)
{
    struct k1_nl_wiad w;
    size_t z;
    uint8_t i = (uint8_t)id;
    int r;
    if (prosby < 0)
        return -ENODEV;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_NEW_KEY, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    if (bssid != NULL)
        k1_nl_atr(&w, NL80211_ATTR_MAC, bssid, 6);
    z = k1_nl_zagniezdz(&w, NL80211_ATTR_KEY);
    k1_nl_atr(&w, NL80211_KEY_DATA, klucz, n);
    k1_nl_atr(&w, NL80211_KEY_IDX, &i, 1);
    k1_nl_atr32(&w, NL80211_KEY_CIPHER, szyfr == K1_WIFI_SZYFR_TKIP  ? WLAN_CIPHER_SUITE_TKIP
                                        : szyfr == K1_WIFI_SZYFR_BIP ? WLAN_CIPHER_SUITE_AES_CMAC
                                                                     : WLAN_CIPHER_SUITE_CCMP);
    if (rsc != NULL)
        k1_nl_atr(&w, NL80211_KEY_SEQ, rsc, 6);
    k1_nl_koniec(&w, z);
    r = k1_nl_wyslij(prosby, &w, NULL, NULL, 2000);
    k1_wymaz(&w, sizeof w); /* the key was in it */
    return r;
}

/* The keys are in: let data through (the port was closed by NL80211_ATTR_CONTROL_PORT). */
int wifi_nl_otworz_port(int nr, const uint8_t bssid[6])
{
    struct k1_nl_wiad w;
    struct nl80211_sta_flag_update f = { .mask = 1u << NL80211_STA_FLAG_AUTHORIZED, .set = 1u << NL80211_STA_FLAG_AUTHORIZED };
    if (prosby < 0)
        return -ENODEV;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_SET_STATION, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    k1_nl_atr(&w, NL80211_ATTR_MAC, bssid, 6);
    k1_nl_atr(&w, NL80211_ATTR_STA_FLAGS2, &f, sizeof f);
    return k1_nl_wyslij(prosby, &w, NULL, NULL, 2000);
}

/* Leave the network (reason 3: the station leaves). */
int wifi_nl_rozlacz(int nr)
{
    struct k1_nl_wiad w;
    uint16_t powod = 3;
    if (prosby < 0)
        return -ENODEV;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_DISCONNECT, 0);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    k1_nl_atr(&w, NL80211_ATTR_REASON_CODE, &powod, sizeof powod);
    return k1_nl_wyslij(prosby, &w, NULL, NULL, 2000);
}

struct wyniki_ctx {
    uint8_t *buf;
    size_t maks, dl;
    int n, pominiete;
};

/* One answer of the dump (an access point): copied as the kernel gave it, unread (k1_wifi.h: K1_WIFI_JADRO_*). */
static void wyniki_odp(void *c, uint8_t polecenie, const void *atr, size_t dl)
{
    struct wyniki_ctx *x = c;
    uint32_t d = (uint32_t)dl;
    size_t calosc = sizeof d + k1_wifi_wyrownaj(dl);
    (void)polecenie;
    if (x->n >= K1_WIFI_JADRO_ODP || calosc > x->maks - x->dl) {
        x->pominiete++;
        return;
    }
    memset(x->buf + x->dl, 0, calosc);
    memcpy(x->buf + x->dl, &d, sizeof d);
    memcpy(x->buf + x->dl + sizeof d, atr, dl);
    x->dl += calosc;
    x->n++;
}

/* What card `nr` heard (the kernel keeps it for about half a minute) → its answers in buf: 0, or -errno. */
int wifi_nl_wyniki(int nr, uint8_t *buf, size_t maks, int *odpowiedzi, size_t *dl, int *pominiete)
{
    struct k1_nl_wiad w;
    struct wyniki_ctx x = { buf, maks, 0, 0, 0 };
    int r;
    if (prosby < 0)
        return -ENODEV;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_GET_SCAN, NLM_F_DUMP);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    r = k1_nl_wyslij(prosby, &w, wyniki_odp, &x, 2000);
    *odpowiedzi = x.n;
    *dl = x.dl;
    *pominiete = x.pominiete;
    return r;
}

/* 0.24.0 (Zasoby): the speed of the link to the network K1 joined — the TX bitrate the card uses with it now (a dump of
 * the stations of card `nr`: for a station card only the access point; RATE_INFO_BITRATE32, else BITRATE — 100 kbit/s). */
static void stacja_odp(void *c, uint8_t polecenie, const void *atr, size_t dl)
{
    const struct nlattr *t[NL80211_ATTR_STA_INFO + 1], *s[NL80211_STA_INFO_TX_BITRATE + 1];
    const struct nlattr *r[NL80211_RATE_INFO_BITRATE32 + 1];
    uint32_t v;
    (void)polecenie;
    if (k1_nl_atrybuty(atr, dl, t, NL80211_ATTR_STA_INFO) != 0 || t[NL80211_ATTR_STA_INFO] == NULL ||
        k1_nl_atrybuty(k1_nl_dane(t[NL80211_ATTR_STA_INFO]), k1_nl_dl(t[NL80211_ATTR_STA_INFO]), s,
                       NL80211_STA_INFO_TX_BITRATE) != 0 || s[NL80211_STA_INFO_TX_BITRATE] == NULL ||
        k1_nl_atrybuty(k1_nl_dane(s[NL80211_STA_INFO_TX_BITRATE]), k1_nl_dl(s[NL80211_STA_INFO_TX_BITRATE]), r,
                       NL80211_RATE_INFO_BITRATE32) != 0)
        return;
    v = r[NL80211_RATE_INFO_BITRATE32] != NULL ? k1_nl_u32(r[NL80211_RATE_INFO_BITRATE32])
                                                 : k1_nl_u16(r[NL80211_RATE_INFO_BITRATE]);
    if (v >= 5 && v / 10 <= K1_SIEC_PREDKOSC_MAKS)
        *(int *)c = (int)((v + 5) / 10);
}

/* Mb/s of the link of card `nr`, or -1 unknown. */
int wifi_nl_predkosc(int nr)
{
    struct k1_nl_wiad w;
    int mbps = -1;
    if (prosby < 0)
        return -1;
    k1_nl_nowa(&w, rodzina, NL80211_CMD_GET_STATION, NLM_F_DUMP);
    k1_nl_atr32(&w, NL80211_ATTR_IFINDEX, (uint32_t)nr);
    return k1_nl_wyslij(prosby, &w, stacja_odp, &mbps, 200) == 0 ? mbps : -1;
}
