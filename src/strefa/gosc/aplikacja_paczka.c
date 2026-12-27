/* K1 gosc — an application's package on the session's disk (0.14.0 step 3, ADR 0070 T7; aplikacja.h): the newest one
 * (aplikacja_zrodlo.c) downloaded only when it is not the version on the disk, read by rozpakuj.c (nothing written of a
 * bad package), unpacked next to the old one and swapped in one rename. Without the network or with a bad answer: the
 * version on the disk. 0.32.6 (ADR 0132): the package goes to the disk, not to the zone's memory — Spotify's is 180 MB,
 * unpacked nearly 400 — into a file without a name (nothing is left of it when the machine stops), and its SHA-256 is
 * checked when the maker says it. The disk grows for both versions (dysk_rosnie.c); one that cannot any more loses the
 * old version first, and only once the whole new package proved good. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"
#include "k1_sha256.h"
#include "rozpakuj.h"

#define ZAPAS_MIB 32u /* of the disk, beside the files of the new version */

static char sciezka[160];

/* A path of the application's folder: <home>/.k1/<obraz>/<co> */
static const char *w_folderze(const struct apl_paczka *z, const char *co, char *p, size_t n)
{
    snprintf(p, n, SESJA_DOM "/.k1/%s/%s", z->obraz, co);
    return p;
}

const char *apl_katalog(const struct apl_paczka *z)
{
    return w_folderze(z, "obecna", sciezka, sizeof sciezka);
}

/* Everything under folder `fd` (a folder of our own unpacking: only files and folders) removed, then `fd` closed. */
static void usun_wnetrze(int fd)
{
    DIR *d = fdopendir(fd);
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        int s;
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (unlinkat(dirfd(d), e->d_name, 0) == 0)
            continue;
        s = openat(dirfd(d), e->d_name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (s >= 0) {
            usun_wnetrze(s);
            unlinkat(dirfd(d), e->d_name, AT_REMOVEDIR);
        }
    }
    if (d != NULL)
        closedir(d);
    else
        close(fd);
}

static void usun(const char *sciezka_)
{
    int fd = open(sciezka_, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd >= 0) {
        usun_wnetrze(fd);
        rmdir(sciezka_);
    }
}

/* The new version's folder while the package is read into it. */
struct zapis {
    const struct apl_paczka *z;
    int kat, plik; /* the folder; the file whose pieces come (-1: none) */
};

/* The package is good and its files need `bajty`: a disk too small for both versions gives up the old one. */
static int zrob_miejsce(void *u, uint64_t bajty)
{
    const struct zapis *s = u;
    uint64_t caly, wolne, trzeba = (bajty >> 20) + ZAPAS_MIB;
    char p[200];
    if (dysk_wolne(SESJA_DOM, &caly, &wolne) == 0 && wolne < trzeba)
        dysk_powieksz(SESJA_DOM, (unsigned)trzeba);
    if (dysk_wolne(SESJA_DOM, &caly, &wolne) != 0 || wolne >= trzeba || access(apl_katalog(s->z), F_OK) != 0)
        return 0;
    loguj("aplikacja: za mało miejsca na dwie wersje (wolne %llu MiB) — stara usunięta przed zapisem nowej",
          (unsigned long long)wolne);
    unlink(w_folderze(s->z, "wersja", p, sizeof p));
    usun(apl_katalog(s->z));
    return 0;
}

/* A folder, or the next piece of a file (the first creates it, the last closes it). */
static int zapisz_wpis(void *u, const struct rozp_wpis *w)
{
    struct zapis *s = u;
    mode_t prawa = w->wykonywalny ? 0755 : 0644;
    int ok = 1;
    if (w->katalog)
        return w->nazwa[0] == '\0' || mkdirat(s->kat, w->nazwa, 0755) == 0 ? 0 : -1;
    if (w->poz == 0)
        s->plik = openat(s->kat, w->nazwa, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, prawa);
    if (s->plik < 0)
        return -1;
    for (size_t m = 0; ok && m < w->dl;) {
        ssize_t r = write(s->plik, w->dane + m, w->dl - m);
        ok = r > 0;
        m += ok ? (size_t)r : 0;
    }
    if (ok && w->poz + w->dl == w->rozmiar) {
        ok = fchmod(s->plik, prawa) == 0 && fsync(s->plik) == 0;
        close(s->plik);
        s->plik = -1;
    }
    return ok ? 0 : -1;
}

static ssize_t z_pliku(void *u, uint64_t poz, uint8_t *b, size_t n)
{
    return pread(*(const int *)u, b, n, (off_t)poz);
}

/* 1: the package has the size and the SHA-256 of the maker's list (0 bytes there: the maker says none) */
static int suma_dobra(int fd, uint64_t jest, const struct spis_paczka *s)
{
    static uint8_t b[1 << 16];
    struct k1_sha256 c;
    uint8_t w[32];
    uint64_t poz = 0;
    if (s->rozmiar == 0)
        return 1;
    if (jest != s->rozmiar)
        return 0;
    k1_sha256_init(&c);
    while (poz < jest) {
        ssize_t n = pread(fd, b, sizeof b, (off_t)poz);
        if (n <= 0)
            return 0;
        k1_sha256_dodaj(&c, b, (size_t)n);
        poz += (uint64_t)n;
    }
    k1_sha256_koniec(&c, w);
    return memcmp(w, s->suma, sizeof w) == 0;
}

