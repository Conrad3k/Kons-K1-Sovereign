/* K1 strefa — the browser's connections (0.10.0 step 2, ADR 0043 T9). Each vsock connection the guest opens to port POL_PORT
 * (its relay, src/strefa/przekaznik) speaks SOCKS5 first. What it says is hostile, so the VMM does not read it: the first bytes go
 * to the zone's connector (lacznik_lacze.c; 0.31.0, ADR 0124), a process of its own, which answers with an address and a port (it
 * also asks the DNS server). Then we ask nadzorca for a TCP socket to the address (it checks D3 and opens it) and pass bytes both
 * ways — here, not through that process. The vsock side (credit, packets, the guest's memory) is in vsock.c; this file keeps each
 * connection's state and its two buffers. Under mz.zamek: called from the processor threads (the guest's packets) and from the
 * main thread (sockets, nadzorca, the connector). Counts only in the log (invariant 8). */
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <linux/virtio_vsock.h>

#include "k1_kanal.h"
#include "k1_komunikat.h"
#include "k1_lacznik.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_socks.h"
#include "k1_teraz.h"
#include "lacznik_lacze.h"
#include "pliki.h"
#include "filmy_lacze.h"
#include "polaczenia.h"
#include "udp.h"

/* s for the connector to answer: it gives a name up by itself after 5 s, so silence means that it does not work */
#define LACZNIK_S 12.0
/* s for a server to answer (0.26.0, R95): the kernel alone tries for over two minutes, and a page with many addresses
 * that never answer would hold every place of the zone; the relay tells the program "host unreachable". */
#define LACZENIE_S 20.0

enum stan { WOLNE = 0, POWITANIE, PROSBA, NADZORCA, LACZENIE, JEST, KONIEC };

struct polaczenie {
    int stan;
    uint32_t port_goscia;
    int fd;                         /* the TCP socket (from nadzorca) */
    int czeka_nadzorce;             /* a request to nadzorca without its answer yet (the slot is not reused) */
    struct pol_kredyt kr;
    uint8_t od[POL_BUFOR];          /* from the guest, not yet used */
    size_t n_od;
    uint8_t do_[POL_BUFOR];         /* for the guest, not yet sent */
    size_t n_do;
    int tcp_koniec, gosc_koniec;    /* EOF from the socket / the guest sends no more */
    int tcp_blad;                   /* the socket ended with an error, or K1 closed it: the guest may not send either */
    int32_t pytanie;                /* POWITANIE, PROSBA: the question the connector has not answered yet (0: none) */
    size_t pytane;                  /* the bytes of `od` it was asked about (with pytanie 0: it said it needs more) */
    double czeka_od;                /* when the connector was asked; LACZENIE: when the connecting began */
};
static struct polaczenie pol[K1_STREFA_POLACZENIA_MAKS];
static unsigned long l_polaczen, l_odmow, l_nazw, l_bez_miejsca, l_ten_sam_port, l_poza_lista, l_bez_socks;
static unsigned szczyt; /* the most slots taken at once */

/* Every slot starts without a socket. Zeroed, it would hold fd 0, and the first use of each slot would close whatever
 * has number 0 by then (the DNS socket, a page's socket). */
static void __attribute__((constructor)) poczatek(void)
{
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++)
        pol[i].fd = -1;
}

static struct polaczenie *nr(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= K1_STREFA_POLACZENIA_MAKS ? &pol[obiekt - 1] : NULL;
}

static uint32_t numer(const struct polaczenie *p)
{
    return (uint32_t)(p - pol) + 1u;
}

static void do_nadzorcy(uint32_t obiekt, uint32_t adres, uint16_t port, int co)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POLACZ, obiekt, (int32_t)adres, port, co, 0, 0);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_log(TAG, "kanał do nadzorcy: %s", strerror(errno));
}

/* To the guest: bytes in the connection's buffer (vsock.c sends them as its credit allows). */
static void dla_goscia(struct polaczenie *p, const void *b, size_t n)
{
    if (n > sizeof p->do_ - p->n_do)
        n = sizeof p->do_ - p->n_do;
    memcpy(p->do_ + p->n_do, b, n);
    p->n_do += n;
}

