/* K1 — host test of the reader of an application's package (src/strefa/gosc/rozpakuj.c, gzip.c, rozpakuj_deb.c; 0.14.0
 * step 3, ADR 0070 T7; 0.32.6, ADR 0132): packages built here, header by header — good ones (GNU and POSIX ustar, the
 * prefix field, long names of GNU and pax, a Debian package, files longer than a piece) and NEGATIVE ones (every rule: ".."
 * and absolute names, another folder, links and devices, the checksum, cut short, no end, bytes after the end, repeats, a
 * file without its folder, limits; the gzip part: a bad CRC, bytes after the member, two members, too big; the ar part:
 * every field of its headers). A bad package calls the receiver not even once. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gzip_proby.h"
#include "k1_test_host.h"
#include "rozpakuj.h"

static uint8_t tar[1 << 20];
static size_t tn;

static void naglowek(const char *nazwa, char typ, size_t rozmiar, int gnu, const char *prefiks)
{
    uint8_t *h = tar + tn;
    unsigned long s = 0;
    memset(h, 0, 512);
    memcpy(h, nazwa, strlen(nazwa) < 100 ? strlen(nazwa) : 100);
    snprintf((char *)h + 100, 8, "%07o", typ == '5' ? 0755 : 0644);
    snprintf((char *)h + 108, 8, "%07o", 0);
    snprintf((char *)h + 116, 8, "%07o", 0);
    snprintf((char *)h + 124, 12, "%011zo", rozmiar);
    snprintf((char *)h + 136, 12, "%011o", 0);
    h[156] = (uint8_t)typ;
    memcpy(h + 257, gnu ? "ustar  \0" : "ustar\0" "00", 8);
    if (prefiks != NULL)
        memcpy(h + 345, prefiks, strlen(prefiks));
    memset(h + 148, ' ', 8);
    for (int i = 0; i < 512; i++)
        s += h[i];
    snprintf((char *)h + 148, 8, "%06lo", s);
    tn += 512;
}
static void dane(const void *d, size_t n)
{
    memcpy(tar + tn, d, n);
    memset(tar + tn + n, 0, (512 - n % 512) % 512);
    tn += (n + 511) / 512 * 512;
}
static void plik(const char *nazwa, const char *tresc, int gnu)
{
    naglowek(nazwa, '0', strlen(tresc), gnu, NULL);
    dane(tresc, strlen(tresc));
}
static void koniec(void)
{
    memset(tar + tn, 0, 1024);
    tn += 1024;
}
static void dobra_paczka(int gnu)
{
    tn = 0;
    naglowek("Discord/", '5', 0, gnu, NULL);
    plik("Discord/discord", "\x7f" "ELF program", gnu);
    tar[100 + 512 * 1 + 4] = '7'; /* 0644 → 0744: executable — the checksum again below */
    {
        uint8_t *h = tar + 512;
        unsigned long s = 0;
        memset(h + 148, ' ', 8);
        for (int i = 0; i < 512; i++)
            s += h[i];
        snprintf((char *)h + 148, 8, "%06lo", s);
    }
    plik("Discord/launcher.conf", "channel = \"stable\"\n", gnu);
    naglowek("Discord/zasoby/", '5', 0, gnu, NULL);
    plik("Discord/zasoby/a.png", "PNG", gnu);
    koniec();
}

struct zebrane {
    int ile, wykonywalne, katalogi, przerwij, odmow, pytane;
    char nazwy[16][300];
    size_t bajty;
    uint64_t miejsce, poz; /* what the receiver was told; the place in the file that comes */
    uint8_t tresc[300000]; /* the bytes of the last file */
};
static int zbierz(void *u, const struct rozp_wpis *w)
{
    struct zebrane *z = u;
    EXPECT(z->pytane == 1 && w->poz == (w->poz ? z->poz : 0) && w->poz + w->dl <= w->rozmiar);
    if (w->poz == 0) {
        if (z->ile < 16)
            snprintf(z->nazwy[z->ile], 300, "%s", w->nazwa);
        z->ile++;
        z->wykonywalne += w->wykonywalny;
        z->katalogi += w->katalog;
    }
    if (w->poz + w->dl <= sizeof z->tresc && w->dl > 0)
        memcpy(z->tresc + w->poz, w->dane, w->dl);
    z->poz = w->poz + w->dl;
    z->bajty += w->dl;
    return z->przerwij && z->ile == z->przerwij;
}
static int miejsce(void *u, uint64_t bajty)
{
    struct zebrane *z = u;
    z->pytane++;
    z->miejsce = bajty;
    return z->odmow;
}

