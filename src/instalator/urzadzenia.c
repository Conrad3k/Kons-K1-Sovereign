/* K1 instalator — its two devices as zapis.c writes them (0.33.6, ADR 0135). The target is written and read back past the page
 * cache (O_DIRECT): what is compared came from the disk, and an error says which MiB it was. Whole sectors: a piece that does
 * not begin or end on one goes through `most` with what the disk holds around it. Where O_DIRECT does not work at all, the
 * cache is used and the log says so. */
#include "urzadzenia.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "k1_io.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "siec.h"

#define TAG "K1-INSTALATOR"
#define BLOK_MAKS 4096u

const struct k1_okno *okno_zapisu; /* 0.14.8 step 2 (ADR 0076): beside another system — every write checked (obok.c) */
static uint8_t most[ZAPIS_KAWALEK + 2 * BLOK_MAKS] __attribute__((aligned(BLOK_MAKS)));
static uint32_t blok = 512; /* the disk's logical sector */
static int przez_bufor; /* O_DIRECT does not work here */
static struct zapis_stan co_padlo;

/* Every write of the target goes through here: with a write window (OBOK, USUN), only inside it — the second layer
 * under the kernel's (nadzorca gives a device-mapper device that errors outside the window). */
int pisz_cel(const void *b, size_t n, uint64_t off)
{
    if (okno_zapisu != NULL && !k1_okno_pozwala(okno_zapisu, off, n)) {
        k1_log(TAG, "odmowa: zapis poza oknem zapisu (%llu MiB, %zu B)", (unsigned long long)(off >> 20), n);
        errno = EPERM;
        return -1;
    }
    return k1_pisz_calosc(FD_CEL, b, n, off);
}

void awaria(enum zapis_nosnik nosnik, uint64_t gdzie, int blad)
{
    co_padlo = (struct zapis_stan){ .nosnik = nosnik, .gdzie = gdzie, .blad = blad };
}

void awaria_daj(int *nosnik, int *mib, int *blad)
{
    *nosnik = (int)co_padlo.nosnik;
    *mib = co_padlo.gdzie >> 20 > INT_MAX ? INT_MAX : (int)(co_padlo.gdzie >> 20);
    *blad = co_padlo.blad > 0 && co_padlo.blad <= K1_INST_ERRNO_MAKS ? co_padlo.blad : 0;
}

/* O_DIRECT on the target (1) or off (0): 0 or -1. */
static int bezposrednio(int tak)
{
    int f = fcntl(FD_CEL, F_GETFL);
    return f < 0 ? -1 : fcntl(FD_CEL, F_SETFL, tak ? f | O_DIRECT : f & ~O_DIRECT);
}

/* [od, od + n) of the target in whole blocks; `pisz`: written, else read. 0 or -1. */
static int blokami(int pisz, uint64_t od, uint8_t *b, size_t n)
{
    off_t r = lseek(FD_CEL, 0, SEEK_END);
    uint64_t a = od - od % blok, koniec = od + n, k = (koniec + blok - 1) / blok * blok, ostatni;
    if (r < 0 || koniec > (uint64_t)r) {
        errno = r < 0 ? errno : ENOSPC;
        return -1;
    }
    if (k > (uint64_t)r) /* the last sectors of a disk that does not end on a block */
        k = (uint64_t)r;
    if (a == od && k == koniec && (uintptr_t)b % BLOK_MAKS == 0)
        return pisz ? pisz_cel(b, n, od) : k1_czytaj_calosc(FD_CEL, b, n, od);
    if (!pisz) {
        if (k1_czytaj_calosc(FD_CEL, most, (size_t)(k - a), a) != 0)
            return -1;
        memcpy(b, most + (od - a), n);
        return 0;
    }
    ostatni = (k - 1) / blok * blok;
    if ((a != od && k1_czytaj_calosc(FD_CEL, most, k - a < blok ? (size_t)(k - a) : blok, a) != 0) ||
        (k != koniec && k1_czytaj_calosc(FD_CEL, most + (ostatni - a), (size_t)(k - ostatni), ostatni) != 0))
        return -1;
    memcpy(most + (od - a), b, n);
    return pisz_cel(most, (size_t)(k - a), a);
}

void urz_sektor(uint32_t sektor)
{
    blok = sektor;
}

static int cel_urz(int pisz, uint64_t od, uint8_t *b, size_t n)
{
    int r, e;
    if (!przez_bufor && bezposrednio(1) == 0) {
        r = blokami(pisz, od, b, n);
        if (r != 0 && errno == EINVAL && blok < BLOK_MAKS) { /* nobody told us the sectors are larger (siec) */
            blok = BLOK_MAKS;
            r = blokami(pisz, od, b, n);
        }
        e = errno;
        if (bezposrednio(0) == 0 && (r == 0 || e != EINVAL)) {
            errno = e;
            return r;
        }
    }
    if (!przez_bufor)
        k1_log(TAG, "dysk bez zapisu z pominięciem pamięci podręcznej — zapis przez nią");
    przez_bufor = 1;
    return pisz ? pisz_cel(b, n, od) : k1_czytaj_calosc(FD_CEL, b, n, od);
}

