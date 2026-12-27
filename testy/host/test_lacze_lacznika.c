/* K1 — host test of a zone's connections with the connector in its own process (0.31.0, ADR 0124): the VMM's side
 * (src/strefa/polaczenia.c, lacznik_lacze.c) and the connector's (src/lacznik/rozmowa.c, protokoly.c) talk through the messages
 * they really send, each one checked as on the channel; nadzorca, the guest, the DNS server and the page's server are played
 * here. Checked: a page by name and by address, bytes in pieces, a client that ends early, a late answer about a place given to
 * another connection, a connector that lies, ends or stays silent, one that cannot start, the network without DNS, a new
 * network. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_lacznik.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_socks.h"
#include "k1_teraz.h"
#include "k1_test_host.h"
#include "filmy_lacze.h"
#include "lacznik_lacze.h"
#include "pliki.h"
#include "polaczenia.h"
#include "rozmowa.h"
#include "strefa.h"
#include "udp.h"

#define IP(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

struct maszyna mz;
static struct k1_strefa_opis opis = { .nr = 1, .okno = 1, .zgody = K1_ZGODA_INTERNET };

/* --- the parts of the VMM polaczenia.c calls --- */
void koniec(const char *powod) { (void)powod; }
void zamek_wez(const char *kto) { (void)kto; }
void zamek_oddaj(void) {}
void vsock_wyslij(void) {}
int vsock_linia_cicha(const char *l) { (void)l; return 0; }
void balon_cel(uint32_t mib) { (void)mib; }
void pliki_odp(const struct k1_komunikat *k) { (void)k; }
void pliki_do_plik(const struct k1_komunikat *k, int fd) { (void)k, (void)fd; }
void pliki_do_kawalek(const struct k1_komunikat *k, int fd) { (void)k, (void)fd; }
void okno_odp(const struct k1_komunikat *k, int fd) { (void)k, (void)fd; }
void powiad_odp(const struct k1_komunikat *k) { (void)k; }
void pliki_obsluz(void) {}
void dzwiek_kanal(int fd) { (void)fd; }
void dane_klucz(int bez) { (void)bez; }
void filmy_od_nadzorcy(int fd, int powod) { (void)fd, (void)powod; }
int udp_od_nadzorcy(const struct k1_komunikat *k, int *fd) { (void)k, (void)fd; return 0; }
int udp_deskryptory(struct pollfd *p, int maks) { (void)p, (void)maks; return 0; }
void udp_obsluz(const struct pollfd *p, int n) { (void)p, (void)n; }
void udp_podsumowanie(void) {}
void k1_log(const char *tag, const char *fmt, ...) { (void)tag, (void)fmt; }

/* --- the messages --- */
static struct k1_komunikat prosby[64], odp_nadz[64], odl[64];
static int odp_fd[64], n_prosb, n_odp, n_odl;
static int lacznik_zywy, lacznik_milczy; /* the connector's end is there; it takes questions and says nothing */
static const uint8_t *okno;
static struct k1_komunikat pytanie;
static int pytan;

void rozmowa_odpowiedz(const struct k1_komunikat *k)
{
    struct k1_komunikat o;
    EXPECT(k1_komunikat_sprawdz(k, sizeof *k, K1_KIER_OD_LACZNIKA, &o) == 0);
    odl[n_odl++] = *k;
}

static void do_lacznika(const struct k1_komunikat *k, int fd)
{
    if (k->typ == K1_KOM_LACZNIK_OKNO) {
        okno = mmap(NULL, K1_LACZNIK_OKNO, PROT_READ, MAP_SHARED, fd, 0);
        EXPECT(okno != MAP_FAILED && ftruncate(fd, 0) != 0); /* sealed: it cannot shrink under the connector */
    } else if (k->typ == K1_KOM_LACZNIK_DNS) {
        rozmowa_dns(dup(fd));
    } else if (k->typ == K1_KOM_LACZNIK_BEZ_DNS) {
        rozmowa_dns(-1);
    } else {
        pytanie = *k, pytan++;
        if (!lacznik_milczy)
            rozmowa_bajty(k->obiekt, k->a, k->c, okno + (size_t)(k->obiekt - 1) * K1_LACZNIK_BAJTY, (size_t)k->b);
    }
}