static uint8_t paczka[GZIP_PROBY_DODATEK(sizeof tar) + sizeof tar + 4096];
static size_t pn;
static int czytaj_paczke(struct zebrane *z, enum rozp_rodzaj rodzaj, const char *katalog, uint64_t maks)
{
    struct pamiec_proby m = { paczka, pn, 1000 };
    struct rozp_paczka p = { { z_pamieci, &m, pn }, rodzaj, katalog, maks };
    struct rozp_odbior o = { miejsce, zbierz, z };
    return rozpakuj(&p, z != NULL ? &o : NULL);
}
/* the first n bytes of `tar`, packed */
static int czytaj_n(struct zebrane *z, size_t n, const char *katalog)
{
    pn = gzip_proby(tar, n, paczka);
    return czytaj_paczke(z, ROZP_TAR_GZ, katalog, 4 << 20);
}
static int czytaj(struct zebrane *z)
{
    memset(z, 0, sizeof *z);
    return czytaj_n(z, tn, "Discord");
}

static void dobre(void)
{
    static struct zebrane z;
    for (int gnu = 0; gnu < 2; gnu++) {
        dobra_paczka(gnu);
        EXPECT(czytaj(&z) == ROZP_OK);
        EXPECT(z.ile == 5 && z.katalogi == 2 && z.wykonywalne == 1 && z.bajty == 12 + 19 + 3);
        EXPECT(strcmp(z.nazwy[0], "") == 0 && strcmp(z.nazwy[1], "discord") == 0 && strcmp(z.nazwy[4], "zasoby/a.png") == 0);
    }
    /* POSIX: the name split into prefix and name */
    tn = 0;
    naglowek("Discord/", '5', 0, 0, NULL);
    naglowek("plik", '0', 2, 0, "Discord");
    dane("ab", 2);
    koniec();
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 2 && strcmp(z.nazwy[1], "plik") == 0);
    /* GNU's long name ('L') and pax "path" + "size" */
    tn = 0;
    naglowek("Discord/", '5', 0, 1, NULL);
    naglowek("././@LongLink", 'L', 20, 1, NULL);
    dane("Discord/dluga-nazwa", 20);
    plik("Discord/dlu", "x", 1);
    {
        const char *p = "20 path=Discord/pax\n10 size=3\n17 mtime=12345.5\n";
        naglowek("PaxHeader", 'x', strlen(p), 0, NULL);
        dane(p, strlen(p));
        naglowek("Discord/nie-ta", '0', 0, 0, NULL); /* the size of the header: 0, the pax size: 3 */
        dane("xyz", 3);
    }
    koniec();
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 3 && strcmp(z.nazwy[1], "dluga-nazwa") == 0 &&
           strcmp(z.nazwy[2], "pax") == 0 && z.bajty == 4);
    /* the callback may stop: ROZP_ODMOWA */
    dobra_paczka(1);
    memset(&z, 0, sizeof z);
    z.przerwij = 2;
    EXPECT(czytaj_n(&z, tn, "Discord") == ROZP_ODMOWA && z.ile == 2);
    memset(&z, 0, sizeof z);
    z.odmow = 1; /* no room for its files: nothing of it */
    EXPECT(czytaj_n(&z, tn, "Discord") == ROZP_ODMOWA && z.ile == 0 && z.pytane == 1 && z.miejsce == 3 * 4096);
    EXPECT(czytaj_n(NULL, tn, "Discord") == ROZP_OK); /* only the rules */
    /* a file of many pieces, and an empty one */
    tn = 0;
    naglowek("Discord/", '5', 0, 0, NULL);
    naglowek("Discord/duzy", '0', 200001, 0, NULL);
    for (size_t i = 0; i < 200001; i++)
        tar[tn + i] = (uint8_t)(i * 7 >> 3);
    memset(tar + tn + 200001, 0, 511);
    tn += (200001 + 511) / 512 * 512;
    koniec();
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 2 && z.bajty == 200001 && memcmp(z.tresc, tar + 1024, 200001) == 0);
    tn -= 1024;
    naglowek("Discord/pusty", '0', 0, 0, NULL);
    koniec();
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 3 && strcmp(z.nazwy[2], "pusty") == 0 && z.poz == 0);
}