static int z_pendrive(void *ctx, uint64_t od, void *b, size_t n)
{
    (void)ctx;
    return k1_czytaj_calosc(FD_ZRODLO, b, n, od);
}

static int z_celu(void *ctx, uint64_t od, void *b, size_t n)
{
    (void)ctx;
    return cel_urz(0, od, b, n);
}

static int na_cel(void *ctx, uint64_t od, const void *b, size_t n)
{
    (void)ctx;
    return cel_urz(1, od, (uint8_t *)(uintptr_t)b, n); /* only read: blokami() copies from it or writes it out */
}

static int na_dysku(void *ctx)
{
    (void)ctx;
    return fdatasync(FD_CEL);
}

static void odczekaj(void *ctx, int proba)
{
    static const int ms[ZAPIS_PROBY - 1] = { 250, 1000, 3000 }; /* a USB port comes back after a second or two */
    int e = errno;
    (void)ctx;
    k1_log(TAG, "nośnik nie wykonał polecenia (%s) — próba %d z %d", strerror(e), proba, ZAPIS_PROBY);
    poll(NULL, 0, ms[proba - 2]);
}

const struct zapis_urz *urz_kopia(int fd_zrodla)
{
    static const struct zapis_urz z_usb = { NULL, z_pendrive, z_celu, na_cel, na_dysku, odczekaj },
                                  z_dysku = { NULL, z_celu, z_celu, na_cel, na_dysku, odczekaj };
    return fd_zrodla == FD_CEL ? &z_dysku : &z_usb;
}

/* The result of zapis.c as the windows know it; the place goes to the log and to INST_GOTOWE. */
static int wynik(enum zapis_wynik r, const struct zapis_stan *s, const char *co)
{
    if (r == ZAPIS_OK) {
        if (s->ponowione || s->poprawione)
            k1_log(TAG, "%s: nośnik zgłaszał błędy, zapis się powiódł (ponowień %u, zapisanych jeszcze raz: %u MiB) — dysk "
                        "albo pendrive może się psuć", co, s->ponowione, s->poprawione);
        return 0;
    }
    co_padlo = *s;
    k1_log(TAG, "%s nieudany: %s, %llu MiB: %s", co, s->nosnik == ZAPIS_ZRODLO ? "źródło" : "dysk",
           (unsigned long long)(s->gdzie >> 20), s->blad != 0 ? strerror(s->blad) : "inne dane niż zapisane");
    return r == ZAPIS_BLAD_ODCZYT    ? K1_INST_BLAD_ODCZYT
           : r == ZAPIS_BLAD_SPRAWDZ ? K1_INST_BLAD_SPRAWDZ
           : r == ZAPIS_BLAD_ZAPIS   ? K1_INST_BLAD_ZAPIS
                                     : K1_INST_BLAD_ARG;
}

struct procenty {
    int od, srodek, do_;
};

static void postep(void *ctx, uint64_t zrobione, uint64_t wszystko, int sprawdzanie)
{
    const struct procenty *p = ctx;
    uint64_t pol = wszystko / 2;
    if (!sprawdzanie)
        etap(p->od + (int)((uint64_t)(p->srodek - p->od) * zrobione / pol), K1_INST_ETAP_KOPIA);
    else
        etap(p->srodek + (int)((uint64_t)(p->do_ - p->srodek) * (zrobione - pol) / (wszystko - pol)), K1_INST_ETAP_SPRAWDZANIE);
}

int kopiuj(int fd_zrodla, const struct zapis_zakres *z, int n, int od, int srodek, int do_)
{
    struct procenty p = { od, srodek, do_ };
    struct zapis_stan s;
    enum zapis_wynik r = zapis_kopiuj(urz_kopia(fd_zrodla), z, n, postep, &p, &s);
    if (s.pominiete > 0)
        k1_log(TAG, "na dysku było już %u MiB tego systemu (przerwany zapis) — nie zapisano ich drugi raz", s.pominiete);
    return wynik(r, &s, "zapis systemu");
}

int zapisz_maly(const void *b, size_t n, uint64_t off, const char *co)
{
    struct zapis_stan s;
    enum zapis_wynik r = ZAPIS_OK;
    size_t ile, i;
    for (i = 0; r == ZAPIS_OK && i < n; i += ile) {
        ile = n - i < ZAPIS_KAWALEK ? n - i : ZAPIS_KAWALEK;
        r = zapis_maly(urz_kopia(FD_ZRODLO), off + i, b != NULL ? (const uint8_t *)b + i : NULL, ile, &s);
    }
    return n == 0 ? 0 : wynik(r, &s, co);
}

int proba_dysku(const uint64_t *gdzie, int n)
{
    struct zapis_stan s;
    int caly;
    enum zapis_wynik r = zapis_proba(urz_kopia(FD_ZRODLO), gdzie, n, &s, &caly);
    if (r == ZAPIS_OK)
        k1_log(TAG, "próba dysku przed kasowaniem: zapis i odczyt w %d miejscach zgodne", n);
    return wynik(r, &s, "próba dysku przed kasowaniem") == 0 ? 0 : caly ? K1_INST_BLAD_PROBA : K1_INST_BLAD_ZAPIS;
}
