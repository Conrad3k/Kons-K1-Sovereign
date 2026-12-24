/* K1 — host test of the zone's UDP port in the VMM (src/strefa/udp.c; ADR 0071), with real sockets on the loopback and the
 * zone, nadzorca and the clock played by the test: a flow gets its socket, a burst larger than the port's buffer comes
 * while the zone takes nothing — every datagram must wait and arrive, in order; the counters of the log say "none lost". */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_test_host.h"
#include "strefa.h"
#include "udp.h"

#define ILE 60    /* datagrams of the burst: 60 × 1400 bytes, the port keeps 64 KiB */
#define DL 1400
#define MIEJSC K1_STREFA_UDP_MAKS

struct maszyna mz;
static struct k1_komunikat prosba; /* the last request to nadzorca */

int k1_kanal_wyslij(int fd, const void *dane, size_t n, int deskryptor)
{
    (void)fd, (void)deskryptor;
    memcpy(&prosba, dane, n < sizeof prosba ? n : sizeof prosba);
    return 0;
}

void obudz(void)
{
}

static void krok(void)
{
    struct pollfd p[MIEJSC];
    int n = udp_deskryptory(p, MIEJSC);
    poll(p, (nfds_t)n, 0);
    udp_obsluz(p, n);
}

/* Two UDP sockets connected to each other: [0] the port's, [1] the far side's. */
static int para(int g[2])
{
    struct sockaddr_in a[2];
    int duzo = 1 << 20;
    for (int i = 0; i < 2; i++) {
        socklen_t l = sizeof a[i];
        memset(&a[i], 0, sizeof a[i]);
        a[i].sin_family = AF_INET;
        a[i].sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        g[i] = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if (g[i] < 0 || bind(g[i], (struct sockaddr *)&a[i], l) != 0 || getsockname(g[i], (struct sockaddr *)&a[i], &l) != 0)
            return -1;
        setsockopt(g[i], SOL_SOCKET, SO_RCVBUF, &duzo, sizeof duzo);
    }
    return connect(g[0], (struct sockaddr *)&a[1], sizeof a[1]) == 0 && connect(g[1], (struct sockaddr *)&a[0], sizeof a[0]) == 0
               ? 0 : -1;
}

/* What the port has for the zone, at most `maks` bytes at once: whole datagrams counted, each checked. */
static int zabierz(size_t maks)
{
    static uint8_t b[2 * K1_UDP_BUFOR];
    static size_t jest;
    static int numer;
    size_t n = udp_do_goscia(b + jest, maks < sizeof b - jest ? maks : sizeof b - jest), od = 0;
    int w;
    struct k1_udp_ramka r;
    udp_wyslane(n);
    jest += n;
    while (od < jest && (w = k1_udp_czytaj(b + od, (uint32_t)(jest - od), 0, &r)) > 0) {
        EXPECT(r.typ == K1_UDP_DANE && r.dl == DL && r.dane[0] == (uint8_t)numer && r.dane[DL - 1] == (uint8_t)numer);
        od += (size_t)w;
        numer++;
    }
    memmove(b, b + od, jest - od);
    jest -= od;
    return numer;
}

int main(void)
{
    static const struct k1_strefa_opis rozmowy = { .zgody = K1_ZGODA_ROZMOWY };
    const uint32_t adres = 0x08080808;
    struct k1_udp_ramka r = { K1_UDP_DANE, adres, 5000, 40000, (const uint8_t *)"x", 1 };
    struct pol_kredyt kr;
    struct k1_komunikat k;
    uint8_t ramka[K1_UDP_RAMKA_MAKS], dane[DL];
    uint32_t port;
    int g[2], rst, n;
    memset(&kr, 0, sizeof kr);
    EXPECT(udp_polacz(1234, &kr) == 0); /* NEGATIVE: a zone without the permission */
    mz.opis = &rozmowy;
    EXPECT(para(g) == 0 && udp_polacz(1234, &kr) == 1);
    EXPECT(udp_odpowiedz(&port, &rst) && !rst && port == 1234);
    udp_odpowiedziano(0);

    /* the zone's first datagram: nadzorca is asked, its socket sends it */
    n = (int)k1_udp_zapisz(&r, ramka, sizeof ramka);
    EXPECT(n > 0 && udp_od_goscia(ramka, (uint32_t)n) == 0);
    krok();
    EXPECT(prosba.typ == K1_KOM_STREFA_POLACZ && prosba.obiekt == 1);
    k = k1_komunikat_nowy(K1_KOM_STREFA_GNIAZDO, 1, K1_STREFA_UDP, 0, 0, 0, 0);
    EXPECT(udp_od_nadzorcy(&k, &g[0]) == 1 && g[0] == -1);
    EXPECT(recv(g[1], dane, sizeof dane, MSG_DONTWAIT) == 1 && dane[0] == 'x');

    /* the burst, while the zone takes nothing: the port fills its buffer, the rest waits in the socket */
    for (int i = 0; i < ILE; i++) {
        memset(dane, i, sizeof dane);
        EXPECT(send(g[1], dane, sizeof dane, 0) == DL);
    }
    for (int i = 0; i < 10; i++)
        krok();
    EXPECT(zabierz(5000) == 3); /* the zone takes a little… */
    for (int i = 0; i < 100; i++) { /* …then all: nothing lost, nothing out of order */
        krok();
        n = zabierz(20000);
    }
    EXPECT(n == ILE);
    close(g[1]);
    return K1_TEST_KONIEC("test_udp_port");
}
