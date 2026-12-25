/* K1 pisarz — writes onto one USB stick what the user asked Pliki for (0.30.0, ADR 0116 pkt 7): a new folder, a file copied from
 * the vault, another name, deleting. FAT16, FAT32 and exFAT (k1_zapis.h); NTFS is only read, by czytnik.
 *
 * Started by nadzorca after a gesture in Pliki (PENDRIVE_PISZ), one at a time, and it ends when Pliki close its channel: between
 * two gestures no program in K1 can write on a stick. fd 3 = the channel to Pliki, fd 4 = the whole stick, opened for reading
 * and writing by nadzorca. Every request gets its answer (PISZ_WYNIK) after the data is on the stick (fdatasync); a file comes in pieces
 * of 1 MiB, in the sealed memfd skarbiec made.
 * Trust boundary: everything on the stick is hostile (the readers and k1_zapis check it), what Pliki send is checked field by
 * field; a folder is found again by the way to it at every request. A stick pulled out: nadzorca stops this process.
 * Sandbox: UID 113, no paths (Landlock), seccomp: base + pread64, pwrite64, fdatasync (the stick); no window, no skarbiec, no
 * other device. Names and content never reach the log — only counts. Documentation: docs/komponenty/pisarz.md. */
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "k1_bajty.h"
#include "k1_io.h"
#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"
#include "k1_zapis.h"

#define TAG "K1-PISARZ"
#define FD_PLIKI 3
#define FD_NOSNIK 4

static struct k1_zapis z;
static int stan; /* of the stick: 0, or K1_PEN_BLAD_* */
static uint8_t kawalek[K1_DOK_KAWALEK];
static struct {
    unsigned foldery, pliki, nazwy, usuniete, bledy;
} razem;

/* ---- the stick ---- */

static int czytaj_nosnik(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    (void)ctx;
    return k1_czytaj_calosc(FD_NOSNIK, buf, n, od);
}

static int pisz_nosnik(void *ctx, uint64_t od, const void *buf, uint32_t n)
{
    (void)ctx;
    return k1_pisz_calosc(FD_NOSNIK, buf, n, od);
}

static int synchronizuj_nosnik(void *ctx)
{
    (void)ctx;
    return fdatasync(FD_NOSNIK);
}

static int nosnik_otworz(void)
{
    struct k1_pisak p = { { czytaj_nosnik, NULL, 0 }, pisz_nosnik, synchronizuj_nosnik };
    off_t rozm = lseek(FD_NOSNIK, 0, SEEK_END);
    if (rozm <= 0)
        return K1_PEN_BLAD_ODCZYT;
    p.n.rozmiar = (uint64_t)rozm;
    return k1_zapis_otworz(&z, &p);
}

/* ---- Pliki ---- */

static void wyslij(struct k1_komunikat k)
{
    if (k1_kanal_wyslij(FD_PLIKI, &k, sizeof k, -1) != 0)
        k1_log(TAG, "wysłanie nieudane: %s", strerror(errno));
}

/* The answer: `wpis` = 1 when an entry was made, at z.polozenie. */
static void wynik(int typ, int r, int wpis)
{
    uint64_t p = r == 0 && wpis ? z.polozenie : 0;
    razem.bledy += r != 0;
    wyslij(k1_komunikat_nowy(K1_KOM_PISZ_WYNIK, 0, typ, r, k1_kom_niskie(p), k1_kom_wysokie(p), r == 0 && wpis));
}

/* What comes with a request: the way, the time, the name. */
struct prosba {
    uint64_t droga[K1_PEN_GLEBOKOSC + 1];
    int64_t czas;
    char nazwa[K1_DOK_NAZWA];
};

static int prosba_z_memfd(const struct k1_komunikat *k, int fd, struct prosba *p)
{
    static uint8_t b[(K1_PEN_GLEBOKOSC + 2) * 8 + K1_DOK_NAZWA];
    size_t droga = (size_t)k->a * 8, nl = k->typ == K1_KOM_PISZ_USUN ? 0 : (size_t)k->b;
    memset(p, 0, sizeof *p);
    if (k1_memfd_czytaj(fd, b, droga + (nl > 0 ? 8 + nl : 0)) != 0)
        return K1_PEN_BLAD_PAMIEC;
    for (int i = 0; i < k->a; i++)
        p->droga[i] = k1_c64(b + 8 * i);
    if (nl > 0) {
        p->czas = (int64_t)k1_c64(b + droga);
        memcpy(p->nazwa, b + droga + 8, nl);
    }
    return p->czas >= 0 ? 0 : K1_PEN_BLAD_BRAK;
}