/* One bad entry at the end of a good package: the result `kod`, and nothing called back. */
static void zla(const char *nazwa, char typ, int kod, int linia)
{
    static struct zebrane z;
    int r;
    dobra_paczka(1);
    tn -= 1024;
    naglowek(nazwa, typ, typ == '0' ? 1 : 0, 1, NULL);
    if (typ == '0')
        dane("x", 1);
    koniec();
    r = czytaj(&z);
    if (r != kod || z.ile != 0)
        fprintf(stderr, "  (linia %d: %s typ %c → %d, wywołań %d)\n", linia, nazwa, typ ? typ : '0', r, z.ile);
    EXPECT(r == kod && z.ile == 0);
}
#define ZLA(n, t, k) zla(n, t, k, __LINE__)

static void zle(void)
{
    static struct zebrane z;
    ZLA("Discord/../etc/passwd", '0', ROZP_NAZWA);
    ZLA("Discord/./x", '0', ROZP_NAZWA);
    ZLA("Discord//x", '0', ROZP_NAZWA);
    ZLA("/Discord/x", '0', ROZP_NAZWA);
    ZLA("Inny/x", '0', ROZP_NAZWA);
    ZLA("Discordx/y", '0', ROZP_NAZWA);
    ZLA("Discord", '0', ROZP_NAZWA);         /* the top folder as a file */
    ZLA("Discord/a\\b", '0', ROZP_NAZWA);
    ZLA("Discord/a\tb", '0', ROZP_NAZWA);
    ZLA("Discord/brak/x", '0', ROZP_NAZWA); /* its folder never came */
    ZLA("Discord/a/b/c/d/e/f/g/h/i", '0', ROZP_NAZWA);
    ZLA("Discord/discord", '0', ROZP_POWTORZONA);
    ZLA("Discord/zasoby", '0', ROZP_POWTORZONA); /* a file with a folder's name */
    ZLA("Discord/discord/", '5', ROZP_POWTORZONA);
    ZLA("Discord/dowiazanie", '2', ROZP_TYP);
    ZLA("Discord/twarde", '1', ROZP_TYP);
    ZLA("Discord/urzadzenie", '3', ROZP_TYP);
    ZLA("Discord/fifo", '6', ROZP_TYP);
    ZLA("Discord/rzadki", 'S', ROZP_TYP);
    /* the checksum, the magic, the size in base 256 */
    dobra_paczka(1);
    tar[512 + 10] ^= 1;
    EXPECT(czytaj(&z) == ROZP_SUMA && z.ile == 0);
    dobra_paczka(1);
    memcpy(tar + 257, "tsrau", 5);
    EXPECT(czytaj(&z) == ROZP_SUMA || z.ile == 0);
    /* cut short: not whole blocks, data past the end, no end block */
    dobra_paczka(1);
    EXPECT(czytaj_n(&z, tn - 100, "Discord") == ROZP_OBCIETA);
    EXPECT(czytaj_n(NULL, 512 * 2, "Discord") == ROZP_OBCIETA);
    EXPECT(czytaj_n(NULL, tn - 1024, "Discord") == ROZP_OBCIETA);
    EXPECT(czytaj_n(NULL, 0, "Discord") == ROZP_OBCIETA);
    /* bytes after the end */
    dobra_paczka(1);
    tar[tn - 3] = 1;
    EXPECT(czytaj(&z) == ROZP_NAGLOWEK && z.ile == 0);
    /* a long name with nothing after it; a pax header with a wrong length */
    dobra_paczka(1);
    tn -= 1024;
    naglowek("././@LongLink", 'L', 10, 1, NULL);
    dane("Discord/x", 10);
    koniec();
    EXPECT(czytaj(&z) == ROZP_NAGLOWEK && z.ile == 0);
    dobra_paczka(1);
    tn -= 1024;
    naglowek("PaxHeader", 'x', 12, 0, NULL);
    dane("99 path=a/b\n", 12);
    koniec();
    EXPECT(czytaj(&z) == ROZP_NAGLOWEK && z.ile == 0);
    /* too many entries */
    tn = 0;
    naglowek("Discord/", '5', 0, 1, NULL);
    for (int i = 0; i < ROZP_WPISY_MAKS + 1; i++) {
        char n[40];
        snprintf(n, sizeof n, "Discord/k%d/", i);
        naglowek(n, '5', 0, 1, NULL);
    }
    koniec();
    EXPECT(czytaj(&z) == ROZP_LIMIT && z.ile == 0);
    /* a bad top folder asked for */
    dobra_paczka(1);
    EXPECT(czytaj_n(NULL, tn, "..") == ROZP_NAZWA);
    EXPECT(czytaj_n(NULL, tn, "/Discord") == ROZP_NAZWA);
    EXPECT(rozpakuj_nazwa_dobra("a/b.c/d") && !rozpakuj_nazwa_dobra("a/") && !rozpakuj_nazwa_dobra("") &&
           !rozpakuj_nazwa_dobra("..") && rozpakuj_nazwa_dobra("...") && rozpakuj_nazwa_dobra(".a"));
}