static void zamknij(struct polaczenie *p, int kod_socks)
{
    if (kod_socks >= 0 && p->stan < JEST) {
        uint8_t o[10];
        socks_odpowiedz(o, kod_socks);
        dla_goscia(p, o, sizeof o);
        l_odmow++;
    }
    if (p->fd >= 0)
        close(p->fd);
    p->fd = -1;
    p->stan = KONIEC;
    p->tcp_koniec = 1;
    p->tcp_blad = 1;
}

static void zwolnij(struct polaczenie *p)
{
    int czeka = p->czeka_nadzorce;
    if (p->fd >= 0)
        close(p->fd);
    memset(p, 0, sizeof *p);
    p->fd = -1;
    p->czeka_nadzorce = czeka;
}

/* Every place free, as at the start (vsock.c: the guest reset the device — its connections are gone; 0.10.5 step 5).
 * An answer of nadzorca still to come keeps its place until it comes, as zwolnij does. */
void pol_wyczysc(void)
{
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++)
        zwolnij(&pol[i]);
}

static unsigned zajete_teraz(void)
{
    unsigned i, n = 0;
    for (i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++)
        n += pol[i].stan != WOLNE || pol[i].czeka_nadzorce;
    if (n > szczyt)
        szczyt = n;
    return n;
}

unsigned pol_zajete(void)
{
    return zajete_teraz();
}

void pol_ten_sam_port(void)
{
    l_ten_sam_port++;
}

/* --- the guest side (vsock.c, under mz.zamek) --- */
int pol_nowe(uint32_t port_goscia, const struct pol_kredyt *kr)
{
    int i;
    for (i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++)
        if (pol[i].stan == WOLNE && !pol[i].czeka_nadzorce) {
            zwolnij(&pol[i]);
            pol[i].stan = POWITANIE;
            pol[i].port_goscia = port_goscia;
            pol[i].kr = *kr;
            l_polaczen++;
            zajete_teraz();
            return i + 1;
        }
    l_bez_miejsca++;
    return 0;
}

int pol_znajdz(uint32_t port_goscia)
{
    int i;
    for (i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++)
        if (pol[i].stan != WOLNE && pol[i].port_goscia == port_goscia)
            return i + 1;
    return 0;
}

uint32_t pol_port(int n)
{
    return pol[n - 1].stan != WOLNE ? pol[n - 1].port_goscia : 0;
}

struct pol_kredyt *pol_kredyt(int n)
{
    return &pol[n - 1].kr;
}

/* Before the socket: "no" to the greeting has its own words. */
static void odmow(struct polaczenie *p, int kod_socks)
{
    static const uint8_t nie[2] = { 5, 0xFF };
    if (p->stan == POWITANIE)
        dla_goscia(p, nie, 2);
    zamknij(p, p->stan == POWITANIE ? -1 : kod_socks);
}

/* What the guest sent so far, to the connector — unless it still thinks, or knows all of it already. */
static void zapytaj(struct polaczenie *p)
{
    if ((p->stan != POWITANIE && p->stan != PROSBA) || p->pytanie != 0 || p->n_od <= p->pytane)
        return;
    p->pytanie = lacznik_zapytaj(numer(p), p->stan == PROSBA ? K1_LACZ_ETAP_PROSBA : K1_LACZ_ETAP_POWITANIE, p->od, p->n_od);
    if (p->pytanie < 0) {
        p->pytanie = 0;
        odmow(p, SOCKS_BLAD);
    } else if (p->pytanie > 0) {
        p->pytane = p->n_od < K1_LACZNIK_BAJTY ? p->n_od : K1_LACZNIK_BAJTY;
        p->czeka_od = k1_teraz();
    }
}

/* SOCKS5 not finished and the guest sends no more: nothing can come of it — closed (0.10.5 step 5: a client that connected to
 * the relay and went away held its place until the zone ended). */
static void bez_konca(struct polaczenie *p)
{
    if ((p->stan == POWITANIE || p->stan == PROSBA) && p->gosc_koniec && p->pytanie == 0 && p->n_od <= p->pytane) {
        l_bez_socks++;
        zamknij(p, -1);
    }
}

