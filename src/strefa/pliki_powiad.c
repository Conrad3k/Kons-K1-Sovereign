/* K1 strefa — the notifications of the zone's programs (0.32.0, ADR 0128): the agent says them on the files port (POWIAD, with
 * the text it already made one of K1; POWIAD_KONIEC: the program took it back), nadzorca hears STREFA_POWIAD with the text
 * in a sealed memfd, and what the user did comes back as POWIAD_ODP. A text against the rules (k1_powiad_czytaj) breaks the
 * port like any bad frame: the agent never sends one. What there is no room for is answered as closed at once.
 * Under mz.zamek: the processor threads (pliki.c) and the main thread. */
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_powiad.h"
#include "pliki.h"

#define CZEKA 8     /* for nadzorca: the main thread takes them at once */
#define ODPOWIEDZI 32

static struct {
    uint32_t nr;
    uint32_t dl; /* 0: taken back */
    uint8_t tekst[K1_POWIAD_MAKS];
} nowe[CZEKA];
static int n_nowych;
static struct {
    uint32_t nr, wynik;
} odp[ODPOWIEDZI]; /* owed to the guest */
static int n_odp;
static unsigned long wszystkie, pominiete;

static void odpowiedz(uint32_t nr, uint32_t wynik)
{
    if (n_odp == ODPOWIEDZI) /* the guest does not read: it hears nothing more of the oldest */
        memmove(&odp[0], &odp[1], (size_t)--n_odp * sizeof odp[0]);
    odp[n_odp].nr = nr, odp[n_odp].wynik = wynik;
    n_odp++;
}

/* POWIAD, POWIAD_KONIEC from the agent; -1: against the rules. */
int powiad_ramka(const struct k1_ps_ramka *r)
{
    struct k1_powiad p;
    if (r->typ == K1_PS_POWIAD && k1_powiad_czytaj(r->dane, r->dl, &p) != 0)
        return -1;
    if (n_nowych == CZEKA) {
        pominiete++;
        if (r->typ == K1_PS_POWIAD)
            odpowiedz(r->nr, K1_POWIAD_ZAMKNIETE);
        return 0;
    }
    nowe[n_nowych].nr = r->nr;
    nowe[n_nowych].dl = r->typ == K1_PS_POWIAD ? r->dl : 0;
    if (nowe[n_nowych].dl > 0)
        memcpy(nowe[n_nowych].tekst, r->dane, r->dl);
    n_nowych++;
    return 0;
}

/* Main thread: what waits for nadzorca. */
void powiad_obsluz(void)
{
    for (int i = 0; i < n_nowych; i++) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POWIAD, nowe[i].nr, (int32_t)nowe[i].dl, 0, 0, 0, 0);
        int fd = nowe[i].dl > 0 ? k1_memfd_z_danymi("k1-powiadomienie", nowe[i].tekst, nowe[i].dl) : -1;
        if ((nowe[i].dl > 0 && fd < 0) || k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, fd) != 0) {
            pominiete++;
            if (nowe[i].dl > 0)
                odpowiedz(nowe[i].nr, K1_POWIAD_ZAMKNIETE);
        } else if (nowe[i].dl > 0 && wszystkie++ == 0) {
            k1_log(TAG, "powiadomienia: pierwsze od programu strefy");
        }
        if (fd >= 0)
            close(fd);
    }
    n_nowych = 0;
}

/* STREFA_POWIAD_ODP from nadzorca. */
void powiad_odp(const struct k1_komunikat *k)
{
    if (pliki_polaczony())
        odpowiedz(k->obiekt, (uint32_t)k->a);
}

void powiad_do_goscia(void)
{
    int i = 0;
    while (i < n_odp && pliki_wolne() >= K1_PS_NAGLOWEK + 17) {
        struct k1_ps_ramka r = { .typ = K1_PS_POWIAD_ODP, .nr = odp[i].nr, .wynik = odp[i].wynik };
        if (pliki_dopisz(&r) != 0)
            break;
        i++;
    }
    n_odp -= i;
    memmove(&odp[0], &odp[i], (size_t)n_odp * sizeof odp[0]);
}

/* The agent went: what it had said is said, nobody hears the answers. */
void powiad_rozlacz(void)
{
    n_odp = 0;
}

void powiad_podsumowanie(void)
{
    if (wszystkie + pominiete > 0)
        k1_log(TAG, "powiadomienia: %lu, pominięte %lu", wszystkie, pominiete);
}