static void gzipy(void)
{
    static struct zebrane z;
    size_t n;
    dobra_paczka(1);
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 5);
    n = pn;
#define PONOWNIE(maks) (memset(&z, 0, sizeof z), czytaj_paczke(&z, ROZP_TAR_GZ, "Discord", maks))
    EXPECT(PONOWNIE(tn) == ROZP_OK);
    EXPECT(PONOWNIE(tn - 1) == ROZP_ZA_DUZA && z.ile == 0); /* more than allowed */
    paczka[n - 6] ^= 1;                                     /* the CRC */
    EXPECT(PONOWNIE(4 << 20) == ROZP_GZIP && z.ile == 0);
    paczka[n - 6] ^= 1;
    paczka[n - 1] ^= 1; /* the length */
    EXPECT(PONOWNIE(4 << 20) == ROZP_GZIP && z.ile == 0);
    paczka[n - 1] ^= 1;
    paczka[n] = 0;
    pn = n + 1;
    EXPECT(PONOWNIE(4 << 20) == ROZP_GZIP && z.ile == 0); /* a byte after the member */
    memcpy(paczka + n, paczka, n);
    pn = 2 * n;
    EXPECT(PONOWNIE(4 << 20) == ROZP_GZIP && z.ile == 0); /* two members */
    for (pn = 0; pn < n; pn += pn < 40 || pn + 40 > n ? 1 : 97) /* cut anywhere */
        EXPECT(PONOWNIE(4 << 20) == ROZP_GZIP && z.ile == 0);
    pn = n;
    paczka[0] = 0;
    EXPECT(PONOWNIE(4 << 20) == ROZP_GZIP && z.ile == 0); /* not gzip */
    {
        struct pamiec_proby m = { paczka, 100, 1000 }; /* a file shorter than it said */
        struct rozp_paczka p = { { z_pamieci, &m, n }, ROZP_TAR_GZ, "Discord", 4 << 20 };
        paczka[0] = 0x1f;
        EXPECT(rozpakuj(&p, NULL) == ROZP_ODCZYT);
    }
}

/* --- a Debian package --- */

static void czlonek(const char *nazwa, const void *d, size_t n)
{
    char h[61];
    snprintf(h, sizeof h, "%-16s%-12d%-6d%-6d%-8s%-10zu`\n", nazwa, 0, 0, 0, "100644", n);
    memcpy(paczka + pn, h, 60);
    memmove(paczka + pn + 60, d, n);
    pn += 60 + n;
    if (n & 1)
        paczka[pn++] = '\n';
}
/* The members of a good package around `tar`; `dane`: the name of the last one. */
static void deb(const char *pierwszy, const char *wersja, const char *drugi, const char *dane_)
{
    static uint8_t gz[sizeof paczka];
    size_t n = gzip_proby(tar, tn, gz);
    memcpy(paczka, "!<arch>\n", 8);
    pn = 8;
    czlonek(pierwszy, wersja, strlen(wersja));
    czlonek(drugi, "xyz", 3);
    czlonek(dane_, gz, n);
}
static void deb_tar(const char *przed)
{
    char n[100];
    tn = 0;
#define N(x) (snprintf(n, sizeof n, "%s%s", przed, x), n)
    if (przed[0])
        naglowek(przed, '5', 0, 1, NULL);
    naglowek(N("usr/"), '5', 0, 1, NULL);
    naglowek(N("usr/bin/"), '5', 0, 1, NULL);
    naglowek(N("usr/bin/spotify"), '2', 0, 1, NULL); /* a link, outside the program's folder: skipped */
    naglowek(N("usr/share/"), '5', 0, 1, NULL);
    plik(N("usr/share/spotify.png"), "poza folderem", 1);
    naglowek(N("usr/share/spotify/"), '5', 0, 1, NULL);
    plik(N("usr/share/spotify/spotify"), "program", 1);
    naglowek(N("usr/share/spotify/Apps/"), '5', 0, 1, NULL);
    plik(N("usr/share/spotify/Apps/xpui.spa"), "strona", 1);
    koniec();
}
static int czytaj_deb(struct zebrane *z)
{
    memset(z, 0, sizeof *z);
    return czytaj_paczke(z, ROZP_DEB, "usr/share/spotify", 4 << 20);
}