/* Writes what the guest sent to the socket (connected); the rest waits for POLLOUT. */
static void do_gniazda(struct polaczenie *p)
{
    while (p->stan == JEST && p->n_od > 0) {
        ssize_t r = write(p->fd, p->od, p->n_od);
        if (r < 0 && (errno == EAGAIN || errno == EINTR))
            return;
        if (r <= 0) {
            zamknij(p, -1);
            return;
        }
        memmove(p->od, p->od + r, p->n_od - (size_t)r);
        p->n_od -= (size_t)r;
        p->kr.przekazane += (uint32_t)r;
    }
    if (p->stan == JEST && p->n_od == 0 && p->gosc_koniec)
        shutdown(p->fd, SHUT_WR);
}

int pol_od_goscia(int n, const void *b, size_t dl)
{
    struct polaczenie *p = &pol[n - 1];
    if (dl > sizeof p->od - p->n_od)
        return -1; /* more than the room we announced: vsock.c ends the machine */
    memcpy(p->od + p->n_od, b, dl);
    p->n_od += dl;
    p->kr.odebrane += (uint32_t)dl;
    if (p->stan == POWITANIE || p->stan == PROSBA)
        zapytaj(p);
    else if (p->stan == JEST)
        do_gniazda(p);
    else if (p->stan == KONIEC) { /* nobody takes it: drop, give the credit back */
        p->kr.przekazane += (uint32_t)p->n_od;
        p->n_od = 0;
    }
    return 0;
}

void pol_gosc_konczy(int n, int calkiem)
{
    struct polaczenie *p = &pol[n - 1];
    p->gosc_koniec = 1;
    if (calkiem) {
        zwolnij(p); /* an answer of nadzorca still to come: the slot waits for it (czeka_nadzorce) */
        return;
    }
    bez_konca(p);
    do_gniazda(p);
}

size_t pol_do_goscia(int n, uint8_t *b, size_t maks)
{
    struct polaczenie *p = &pol[n - 1];
    size_t k = p->n_do < maks ? p->n_do : maks;
    memcpy(b, p->do_, k);
    memmove(p->do_, p->do_ + k, p->n_do - k);
    p->n_do -= k;
    return k;
}

int pol_stan_dla_vsock(int n, int *koniec)
{
    struct polaczenie *p = &pol[n - 1];
    *koniec = !p->tcp_koniec || p->n_do > 0 ? 0 : p->tcp_blad ? VIRTIO_VSOCK_SHUTDOWN_RCV | VIRTIO_VSOCK_SHUTDOWN_SEND
                                                              : VIRTIO_VSOCK_SHUTDOWN_SEND;
    return p->n_do > 0;
}

/* --- the connector's answers (lacznik_lacze.c, main thread) --- */
/* Can this be an answer at this point (k1_kom_lacznik.c checked its fields)? */
static int pasuje(const struct polaczenie *p, const struct k1_komunikat *k)
{
    if ((size_t)k->c > p->pytane)
        return 0;
    if (k->b == K1_LACZ_WIECEJ)
        return p->pytane < K1_LACZNIK_BAJTY; /* no greeting and no request is that long */
    return (p->stan == POWITANIE) == (k->b == K1_LACZ_POWITANIE || k->b == K1_LACZ_ZLE_POWITANIE);
}

static void popros_o_gniazdo(struct polaczenie *p, uint32_t adres, uint16_t port, int co)
{
    p->stan = NADZORCA;
    p->czeka_nadzorce = 1;
    do_nadzorcy(numer(p), adres, port, co);
}