/* The package in `fd` unpacked into <home>/.k1/<obraz>/nowa (made afresh): 0, or the reader's error. */
static int rozpakuj_paczke(const struct apl_pobieranie *p, const struct apl_nowa *n, int fd, const char *nowa)
{
    struct zapis z = { p->z, -1, -1 };
    struct rozp_odbior o = { zrob_miejsce, zapisz_wpis, &z };
    struct rozp_paczka paczka = { { z_pliku, &fd, 0 }, p->z->zrodlo == APL_SPIS_APT ? ROZP_DEB : ROZP_TAR_GZ,
                                  p->z->katalog, (uint64_t)p->z->rozpakowane_mib << 20 };
    struct stat s;
    int r;
    if (fstat(fd, &s) != 0 || s.st_size <= 0)
        return ROZP_ODCZYT;
    paczka.z.n = (uint64_t)s.st_size;
    if (!suma_dobra(fd, paczka.z.n, &n->spis))
        return ROZP_SUMA;
    if (mkdir(nowa, 0755) != 0 || (z.kat = open(nowa, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) < 0)
        return ROZP_ODMOWA;
    r = rozpakuj(&paczka, &o);
    if (z.plik >= 0)
        close(z.plik);
    if (r == ROZP_OK && (fstatat(z.kat, p->program, &s, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISREG(s.st_mode) ||
                         (s.st_mode & 0111) == 0))
        r = ROZP_BEZ_PROGRAMU;
    close(z.kat);
    return r;
}

/* The version on the disk (the file "wersja" next to "obecna"). */
static void wersja_z_dysku(const struct apl_paczka *z, char *w)
{
    char p[200], b[APL_WERSJA_MAKS + 2];
    int fd = open(w_folderze(z, "wersja", p, sizeof p), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
    struct stat s;
    w[0] = '\0';
    if (fd >= 0)
        close(fd);
    if (n <= 0 || stat(apl_katalog(z), &s) != 0)
        return;
    b[n] = '\0';
    b[strcspn(b, "\n")] = '\0';
    if (spis_wersja_dobra(b, APL_WERSJA_MAKS))
        memcpy(w, b, strlen(b) + 1);
}

/* nowa → obecna (the old one removed), then the version file (written aside, renamed): 0, -1 */
static int zamien(const struct apl_paczka *z, const char *nowa, const char *wersja)
{
    char stara[200], plik[200], tmp[200];
    int fd, ok;
    w_folderze(z, "stara", stara, sizeof stara);
    w_folderze(z, "wersja", plik, sizeof plik);
    w_folderze(z, "wersja.nowa", tmp, sizeof tmp);
    usun(stara);
    unlink(plik); /* first: a folder without its version is never taken for the newest */
    if (rename(apl_katalog(z), stara) != 0 && errno != ENOENT)
        return -1;
    if (rename(nowa, apl_katalog(z)) != 0)
        return -1;
    usun(stara);
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0644);
    ok = fd >= 0 && write(fd, wersja, strlen(wersja)) == (ssize_t)strlen(wersja) && fsync(fd) == 0;
    if (fd >= 0)
        close(fd);
    return ok && rename(tmp, plik) == 0 ? 0 : -1;
}

/* The package of version `n` downloaded, unpacked and in the place of the old one: 0, -1, APL_ZAMKNIJ. */
static int zmien_wersje(const struct apl_pobieranie *p, const struct apl_nowa *n)
{
    char nowa[200], kat[200];
    int fd, r;
    usun(w_folderze(p->z, "nowa", nowa, sizeof nowa)); /* left by a machine that stopped in the middle */
    fd = open(w_folderze(p->z, "", kat, sizeof kat), O_TMPFILE | O_RDWR | O_CLOEXEC, 0600);
    if (fd < 0) {
        loguj("aplikacja: plik na paczkę: %s", strerror(errno));
        return -1;
    }
    r = apl_pobierz(p, n, fd);
    if (r == 0 && (r = rozpakuj_paczke(p, n, fd, nowa)) != ROZP_OK) {
        loguj("aplikacja: paczka wersji %s odrzucona (błąd %d)", n->wersja, r);
        r = -1;
    }
    close(fd);
    if (r == 0)
        r = zamien(p->z, nowa, n->wersja);
    if (r != 0)
        usun(nowa);
    return r;
}

int apl_odswiez(struct apl_pobieranie *p)
{
    struct apl_nowa n;
    char kat[200];
    int r;
    mkdir(SESJA_DOM "/.k1", 0755);
    mkdir(w_folderze(p->z, "", kat, sizeof kat), 0755);
    wersja_z_dysku(p->z, p->wersja);
    if (!apl_najnowsza(p, &n)) {
        if (p->wersja[0])
            loguj("aplikacja: bez odpowiedzi producenta — wersja z dysku %s", p->wersja);
        return p->wersja[0] ? APL_JEST : APL_BRAK;
    }
    if (strcmp(n.wersja, p->wersja) == 0) {
        loguj("aplikacja: wersja %s na dysku jest najnowsza — bez pobierania", p->wersja);
        return APL_JEST;
    }
    loguj("aplikacja: pobieram wersję %s (na dysku: %s)", n.wersja, p->wersja[0] ? p->wersja : "brak");
    r = zmien_wersje(p, &n);
    if (r == APL_ZAMKNIJ)
        return APL_ZAMKNIJ;
    if (r == 0) {
        memcpy(p->wersja, n.wersja, sizeof n.wersja);
        loguj("aplikacja: wersja %s gotowa", p->wersja);
        return APL_JEST;
    }
    wersja_z_dysku(p->z, p->wersja);
    if (p->wersja[0])
        loguj("aplikacja: zostaje wersja z dysku %s", p->wersja);
    return p->wersja[0] ? APL_JEST : APL_BRAK;
}
