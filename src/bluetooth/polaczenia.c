/* K1 bluetooth — channels to devices and the kernel's nodes for keyboards, through nadzorca (usluga.h): the service asks
 * (BT_PROSBA), nadzorca opens and hands the descriptor over (BT_GNIAZDO) or says why not (BT_ODMOWA); a channel is then still on
 * its way — ready when it can be written to. */
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "usluga.h"

#define CZEKAJ_S 15.0 /* calling a device takes up to 5 s, agreeing on the key a little more */
#define PSM_UHID (-1)

static struct {
    uint32_t nr; /* 0: free */
    struct k1_bt_adres adr;
    int psm, fd;
    pol_gotowe gotowe;
    double termin;
} p[POL_MAKS];
static uint32_t ostatni;

static void prosba(uint32_t nr, int co, int psm, const struct k1_bt_adres *a)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_BT_PROSBA, nr, co, 0, 0, 0, 0);
    if (co == K1_BT_GN_POLACZENIE) {
        k.b = psm;
        k1_bt_adres_do_pol(a, &k.c, &k.d);
    }
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_koniec(TAG, "kanał do nadzorcy: %s", strerror(errno));
}

static uint32_t numer(void)
{
    ostatni = ostatni >= K1_BT_PROSBA_MAKS ? 1 : ostatni + 1;
    return ostatni;
}

static int popros(const struct k1_bt_adres *a, int psm, pol_gotowe gotowe)
{
    for (int i = 0; i < POL_MAKS; i++)
        if (p[i].nr == 0) {
            p[i].nr = numer();
            p[i].adr = *a;
            p[i].psm = psm;
            p[i].fd = -1;
            p[i].gotowe = gotowe;
            p[i].termin = k1_teraz() + CZEKAJ_S;
            prosba(p[i].nr, psm == PSM_UHID ? K1_BT_GN_HID : K1_BT_GN_POLACZENIE, psm, a);
            return 0;
        }
    return -1;
}

int pol_otworz(const struct k1_bt_adres *a, int psm, pol_gotowe gotowe)
{
    return popros(a, psm, gotowe);
}

int pol_uhid(const struct k1_bt_adres *a, pol_gotowe gotowe)
{
    return popros(a, PSM_UHID, gotowe);
}

void pol_radio(void)
{
    prosba(numer(), K1_BT_GN_RADIO, 0, NULL);
}

/* The end of request i: the descriptor (or why there is none) to whoever asked. */
static void koniec(int i, int fd, int blad)
{
    struct k1_bt_adres a = p[i].adr;
    pol_gotowe gotowe = p[i].gotowe;
    int psm = p[i].psm;
    if (fd < 0 && p[i].fd >= 0)
        close(p[i].fd);
    p[i].nr = 0;
    p[i].fd = -1;
    gotowe(&a, psm, fd, blad);
}

void pol_przerwij(const struct k1_bt_adres *a)
{
    for (int i = 0; i < POL_MAKS; i++)
        if (p[i].nr != 0 && k1_bt_adres_rowny(&p[i].adr, a)) {
            if (p[i].fd >= 0)
                close(p[i].fd);
            p[i].nr = 0;
            p[i].fd = -1;
        }
}

void pol_od_nadzorcy(const struct k1_komunikat *k, int fd)
{
    for (int i = 0; i < POL_MAKS; i++) {
        if (p[i].nr == 0 || p[i].nr != k->obiekt || p[i].fd >= 0)
            continue;
        if (k->typ == K1_KOM_BT_ODMOWA)
            koniec(i, -1, k->b);
        else if (p[i].psm == PSM_UHID)
            koniec(i, fd, 0);
        else
            p[i].fd = fd; /* on its way: poll */
        return;
    }
    if (fd >= 0) /* nobody waits for it any more */
        close(fd);
}

int pol_poll(struct pollfd *pfd)
{
    for (int i = 0; i < POL_MAKS; i++)
        pfd[i] = (struct pollfd){ p[i].nr != 0 ? p[i].fd : -1, POLLOUT, 0 };
    return POL_MAKS;
}

void pol_obsluz(const struct pollfd *pfd)
{
    for (int i = 0; i < POL_MAKS; i++) {
        int blad = 0;
        socklen_t n = sizeof blad;
        if (p[i].nr == 0 || p[i].fd < 0 || pfd[i].fd != p[i].fd || pfd[i].revents == 0)
            continue;
        if (getsockopt(p[i].fd, SOL_SOCKET, SO_ERROR, &blad, &n) != 0)
            blad = errno;
        if (blad == 0 && (pfd[i].revents & (POLLHUP | POLLERR)))
            blad = ECONNREFUSED;
        koniec(i, blad == 0 ? p[i].fd : -1, blad);
    }
}

double pol_czas(double t)
{
    double najblizszy = 0;
    for (int i = 0; i < POL_MAKS; i++) {
        if (p[i].nr != 0 && t >= p[i].termin)
            koniec(i, -1, ETIMEDOUT);
        if (p[i].nr != 0 && (najblizszy <= 0 || p[i].termin < najblizszy))
            najblizszy = p[i].termin;
    }
    return najblizszy;
}

int pol_wyslij(int fd, const void *b, size_t n)
{
    ssize_t r = send(fd, b, n, MSG_DONTWAIT | MSG_NOSIGNAL);
    if (r == (ssize_t)n)
        return 1;
    return r < 0 && (errno == EAGAIN || errno == EINTR || errno == ENOBUFS) ? 0 : -1;
}

int pol_odbierz(int fd, uint8_t *b, size_t n)
{
    ssize_t r = recv(fd, b, n, MSG_DONTWAIT);
    if (r > 0)
        return (int)r;
    return r < 0 && (errno == EAGAIN || errno == EINTR) ? 0 : -1;
}