void pol_lacznik_odp(const struct k1_komunikat *k)
{
    static const uint8_t tak[2] = { 5, 0 };
    struct polaczenie *p = nr(k->obiekt);
    size_t z = (size_t)k->c;
    if (p == NULL || p->pytanie == 0 || p->pytanie != k->a)
        return; /* about a connection that is gone */
    p->pytanie = 0;
    if (!pasuje(p, k)) {
        odmow(p, SOCKS_BLAD);
        return;
    }
    l_nazw += k->b == K1_LACZ_NAZWA || (k->b == K1_LACZ_ODMOWA && (k->e == SOCKS_BRAK_HOSTA || k->e == SOCKS_BRAK_SIECI));
    l_poza_lista += k->b == K1_LACZ_POZA_LISTA;
    switch (k->b) {
    case K1_LACZ_WIECEJ:
        zapytaj(p); /* more came meanwhile? */
        bez_konca(p);
        return;
    case K1_LACZ_POWITANIE:
        dla_goscia(p, tak, sizeof tak);
        p->stan = PROSBA;
        break;
    case K1_LACZ_ADRES:
    case K1_LACZ_NAZWA:
        popros_o_gniazdo(p, (uint32_t)k->d, (uint16_t)k->e, K1_STREFA_TCP);
        break;
    case K1_LACZ_POBRANE:
        popros_o_gniazdo(p, 0, 0, K1_STREFA_POBRANE);
        break;
    default: /* ZLE_POWITANIE, ODMOWA, POZA_LISTA (0.10.5: a host not on the download zone's list) */
        odmow(p, k->b == K1_LACZ_ODMOWA ? k->e : SOCKS_NIE_WOLNO);
        return;
    }
    memmove(p->od, p->od + z, p->n_od - z);
    p->n_od -= z;
    p->kr.przekazane += (uint32_t)z;
    p->pytane = 0;
    zapytaj(p);
    bez_konca(p);
}

void pol_lacznik_jest(void)
{
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++)
        zapytaj(&pol[i]);
}

void pol_lacznik_brak(int odmowa)
{
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++) {
        struct polaczenie *p = &pol[i];
        if ((p->stan == POWITANIE || p->stan == PROSBA) && (p->pytanie != 0 || (odmowa && p->n_od > p->pytane))) {
            p->pytanie = 0;
            odmow(p, SOCKS_BLAD);
        }
    }
}

/* --- nadzorca's answers (main thread) --- */
/* 0.29.0 (ADR 0109): the guest's clock stood still while the computer slept; 0.30.2: K1's own was set from the internet.
 * A guest that starts reads the line when its session runs — late: it hears the time again with its first window (`okno`,
 * from okno_etap). Under mz.zamek. */
void czas_do_goscia(int okno)
{
    static int czeka, jest_okno;
    struct timespec t;
    char l[64];
    if (okno && (jest_okno++ || !czeka))
        return;
    clock_gettime(CLOCK_REALTIME, &t);
    snprintf(l, sizeof l, "czas %lld %ld\n", (long long)t.tv_sec, t.tv_nsec / 1000000);
    czeka = vsock_linia_cicha(l) != 0;
    k1_log(TAG, "zegar: gość %s", czeka ? "nie słucha" : "ustawia go według K1");
    czeka |= !jest_okno;
}

/* A message of nadzorca that is not about a connection: 1 when it was one (handled; *fd taken), 0 otherwise. */

