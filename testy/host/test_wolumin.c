/* Host test of the common reader of a USB stick (k1_wolumin.c with k1_exfat.c, k1_ntfs.c, k1_ntfs_rekord.c; 0.30.0, ADR
 * 0116), ASan/UBSan build. The images were made by other programs (testy/host/obrazy-pendrive/zrob.sh), the same content in
 * both; FAT has its own test (test_fat). Then the same images damaged on purpose, byte by byte in their tables: every one
 * must end in an error or in valid names and sizes, never in a hang or a read outside the stick.
 * Usage: test_wolumin KATALOG (exfat.img, ntfs.img; optionally fat32-gpt.img of test_fat) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_test_host.h"
#include "k1_wolumin.h"

struct obraz {
    uint8_t *d;
    size_t n;
    unsigned odczytow;
};

static int czytaj(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    struct obraz *o = ctx;
    o->odczytow++;
    if (od > o->n || n > o->n - od) {
        fprintf(stderr, "BŁĄD: odczyt poza obrazem (%llu + %u)\n", (unsigned long long)od, n);
        exit(1);
    }
    memcpy(buf, o->d + od, n);
    return 0;
}

static struct obraz wczytaj(const char *kat, const char *nazwa)
{
    char p[512];
    struct obraz o = { NULL, 0, 0 };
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

static struct k1_wolumin v;
static int otworz(struct obraz *o)
{
    struct k1_nosnik n = { czytaj, o, o->n };
    return k1_wolumin_otworz(&v, &n);
}

/* ---- a folder into an array, a file into memory ---- */

#define MAKS 1300
static struct k1_wol_wpis spis[MAKS];
static int n_spis;
static int do_spisu(void *ctx, const struct k1_wol_wpis *w)
{
    (void)ctx;
    if (!k1_dok_nazwa_poprawna(w->nazwa, strlen(w->nazwa)) || w->czas < 0) {
        fprintf(stderr, "BŁĄD: niepoprawna nazwa albo czas\n");
        exit(1);
    }
    if (n_spis < MAKS)
        spis[n_spis++] = *w;
    return 0;
}

static int folder(const struct k1_wol_plik *p)
{
    n_spis = 0;
    return k1_wolumin_folder(&v, p, do_spisu, NULL);
}

static struct k1_wol_wpis znajdz(const char *nazwa)
{
    struct k1_wol_wpis pusty = { 0 };
    for (int i = 0; i < n_spis; i++)
        if (strcmp(spis[i].nazwa, nazwa) == 0)
            return spis[i];
    return pusty;
}

static uint8_t tresc[4u << 20];
static uint64_t n_tresc;
static int do_tresci(void *ctx, const void *buf, uint32_t n)
{
    (void)ctx;
    if (n_tresc + n > sizeof tresc)
        return -1;
    memcpy(tresc + n_tresc, buf, n);
    n_tresc += n;
    return 0;
}

static int plik(const struct k1_wol_wpis *w, uint64_t od, uint32_t ile)
{
    n_tresc = 0;
    return k1_wolumin_czytaj(&v, &w->plik, od, ile, do_tresci, NULL);
}

static int wzor(uint64_t od) /* the content zrob.sh wrote, from byte `od` */
{
    for (uint64_t i = 0; i < n_tresc; i++)
        if (tresc[i] != (uint8_t)(((od + i) % 251 * 31 + 7) % 251))
            return 0;
    return 1;
}

/* ---- the content both images have ---- */