int k1_kanal_wyslij(int gniazdo, const void *buf, size_t len, int fd)
{
    struct k1_komunikat k;
    int nadz = gniazdo == FD_NADZORCA;
    EXPECT(k1_komunikat_sprawdz(buf, len, nadz ? K1_KIER_DO_NADZORCY : K1_KIER_DO_LACZNIKA, &k) == 0);
    if (nadz)
        prosby[n_prosb++] = k;
    else if (!lacznik_zywy)
        return errno = EPIPE, -1;
    else
        do_lacznika(&k, fd);
    return 0;
}

enum k1_odbior_wynik k1_odbierz_komunikat(int gniazdo, uid_t uid, enum k1_kanal_kierunek kier, struct k1_komunikat *k, int *fd)
{
    int z_lacznika = kier == K1_KIER_OD_LACZNIKA, *n = z_lacznika ? &n_odl : &n_odp;
    struct k1_komunikat *t = z_lacznika ? odl : odp_nadz;
    EXPECT(uid == (z_lacznika ? (uid_t)K1_UID_LACZNIK_PROBNA : 0) && (gniazdo == FD_NADZORCA) == !z_lacznika);
    if (*n == 0)
        return z_lacznika && !lacznik_zywy ? K1_ODB_KONIEC : K1_ODB_PUSTO;
    *k = t[0];
    if (fd != NULL)
        *fd = z_lacznika ? -1 : odp_fd[0];
    memmove(t, t + 1, (size_t)--*n * sizeof *t);
    if (!z_lacznika)
        memmove(odp_fd, odp_fd + 1, (size_t)*n * sizeof *odp_fd);
    return K1_ODB_JEST;
}

/* --- nadzorca, the guest --- */
static void nadzorca(int typ, uint32_t obiekt, int32_t a, int32_t b, int fd)
{
    struct k1_komunikat o;
    odp_nadz[n_odp] = k1_komunikat_nowy((enum k1_komunikat_typ)typ, obiekt, a, b, 0, 0, 0);
    EXPECT(k1_komunikat_sprawdz(&odp_nadz[n_odp], sizeof o, K1_KIER_OD_NADZORCY, &o) == 0);
    odp_fd[n_odp++] = fd;
}

/* The oldest request, which must ask for `co`: taken off. */
static struct k1_komunikat prosba(int co)
{
    struct k1_komunikat k = { 0 };
    EXPECT(n_prosb > 0 && prosby[0].typ == K1_KOM_STREFA_POLACZ && prosby[0].c == co);
    if (n_prosb > 0) {
        k = prosby[0];
        memmove(prosby, prosby + 1, (size_t)--n_prosb * sizeof prosby[0]);
    }
    return k;
}

/* The main thread's turn; the TCP sockets as poll sees them. */
static void obrot(void)
{
    struct pollfd p[2 + K1_STREFA_POLACZENIA_MAKS];
    int n = pol_deskryptory(p, 2 + K1_STREFA_POLACZENIA_MAKS);
    p[0].revents = n_odp > 0 ? POLLIN : 0;
    p[1].revents = p[1].fd >= 0 && (n_odl > 0 || !lacznik_zywy) ? POLLIN : 0;
    poll(p + 2, (nfds_t)(n - 2), 0);
    pol_obsluz(p, n);
}

static void lacznik_rusza(void)
{
    int fd;
    prosba(K1_STREFA_LACZNIK);
    fd = open("/dev/null", O_RDWR);
    lacznik_zywy = 1, n_odl = 0;
    nadzorca(K1_KOM_STREFA_GNIAZDO, 0, K1_STREFA_LACZNIK, 0, fd);
    obrot();
    EXPECT(lacznik_fd() >= 0);
}

static int nowe(uint32_t port)
{
    static const struct pol_kredyt kr = { .jego_bufor = 65536 };
    int n = pol_nowe(port, &kr);
    EXPECT(n > 0);
    return n;
}

/* The bytes that wait for the guest of connection n are exactly `b`. */
static int gosc_dostal(int n, const void *b, size_t dl)
{
    uint8_t o[256];
    size_t k = pol_do_goscia(n, o, sizeof o);
    return k == dl && memcmp(o, b, dl) == 0;
}

static int zamkniete(int n, int kod)
{
    uint8_t o[10];
    int kon;
    socks_odpowiedz(o, kod);
    return gosc_dostal(n, o, sizeof o) && (pol_stan_dla_vsock(n, &kon), kon != 0);
}