static void deby(void)
{
    static struct zebrane z;
    size_t n;
    for (int i = 0; i < 2; i++) {
        deb_tar(i ? "./" : "");
        deb("debian-binary", "2.0\n", i ? "control.tar.xz" : "control.tar.gz", i ? "data.tar.gz/" : "data.tar.gz");
        EXPECT(czytaj_deb(&z) == ROZP_OK && z.ile == 4 && z.katalogi == 2 && z.bajty == 7 + 6);
        EXPECT(strcmp(z.nazwy[0], "") == 0 && strcmp(z.nazwy[1], "spotify") == 0 && strcmp(z.nazwy[3], "Apps/xpui.spa") == 0);
    }
    n = pn;
    czlonek("_gpgorigin", "podpis", 6); /* after the data: nothing to K1 (deb(5)) */
    EXPECT(czytaj_deb(&z) == ROZP_OK && z.ile == 4);
    pn = n - 100; /* cut in the data */
    EXPECT(czytaj_deb(&z) == ROZP_OBCIETA && z.ile == 0);
    for (pn = 0; pn < 8 + 64 + 64 + 60; pn++) /* … and in every header */
        EXPECT(czytaj_deb(&z) != ROZP_OK && z.ile == 0);
    /* the same tar.gz alone: not a Debian package; and a Debian package is not a tar.gz */
    pn = gzip_proby(tar, tn, paczka);
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.gz");
    EXPECT(czytaj_paczke(NULL, ROZP_TAR_GZ, "usr/share/spotify", 4 << 20) == ROZP_GZIP);
    /* the names and the version of the members */
    deb("debian-binar", "2.0\n", "control.tar.gz", "data.tar.gz");
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    deb("debian-binary", "3.0\n", "control.tar.gz", "data.tar.gz");
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    deb("debian-binary", "2.0\n", "inny", "data.tar.gz");
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.xz"); /* a packing K1 does not read */
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK && z.ile == 0);
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.gz2");
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    /* the numbers of the header of the data: longer than the file, not a number, the end of the header */
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.gz");
    n = 8 + 64 + 64; /* its header */
    memcpy(paczka + n + 48, "9999999999", 10);
    EXPECT(czytaj_deb(&z) == ROZP_OBCIETA);
    memcpy(paczka + n + 48, "-1        ", 10);
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    memcpy(paczka + n + 48, "12x       ", 10);
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.gz");
    paczka[n + 58] = 'x';
    EXPECT(czytaj_deb(&z) == ROZP_NAGLOWEK);
    /* in the program's folder the rules are as strict as ever */
    deb_tar("");
    tn -= 1024;
    naglowek("usr/share/spotify/dowiazanie", '2', 0, 1, NULL);
    koniec();
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.gz");
    EXPECT(czytaj_deb(&z) == ROZP_TYP && z.ile == 0);
    deb_tar("");
    tn -= 1024;
    plik("usr/share/spotify/../../bin/x", "x", 1);
    koniec();
    deb("debian-binary", "2.0\n", "control.tar.gz", "data.tar.gz");
    EXPECT(czytaj_deb(&z) == ROZP_NAZWA && z.ile == 0);
}

int main(void)
{
    dobre();
    zle();
    gzipy();
    deby();
    return K1_TEST_KONIEC("test_rozpakuj");
}
