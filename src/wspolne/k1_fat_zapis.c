/* K1 — writing onto FAT16 and FAT32. See k1_fat_zapis.h.
 * Source of the rules: Microsoft "FAT32 File System Specification" (1.03): the FAT entry keeps its top 4 bits, FAT[1] has the
 * "clean" bit (27 of FAT32, 15 of FAT16), FSInfo is a hint, a long name comes before its short entry from the last part to
 * the first, all with the short name's checksum; an entry that starts with 0 ends the folder.
 * The order keeps the stick valid whenever it is pulled out: the clusters and their data first, then the entry that names
 * them; when deleting the entry first, then the clusters. In between there are at most lost clusters. */
#include "k1_fat_zapis.h"

#include <string.h>

#include "k1_bajty.h"

#define KONIEC_LANCUCHA 0x0fffffffu
#define WPISOW_NAZWY 11     /* a K1 name: up to 127 characters, 13 in a part, and the short entry */
#define GLEBOKOSC 32        /* folders in folders followed when deleting */
#define WPISOW_DRZEWA (1u << 22) /* entries looked at when deleting one folder: a damaged stick may have loops */

static int poprawny(const struct fat *f, uint32_t k)
{
    return k >= 2 && k <= f->klastrow + 1;
}

/* ---- the FAT ---- */

static int wez(struct fat_zapis *z, uint32_t k, uint32_t *v)
{
    uint32_t n = (uint32_t)z->f.typ / 8;
    uint8_t *w;
    int r = k1_tablica_daj(&z->p, &z->t, (uint64_t)k * n, n, 0, &w);
    if (r == 0)
        *v = n == 2 ? k1_c16(w) : k1_c32(w) & KONIEC_LANCUCHA;
    return r;
}

static int ustaw(struct fat_zapis *z, uint32_t k, uint32_t v)
{
    uint32_t n = (uint32_t)z->f.typ / 8;
    uint8_t *w;
    int r = k1_tablica_daj(&z->p, &z->t, (uint64_t)k * n, n, 1, &w);
    if (r != 0)
        return r;
    if (n == 2)
        k1_z16(w, (uint16_t)v);
    else
        k1_z32(w, (k1_c32(w) & ~KONIEC_LANCUCHA) | (v & KONIEC_LANCUCHA));
    return 0;
}

/* The changed FAT goes out; the reader forgets the sector it kept. */
static int oddaj(struct fat_zapis *z)
{
    z->f.bufor_jest = 0;
    return k1_tablica_oproznij(&z->p, &z->t);
}

int fat_z_otworz(struct fat_zapis *z, const struct k1_pisak *p, uint64_t start)
{
    uint8_t b[512];
    uint32_t v;
    int r;
    memset(z, 0, sizeof *z);
    z->p = *p;
    if ((r = fat_otworz_w(&z->f, &p->n, start)) != 0)
        return r;
    if ((r = k1_nosnik_czytaj(&p->n, start, b, sizeof b)) != 0)
        return r;
    if (z->f.typ == 12 || (z->f.typ == 32 && (k1_c16(b + 40) & 0x80))) /* one FAT of several in use: not for us */
        return NOSNIK_BLAD_TYLKO;
    z->t.od = start + z->f.fat_od;
    z->t.bajty = z->f.fat_bajty;
    z->t.kopii = (int)z->f.n_fat;
    z->szukaj = 2;
    if ((r = wez(z, 1, &v)) != 0)
        return r;
    z->czysty = (v & (z->f.typ == 32 ? 1u << 27 : 1u << 15)) != 0;
    return 0;
}

/* FSInfo: how many clusters are free (when it knew) and where to look for the next one. */
static int fsinfo(struct fat_zapis *z)
{
    uint64_t od = z->f.start + (uint64_t)z->f.fsinfo * z->f.sektor;
    uint8_t b[512];
    uint32_t wolne;
    if (z->f.typ != 32 || z->f.fsinfo == 0 || k1_nosnik_czytaj(&z->p.n, od, b, sizeof b) != 0 ||
        k1_c32(b) != 0x41615252u || k1_c32(b + 484) != 0x61417272u)
        return 0;
    wolne = k1_c32(b + 488);
    if (wolne > z->f.klastrow || (int64_t)wolne - z->zajete < 0 || (int64_t)wolne - z->zajete > z->f.klastrow)
        wolne = UINT32_MAX; /* unknown: the next system counts them */
    else
        wolne = (uint32_t)((int64_t)wolne - z->zajete);
    k1_z32(b + 488, wolne);
    k1_z32(b + 492, z->szukaj);
    z->zajete = 0;
    return k1_pisak_pisz(&z->p, od + 488, b + 488, 8);
}