static void wspolne(void)
{
    struct k1_wol_wpis w, wak;
    int zgodne = 1, rozne = 1;
    EXPECT(folder(NULL) == 0);
    w = znajdz("Zdjęcie Łódź.txt");
    EXPECT(!w.folder && w.plik.rozmiar == 4 && plik(&w, 0, 100) == 0 && n_tresc == 4 && memcmp(tresc, "abc\n", 4) == 0);
    w = znajdz("pusty.txt");
    EXPECT(w.nazwa[0] && !w.folder && w.plik.rozmiar == 0 && plik(&w, 0, 100) == 0 && n_tresc == 0);
    EXPECT(znajdz(".ukryty").nazwa[0] == '\0' && znajdz("Dziury").nazwa[0] == '\0');
    w = znajdz("duzy.bin");
    EXPECT(w.plik.rozmiar == 307200 && plik(&w, 0, 1u << 20) == 0 && n_tresc == 307200 && wzor(0));
    EXPECT(w.czas == 1784118600); /* 2026-07-15 12:30:00 UTC */
    EXPECT(plik(&w, 100001, 5000) == 0 && n_tresc == 5000 && wzor(100001));
    EXPECT(plik(&w, 307199, 5000) == 0 && n_tresc == 1 && wzor(307199) && plik(&w, 307200, 5) == 0 && n_tresc == 0);
    w = znajdz("kawalki.bin"); /* hundreds of pieces all over the volume: whole, on from the middle, and back */
    EXPECT(w.plik.rozmiar == 3000000 && plik(&w, 0, 4u << 20) == 0 && n_tresc == 3000000 && wzor(0));
    EXPECT(plik(&w, 1u << 20, 1u << 20) == 0 && n_tresc == 1u << 20 && wzor(1u << 20));
    EXPECT(plik(&w, 2u << 20, 1u << 20) == 0 && n_tresc == 3000000 - (2u << 20) && wzor(2u << 20));
    EXPECT(plik(&w, 12345, 20000) == 0 && n_tresc == 20000 && wzor(12345));
    wak = znajdz("Wakacje");
    EXPECT(wak.folder && folder(&wak.plik) == 0 && n_spis == 1 && spis[0].folder && strcmp(spis[0].nazwa, "2026 lato") == 0);
    w = spis[0];
    EXPECT(folder(&w.plik) == 0 && n_spis == 1 && strncmp(spis[0].nazwa, "A bardzo długa nazwa", 21) == 0 &&
           strstr(spis[0].nazwa, ".jpg") != NULL && spis[0].plik.rozmiar == 5000);
    w = spis[0];
    EXPECT(plik(&w, 0, 5000) == 0 && n_tresc == 5000 && wzor(0));
    EXPECT(folder(NULL) == 0);
    w = znajdz("Duzo");
    EXPECT(w.folder && folder(&w.plik) == 0 && n_spis == 1100);
    for (int i = 0; i < n_spis; i++) {
        char t[16];
        int nr = atoi(spis[i].nazwa + 1);
        snprintf(t, sizeof t, "%d", nr);
        zgodne &= plik(&spis[i], 0, 16) == 0 && n_tresc == strlen(t) && memcmp(tresc, t, strlen(t)) == 0;
        for (int j = 0; j < i; j++)
            rozne &= spis[i].polozenie != spis[j].polozenie && strcmp(spis[i].nazwa, spis[j].nazwa) != 0;
    }
    EXPECT(zgodne);
    EXPECT(rozne);
}

static void ntfs(struct obraz *o)
{
    char nazwa[K1_DOK_NAZWA];
    struct k1_wol_wpis w, s;
    EXPECT(otworz(o) == 0 && v.rodzaj == K1_WOL_NTFS && k1_wolumin_klaster(&v) == 4096);
    EXPECT(strcmp(k1_pen_system(v.rodzaj), "NTFS") == 0);
    EXPECT(k1_wolumin_etykieta(&v, nazwa) == 0 && strcmp(nazwa, "Kopia zdjęć") == 0);
    wspolne();
    EXPECT(folder(NULL) == 0 && znajdz("ukryty.txt").nazwa[0] == '\0' && znajdz("dowiazanie.bin").nazwa[0] == '\0' &&
           znajdz("$MFT").nazwa[0] == '\0');
    w = znajdz("w rekordzie.txt");
    EXPECT(plik(&w, 0, 100) == 0 && n_tresc == 7 && memcmp(tresc, "krótki", 7) == 0);
    w = znajdz("druga nazwa.bin");
    EXPECT(w.plik.rozmiar == 307200 && w.polozenie != znajdz("duzy.bin").polozenie && plik(&w, 0, 1u << 20) == 0 && wzor(0));
    w = znajdz("dziurawy.bin"); /* 5 GiB, almost all of it holes */
    EXPECT(w.plik.rozmiar == 5ull << 30 && plik(&w, 0, 1u << 20) == 0 && n_tresc == 1u << 20 && memcmp(tresc, "start", 5) == 0 &&
           k1_same_zera(tresc + 5, (1u << 20) - 5));
    EXPECT(plik(&w, (5ull << 30) - 100, 1u << 20) == 0 && n_tresc == 100 && memcmp(tresc + 95, "konec", 5) == 0 &&
           k1_same_zera(tresc, 95));
    s = znajdz("Skompresowane");
    EXPECT(s.folder && folder(&s.plik) == 0 && n_spis == 1 && spis[0].plik.rozmiar == 200000);
    w = spis[0];
    EXPECT(plik(&w, 0, 1000) == NOSNIK_BLAD_WINDOWS && n_tresc == 0);
}

static void exfat(struct obraz *o)
{
    char nazwa[K1_DOK_NAZWA];
    EXPECT(otworz(o) == 0 && v.rodzaj == K1_WOL_EXFAT && k1_wolumin_klaster(&v) == 4096);
    EXPECT(k1_wolumin_etykieta(&v, nazwa) == 0 && strcmp(nazwa, "Łódź 2026") == 0);
    wspolne();
    k1_wolumin_zapomnij(&v);
    wspolne();
}

