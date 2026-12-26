/* K1 lacznik — what the connections say (rozmowa.h): the greeting and the request of SOCKS5 (protokoly.c), what the zone may
 * reach, the names through the DNS server the router gave. One place for each connection of the zone: a new question for it
 * takes the place of a name still looked up (the VMM gave the connection's number to another one). Names and addresses are
 * never logged — counts only (invariant 8). */
#include "rozmowa.h"

#include <errno.h>
#include <string.h>
#include <sys/random.h>
#include <unistd.h>

#include "k1_lacznik.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "protokoly.h"

#define TAG "K1-LACZNIK"
#define DNS_CZEKAJ 2.5   /* s before asking again; twice, then the name is not found */
#define DNS_NOWE_S 3.0   /* a new socket to the DNS server is asked for at most this often */
#define DNS_NA_RAZ 32    /* answers read at one time */

struct nazwa {
    int32_t pytanie; /* 0: nothing waits here */
    struct socks_cel cel;
    size_t zuzyte;
    uint16_t id;
    int proby;       /* times asked; 0: waits for a socket */
    double od;       /* when it was asked (proby = 0: when it began to wait) */
};
static struct nazwa nazwy[K1_STREFA_POLACZENIA_MAKS];
static unsigned zgody;
static int test, dns_fd = -1, prosba;
static double prosba_od = -DNS_NOWE_S;
static unsigned long l_prosb, l_nazw, l_bez_nazwy, l_poza_lista, l_nowych;

void rozmowa_start(unsigned zgody_strefy, int tryb_testu)
{
    zgody = zgody_strefy, test = tryb_testu;
}

static void powiedz(uint32_t nr, int32_t pytanie, int co, size_t zuzyte, uint32_t adres, int liczba)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_LACZNIK_ODP, nr, pytanie, co, (int32_t)zuzyte, (int32_t)adres, liczba);
    rozmowa_odpowiedz(&k);
}

static void odmow(uint32_t nr, int32_t pytanie, int kod)
{
    powiedz(nr, pytanie, K1_LACZ_ODMOWA, 0, 0, kod);
}

static void nazwa_koniec(struct nazwa *n, int kod)
{
    odmow((uint32_t)(n - nazwy) + 1u, n->pytanie, kod);
    n->pytanie = 0;
    l_bez_nazwy++;
}

/* A socket to the DNS server, please (once until it comes). `nowe`: the one we have does not answer — after the computer moved
 * to another network it still carries the address of the old one. */
static void popros_o_dns(int nowe)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_LACZNIK_POTRZEBA, 0, nowe, 0, 0, 0, 0);
    double t = k1_teraz();
    if (prosba || (nowe && t - prosba_od < DNS_NOWE_S))
        return;
    prosba = 1, prosba_od = t;
    l_nowych += nowe != 0;
    rozmowa_odpowiedz(&k);
}

static void zapytaj(struct nazwa *n)
{
    uint8_t b[NAZWA_MAKS + 32];
    size_t dl;
    ssize_t r;
    if (getrandom(&n->id, sizeof n->id, 0) != (ssize_t)sizeof n->id)
        n->id = (uint16_t)(n->id * 31u + 7u);
    dl = dns_zapytanie(b, sizeof b, n->id, n->cel.nazwa);
    if (dl == 0) {
        nazwa_koniec(n, SOCKS_BLAD);
        return;
    }
    r = write(dns_fd, b, dl);
    n->od = k1_teraz();
    n->proby++;
    if (r < 0 && errno != EAGAIN && errno != EINTR && errno != ECONNREFUSED) /* the socket's own address is gone */
        popros_o_dns(1);
}

