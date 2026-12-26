/* K1 strefa — the link to the zone's connector (lacznik_lacze.h; 0.31.0, ADR 0124). The VMM asks nadzorca for the process
 * (STREFA_POLACZ c=K1_STREFA_LACZNIK) at the start of a zone with the network, or at its first connection; gives it a window (a
 * memfd that cannot change its size) and the socket to the DNS server, which nadzorca opened — kept here without being read, for
 * the next connector if this one ends. A question is a copy of a connection's first bytes, never looked at in this process; the
 * answers are checked field by field (k1_kom_lacznik.c, its UID) and against the question (polaczenia.c). */
#include "lacznik_lacze.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_lacznik.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "polaczenia.h"
#include "strefa.h"

#define ZNOW_S 0.1    /* the connector before still ends: asked again after this */
#define ZNOW_RAZY 30

static struct {
    int kanal, dns_fd;  /* -1: none */
    uint8_t *okno;
    int prosba, proby;  /* nadzorca is asked for the process; how many times */
    double znow;        /* when to ask it again, 0: its answer is on the way */
    int dns_prosba;     /* …for the DNS socket */
    int32_t pytanie;    /* the last question's number */
} lc = { .kanal = -1, .dns_fd = -1 };

static void popros(int co)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POLACZ, 0, 0, 0, co, 0, 0);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_log(TAG, "kanał do nadzorcy: %s", strerror(errno));
}

static int wyslij(const struct k1_komunikat *k, int fd)
{
    return k1_kanal_wyslij(lc.kanal, k, sizeof *k, fd);
}

static void zamknij_kanal(void)
{
    if (lc.okno != NULL)
        munmap(lc.okno, K1_LACZNIK_OKNO);
    if (lc.kanal >= 0)
        close(lc.kanal);
    lc.okno = NULL, lc.kanal = -1;
}

void lacznik_potrzebny(void)
{
    if (lc.kanal >= 0 || lc.prosba)
        return;
    lc.prosba = 1, lc.proby = 1, lc.znow = 0;
    popros(K1_STREFA_LACZNIK);
}

/* A new connector: its channel, the window, the DNS socket we have. */
static int przyjmij(int fd)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_LACZNIK_OKNO, 0, 0, 0, 0, 0, 0);
    int okno = k1_memfd_nowy("strefa-lacznik"), r = -1;
    void *m = MAP_FAILED;
    lc.kanal = fcntl(fd, F_DUPFD_CLOEXEC, 0); /* (dup is not in the sandbox) */
    if (okno >= 0 && ftruncate(okno, (off_t)K1_LACZNIK_OKNO) == 0 &&
        fcntl(okno, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) == 0)
        m = mmap(NULL, K1_LACZNIK_OKNO, PROT_READ | PROT_WRITE, MAP_SHARED, okno, 0);
    if (m != MAP_FAILED && lc.kanal >= 0) {
        lc.okno = m;
        r = wyslij(&k, okno);
    }
    if (okno >= 0)
        close(okno);
    if (r != 0) {
        zamknij_kanal();
        return -1;
    }
    if (lc.dns_fd >= 0) {
        k = k1_komunikat_nowy(K1_KOM_LACZNIK_DNS, 0, 0, 0, 0, 0, 0);
        (void)wyslij(&k, lc.dns_fd);
    }
    return 0;
}

static void od_nadzorcy_dns(int fd)
{
    struct k1_komunikat k = k1_komunikat_nowy(fd >= 0 ? K1_KOM_LACZNIK_DNS : K1_KOM_LACZNIK_BEZ_DNS, 0, 0, 0, 0, 0, 0);
    lc.dns_prosba = 0;
    if (lc.dns_fd >= 0)
        close(lc.dns_fd);
    lc.dns_fd = fd >= 0 ? fcntl(fd, F_DUPFD_CLOEXEC, 0) : -1;
    if (lc.kanal >= 0 && wyslij(&k, fd) != 0)
        lacznik_zly("nie przyjmuje gniazda DNS");
}

void lacznik_od_nadzorcy(const struct k1_komunikat *k, int fd)
{
    int jest = k->typ == K1_KOM_STREFA_GNIAZDO;
    if ((jest ? k->a : k->b) == K1_STREFA_DNS) {
        od_nadzorcy_dns(jest ? fd : -1);
        return;
    }
    if (!lc.prosba)
        return;
    if (!jest && k->a == K1_STREFA_ODM_LIMIT && lc.proby < ZNOW_RAZY) {
        lc.znow = k1_teraz() + ZNOW_S;
        return;
    }
    lc.prosba = 0;
    if (jest && przyjmij(fd) == 0) {
        pol_lacznik_jest();
    } else {
        k1_log(TAG, "łącznik sieci: nie ruszył (powód %d)", jest ? 0 : k->a);
        pol_lacznik_brak(1);
    }
}

int lacznik_czas_ms(void)
{
    double t = lc.prosba && lc.znow > 0 ? lc.znow - k1_teraz() : -1;
    return !lc.prosba || lc.znow <= 0 ? -1 : t > 0 ? (int)(t * 1000) + 1 : 0;
}

void lacznik_czas(void)
{
    if (lacznik_czas_ms() != 0)
        return;
    lc.znow = 0, lc.proby++;
    popros(K1_STREFA_LACZNIK);
}

int32_t lacznik_zapytaj(uint32_t nr, int etap, const uint8_t *b, size_t n)
{
    struct k1_komunikat k;
    if (lc.kanal < 0) {
        lacznik_potrzebny();
        return 0;
    }
    if (n > K1_LACZNIK_BAJTY)
        n = K1_LACZNIK_BAJTY;
    memcpy(lc.okno + (size_t)(nr - 1) * K1_LACZNIK_BAJTY, b, n);
    lc.pytanie = lc.pytanie == INT32_MAX ? 1 : lc.pytanie + 1;
    k = k1_komunikat_nowy(K1_KOM_LACZNIK_BAJTY, nr, lc.pytanie, (int32_t)n, etap, 0, 0);
    return wyslij(&k, -1) == 0 ? lc.pytanie : -1;
}

int lacznik_fd(void)
{
    return lc.kanal;
}

void lacznik_zly(const char *powod)
{
    k1_log(TAG, "łącznik sieci: %s — nowy przy następnym połączeniu", powod);
    zamknij_kanal();
    pol_lacznik_brak(0);
}

/* The connector needs the DNS socket: the one we have (it does not know of it: a race with a new one), or from nadzorca. */
static void potrzeba_dns(int nowe)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_LACZNIK_DNS, 0, 0, 0, 0, 0, 0);
    if (!nowe && lc.dns_fd >= 0) {
        (void)wyslij(&k, lc.dns_fd);
    } else if (!lc.dns_prosba) {
        lc.dns_prosba = 1;
        popros(K1_STREFA_DNS);
    }
}

void lacznik_odbierz(void)
{
    for (int i = 0; i < 64 && lc.kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(lc.kanal, (uid_t)(K1_UID_LACZNIK_STREF + mz.opis->nr),
                                                      K1_KIER_OD_LACZNIKA, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC)
            lacznik_zly("zakończył się");
        else if (w != K1_ODB_JEST)
            lacznik_zly("zła odpowiedź");
        else if (k.typ == K1_KOM_LACZNIK_POTRZEBA)
            potrzeba_dns(k.a);
        else
            pol_lacznik_odp(&k);
    }
}