int fat_z_trwa(struct fat_zapis *z, int trwa)
{
    uint32_t v, bit = z->f.typ == 32 ? 1u << 27 : 1u << 15;
    int r;
    if (!trwa && ((r = fsinfo(z)) != 0 || (r = k1_pisak_synchronizuj(&z->p)) != 0))
        return r;
    if (!z->czysty) /* it was left half done before us: not ours to say it is fine */
        return 0;
    if ((r = wez(z, 1, &v)) != 0 || (r = ustaw(z, 1, trwa ? v & ~bit : v | bit)) != 0 || (r = oddaj(z)) != 0)
        return r;
    return k1_pisak_synchronizuj(&z->p);
}

int fat_z_przydziel(struct fat_zapis *z, uint32_t ile, uint32_t *pierwszy)
{
    uint32_t poprz = 0, zostalo = ile;
    int r = 0;
    *pierwszy = 0;
    for (uint32_t i = 0; i < z->f.klastrow && zostalo > 0; i++) {
        uint32_t k = z->szukaj + i, v;
        k = k > z->f.klastrow + 1 ? k - z->f.klastrow : k;
        if ((r = wez(z, k, &v)) != 0)
            break;
        if (v != 0)
            continue;
        if ((r = ustaw(z, k, KONIEC_LANCUCHA)) != 0 || (poprz != 0 && (r = ustaw(z, poprz, k)) != 0))
            break;
        *pierwszy = poprz == 0 ? k : *pierwszy;
        poprz = k;
        zostalo--;
        z->zajete++;
    }
    if (r == 0 && zostalo > 0)
        r = NOSNIK_BLAD_MIEJSCE;
    if (r != 0) {
        if (*pierwszy != 0)
            (void)fat_z_zwolnij(z, *pierwszy);
        *pierwszy = 0;
        return r;
    }
    z->szukaj = poprz == z->f.klastrow + 1 ? 2 : poprz + 1;
    return oddaj(z);
}

int fat_z_zwolnij(struct fat_zapis *z, uint32_t pierwszy)
{
    uint32_t k = pierwszy, v;
    int r;
    for (uint32_t krok = 0; poprawny(&z->f, k) && krok < z->f.klastrow; krok++, k = v) {
        if ((r = wez(z, k, &v)) != 0)
            return r;
        if (v == 0) /* free already: a damaged stick, two files on one cluster */
            break;
        if ((r = ustaw(z, k, 0)) != 0)
            return r;
        z->zajete--;
    }
    return oddaj(z);
}

/* ---- names ---- */

int k1_zap_utf16(const char *nazwa, uint16_t *z, int maks)
{
    size_t n = strlen(nazwa);
    int ile = 0;
    for (size_t i = 0; i < n;) {
        uint32_t k;
        size_t d = k1_dok_utf8((const unsigned char *)nazwa + i, n - i, &k);
        if (d == 0) /* not possible: a valid K1 name */
            k = '_', d = 1;
        if (ile + (k >= 0x10000 ? 2 : 1) > maks)
            break;
        if (k >= 0x10000) {
            z[ile++] = (uint16_t)(0xd800 + ((k - 0x10000) >> 10));
            k = 0xdc00 + ((k - 0x10000) & 0x3ff);
        }
        z[ile++] = (uint16_t)k;
        i += d;
    }
    return ile;
}

int fat_z_zajeta(struct fat_zapis *z, uint32_t folder, const char *nazwa, uint64_t oprocz)
{
    static struct fat_spacer s;
    struct fat_dluga d;
    uint8_t e[FAT_WPIS];
    uint64_t pol;
    int r;
    memset(&d, 0, sizeof d);
    fat_spacer_od(&z->f, &s, folder);
    while ((r = fat_spacer_wpis(&z->f, &s, e, &pol)) > 0 && e[0] != 0) {
        char dluga[K1_DOK_NAZWA], krotka[K1_DOK_NAZWA];
        if (e[0] != FAT_USUNIETY && (e[11] & 0x3f) == FAT_ATR_DLUGA) {
            fat_dluga_czesc(&d, e);
            continue;
        }
        if (e[0] != FAT_USUNIETY && (e[11] & FAT_ATR_ETYKIETA) == 0 && e[0] != '.' && pol != oprocz) { /* the hidden ones too */
            fat_wpis_nazwa(&d, e, dluga);
            fat_nazwa_krotka(e, e[12], krotka);
            if (k1_dok_nazwy_rowne(dluga, nazwa) || k1_dok_nazwy_rowne(krotka, nazwa))
                return 1;
        }
        d.czeka = d.gotowa = 0;
    }
    return r < 0 ? r : 0;
}

