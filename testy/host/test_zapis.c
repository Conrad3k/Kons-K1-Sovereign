/* Host test of writing onto a USB stick (k1_zapis.c with k1_fat_zapis.c, k1_exfat_zapis.c, k1_pisak.c; 0.30.0, ADR 0116),
 * ASan/UBSan build. The images come from obrazy_zapis.sh (mkfs.fat, mkfs.exfat, mtools — not our code); what K1 wrote is
 * read back with K1's reader (checked against other programs' images: test_fat, test_wolumin) and, after the test, the
 * same script checks the images with fsck.fat, fsck.exfat and mtools.
 * Usage: test_zapis KATALOG */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_czas.h"
#include "k1_test_host.h"
#include "k1_wolumin.h"
#include "k1_zapis.h"

struct obraz {
    uint8_t *d;
    size_t n;
    long zapisow, limit; /* writes so far; after `limit` of them (≥ 0) the stick is pulled out: errors only */
};

static int czytaj(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    struct obraz *o = ctx;
    if (od > o->n || n > o->n - od) {
        fprintf(stderr, "BŁĄD: odczyt poza obrazem\n");
        exit(1);
    }
    if (o->limit >= 0 && o->zapisow > o->limit)
        return -1;
    memcpy(buf, o->d + od, n);
    return 0;
}

static int pisz(void *ctx, uint64_t od, const void *buf, uint32_t n)
{
    struct obraz *o = ctx;
    if (od > o->n || n > o->n - od) {
        fprintf(stderr, "BŁĄD: zapis poza obrazem\n");
        exit(1);
    }
    if (++o->zapisow > o->limit && o->limit >= 0)
        return -1;
    memcpy(o->d + od, buf, n);
    return 0;
}

static int synchronizuj(void *ctx)
{
    struct obraz *o = ctx;
    return o->limit >= 0 && o->zapisow > o->limit ? -1 : 0;
}