/* The next piece of the file; it must be the one that is due, whole. */
static int dopisz(const struct k1_komunikat *k, int fd)
{
    uint64_t zostalo = z.plik.rozmiar - z.plik.zapisane;
    int r;
    if (k->a == 0) {
        k1_zapis_porzuc(&z);
        return 0;
    }
    if (!z.plik.jest)
        return K1_PEN_BLAD_BRAK;
    r = (uint64_t)k->b * K1_DOK_KAWALEK != z.plik.zapisane || (uint64_t)k->a != (zostalo < K1_DOK_KAWALEK ? zostalo : K1_DOK_KAWALEK)
            ? K1_PEN_BLAD_BRAK
        : k1_memfd_czytaj(fd, kawalek, (size_t)k->a) != 0 ? K1_PEN_BLAD_PAMIEC : 0;
    if (r != 0) {
        k1_zapis_porzuc(&z);
        return r;
    }
    return k1_zapis_dopisz(&z, kawalek, (uint32_t)k->a);
}

static void obsluz(const struct k1_komunikat *k, int fd)
{
    static struct prosba p;
    uint64_t rozmiar = k1_kom_u64(k->c, k->d);
    int r = stan, wpis = 0;
    if (r == 0 && k->typ != K1_KOM_PISZ_KAWALEK)
        r = prosba_z_memfd(k, fd, &p);
    if (r != 0) {
        wynik(k->typ, r, 0);
        return;
    }
    switch (k->typ) {
    case K1_KOM_PISZ_FOLDER:
        razem.foldery += (r = k1_zapis_folder(&z, p.droga, k->a, p.nazwa, p.czas)) == 0;
        wpis = 1;
        break;
    case K1_KOM_PISZ_PLIK:
        r = k1_zapis_plik(&z, p.droga, k->a, p.nazwa, rozmiar, p.czas);
        wpis = r == 0 && !z.plik.jest; /* an empty one: made at once */
        razem.pliki += (unsigned)wpis;
        break;
    case K1_KOM_PISZ_KAWALEK:
        r = dopisz(k, fd);
        wpis = r == 0 && k->a > 0 && !z.plik.jest;
        razem.pliki += (unsigned)wpis;
        break;
    case K1_KOM_PISZ_NAZWA:
        razem.nazwy += (r = k1_zapis_nazwij(&z, p.droga, k->a, p.nazwa)) == 0;
        wpis = 1;
        break;
    default: /* PISZ_USUN */
        razem.usuniete += (r = k1_zapis_usun(&z, p.droga, k->a)) == 0;
        break;
    }
    wynik(k->typ, r, wpis);
}

int main(void)
{
    k1_klatka_w_usludze(TAG);
    stan = nosnik_otworz();
    k1_log(TAG, "pendrive: %s", stan == 0 ? k1_pen_system(z.rodzaj) : stan == K1_PEN_BLAD_TYLKO ? "tylko do odczytu" : "nie do zapisu");
    wyslij(k1_komunikat_nowy(K1_KOM_PISZ_STAN, 0, stan == 0 ? z.rodzaj : 0, stan, 0, 0, 0));
    for (;;) {
        struct pollfd pf = { FD_PLIKI, POLLIN, 0 };
        struct k1_komunikat k;
        enum k1_odbior_wynik w;
        int fd = -1;
        if (poll(&pf, 1, -1) < 0) {
            if (errno != EINTR)
                k1_koniec(TAG, "poll: %s", strerror(errno));
            continue;
        }
        w = k1_odbierz_komunikat(FD_PLIKI, K1_UID_PLIKI, K1_KIER_DO_PISARZA, &k, &fd);
        if (w == K1_ODB_KONIEC)
            break;
        if (w == K1_ODB_JEST)
            obsluz(&k, fd);
        if (fd >= 0)
            close(fd);
    }
    stan = stan == 0 ? k1_zapis_zamknij(&z) : 0;
    k1_log(TAG, "koniec: foldery %u, pliki %u, nazwy %u, usunięte %u, nieudane %u%s", razem.foldery, razem.pliki, razem.nazwy,
           razem.usuniete, razem.bledy, stan != 0 ? "; zamknięcie nieudane" : "");
    return 0;
}