static const uint8_t powitanie[] = { 5, 1, 0 }, tak[] = { 5, 0 };
static const uint8_t do_adresu[] = { 5, 1, 0, 1, 93, 184, 216, 34, 0, 80 };
static const uint8_t do_nazwy[] = { 5, 1, 0, 3, 11, 'e', 'x', 'a', 'm', 'p', 'l', 'e', '.', 'c', 'o', 'm', 1, 0xBB };

static void przywitaj(int n)
{
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0);
    obrot();
    EXPECT(gosc_dostal(n, tak, sizeof tak));
}

/* The page's server on connection n: nadzorca gives a socket; its other end. */
static int polacz(int n, uint32_t adres, uint16_t port)
{
    int para[2];
    uint8_t o[10];
    struct k1_komunikat k = prosba(K1_STREFA_TCP);
    EXPECT(k.obiekt == (uint32_t)n && (uint32_t)k.a == adres && k.b == port);
    EXPECT(socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, para) == 0);
    nadzorca(K1_KOM_STREFA_GNIAZDO, (uint32_t)n, K1_STREFA_TCP, 0, para[0]);
    obrot(), obrot();
    socks_odpowiedz(o, SOCKS_OK);
    EXPECT(gosc_dostal(n, o, sizeof o));
    return para[1];
}

/* --- the DNS server --- */
static int dns = -1;

static void dns_dany(void)
{
    int para[2];
    prosba(K1_STREFA_DNS);
    EXPECT(socketpair(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK, 0, para) == 0);
    if (dns >= 0)
        close(dns);
    dns = para[1];
    nadzorca(K1_KOM_STREFA_GNIAZDO, 0, K1_STREFA_DNS, 0, para[0]);
    obrot();
}

/* It answers the question that waits with an address (0: no such name). */
static void dns_odpowiada(uint32_t adres)
{
    uint8_t b[512];
    ssize_t n = read(dns, b, sizeof b);
    static const uint8_t rek[] = { 0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4 };
    EXPECT(n > 12);
    if (n <= 12)
        return;
    b[2] |= 0x80;
    if (adres == 0) {
        b[3] = 3;
    } else {
        b[7] = 1;
        memcpy(b + n, rek, sizeof rek);
        n += (ssize_t)sizeof rek;
        b[n++] = (uint8_t)(adres >> 24), b[n++] = (uint8_t)(adres >> 16), b[n++] = (uint8_t)(adres >> 8), b[n++] = (uint8_t)adres;
    }
    EXPECT(write(dns, b, (size_t)n) == n);
    rozmowa_dns_czytaj();
    obrot();
}

static void t_strona(void)
{
    char b[16];
    int s, n;
    lacznik_potrzebny(); /* the start of a zone with the network */
    lacznik_potrzebny();
    EXPECT(n_prosb == 1); /* asked once */
    n = nowe(1000);
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0 && pytan == 0); /* the page is faster than the process… */
    lacznik_rusza();
    obrot();
    EXPECT(pytan == 1 && gosc_dostal(n, tak, sizeof tak)); /* …and waits for it */
    /* the request in pieces; the first bytes for the server with its last piece */
    EXPECT(pol_od_goscia(n, do_adresu, 4) == 0);
    obrot();
    EXPECT(n_prosb == 0);
    memcpy(b, do_adresu + 4, 6), memcpy(b + 6, "GET /", 5);
    EXPECT(pol_od_goscia(n, b, 11) == 0);
    obrot();
    s = polacz(n, IP(93, 184, 216, 34), 80);
    EXPECT(read(s, b, sizeof b) == 5 && memcmp(b, "GET /", 5) == 0);
    pytan = 0;
    EXPECT(pol_od_goscia(n, "abc", 3) == 0 && read(s, b, sizeof b) == 3); /* the bytes of a page: straight to the server */
    EXPECT(write(s, "xyz", 3) == 3);
    obrot();
    EXPECT(gosc_dostal(n, "xyz", 3) && pytan == 0); /* …and back, the connector never asked */
    close(s);
    pol_gosc_konczy(n, 1);
}