/* A contiguous file (NoFatChain) and one written only in part: made by hand, as cameras and Windows leave them. */
static void exfat_ciagly(const struct obraz *zrodlo)
{
    struct obraz o = { malloc(zrodlo->n), zrodlo->n, 0 };
    struct k1_wol_wpis w;
    uint8_t *s;
    uint32_t k;
    memcpy(o.d, zrodlo->d, o.n);
    EXPECT(otworz(&o) == 0 && folder(NULL) == 0);
    w = znajdz("duzy.bin");
    s = o.d + (1u << 20) + w.polozenie + 32; /* the stream entry follows the file's */
    k = k1_c32(s + 20);
    EXPECT(s[0] == 0xc0 && w.plik.poczatek == k);
    s[1] |= 2;
    k1_z64(s + 8, 5000);
    for (uint32_t i = 0; i < 307200 / 4096; i++) /* the FAT says nothing now */
        k1_z32(o.d + (1u << 20) + v.u.exfat.fat_od + (k + i) * 4, 0);
    for (uint32_t i = 0; i < 307200; i++)
        o.d[(1u << 20) + exfat_gdzie(&v.u.exfat, k) + i] = (uint8_t)(i % 251 * 31 + 7) % 251;
    EXPECT(otworz(&o) == 0 && folder(NULL) == 0);
    w = znajdz("duzy.bin");
    EXPECT(w.plik.ciagly && plik(&w, 0, 1u << 20) == 0 && n_tresc == 307200 && k1_same_zera(tresc + 5000, 307200 - 5000));
    n_tresc = 5000;
    for (uint32_t i = 0; i < 5000; i++)
        tresc[i] = tresc[i] == (uint8_t)(i % 251 * 31 + 7) % 251 ? 1 : 0;
    EXPECT(tresc[0] && tresc[4999] && memchr(tresc, 0, 5000) == NULL);
    EXPECT(plik(&w, 4999, 10) == 0 && n_tresc == 10 && tresc[0] != 0 && k1_same_zera(tresc + 1, 9));
    k1_z32(s + 20, v.u.exfat.klastrow); /* the last clusters: the file ends beyond the volume */
    EXPECT(otworz(&o) == 0 && folder(NULL) == 0);
    w = znajdz("duzy.bin");
    EXPECT(plik(&w, 100000, 10) == NOSNIK_BLAD_USZKODZONY);
    free(o.d);
}

/* ---- damaged on purpose ---- */

static uint32_t los = 1;
static uint32_t losowa(void)
{
    los ^= los << 13;
    los ^= los >> 17;
    los ^= los << 5;
    return los;
}

/* Everything read once: the folders two levels deep, the first bytes of every file. */
static void przejdz(void)
{
    static struct k1_wol_wpis korzen[MAKS];
    int n;
    if (folder(NULL) != 0)
        return;
    n = n_spis < 40 ? n_spis : 40;
    memcpy(korzen, spis, (size_t)n * sizeof spis[0]);
    for (int i = 0; i < n; i++) {
        if (korzen[i].folder) {
            (void)folder(&korzen[i].plik);
        } else {
            (void)plik(&korzen[i], 0, 1u << 16);
            (void)plik(&korzen[i], korzen[i].plik.rozmiar / 2, 1u << 16);
        }
    }
}

/* `ile` changed bytes in the parts of the image that hold the file system's own tables (od..do_), `razy` times. */
static void uszkodzone(const struct obraz *zrodlo, uint64_t od, uint64_t dl, int razy)
{
    struct obraz o = { malloc(zrodlo->n), zrodlo->n, 0 };
    unsigned najwiecej = 0;
    char nazwa[K1_DOK_NAZWA];
    memcpy(o.d, zrodlo->d, o.n);
    for (int i = 0; i < razy; i++) {
        uint64_t gdzie[8];
        o.odczytow = 0;
        for (int j = 0; j < 8; j++) {
            gdzie[j] = od + losowa() % dl;
            o.d[gdzie[j]] = (uint8_t)losowa();
        }
        if (otworz(&o) == 0) {
            (void)k1_wolumin_etykieta(&v, nazwa);
            przejdz();
        }
        najwiecej = o.odczytow > najwiecej ? o.odczytow : najwiecej;
        for (int j = 0; j < 8; j++)
            o.d[gdzie[j]] = zrodlo->d[gdzie[j]];
    }
    EXPECT(najwiecej < 400000); /* a loop would read on and on */
    free(o.d);
}

int main(int argc, char **argv)
{
    struct obraz e, n;
    const uint64_t mib = 1u << 20;
    uint64_t mft;
    if (argc != 2)
        return 2;
    e = wczytaj(argv[1], "exfat.img");
    n = wczytaj(argv[1], "ntfs.img");
    exfat(&e);
    exfat_ciagly(&e);
    ntfs(&n);
    mft = mib + v.u.ntfs.mft.p[0].lcn * 4096;
    EXPECT(otworz(&e) == 0);
    uszkodzone(&e, mib, 512, 300);                                                        /* the boot sector */
    uszkodzone(&e, mib + v.u.exfat.fat_od, 4096, 60);                                     /* the FAT */
    uszkodzone(&e, mib + exfat_gdzie(&v.u.exfat, v.u.exfat.korzen), 2048, 300);           /* the root folder */
    uszkodzone(&n, mib, 512, 300);
    uszkodzone(&n, mft, 1024, 200);        /* $MFT itself */
    uszkodzone(&n, mft + 5 * 1024, 1024, 300); /* the root folder */
    uszkodzone(&n, mft + 64 * 1024, 40 * 1024, 100);
    free(e.d);
    free(n.d);
    return K1_TEST_KONIEC("test_wolumin");
}
