/* K1 nadzorca — the radio of the Wi-Fi card (0.31.0: from wifi.c; ADR 0041). Part of nadzorca.
 *
 * rfkill: the switch in the computer (hard, only read) and the one of Ustawienia (soft — set here through /dev/rfkill;
 * sysfs is read only in K1). What the radio should do is decided in wifi.c. */
#include "nadzorca.h"

#include <linux/rfkill.h>

#include "k1_wifi.h"

/* 1 when file `plik` of a radio switch (directory `kat`, sysfs) says "1". */
static int przelacznik(const char *kat, const char *plik)
{
    char p[128], v[8];
    snprintf(p, sizeof p, "%s/%s", kat, plik);
    return k1_czytaj_plik(AT_FDCWD, p, v, sizeof v) > 0 && v[0] == '1';
}

/* The radio of the card: K1_WIFI_PRZELACZNIK / WYLACZONE / WLACZONE from its own rfkill (none: on) and from the
 * laptop's (#123: a key or a switch of the case has one of its own — "asus-wlan" — that is no phy's). */
int wifi_radio_stan(const char *rfkill)
{
    char s[96], v[24];
    int twardy = 0, miekki = 0;
    DIR *d = opendir(SYS "/class/rfkill");
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        if (strncmp(e->d_name, "rfkill", 6) != 0 || strlen(e->d_name) >= K1_RFKILL_MAKS)
            continue;
        if (strcmp(e->d_name, rfkill) != 0) {
            snprintf(s, sizeof s, SYS "/class/rfkill/%s/type", e->d_name);
            if (k1_czytaj_plik(AT_FDCWD, s, v, sizeof v) <= 0 || strncmp(v, "wlan", 4) != 0)
                continue;
            snprintf(s, sizeof s, SYS "/class/rfkill/%s/name", e->d_name);
            if (k1_czytaj_plik(AT_FDCWD, s, v, sizeof v) <= 0 || strncmp(v, "phy", 3) == 0)
                continue; /* another Wi-Fi card's */
        }
        snprintf(s, sizeof s, SYS "/class/rfkill/%s", e->d_name);
        twardy |= przelacznik(s, "hard");
        miekki |= przelacznik(s, "soft");
    }
    if (d != NULL)
        closedir(d);
    return twardy ? K1_WIFI_PRZELACZNIK : miekki ? K1_WIFI_WYLACZONE : K1_WIFI_WLACZONE;
}

/* The switch of card `nazwa` (class/net in `kat`): "rfkill3" into `rfkill`, "" when it has none. */
void wifi_radio_znajdz(int kat, const char *nazwa, char rfkill[K1_RFKILL_MAKS])
{
    char p[64];
    int fd;
    DIR *d;
    struct dirent *e;
    rfkill[0] = '\0';
    snprintf(p, sizeof p, "%s/phy80211", nazwa);
    fd = openat(kat, p, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    d = fd >= 0 ? fdopendir(fd) : NULL;
    while (d != NULL && (e = readdir(d)) != NULL)
        if (strncmp(e->d_name, "rfkill", 6) == 0 && strlen(e->d_name) < K1_RFKILL_MAKS)
            snprintf(rfkill, K1_RFKILL_MAKS, "%s", e->d_name);
    if (d != NULL)
        closedir(d);
    else if (fd >= 0)
        close(fd);
}

/* The radio on or off through /dev/rfkill (net/rfkill/core.c: rfkill_fop_write): the soft switch of the card's phy (its
 * number from sysfs, RFKILL_OP_CHANGE). On with `wszystkie`: every Wi-Fi switch of the computer (RFKILL_OP_CHANGE_ALL)
 * — the laptop's own may have been left off by another system. */
void wifi_radio_ustaw(const char *rfkill, int wlacz, int wszystkie)
{
    struct rfkill_event e = { .op = RFKILL_OP_CHANGE, .type = RFKILL_TYPE_WLAN, .soft = !wlacz };
    char p[96], v[16];
    int fd = -1;
    long nr = -1;
    wszystkie = wszystkie && wlacz;
    if (wszystkie) {
        e.op = RFKILL_OP_CHANGE_ALL;
        nr = 0;
    } else if (rfkill[0] != '\0') {
        snprintf(p, sizeof p, SYS "/class/rfkill/%s/index", rfkill);
        if (k1_czytaj_plik(AT_FDCWD, p, v, sizeof v) > 0)
            nr = strtol(v, NULL, 10);
    } else {
        return;
    }
    e.idx = (uint32_t)nr;
    if (nr >= 0)
        fd = open(DEV "/rfkill", O_WRONLY | O_CLOEXEC);
    if (fd < 0 || write(fd, &e, sizeof e) != (ssize_t)sizeof e)
        k1_log(TAG, "wifi: przełączenie radia: %s", nr < 0 ? "brak numeru przełącznika" : strerror(errno));
    if (fd >= 0)
        close(fd);
}