static void t_nazwa(void)
{
    int n = nowe(1001), m, s;
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_nazwy, sizeof do_nazwy) == 0);
    pol_gosc_konczy(n, 0); /* a client that sends its whole request and says "no more": not dropped */
    obrot();
    dns_dany();
    dns_odpowiada(IP(93, 184, 216, 35));
    s = polacz(n, IP(93, 184, 216, 35), 443);
    close(s);
    pol_gosc_konczy(n, 1);
    n = nowe(1002); /* no such name */
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_nazwy, sizeof do_nazwy) == 0);
    obrot();
    dns_odpowiada(0);
    EXPECT(zamkniete(n, SOCKS_BRAK_HOSTA));
    pol_gosc_konczy(n, 1);
    n = nowe(1003); /* the guest gives up while the name is looked up; its place goes to another connection */
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_nazwy, sizeof do_nazwy) == 0);
    pol_gosc_konczy(n, 1);
    m = nowe(1004);
    EXPECT(m == n);
    dns_odpowiada(IP(1, 2, 3, 4));
    EXPECT(n_prosb == 0); /* the late answer is nobody's */
    przywitaj(m);
    pol_gosc_konczy(m, 1);
}

static void t_odmowy(void)
{
    static const uint8_t http[] = "GET / HTTP/1.1", ipv6[] = { 5, 1, 0, 4, 0 }, nie[] = { 5, 0xFF };
    int n = nowe(1010), kon;
    EXPECT(pol_od_goscia(n, http, sizeof http) == 0);
    obrot();
    EXPECT(gosc_dostal(n, nie, 2) && (pol_stan_dla_vsock(n, &kon), kon != 0));
    pol_gosc_konczy(n, 1);
    n = nowe(1011);
    przywitaj(n);
    EXPECT(pol_od_goscia(n, ipv6, sizeof ipv6) == 0);
    obrot();
    EXPECT(zamkniete(n, SOCKS_TYP_ADRESU));
    pol_gosc_konczy(n, 1);
    rozmowa_start(0, 0); /* a zone without the network */
    n = nowe(1012);
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_adresu, sizeof do_adresu) == 0);
    obrot();
    EXPECT(zamkniete(n, SOCKS_NIE_WOLNO) && n_prosb == 0);
    pol_gosc_konczy(n, 1);
    rozmowa_start(opis.zgody, 0);
    n = nowe(1013); /* half a greeting, and the client is gone */
    EXPECT(pol_od_goscia(n, powitanie, 1) == 0);
    obrot();
    pol_gosc_konczy(n, 0);
    EXPECT((pol_stan_dla_vsock(n, &kon), kon != 0));
    pol_gosc_konczy(n, 1);
}

/* A connector somebody took over: answers that do not fit the question. */
static void t_klamie(void)
{
    static const uint8_t nie[] = { 5, 0xFF };
    int n = nowe(1020);
    lacznik_milczy = 1;
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0);
    odl[n_odl++] = k1_komunikat_nowy(K1_KOM_LACZNIK_ODP, (uint32_t)n, pytanie.a + 1, K1_LACZ_POWITANIE, 3, 0, 0);
    obrot();
    EXPECT(gosc_dostal(n, "", 0)); /* another question's number: not taken */
    odl[n_odl++] = k1_komunikat_nowy(K1_KOM_LACZNIK_ODP, (uint32_t)n, pytanie.a, K1_LACZ_ADRES, 3, (int32_t)IP(1, 2, 3, 4), 80);
    obrot();
    EXPECT(gosc_dostal(n, nie, 2) && n_prosb == 0); /* an address before the request */
    pol_gosc_konczy(n, 1);
    lacznik_milczy = 0;
    n = nowe(1021);
    przywitaj(n);
    lacznik_milczy = 1;
    EXPECT(pol_od_goscia(n, do_adresu, 4) == 0);
    odl[n_odl++] = k1_komunikat_nowy(K1_KOM_LACZNIK_ODP, (uint32_t)n, pytanie.a, K1_LACZ_ADRES, 10, (int32_t)IP(1, 2, 3, 4), 80);
    obrot();
    EXPECT(zamkniete(n, SOCKS_BLAD) && n_prosb == 0); /* it used more bytes than there were */
    pol_gosc_konczy(n, 1);
    lacznik_milczy = 0;
}