static struct obraz wczytaj(const char *kat, const char *nazwa)
{
    struct obraz o = { NULL, 0, 0, -1 };
    char p[512];
    FILE *f;
    snprintf(p, sizeof p, "%s/%s", kat, nazwa);
    if ((f = fopen(p, "rb")) == NULL) {
        fprintf(stderr, "brak obrazu %s\n", p);
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    o.n = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    if ((o.d = malloc(o.n)) == NULL || fread(o.d, 1, o.n, f) != o.n)
        exit(1);
    fclose(f);
    return o;
}

static void odloz(const struct obraz *o, const char *kat, const char *nazwa)
{
    char p[512];
    FILE *f;
    snprintf(p, sizeof p, "%s/%s", kat, nazwa);
    if ((f = fopen(p, "wb")) == NULL || fwrite(o->d, 1, o->n, f) != o->n || fclose(f) != 0)
        exit(1);
}

static struct k1_zapis z;
static struct k1_wolumin v;

static int otworz(struct obraz *o)
{
    struct k1_pisak p = { { czytaj, o, o->n }, pisz, synchronizuj };
    return k1_zapis_otworz(&z, &p);
}

static int otworz_odczyt(struct obraz *o)
{
    struct k1_nosnik n = { czytaj, o, o->n };
    return k1_wolumin_otworz(&v, &n);
}

/* ---- reading back ---- */

struct szukany {
    const char *nazwa;
    struct k1_wol_wpis w;
    int jest, ile;
};

static int szukaj(void *ctx, const struct k1_wol_wpis *w)
{
    struct szukany *s = ctx;
    s->ile++;
    if (s->nazwa != NULL && strcmp(s->nazwa, w->nazwa) == 0) {
        s->w = *w;
        s->jest++;
    }
    return 0;
}

/* How many entries `nazwa` has in the folder (into *w), and how many entries there are. */
static int znajdz(const struct k1_wol_plik *folder, const char *nazwa, struct k1_wol_wpis *w, int *ile)
{
    struct szukany s = { nazwa, { 0 }, 0, 0 };
    if (k1_wolumin_folder(&v, folder, szukaj, &s) != 0)
        return -1;
    if (w != NULL)
        *w = s.w;
    if (ile != NULL)
        *ile = s.ile;
    return s.jest;
}

static uint8_t wzor(uint64_t i, unsigned nr)
{
    return (uint8_t)(i * 7 + (i >> 9) + nr);
}

struct porownanie {
    uint64_t i;
    unsigned nr;
    int zle;
};

static int porownaj(void *ctx, const void *buf, uint32_t n)
{
    struct porownanie *p = ctx;
    for (uint32_t j = 0; j < n; j++, p->i++)
        p->zle |= ((const uint8_t *)buf)[j] != wzor(p->i, p->nr);
    return 0;
}

/* 1 when the file has exactly `n` bytes of pattern `nr`. */
static int tresc_ok(const struct k1_wol_wpis *w, uint64_t n, unsigned nr)
{
    struct porownanie p = { 0, nr, 0 };
    return !w->folder && w->plik.rozmiar == n && k1_wolumin_czytaj(&v, &w->plik, 0, UINT32_MAX, porownaj, &p) == 0 && p.i == n &&
           !p.zle;
}

/* ---- writing ---- */

#define CZAS 1798200000 /* 2026-12-25 12:00 UTC: 13:00 in Poland */

static int plik(const uint64_t *droga, int n, const char *nazwa, uint64_t rozmiar, unsigned nr)
{
    static uint8_t b[40000];
    int r = k1_zapis_plik(&z, droga, n, nazwa, rozmiar, CZAS);
    for (uint64_t i = 0; r == 0 && i < rozmiar;) {
        uint32_t ile = rozmiar - i < sizeof b ? (uint32_t)(rozmiar - i) : (uint32_t)sizeof b;
        for (uint32_t j = 0; j < ile; j++)
            b[j] = wzor(i + j, nr);
        r = k1_zapis_dopisz(&z, b, ile);
        i += ile;
    }
    return r;
}

/* Free clusters, counted on the image. */
static uint32_t wolne(void)
{
    uint32_t n = 0;
    if (z.rodzaj == K1_WOL_EXFAT) {
        const struct obraz *o = z.u.exfat.p.n.ctx;
        for (uint32_t k = 0; k < z.u.exfat.f.klastrow; k++)
            n += !(o->d[z.u.exfat.mapa.od + k / 8] >> (k % 8) & 1);
    } else {
        const struct obraz *o = z.u.fat.p.n.ctx;
        for (uint32_t k = 2; k < z.u.fat.f.klastrow + 2; k++) {
            const uint8_t *w = o->d + z.u.fat.t.od + (uint64_t)k * (uint32_t)z.u.fat.f.typ / 8;
            n += z.u.fat.f.typ == 16 ? k1_c16(w) == 0 : (k1_c32(w) & 0x0fffffff) == 0;
        }
    }
    return n;
}

static const char DLUGA[] = "Zażółć gęślą jaźń, czyli bardzo długa nazwa pliku z wakacji nad morzem.jpg";

/* A folder with many files of many sizes, half of them deleted, others in their place. */
static void wiele(const struct obraz *o, uint32_t klaster)
{
    struct k1_wol_wpis f, w;
    uint64_t droga[2];
    char nazwa[K1_DOK_NAZWA];
    uint32_t przed = wolne();
    int ile, zle = 0;
    EXPECT(k1_zapis_folder(&z, NULL, 0, "Dokumenty z K1", CZAS) == 0);
    droga[0] = z.polozenie;
    for (int i = 0; i < 300; i++) {
        snprintf(nazwa, sizeof nazwa, "Zdjęcie z Łodzi numer %03d, dość długa nazwa.jpg", i);
        zle += plik(droga, 1, nazwa, (uint64_t)i * klaster / 100, (unsigned)i) != 0;
    }
    EXPECT(zle == 0);
    EXPECT(otworz_odczyt((struct obraz *)(uintptr_t)o) == 0 && znajdz(NULL, "Dokumenty z K1", &f, NULL) == 1 && f.folder &&
        f.polozenie == droga[0] && f.czas == CZAS);
    EXPECT(znajdz(&f.plik, "nie ma", NULL, &ile) == 0 && ile == 300);
    for (int i = 0; i < 300; i += 7) {
        snprintf(nazwa, sizeof nazwa, "Zdjęcie z Łodzi numer %03d, dość długa nazwa.jpg", i);
        zle += znajdz(&f.plik, nazwa, &w, NULL) != 1 || !tresc_ok(&w, (uint64_t)i * klaster / 100, (unsigned)i) || w.czas != CZAS;
    }
    EXPECT(zle == 0);
    for (int i = 0; i < 300; i += 2) {
        snprintf(nazwa, sizeof nazwa, "Zdjęcie z Łodzi numer %03d, dość długa nazwa.jpg", i);
        zle += znajdz(&f.plik, nazwa, &w, NULL) != 1;
        droga[1] = w.polozenie;
        zle += k1_zapis_usun(&z, droga, 2) != 0;
        k1_wolumin_zapomnij(&v);
    }
    EXPECT(zle == 0 && znajdz(&f.plik, NULL, NULL, &ile) == 0 && ile == 150);
    for (int i = 0; i < 60; i++) {
        snprintf(nazwa, sizeof nazwa, "nowy %d.txt", i);
        zle += plik(droga, 1, nazwa, 3 * (uint64_t)klaster + 1, (unsigned)i) != 0;
    }
    k1_wolumin_zapomnij(&v);
    EXPECT(zle == 0 && znajdz(&f.plik, "nowy 59.txt", &w, &ile) == 1 && ile == 210 && tresc_ok(&w, 3 * (uint64_t)klaster + 1, 59));
    snprintf(nazwa, sizeof nazwa, "Zdjęcie z Łodzi numer %03d, dość długa nazwa.jpg", 299);
    EXPECT(znajdz(&f.plik, nazwa, &w, NULL) == 1 && tresc_ok(&w, (uint64_t)299 * klaster / 100, 299));
    /* a folder with folders in it goes whole: every cluster is free again */
    EXPECT(k1_zapis_folder(&z, droga, 1, "W środku", CZAS) == 0);
    droga[1] = z.polozenie;
    EXPECT(plik(droga, 2, "a.bin", 100000, 1) == 0 && k1_zapis_usun(&z, droga, 1) == 0);
    k1_wolumin_zapomnij(&v);
    EXPECT(znajdz(NULL, "Dokumenty z K1", NULL, NULL) == 0);
    EXPECT(wolne() == przed);
}

static void nazwy(uint32_t klaster)
{
    struct k1_wol_wpis w;
    uint64_t droga[1];
    int ile;
    EXPECT(k1_zapis_folder(&z, NULL, 0, "Nazwy", CZAS) == 0);
    droga[0] = z.polozenie;
    EXPECT(plik(droga, 1, DLUGA, 10, 1) == 0 && plik(droga, 1, DLUGA, 20, 2) == 0 && plik(droga, 1, DLUGA, 30, 3) == 0);
    EXPECT(plik(droga, 1, "ŁÓDŹ.TXT", klaster, 4) == 0 && plik(droga, 1, "łódź.txt", klaster, 5) == 0); /* one name in Windows */
    EXPECT(plik(droga, 1, "pusty", 0, 0) == 0 && z.plik.jest == 0);
    EXPECT(plik(droga, 1, "日本 🙂.txt", 5, 6) == 0);
    k1_wolumin_zapomnij(&v);
    EXPECT(znajdz(NULL, "Nazwy", &w, NULL) == 1);
    const struct k1_wol_plik f = w.plik;
    EXPECT(znajdz(&f, DLUGA, &w, &ile) == 1 && tresc_ok(&w, 10, 1) && ile == 7);
    EXPECT(znajdz(&f, "Zażółć gęślą jaźń, czyli bardzo długa nazwa pliku z wakacji nad morzem (3).jpg", &w, NULL) == 1 &&
        tresc_ok(&w, 30, 3));
    EXPECT(znajdz(&f, "łódź (2).txt", &w, NULL) == 1 && tresc_ok(&w, klaster, 5));
    EXPECT(znajdz(&f, "pusty", &w, NULL) == 1 && w.plik.rozmiar == 0 && znajdz(&f, "日本 🙂.txt", &w, NULL) == 1 && tresc_ok(&w, 5, 6));
    /* another name: the content, the size and the time stay; the same name in other letters is not "taken" */
    uint64_t do_zmiany[2] = { droga[0], w.polozenie };
    EXPECT(k1_zapis_nazwij(&z, do_zmiany, 2, "ŁÓDŹ.txt") == NOSNIK_BLAD_ZAJETA && k1_zapis_nazwij(&z, do_zmiany, 2, "a:b") == NOSNIK_BLAD_BRAK);
    EXPECT(k1_zapis_nazwij(&z, do_zmiany, 2, "Zupełnie inna, znacznie dłuższa nazwa.txt") == 0);
    do_zmiany[1] = z.polozenie;
    EXPECT(k1_zapis_nazwij(&z, do_zmiany, 2, "zupełnie INNA, znacznie dłuższa nazwa.txt") == 0);
    EXPECT(k1_zapis_nazwij(&z, droga, 1, "Nazwy i nazwy") == 0);
    k1_wolumin_zapomnij(&v);
    EXPECT(znajdz(&f, "zupełnie INNA, znacznie dłuższa nazwa.txt", &w, &ile) == 1 && ile == 7 && tresc_ok(&w, 5, 6) && w.czas == CZAS);
    EXPECT(znajdz(NULL, "Nazwy", NULL, NULL) == 0 && znajdz(NULL, "Nazwy i nazwy", &w, NULL) == 1);
    droga[0] = w.polozenie;
    EXPECT(k1_zapis_nazwij(&z, droga, 1, "Nazwy") == 0);
    droga[0] = z.polozenie;
    k1_wolumin_zapomnij(&v);
    EXPECT(znajdz(&f, "zupełnie INNA, znacznie dłuższa nazwa.txt", &w, NULL) == 1);
    /* the names of Windows' devices: with a "_" */
    EXPECT(plik(droga, 1, "nul.txt", 5, 6) == 0 && plik(droga, 1, "CON", 5, 6) == 0 && plik(droga, 1, "Com1.tar.gz", 5, 6) == 0);
    EXPECT(k1_zapis_folder(&z, droga, 1, "aux", CZAS) == 0 && plik(droga, 1, "konto.txt", 5, 6) == 0 && plik(droga, 1, "COM.txt", 5, 6) == 0);
    k1_wolumin_zapomnij(&v);
    EXPECT(znajdz(&f, "nul_.txt", NULL, &ile) == 1 && znajdz(&f, "CON_", NULL, NULL) == 1 && znajdz(&f, "Com1_.tar.gz", NULL, NULL) == 1);
    EXPECT(znajdz(&f, "aux_", NULL, NULL) == 1 && znajdz(&f, "konto.txt", NULL, NULL) == 1 && znajdz(&f, "COM.txt", NULL, NULL) == 1);
    EXPECT(ile == 13);
    /* refusals: a bad name, an old way, a way through a file, the main folder itself */
    EXPECT(plik(droga, 1, "a/b", 5, 6) == NOSNIK_BLAD_BRAK && plik(droga, 1, "", 5, 6) == NOSNIK_BLAD_BRAK);
    const uint64_t zla[2] = { droga[0] + 32, w.polozenie }, przez_plik[2] = { droga[0], w.polozenie };
    EXPECT(plik(zla, 1, "x", 5, 6) == NOSNIK_BLAD_BRAK && plik(przez_plik, 2, "x", 5, 6) == NOSNIK_BLAD_BRAK);
    EXPECT(k1_zapis_usun(&z, zla, 2) == NOSNIK_BLAD_BRAK && k1_zapis_usun(&z, NULL, 0) == NOSNIK_BLAD_BRAK);
    EXPECT(k1_zapis_dopisz(&z, "x", 1) == NOSNIK_BLAD_BRAK);
}

/* No room: nothing changes; a file given up half way leaves nothing. */
static void miejsca(uint32_t klaster)
{
    static uint8_t b[1000];
    uint32_t przed = wolne();
    EXPECT(plik(NULL, 0, "za duży.bin", ((uint64_t)przed + 1) * klaster, 1) == NOSNIK_BLAD_MIEJSCE && wolne() == przed);
    EXPECT(k1_zapis_plik(&z, NULL, 0, "w połowie.bin", 50 * (uint64_t)klaster, CZAS) == 0 && wolne() == przed - 50);
    EXPECT(k1_zapis_dopisz(&z, b, sizeof b) == 0 && k1_zapis_folder(&z, NULL, 0, "teraz nie", CZAS) == NOSNIK_BLAD_BRAK);
    k1_zapis_porzuc(&z);
    EXPECT(wolne() == przed);
    EXPECT(plik(NULL, 0, "wszystko.bin", (uint64_t)przed * klaster, 9) == 0 && wolne() == 0);
    EXPECT(plik(NULL, 0, "nic nie wejdzie", 1, 1) == NOSNIK_BLAD_MIEJSCE);
    const uint64_t droga[1] = { z.polozenie };
    EXPECT(k1_zapis_usun(&z, droga, 1) == 0 && wolne() == przed);
}

/* Pulled out after each write in turn: what was on the stick stays whole, and it can always be read. */
static void wyjmowany(const struct obraz *wzorzec, const char *stary, uint64_t stary_n)
{
    struct obraz o = { malloc(wzorzec->n), wzorzec->n, 0, -1 };
    long wszystkich = 1;
    int zle = 0, calych = 0;
    for (long l = 0; l < wszystkich; l += wszystkich > 400 ? wszystkich / 200 : 1) {
        struct k1_wol_wpis w;
        uint64_t droga[1];
        memcpy(o.d, wzorzec->d, o.n);
        for (int proba = l == 0 ? 0 : 1; proba < 2; proba++) { /* the first pass counts the writes */
            o.zapisow = 0;
            o.limit = proba == 0 ? -1 : l;
            if (otworz(&o) == 0 && k1_zapis_folder(&z, NULL, 0, "Nowy", CZAS) == 0) {
                droga[0] = z.polozenie;
                for (int i = 0; i < 40; i++) {
                    char n[64];
                    snprintf(n, sizeof n, "plik o dłuższej nazwie, numer %d", i);
                    if (plik(droga, 1, n, 5000, (unsigned)i) != 0)
                        break;
                }
                (void)k1_zapis_usun(&z, droga, 1);
            }
            (void)k1_zapis_zamknij(&z);
            if (proba == 0) {
                wszystkich = o.zapisow;
                memcpy(o.d, wzorzec->d, o.n);
            }
        }
        o.limit = -1;
        zle += otworz_odczyt(&o) != 0 || znajdz(NULL, stary, &w, NULL) != 1 || !tresc_ok(&w, stary_n, 77);
        if (znajdz(NULL, "Nowy", &w, NULL) == 1) { /* every file that has its entry is whole */
            struct k1_wol_plik f = w.plik;
            for (int i = 0; i < 40; i++) {
                char n[64];
                snprintf(n, sizeof n, "plik o dłuższej nazwie, numer %d", i);
                if (znajdz(&f, n, &w, NULL) == 1)
                    zle += !tresc_ok(&w, 5000, (unsigned)i), calych++;
            }
        }
    }
    EXPECT(zle == 0 && calych > 0 && wszystkich > 100);
    free(o.d);
}

static void obraz(const char *kat, const char *nazwa, int rodzaj)
{
    struct obraz o = wczytaj(kat, nazwa);
    struct k1_wol_wpis w;
    uint32_t klaster;
    EXPECT(otworz(&o) == 0 && z.rodzaj == rodzaj);
    klaster = rodzaj == K1_WOL_EXFAT ? z.u.exfat.f.klaster : z.u.fat.f.klaster;
    wiele(&o, klaster);
    nazwy(klaster);
    miejsca(klaster);
    EXPECT(plik(NULL, 0, "Z K1.bin", 123456, 77) == 0 && k1_zapis_zamknij(&z) == 0);
    EXPECT(otworz_odczyt(&o) == 0 && znajdz(NULL, "Z K1.bin", &w, NULL) == 1 && tresc_ok(&w, 123456, 77));
    EXPECT(otworz(&o) == 0 && (rodzaj == K1_WOL_EXFAT ? z.u.exfat.czysty : z.u.fat.czysty)); /* the mark is off again */
    odloz(&o, kat, nazwa);
    wyjmowany(&o, "Z K1.bin", 123456);
    printf("%s: %s, klaster %u\n", nazwa, k1_pen_system(rodzaj), klaster);
    free(o.d);
}

/* The folder of 1100 files another program made (exFAT: in one piece, without a chain) grows. */
static void cudzy_folder(const char *kat)
{
    struct obraz o = wczytaj(kat, "exfat-cudzy.img");
    struct k1_wol_wpis f, w;
    char nazwa[64];
    int zle = 0, ile;
    EXPECT(otworz(&o) == 0 && otworz_odczyt(&o) == 0 && znajdz(NULL, "kawalki.bin", &w, NULL) == 1);
    EXPECT(k1_zapis_usun(&z, &w.polozenie, 1) == 0); /* a file in many pieces */
    EXPECT(znajdz(NULL, "Duzo", &f, NULL) == 1 && f.folder);
    for (int i = 0; i < 900; i++) {
        snprintf(nazwa, sizeof nazwa, "dopisany %d", i);
        zle += plik(&f.polozenie, 1, nazwa, 10, 3) != 0;
    }
    EXPECT(zle == 0 && k1_zapis_zamknij(&z) == 0 && otworz_odczyt(&o) == 0 && znajdz(NULL, "Duzo", &w, NULL) == 1 &&
        w.plik.rozmiar > f.plik.rozmiar && znajdz(&w.plik, "dopisany 899", &f, &ile) == 1 && ile == 2000 && tresc_ok(&f, 10, 3));
    odloz(&o, kat, "exfat-cudzy.img");
    free(o.d);
}

static void tylko_odczyt(const char *kat)
{
    struct obraz o = wczytaj(kat, "fat12.img"), n = wczytaj(kat, "ntfs.img");
    EXPECT(otworz(&o) == NOSNIK_BLAD_TYLKO && otworz(&n) == NOSNIK_BLAD_TYLKO && o.zapisow == 0 && n.zapisow == 0);
    memset(n.d, 0, n.n);
    EXPECT(otworz(&n) == NOSNIK_BLAD_FORMAT);
    free(o.d);
    free(n.d);
}

int main(int argc, char **argv)
{
    struct k1_zap_czas c = k1_zap_czas_z(CZAS), lato = k1_zap_czas_z(1782907200), dawno = k1_zap_czas_z(0);
    EXPECT(argc == 2);
    if (argc != 2)
        return 1;
    EXPECT(c.d == (46 << 9 | 12 << 5 | 25) && c.t == 13 << 11 && c.strefa == (0x80 | 4) && lato.strefa == (0x80 | 8));
    EXPECT(dawno.d == (1 << 5 | 1));
    k1_strefa_czasu_ustaw(6); /* Rio de Janeiro: UTC-3 (-12 * 15 min) */
    EXPECT(k1_zap_czas_z(CZAS).strefa == (uint8_t)(0x80u | ((unsigned)(-12) & 0x7fu)));
    k1_strefa_czasu_ustaw(13); /* New Delhi: UTC+5:30 (22 * 15 min) */
    EXPECT(k1_zap_czas_z(CZAS).strefa == (0x80 | 22));
    k1_strefa_czasu_ustaw(19); /* Pago Pago: UTC-11 clamps 1980-01-01 00:00 UTC to 1980-01-01 00:00 */
    dawno = k1_zap_czas_z(0);
    EXPECT(dawno.d == (1 << 5 | 1) && dawno.t == 0 && dawno.strefa == (uint8_t)(0x80u | ((unsigned)(-44) & 0x7fu)));
    k1_strefa_czasu_ustaw(0);
    obraz(argv[1], "fat32.img", 32);
    obraz(argv[1], "fat16.img", 16);
    obraz(argv[1], "exfat.img", K1_WOL_EXFAT);
    cudzy_folder(argv[1]);
    tylko_odczyt(argv[1]);
    return K1_TEST_KONIEC("test_zapis");
}
