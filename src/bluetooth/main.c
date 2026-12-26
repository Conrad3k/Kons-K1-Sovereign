/* K1 bluetooth — the Bluetooth service (0.31.5, ADR 0127): keyboards, mice, headphones and speakers without a cable.
 *
 * Job: the adapter (on, off, looking around — karta.c), pairing (parowanie.c), the list of devices (urzadzenia.c), keyboards
 * and mice as input devices of the kernel (hid.c), the sound of K1 for headphones (a2dp.c, glosnik.c), the remembered
 * devices with their keys in skarbiec (skarb.c), gui and Ustawienia (klienci.c). There is no BlueZ in K1: the kernel does
 * the radio, the encryption and the pairing; what a system adds is here, only what these devices need.
 *
 * Trust boundary: everything a device says is untrusted — also one that is paired. The formats are pure functions with host
 * tests and fuzzing (mgmt, eir, sdp, hid_opis, hogp, avdtp, pamiec). The service has no privileges: sockets and /dev/uhid
 * come from nadzorca (seccomp: no socket, no setsockopt), the sound from the sound service as samples. What it could do if a
 * device took it over: type and point as a keyboard and a mouse would, hear what K1 plays (docs/RYZYKA.md).
 * The log: numbers and kinds — never a name, an address, a key, a code, what was typed.
 * Channels: fd 3 = nadzorca (KANAL_BLUETOOTH), fd 4 = skarbiec; from nadzorca also the sockets (BT_GNIAZDO), the clients
 * (BT_KLIENT), the channel to the sound service (DZWIEK_KANAL). Documentation: docs/komponenty/bluetooth.md. */
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "usluga.h"

static int nasluch[K1_BT_NASLUCHY] = { -1, -1, -1 };

/* The listening socket of one channel (a new service gets each once). */
static void nowy_nasluch(int psm, int fd)
{
    for (int i = 0; i < K1_BT_NASLUCHY; i++)
        if (k1_bt_nasluch_psm(i) == psm) {
            if (nasluch[i] >= 0)
                close(nasluch[i]);
            nasluch[i] = fd;
            return;
        }
    close(fd);
}

static void z_nadzorcy(void)
{
    for (int i = 0; i < 16; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_OD_NADZORCY, &k, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC)
            k1_koniec(TAG, "nadzorca zamknął kanał");
        if (w != K1_ODB_JEST) {
            k1_log(TAG, "odrzucono komunikat od nadzorcy");
            if (fd >= 0)
                close(fd);
            continue;
        }
        if (k.typ == K1_KOM_BT_GNIAZDO && fd >= 0 && k.a == K1_BT_GN_STEROWANIE)
            karta_gniazdo(fd);
        else if (k.typ == K1_KOM_BT_GNIAZDO && fd >= 0 && k.a == K1_BT_GN_NASLUCH)
            nowy_nasluch(k.b, fd);
        else if (k.typ == K1_KOM_BT_GNIAZDO || k.typ == K1_KOM_BT_ODMOWA)
            pol_od_nadzorcy(&k, fd);
        else if (k.typ == K1_KOM_BT_KLIENT && fd >= 0)
            klienci_nowy(&k, fd);
        else if (k.typ == K1_KOM_DZWIEK_KANAL && fd >= 0)
            glosnik_kanal(fd);
        else if (fd >= 0)
            close(fd);
    }
}

/* A device opened a channel to K1. */
static void przychodzi(int i)
{
    for (int j = 0; j < 4 && nasluch[i] >= 0; j++) {
        struct k1_bt_sockaddr_l2 kto;
        struct k1_bt_adres a;
        int32_t p1, p2;
        socklen_t n = sizeof kto;
        int fd;
        memset(&kto, 0, sizeof kto);
        fd = accept4(nasluch[i], (struct sockaddr *)&kto, &n, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0)
            return;
        memcpy(a.b, kto.adres, sizeof a.b);
        a.typ = kto.typ;
        k1_bt_adres_do_pol(&a, &p1, &p2);
        if (n < sizeof kto || k1_bt_adres_z_pol(p1, p2, &a) != 0) /* an address that no device has */
            close(fd);
        else
            urz_przychodzi(k1_bt_nasluch_psm(i), &a, fd);
    }
}

static const struct {
    int (*poll)(struct pollfd *p);
    void (*obsluz)(const struct pollfd *p);
    double (*czas)(double t);
} czesci[] = { /* the kernel's events first: a key comes before the channel it opens */
    { karta_poll, karta_obsluz, karta_czas },       { pol_poll, pol_obsluz, pol_czas },
    { hid_poll, hid_obsluz, hid_czas },             { a2dp_poll, a2dp_obsluz, a2dp_czas },
    { glosnik_poll, glosnik_obsluz, glosnik_czas }, { skarb_poll, skarb_obsluz, skarb_czas },
    { klienci_poll, klienci_obsluz, klienci_czas },
};
#define CZESCI (sizeof czesci / sizeof czesci[0])
#define POLL_MAKS (1 + K1_BT_NASLUCHY + 1 + POL_MAKS + HID_POLL + 2 + 1 + 1 + KLIENCI_MAKS)

/* What is due now, done; the poll's timeout until the next thing (-1: nothing). */
static int czas(void)
{
    double t = k1_teraz(), n = urz_czas(t);
    for (size_t i = 0; i < CZESCI; i++) {
        double c = czesci[i].czas(t);
        if (c > 0 && (n <= 0 || c < n))
            n = c;
    }
    return n <= 0 ? -1 : n <= t ? 0 : (int)((n - t) * 1000.0) + 1;
}

int main(void)
{
    k1_klatka_w_usludze(TAG);
    klienci_start();
    k1_log(TAG, "usługa Bluetooth gotowa — czekam na kartę");
    for (;;) {
        struct pollfd p[POLL_MAKS];
        int n = 1 + K1_BT_NASLUCHY, od[CZESCI], ms = czas();
        p[0] = (struct pollfd){ FD_NADZORCA, POLLIN, 0 };
        for (int i = 0; i < K1_BT_NASLUCHY; i++)
            p[1 + i] = (struct pollfd){ nasluch[i], POLLIN, 0 };
        for (size_t i = 0; i < CZESCI; i++) {
            od[i] = n;
            n += czesci[i].poll(p + n);
        }
        if (poll(p, (nfds_t)n, ms) < 0 && errno != EINTR)
            k1_koniec(TAG, "poll: %s", strerror(errno));
        for (size_t i = 0; i < CZESCI; i++)
            czesci[i].obsluz(p + od[i]);
        for (int i = 0; i < K1_BT_NASLUCHY; i++)
            if (p[1 + i].revents)
                przychodzi(i);
        if (p[0].revents)
            z_nadzorcy();
    }
}