static void t_konczy_sie(void)
{
    static const uint8_t nie[] = { 5, 0xFF };
    int n = nowe(1030), m = nowe(1031), s;
    przywitaj(m);
    EXPECT(pol_od_goscia(m, do_adresu, sizeof do_adresu) == 0);
    obrot();
    s = polacz(m, IP(93, 184, 216, 34), 80);
    lacznik_milczy = 1;
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0);
    lacznik_zywy = 0; /* it crashed with a question open */
    obrot();
    EXPECT(gosc_dostal(n, nie, 2) && lacznik_fd() < 0 && n_prosb == 0);
    pol_gosc_konczy(n, 1);
    EXPECT(write(s, "dalej", 5) == 5);
    obrot();
    EXPECT(gosc_dostal(m, "dalej", 5)); /* a page that loads: not touched */
    close(s);
    pol_gosc_konczy(m, 1);
    lacznik_milczy = 0;
    n = nowe(1032); /* the next connection: a new one; the one before still ends — asked again */
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0);
    prosba(K1_STREFA_LACZNIK);
    nadzorca(K1_KOM_STREFA_ODMOWA, 0, K1_STREFA_ODM_LIMIT, K1_STREFA_LACZNIK, -1);
    obrot();
    EXPECT(n_prosb == 0 && lacznik_czas_ms() > 0 && gosc_dostal(n, "", 0));
    usleep(110000);
    obrot();
    lacznik_rusza(); /* it gets the DNS socket we have */
    obrot();
    EXPECT(gosc_dostal(n, tak, sizeof tak) && rozmowa_dns_fd() >= 0);
    pol_gosc_konczy(n, 1);
}

static void t_nie_rusza(void)
{
    static const uint8_t nie[] = { 5, 0xFF };
    int n;
    lacznik_zly("próba");
    n = nowe(1040);
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0);
    prosba(K1_STREFA_LACZNIK);
    nadzorca(K1_KOM_STREFA_ODMOWA, 0, K1_STREFA_ODM_BLAD, K1_STREFA_LACZNIK, -1);
    obrot();
    EXPECT(gosc_dostal(n, nie, 2)); /* the page fails, the zone lives */
    pol_gosc_konczy(n, 1);
    n = nowe(1041);
    EXPECT(pol_od_goscia(n, powitanie, sizeof powitanie) == 0);
    lacznik_rusza();
    obrot();
    EXPECT(gosc_dostal(n, tak, sizeof tak));
    pol_gosc_konczy(n, 1);
}

/* Another network: the old DNS socket is silent — after two tries a new one; without the network: at once "no network". */
static void t_inna_siec(void)
{
    double t = k1_teraz();
    int n = nowe(1050);
    uint8_t smiec[512];
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_nazwy, sizeof do_nazwy) == 0);
    for (; n_prosb == 0 && k1_teraz() - t < 8; usleep(20000))
        (void)rozmowa_czas(), obrot();
    EXPECT(k1_teraz() - t > 4 && zamkniete(n, SOCKS_BRAK_HOSTA));
    EXPECT(read(dns, smiec, sizeof smiec) > 0 && read(dns, smiec, sizeof smiec) > 0 && read(dns, smiec, sizeof smiec) < 0);
    pol_gosc_konczy(n, 1);
    dns_dany(); /* the one asked for */
    n = nowe(1051);
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_nazwy, sizeof do_nazwy) == 0);
    obrot();
    dns_odpowiada(IP(5, 6, 7, 8));
    close(polacz(n, IP(5, 6, 7, 8), 443));
    pol_gosc_konczy(n, 1);
    rozmowa_dns(-1); /* a connector that has none, and K1 without the network */
    lacznik_zly("próba");
    lacznik_potrzebny();
    nadzorca(K1_KOM_STREFA_ODMOWA, 0, K1_STREFA_ODM_SIEC, K1_STREFA_DNS, -1);
    obrot();
    lacznik_rusza();
    n = nowe(1052);
    przywitaj(n);
    EXPECT(pol_od_goscia(n, do_nazwy, sizeof do_nazwy) == 0);
    obrot();
    prosba(K1_STREFA_DNS);
    nadzorca(K1_KOM_STREFA_ODMOWA, 0, K1_STREFA_ODM_SIEC, K1_STREFA_DNS, -1);
    obrot(), obrot();
    EXPECT(zamkniete(n, SOCKS_BRAK_SIECI));
    pol_gosc_konczy(n, 1);
}

int main(void)
{
    mz.opis = &opis;
    rozmowa_start(opis.zgody, 0);
    t_strona();
    t_nazwa();
    t_odmowy();
    t_klamie();
    t_konczy_sie();
    t_nie_rusza();
    t_inna_siec();
    EXPECT(pol_zajete() == 0 && n_prosb == 0);
    return K1_TEST_KONIEC("łącze łącznika");
}