static int nie_polaczenie(const struct k1_komunikat *k, int *fd)
{
    if (k->typ == K1_KOM_STREFA_BALON) /* 0.10.1 step 2: the balloon's target (balon.c) */
        balon_cel((uint32_t)k->a);
    else if (k->typ == K1_KOM_STREFA_PLIK_ODP) /* 0.11.0 step 2: a file of the zone (pliki.c) */
        pliki_odp(k);
    else if (k->typ == K1_KOM_STREFA_DO_PLIK) /* step 3 */
        pliki_do_plik(k, *fd), vsock_wyslij();
    else if (k->typ == K1_KOM_STREFA_OKNO_ODP) /* 0.28.5: a program's window of files (pliki_okno.c) */
        okno_odp(k, *fd), vsock_wyslij();
    else if (k->typ == K1_KOM_STREFA_POWIAD_ODP) /* 0.32.0 (pliki_powiad.c) */
        powiad_odp(k), vsock_wyslij();
    else if (k->typ == K1_KOM_STREFA_DO_KAWALEK)
        pliki_do_kawalek(k, *fd), vsock_wyslij();
    else if (k->typ == K1_KOM_DZWIEK_KANAL && *fd >= 0) /* 0.12.0 step 3: sound (dzwiek.c) */
        dzwiek_kanal(*fd);
    else if (udp_od_nadzorcy(k, fd)) /* 0.14.0 step 4: a socket of a UDP flow (udp.c) */
        ;
    else if (k->obiekt == 0 && (k->typ == K1_KOM_STREFA_GNIAZDO ? k->a : k->typ == K1_KOM_STREFA_ODMOWA ? k->b : -1) ==
                                   K1_STREFA_FILMY)
        filmy_od_nadzorcy(k->typ == K1_KOM_STREFA_GNIAZDO ? *fd : -1, k->a); /* 0.13.2 step 3: the film decoder */
    else if (k->obiekt == 0 && (k->typ == K1_KOM_STREFA_GNIAZDO || k->typ == K1_KOM_STREFA_ODMOWA))
        lacznik_od_nadzorcy(k, *fd); /* 0.31.0: the connector, its DNS socket */
    else if (k->typ == K1_KOM_STREFA_POBUDKA || k->typ == K1_KOM_STREFA_ZEGAR)
        czas_do_goscia(0);
    else if (k->typ == K1_KOM_STREFA_KLUCZ) /* 0.31.0: skarbiec without its key during sleep (dane.c) */
        dane_klucz(k->a);
    else if (k->typ == K1_KOM_STREFA_ZAMKNIJ) /* 0.10.2 step 1: K1 powers off (main.c closes) */
        mz.prosba_nadzorcy = 1;
    else
        return 0;
    if (*fd >= 0)
        close(*fd); /* each of them duplicates what it keeps */
    *fd = -1;
    return 1;
}

static void od_nadzorcy(void)
{
    struct k1_komunikat k;
    int fd = -1, i;
    for (i = 0; i < 32; i++) {
        struct polaczenie *p;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_OD_NADZORCY, &k, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            koniec("nadzorca zamknął kanał połączeń");
            return;
        }
        if (w == K1_ODB_JEST && nie_polaczenie(&k, &fd))
            continue;
        if (w != K1_ODB_JEST || (p = nr(k.obiekt)) == NULL) {
            if (fd >= 0)
                close(fd);
            continue;
        }
        p->czeka_nadzorce = 0;
        if (k.typ == K1_KOM_STREFA_GNIAZDO && p->stan == NADZORCA) {
            p->fd = fd, p->stan = LACZENIE, p->czeka_od = k1_teraz();
        } else if (k.typ == K1_KOM_STREFA_ODMOWA) {
            static const int kod[K1_STREFA_ODM_MAKS + 1] = { SOCKS_BLAD, SOCKS_NIE_WOLNO, SOCKS_BRAK_SIECI, SOCKS_BLAD,
                                                             SOCKS_BLAD, SOCKS_NIE_WOLNO /* ZGODA, 0.14.0 */ };
            if (fd >= 0)
                close(fd);
            if (p->stan == NADZORCA)
                zamknij(p, kod[k.a <= K1_STREFA_ODM_MAKS ? k.a : 0]);
        } else if (fd >= 0) {
            close(fd); /* a late answer for a connection the guest already closed */
        }
        if (p->stan == WOLNE)
            zwolnij(p);
    }
}

/* --- the sockets (main thread) --- */
int pol_deskryptory(struct pollfd *p, int maks)
{
    int n = 0, i;
    zamek_wez("połączenia: deskryptory");
    p[n++] = (struct pollfd){ FD_NADZORCA, POLLIN, 0 };
    p[n++] = (struct pollfd){ lacznik_fd(), POLLIN, 0 };
    for (i = 0; i < K1_STREFA_POLACZENIA_MAKS && n < maks; i++) {
        struct polaczenie *c = &pol[i];
        short z = 0;
        if (c->stan == LACZENIE || (c->stan == JEST && c->n_od > 0))
            z |= POLLOUT;
        if (c->stan == JEST && !c->tcp_koniec && c->n_do < sizeof c->do_)
            z |= POLLIN;
        p[n++] = (struct pollfd){ z ? c->fd : -1, z, 0 };
    }
    n += udp_deskryptory(p + n, maks - n); /* 0.14.0 step 4: after every connection's place */
    zamek_oddaj();
    return n;
}

