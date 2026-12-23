/* K1 nadzorca — the network in Zasoby (0.24.0, the owner's wish of 2026-12-18: a badge "Sieć" next to the processor,
 * memory and the graphics card). Once a second while Zasoby runs (raport_zasobow): the bytes all cards of K1 received
 * and sent (sysfs class/net/<card>/statistics/{rx,tx}_bytes, without loopback — the zones' traffic goes through
 * nadzorca's sockets, so it is counted too) → KiB/s, and the speed of the link K1 is connected through (siec_lacze:
 * a cable's from sysfs, Wi-Fi's from nl80211) → K1_KOM_ZASOBY_SIEC. Only numbers: no card names, no addresses
 * (niezmiennik 8). Part of nadzorca. */
#include "nadzorca.h"

#include <dirent.h>
#include <inttypes.h>

#include "k1_siec_pomiar.h"

#define KLASA SYS "/class/net"

static int licznik(int kat, const char *karta, const char *plik, uint64_t *v)
{
    char p[96], b[32], *k;
    unsigned long long x;
    snprintf(p, sizeof p, "%s/statistics/%s", karta, plik);
    if (k1_czytaj_plik(kat, p, b, sizeof b) <= 0)
        return -1;
    errno = 0;
    x = strtoull(b, &k, 10);
    if (errno != 0 || k == b)
        return -1;
    *v += x;
    return 0;
}

/* The sum of the byte counters of all cards but loopback; -1 when there is no class/net. */
static int sumy(uint64_t *odebrane, uint64_t *wyslane)
{
    int kat = open(KLASA, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    DIR *d;
    struct dirent *e;
    *odebrane = *wyslane = 0;
    if (kat < 0)
        return -1;
    d = fdopendir(dup(kat));
    if (d == NULL) {
        close(kat);
        return -1;
    }
    while ((e = readdir(d)) != NULL) {
        uint64_t r = 0, w = 0;
        if (e->d_name[0] == '.' || strcmp(e->d_name, "lo") == 0 || strlen(e->d_name) >= 32)
            continue;
        if (licznik(kat, e->d_name, "rx_bytes", &r) == 0 && licznik(kat, e->d_name, "tx_bytes", &w) == 0) {
            *odebrane += r;
            *wyslane += w;
        }
    }
    closedir(d);
    close(kat);
    return 0;
}

void raport_sieci(int kanal)
{
    static uint64_t poprz_od, poprz_wys;
    static double poprz_t;
    static int jest;
    uint64_t od, wys;
    double t = k1_teraz();
    int32_t a = 0, b = 0, mbps;
    int wifi;
    struct k1_komunikat k;
    if (sumy(&od, &wys) != 0)
        return;
    if (jest) {
        a = k1_siec_kibs(poprz_od, od, t - poprz_t);
        b = k1_siec_kibs(poprz_wys, wys, t - poprz_t);
    }
    poprz_od = od;
    poprz_wys = wys;
    poprz_t = t;
    jest = 1;
    mbps = siec_lacze(&wifi);
    k = k1_komunikat_nowy(K1_KOM_ZASOBY_SIEC, 0, a, b, mbps,
                          mbps == 0 ? K1_SIEC_LACZE_BRAK : wifi ? K1_SIEC_LACZE_WIFI : K1_SIEC_LACZE_KABEL, 0);
    k1_kanal_wyslij(kanal, &k, sizeof k, -1);
}

/* 0.24.1 (the owner's wish of 2026-12-19: each panel of Zasoby names its device): the PCI (or USB) numbers of K1's
 * network card — Zasoby turn them into names; still no text from sysfs leaves nadzorca. 0.24.2: the graphics cards come
 * in ZASOBY_KARTY (karta_pomiar.c), a and b are 0. */
struct k1_komunikat siec_sprzet(void)
{
    int flagi;
    uint32_t siec = siec_karta_sieci(&flagi);
    if ((siec >> 16) == 0) /* a vendor 0 is no device: none */
        siec = 0, flagi = 0;
    return k1_komunikat_nowy(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, (int32_t)(siec >> 16), (int32_t)(siec & 0xffff), flagi);
}

void raport_sprzetu(int kanal)
{
    struct k1_komunikat k = siec_sprzet();
    k1_kanal_wyslij(kanal, &k, sizeof k, -1);
}