static void prosba_polaczenia(uint32_t nr, int32_t pytanie, const uint8_t *b, size_t n)
{
    struct socks_cel cel;
    size_t z = 0;
    int w = socks_prosba(b, n, &z, &cel);
    if (w == 0) {
        powiedz(nr, pytanie, K1_LACZ_WIECEJ, 0, 0, 0);
        return;
    }
    l_prosb++;
    if (w < 0) {
        odmow(nr, pytanie, -w);
        return;
    }
    w = lacznik_cel(&cel, zgody, test);
    if (w == CEL_ODMOWA) { /* the download zone, a host not on its list (0.10.5); a zone without the network (0.14.0) */
        l_poza_lista++;
        powiedz(nr, pytanie, K1_LACZ_POZA_LISTA, 0, 0, 0);
    } else if (w == CEL_POBRANE) {
        powiedz(nr, pytanie, K1_LACZ_POBRANE, z, 0, 0);
    } else if (cel.adres != 0) {
        powiedz(nr, pytanie, K1_LACZ_ADRES, z, cel.adres, cel.port);
    } else {
        struct nazwa *m = &nazwy[nr - 1];
        l_nazw++;
        *m = (struct nazwa){ .pytanie = pytanie, .cel = cel, .zuzyte = z, .od = k1_teraz() };
        if (dns_fd >= 0)
            zapytaj(m);
        else
            popros_o_dns(0);
    }
}

void rozmowa_bajty(uint32_t nr, int32_t pytanie, int etap, const uint8_t *b, size_t n)
{
    size_t z = 0;
    int w;
    nazwy[nr - 1].pytanie = 0;
    if (etap == K1_LACZ_ETAP_PROSBA) {
        prosba_polaczenia(nr, pytanie, b, n);
        return;
    }
    w = socks_powitanie(b, n, &z);
    powiedz(nr, pytanie, w == 0 ? K1_LACZ_WIECEJ : w < 0 ? K1_LACZ_ZLE_POWITANIE : K1_LACZ_POWITANIE, w > 0 ? z : 0, 0, 0);
}

void rozmowa_dns(int fd)
{
    if (dns_fd >= 0)
        close(dns_fd);
    dns_fd = fd;
    prosba = 0;
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++) {
        struct nazwa *n = &nazwy[i];
        if (n->pytanie == 0)
            continue;
        if (fd < 0)
            nazwa_koniec(n, SOCKS_BRAK_SIECI);
        else /* those that waited, and those the old socket never answered */
            n->proby = 0, zapytaj(n);
    }
}

int rozmowa_dns_fd(void)
{
    return dns_fd;
}

static void odczytano(const uint8_t *b, size_t dl)
{
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++) {
        struct nazwa *n = &nazwy[i];
        uint32_t adres = 0;
        int w;
        if (n->pytanie == 0 || n->proby == 0)
            continue;
        w = dns_odpowiedz(b, dl, n->id, n->cel.nazwa, &adres);
        if (w < 0)
            continue;
        if (w == 0) {
            nazwa_koniec(n, SOCKS_BRAK_HOSTA);
        } else {
            powiedz((uint32_t)i + 1u, n->pytanie, K1_LACZ_NAZWA, n->zuzyte, adres, n->cel.port);
            n->pytanie = 0;
        }
        return;
    }
}

void rozmowa_dns_czytaj(void)
{
    static uint8_t b[1500];
    for (int i = 0; i < DNS_NA_RAZ && dns_fd >= 0; i++) {
        ssize_t n = read(dns_fd, b, sizeof b); /* an error (ICMP "port unreachable") is read too: left there, poll would
                                                * wake at once forever */
        if (n < 0)
            return;
        odczytano(b, (size_t)n);
    }
}

int rozmowa_czas(void)
{
    double t = k1_teraz(), najblizej = -1;
    for (int i = 0; i < K1_STREFA_POLACZENIA_MAKS; i++) {
        struct nazwa *n = &nazwy[i];
        double zostalo;
        if (n->pytanie == 0)
            continue;
        if (t - n->od >= DNS_CZEKAJ) {
            if (n->proby == 1) {
                zapytaj(n);
            } else { /* twice without a word (or no socket came): not found; the next name gets a new socket */
                if (n->proby > 1)
                    popros_o_dns(1);
                nazwa_koniec(n, SOCKS_BRAK_HOSTA);
            }
        }
        if (n->pytanie == 0)
            continue;
        zostalo = DNS_CZEKAJ - (t - n->od);
        if (najblizej < 0 || zostalo < najblizej)
            najblizej = zostalo > 0 ? zostalo : 0;
    }
    return najblizej < 0 ? -1 : (int)(najblizej * 1000) + 1;
}

void rozmowa_podsumowanie(void)
{
    if (l_prosb > 0)
        k1_log(TAG, "prośby %lu, nazwy %lu (nieznalezione %lu), poza listą hostów %lu, nowe gniazda DNS %lu", l_prosb, l_nazw,
               l_bez_nazwy, l_poza_lista, l_nowych);
}