/* A character of a short name for letter `c` of the long one; 0: none. */
static uint8_t znak_krotki(char c)
{
    return (c >= 'a' && c <= 'z') ? (uint8_t)(c - 32) : (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? (uint8_t)c : 0;
}

/* The short name beside a long one, as Windows makes it when many are alike: two letters, four digits of a sum of the long
 * name, "~", a digit (put there by miejsce()), the extension. */
static void krotka(const char *nazwa, uint32_t proba, uint8_t out[11])
{
    static const char hex[] = "0123456789ABCDEF";
    const char *kropka = strrchr(nazwa, '.');
    uint32_t suma = 2166136261u ^ proba;
    int n = 0;
    memset(out, ' ', 11);
    for (const char *c = nazwa; *c != '\0'; c++) {
        suma = (suma ^ (uint8_t)*c) * 16777619u;
        if (n < 2 && znak_krotki(*c) != 0 && (kropka == NULL || c < kropka))
            out[n++] = znak_krotki(*c);
    }
    while (n < 2)
        out[n++] = '_';
    for (int i = 0; i < 4; i++)
        out[n++] = (uint8_t)hex[(suma >> (4 * i)) & 15];
    out[n] = '~';
    n = 8;
    for (const char *c = kropka; c != NULL && *c != '\0' && n < 11; c++)
        if (znak_krotki(*c) != 0)
            out[n++] = znak_krotki(*c);
}

/* ---- a new entry ---- */

/* Where the entries of a new name go: free ones one after another, deleted before or after the folder's end. */
struct miejsca {
    uint64_t gdzie[WPISOW_NAZWY];
    int n, potrzeba;
    uint64_t za;     /* the entry after them must end the folder now (0: it does, or there is none) */
    int za_koncem;   /* the folder's end was seen */
    unsigned cyfry;  /* bit n: the short name with digit n is taken */
};

/* One more entry of the folder; 1 when nothing further is needed. */
static int przymierz(struct miejsca *m, const uint8_t *e, uint64_t pol, const uint8_t krotka_n[11])
{
    int pelne = m->n == m->potrzeba;
    if (m->za_koncem && pelne) {
        m->za = pol;
        return 1;
    }
    if (e[0] == 0 && !m->za_koncem) {
        if (pelne)
            return 1; /* there was room among the deleted ones */
        m->za_koncem = 1;
    }
    if (m->za_koncem || e[0] == FAT_USUNIETY) {
        if (!pelne)
            m->gdzie[m->n++] = pol;
        return 0;
    }
    if (!pelne)
        m->n = 0;
    if ((e[11] & 0x3f) != FAT_ATR_DLUGA && memcmp(e, krotka_n, 7) == 0 && memcmp(e + 8, krotka_n + 8, 3) == 0 &&
        e[7] >= '1' && e[7] <= '9')
        m->cyfry |= 1u << (e[7] - '0');
    return 0;
}

/* One more cluster for the folder that ends with cluster `ostatni`; the places still missing are in it. */
static int powieksz(struct fat_zapis *z, uint32_t ostatni, struct miejsca *m)
{
    uint32_t k;
    int r = fat_z_przydziel(z, 1, &k);
    if (r != 0)
        return r;
    if ((r = k1_pisak_zera(&z->p, z->f.start + fat_gdzie(&z->f, k), z->f.klaster)) != 0 ||
        (r = k1_pisak_synchronizuj(&z->p)) != 0 || (r = ustaw(z, ostatni, k)) != 0) {
        (void)fat_z_zwolnij(z, k);
        return r;
    }
    for (int i = 0; m->n < m->potrzeba; i++)
        m->gdzie[m->n++] = fat_gdzie(&z->f, k) + (uint64_t)i * FAT_WPIS;
    return oddaj(z);
}

static int miejsce(struct fat_zapis *z, uint32_t folder, const uint8_t krotka_n[11], struct miejsca *m)
{
    static struct fat_spacer s;
    uint8_t e[FAT_WPIS];
    uint64_t pol;
    int r;
    fat_spacer_od(&z->f, &s, folder);
    while ((r = fat_spacer_wpis(&z->f, &s, e, &pol)) > 0)
        if (przymierz(m, e, pol, krotka_n))
            return 0;
    if (r < 0 || m->n == m->potrzeba)
        return r;
    if (s.staly || s.wpisow == FAT_FOLDER_MAKS)
        return NOSNIK_BLAD_MIEJSCE; /* the root of FAT16 has a fixed number of entries */
    return powieksz(z, s.ostatni, m);
}

/* Part `nr` (from 1) of the long name `u` of `n` units. */
static void czesc(uint8_t e[FAT_WPIS], const uint16_t *u, int n, int nr, uint8_t suma)
{
    memset(e, 0, FAT_WPIS);
    e[0] = (uint8_t)(nr | ((nr - 1) * 13 + 13 >= n ? 0x40 : 0));
    e[11] = FAT_ATR_DLUGA;
    e[13] = suma;
    for (int i = 0; i < 13; i++) {
        int j = (nr - 1) * 13 + i;
        k1_z16(e + fat_dluga_miejsca[i], j < n ? u[j] : j == n ? 0 : 0xffff);
    }
}

static void krotki_wpis(uint8_t e[FAT_WPIS], const uint8_t nazwa[11], int atr, uint32_t klaster, uint32_t rozmiar,
                        const struct k1_zap_czas *c)
{
    memset(e, 0, FAT_WPIS);
    memcpy(e, nazwa, 11);
    e[11] = (uint8_t)atr;
    k1_z16(e + 14, c->t); /* made */
    k1_z16(e + 16, c->d);
    k1_z16(e + 18, c->d); /* last opened: the day */
    k1_z16(e + 20, (uint16_t)(klaster >> 16));
    k1_z16(e + 22, c->t); /* changed */
    k1_z16(e + 24, c->d);
    k1_z16(e + 26, (uint16_t)klaster);
    k1_z32(e + 28, rozmiar);
}

int fat_z_pusty_folder(struct fat_zapis *z, uint32_t klaster, uint32_t rodzic, const struct k1_zap_czas *c)
{
    uint64_t od = z->f.start + fat_gdzie(&z->f, klaster);
    uint8_t e[2 * FAT_WPIS];
    int r = k1_pisak_zera(&z->p, od, z->f.klaster);
    if (r != 0)
        return r;
    krotki_wpis(e, (const uint8_t *)".          ", FAT_ATR_FOLDER, klaster, 0, c);
    krotki_wpis(e + FAT_WPIS, (const uint8_t *)"..         ", FAT_ATR_FOLDER, rodzic, 0, c); /* 0: the root */
    return k1_pisak_pisz(&z->p, od, e, sizeof e);
}

/* The entries of a new name; the short one is `e`, given its short name here. */
static int wpisz(struct fat_zapis *z, uint32_t folder, const char *nazwa, uint8_t ostatni[FAT_WPIS], uint64_t *polozenie)
{
    uint8_t e[FAT_WPIS], kr[11];
    uint16_t u[K1_DOK_NAZWA];
    struct miejsca m;
    int n = k1_zap_utf16(nazwa, u, K1_DOK_NAZWA), czesci = (n + 12) / 13, r, cyfra = 0;
    for (uint32_t proba = 0; cyfra == 0; proba++) {
        if (proba == 8)
            return NOSNIK_BLAD_MIEJSCE;
        krotka(nazwa, proba, kr);
        memset(&m, 0, sizeof m);
        m.potrzeba = czesci + 1;
        if ((r = miejsce(z, folder, kr, &m)) != 0)
            return r;
        for (int i = 9; i >= 1; i--)
            cyfra = m.cyfry & 1u << i ? cyfra : i;
    }
    kr[7] = (uint8_t)('0' + cyfra);
    if (m.za != 0 && (r = k1_pisak_zera(&z->p, z->f.start + m.za, 1)) != 0)
        return r;
    for (int i = 0; i < czesci; i++) {
        czesc(e, u, n, czesci - i, fat_suma_krotkiej(kr));
        if ((r = k1_pisak_pisz(&z->p, z->f.start + m.gdzie[i], e, sizeof e)) != 0)
            return r;
    }
    memcpy(ostatni, kr, sizeof kr);
    ostatni[12] = 0; /* no "all in small letters" of the old name */
    *polozenie = m.gdzie[czesci];
    return k1_pisak_pisz(&z->p, z->f.start + *polozenie, ostatni, FAT_WPIS);
}

int fat_z_wpisz(struct fat_zapis *z, uint32_t folder, const char *nazwa, int jest_folder, uint32_t klaster, uint32_t rozmiar,
                const struct k1_zap_czas *c, uint64_t *polozenie)
{
    uint8_t e[FAT_WPIS];
    krotki_wpis(e, (const uint8_t *)"           ", jest_folder ? FAT_ATR_FOLDER : FAT_ATR_ARCHIWUM, klaster, rozmiar, c);
    return wpisz(z, folder, nazwa, e, polozenie);
}

/* ---- deleting ---- */

/* The clusters of a folder no entry names any more, and of everything in it. */
static int zwolnij_drzewo(struct fat_zapis *z, uint32_t klaster)
{
    static struct fat_spacer s[GLEBOKOSC];
    static uint32_t k[GLEBOKOSC];
    int n = 1, r = 0;
    k[0] = klaster;
    fat_spacer_od(&z->f, &s[0], klaster);
    for (uint32_t wpisow = 0; n > 0 && r == 0; wpisow++) {
        uint8_t e[FAT_WPIS];
        uint64_t pol;
        uint32_t p;
        if (wpisow == WPISOW_DRZEWA)
            return NOSNIK_BLAD_USZKODZONY;
        if (fat_spacer_wpis(&z->f, &s[n - 1], e, &pol) <= 0 || e[0] == 0) { /* its end, or as far as it can be read */
            r = fat_z_zwolnij(z, k[--n]);
            continue;
        }
        if (e[0] == FAT_USUNIETY || e[0] == '.' || (e[11] & FAT_ATR_ETYKIETA))
            continue;
        p = fat_wpis_klaster(&z->f, e);
        if (!poprawny(&z->f, p))
            continue;
        if ((e[11] & FAT_ATR_FOLDER) && n < GLEBOKOSC) {
            k[n] = p;
            fat_spacer_od(&z->f, &s[n++], p);
        } else {
            r = fat_z_zwolnij(z, p);
        }
    }
    return r;
}

/* The entry at `polozenie` (into `e`) and where the parts of its long name are; how many, or an error. */
static int znajdz(struct fat_zapis *z, uint32_t folder, uint64_t polozenie, uint8_t e[FAT_WPIS], uint64_t czesci[20])
{
    static struct fat_spacer s;
    uint64_t pol = 0;
    int n = 0, r;
    fat_spacer_od(&z->f, &s, folder);
    while ((r = fat_spacer_wpis(&z->f, &s, e, &pol)) > 0 && e[0] != 0 && pol != polozenie) {
        if (e[0] != FAT_USUNIETY && (e[11] & 0x3f) == FAT_ATR_DLUGA && (n == 0 || !(e[0] & 0x40)) && n < 20)
            czesci[n++] = pol;
        else if (e[0] != FAT_USUNIETY && (e[11] & 0x3f) == FAT_ATR_DLUGA && (e[0] & 0x40))
            czesci[0] = pol, n = 1; /* a new long name begins: the parts before belong to nothing */
        else
            n = 0;
    }
    if (r <= 0 || pol != polozenie || e[0] == 0 || e[0] == FAT_USUNIETY || e[0] == '.' || (e[11] & FAT_ATR_ETYKIETA))
        return r < 0 ? r : NOSNIK_BLAD_BRAK;
    return n;
}

/* An entry and the parts of its name are deleted ones. */
static int skresl(struct fat_zapis *z, uint64_t polozenie, const uint64_t *czesci, int n)
{
    static const uint8_t usuniety = FAT_USUNIETY;
    int r = 0;
    for (int i = 0; i < n && r == 0; i++)
        r = k1_pisak_pisz(&z->p, z->f.start + czesci[i], &usuniety, 1);
    if (r != 0 || (r = k1_pisak_pisz(&z->p, z->f.start + polozenie, &usuniety, 1)) != 0)
        return r;
    return k1_pisak_synchronizuj(&z->p);
}

int fat_z_nazwij(struct fat_zapis *z, uint32_t folder, uint64_t polozenie, const char *nazwa, uint64_t *nowe)
{
    uint64_t czesci[20];
    uint8_t e[FAT_WPIS];
    int n = znajdz(z, folder, polozenie, e, czesci), r;
    if (n < 0 || (r = wpisz(z, folder, nazwa, e, nowe)) != 0)
        return n < 0 ? n : r;
    return skresl(z, polozenie, czesci, n);
}

int fat_z_usun(struct fat_zapis *z, uint32_t folder, uint64_t polozenie)
{
    uint64_t czesci[20];
    uint8_t e[FAT_WPIS];
    int n = znajdz(z, folder, polozenie, e, czesci), r;
    uint32_t k;
    if (n < 0 || (r = skresl(z, polozenie, czesci, n)) != 0)
        return n < 0 ? n : r;
    k = fat_wpis_klaster(&z->f, e);
    if (!poprawny(&z->f, k))
        return 0;
    return e[11] & FAT_ATR_FOLDER ? zwolnij_drzewo(z, k) : fat_z_zwolnij(z, k);
}