static void gniazdo(struct polaczenie *c, short z)
{
    if (c->stan == LACZENIE && (z & (POLLOUT | POLLERR | POLLHUP))) {
        int blad = 0;
        socklen_t dl = sizeof blad;
        if (getsockopt(c->fd, SOL_SOCKET, SO_ERROR, &blad, &dl) != 0 || blad != 0) {
            zamknij(c, blad == ECONNREFUSED ? SOCKS_ODMOWA : SOCKS_BRAK_HOSTA);
            return;
        }
        uint8_t o[10];
        socks_odpowiedz(o, SOCKS_OK);
        dla_goscia(c, o, sizeof o);
        c->stan = JEST;
    }
    if (c->stan == JEST && (z & POLLOUT))
        do_gniazda(c);
    if (c->stan == JEST && (z & (POLLIN | POLLHUP | POLLERR)) && c->n_do < sizeof c->do_) {
        ssize_t r = read(c->fd, c->do_ + c->n_do, sizeof c->do_ - c->n_do);
        if (r > 0)
            c->n_do += (size_t)r;
        else if (r == 0) /* the server's end of sending: the guest may still send (a half-close, 0.10.5 step 5) */
            c->tcp_koniec = 1;
        else if (errno != EAGAIN && errno != EINTR)
            c->tcp_koniec = c->tcp_blad = 1;
    }
}

void pol_obsluz(const struct pollfd *p, int n)
{
    int i;
    double t = k1_teraz();
    zamek_wez("połączenia: gniazda");
    if (p[0].revents & (POLLIN | POLLHUP))
        od_nadzorcy();
    if (p[1].fd >= 0 && p[1].fd == lacznik_fd() && (p[1].revents & (POLLIN | POLLHUP | POLLERR)))
        lacznik_odbierz();
    lacznik_czas();
    for (i = 0; i < K1_STREFA_POLACZENIA_MAKS && i + 2 < n; i++) {
        struct polaczenie *c = &pol[i];
        if (p[i + 2].fd >= 0 && p[i + 2].revents)
            gniazdo(c, p[i + 2].revents);
        if (c->pytanie != 0 && t - c->czeka_od > LACZNIK_S)
            lacznik_zly("nie odpowiada");
        if (c->stan == LACZENIE && t - c->czeka_od > LACZENIE_S)
            zamknij(c, SOCKS_BRAK_HOSTA);
    }
    if (n > 2 + K1_STREFA_POLACZENIA_MAKS)
        udp_obsluz(p + 2 + K1_STREFA_POLACZENIA_MAKS, n - 2 - K1_STREFA_POLACZENIA_MAKS); /* 0.14.0 step 4 */
    pliki_obsluz(); /* 0.11.0 step 2: a file of the zone, to nadzorca */
    vsock_wyslij(); /* what came from the sockets, to the guest */
    zamek_oddaj();
}

void pol_od_nadzorcy(void)
{
    zamek_wez("połączenia: nadzorca na starcie");
    od_nadzorcy();
    zamek_oddaj();
}

void pol_podsumowanie(void)
{
    udp_podsumowanie(); /* 0.14.0 step 4 */
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++) /* a place still taken at the end: how it was left (S36) */
        if (pol[i].stan != WOLNE || pol[i].czeka_nadzorce) {
            k1_log(TAG, "połączenie %d zajęte na końcu: stan %d, czeka na nadzorcę %d, koniec gniazda %d/%d, gościa %d, "
                   "bajty do gościa %zu, od gościa %zu", i + 1, pol[i].stan, pol[i].czeka_nadzorce, pol[i].tcp_koniec,
                   pol[i].tcp_blad, pol[i].gosc_koniec, pol[i].n_do, pol[i].n_od);
            break;
        }
    if (l_polaczen > 0)
        k1_log(TAG, "połączenia przeglądarki: %lu, nazwy %lu, odmowy %lu (poza listą hostów %lu); bez wolnego miejsca %lu, "
               "port w użyciu %lu, bez SOCKS5 %lu; najwięcej naraz %u, zajęte na końcu %u", l_polaczen, l_nazw, l_odmow,
               l_poza_lista, l_bez_miejsca, l_ten_sam_port, l_bez_socks, szczyt, zajete_teraz());
}
