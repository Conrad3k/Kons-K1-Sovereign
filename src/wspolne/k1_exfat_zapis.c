/* K1 — writing onto exFAT. See k1_exfat_zapis.h.
 * Source of the rules: Microsoft "exFAT file system specification" (1.00): VolumeDirty in the boot sector (3.1.13), the
 * map of clusters (7.1), the table of capital letters (7.2), the set of entries of a file with its sum (6.3.3) and the sum of
 * its name (7.6.4). New files get a chain in the FAT (never NoFatChain): one way to write them, whatever is free.
 * The order is that of k1_fat_zapis.c: data and clusters before the entry that names them, when deleting the other way. */
#include "k1_exfat_zapis.h"

#include <string.h>

#include "k1_bajty.h"

#define T_MAPA 0x81
#define T_WIELKIE 0x82
#define W_UZYCIU 0x80       /* the bit of an entry's type a deleted one loses */
#define PRZYDZIELALNY 0x01  /* AllocationPossible */
#define ATR_ARCHIWUM 0x20
#define KONIEC_LANCUCHA 0xffffffffu
#define GLEBOKOSC 32
#define WPISOW_DRZEWA (1u << 22)
#define BRUDNY 0x02         /* VolumeDirty */

static int poprawny(const struct exfat *f, uint32_t k)
{
    return k >= 2 && k - 2 < f->klastrow;
}

static const struct exfat_plik *co(const struct exfat_miejsce *m) /* as the reader wants a folder */
{
    return m->rodzic != NULL ? &m->plik : NULL;
}

static int pisz(struct exfat_zapis *z, uint64_t od, const void *b, uint32_t n) /* `od` from the volume's start */
{
    return k1_pisak_pisz(&z->p, z->f.start + od, b, n);
}

/* ---- opening: the map and the capital letters ---- */

/* The map must be one piece on the stick (every formatting program makes it so). */
static int mapa_jest(struct exfat_zapis *z, uint32_t klaster, uint64_t bajty)
{
    uint64_t ile = (bajty + z->f.klaster - 1) / z->f.klaster;
    uint32_t k = klaster, nast;
    if (z->mapa.bajty != 0 || !poprawny(&z->f, k) || bajty < ((uint64_t)z->f.klastrow + 7) / 8 || ile > z->f.klastrow)
        return NOSNIK_BLAD_TYLKO;
    for (uint64_t i = 1; i < ile; i++, k = nast)
        if (exfat_nastepny(&z->f, k, &nast) != 0 || nast != k + 1)
            return NOSNIK_BLAD_TYLKO;
    z->mapa.od = z->f.start + exfat_gdzie(&z->f, klaster);
    z->mapa.bajty = ((uint64_t)z->f.klastrow + 7) / 8;
    z->mapa.kopii = 1;
    return 0;
}

struct wielkie {
    struct exfat_zapis *z;
    uint32_t suma, i;
    int skok, pol; /* 0xffff was read: a number of letters without capitals follows; half of a unit waits */
    uint8_t reszta;
};

static int wielkie_kawalek(void *ctx, const void *buf, uint32_t n)
{
    struct wielkie *w = ctx;
    const uint8_t *b = buf;
    for (uint32_t j = 0; j < n; j++) {
        uint32_t v;
        w->suma = ((w->suma & 1) << 31) + (w->suma >> 1) + b[j];
        if (!w->pol) {
            w->reszta = b[j];
            w->pol = 1;
            continue;
        }
        w->pol = 0;
        v = (uint32_t)w->reszta | (uint32_t)b[j] << 8;
        if (w->skok) {
            w->i += v;
            w->skok = 0;
        } else if (v == 0xffff && w->i != 0xffff) {
            w->skok = 1;
        } else if (w->i < 65536) {
            w->z->wielkie[w->i++] = (uint16_t)v;
        }
    }
    return 0;
}

static int wielkie_jest(struct exfat_zapis *z, const uint8_t *e)
{
    struct exfat_plik p = { k1_c32(e + 20), 0, k1_c64(e + 24), k1_c64(e + 24) };
    struct wielkie w = { z, 0, 0, 0, 0, 0 };
    int r;
    for (uint32_t i = 0; i < 65536; i++)
        z->wielkie[i] = (uint16_t)i;
    if (p.rozmiar == 0 || p.rozmiar > sizeof z->wielkie || p.rozmiar % 2 != 0)
        return NOSNIK_BLAD_TYLKO;
    if ((r = exfat_czytaj_od(&z->f, NULL, &p, 0, (uint32_t)p.rozmiar, wielkie_kawalek, &w)) != 0)
        return r;
    return w.suma == k1_c32(e + 4) ? 0 : NOSNIK_BLAD_TYLKO;
}

int exfat_z_otworz(struct exfat_zapis *z, const struct k1_pisak *p, uint64_t start)
{
    static struct exfat_spacer s;
    uint8_t b[512], e[EXFAT_WPIS];
    uint64_t pol;
    int r, wielkie = 0;
    memset(z, 0, sizeof *z);
    z->p = *p;
    if ((r = exfat_otworz_w(&z->f, &p->n, start)) != 0 || (r = k1_nosnik_czytaj(&p->n, start, b, sizeof b)) != 0)
        return r;
    if (b[110] != 1) /* two FATs, two maps (TexFAT) */
        return NOSNIK_BLAD_TYLKO;
    z->czysty = (k1_c16(b + 106) & BRUDNY) == 0;
    exfat_spacer_od(&z->f, &s, NULL);
    while ((r = exfat_spacer_wpis(&z->f, &s, e, &pol)) > 0 && e[0] != 0) {
        if (e[0] == T_MAPA && (r = mapa_jest(z, k1_c32(e + 20), k1_c64(e + 24))) != 0)
            return r;
        if (e[0] == T_WIELKIE && (r = wielkie_jest(z, e)) != 0)
            return r;
        wielkie |= e[0] == T_WIELKIE;
    }
    if (r < 0 || z->mapa.bajty == 0 || !wielkie)
        return r < 0 ? r : NOSNIK_BLAD_TYLKO;
    z->fat.od = start + z->f.fat_od;
    z->fat.bajty = ((uint64_t)z->f.klastrow + 2) * 4;
    z->fat.kopii = 1;
    z->szukaj = 2;
    return 0;
}

int exfat_z_trwa(struct exfat_zapis *z, int trwa)
{
    static const uint8_t nieznane = 0xff; /* PercentInUse: "not known" */
    uint8_t b[2];
    int r;
    if (!trwa && (r = k1_pisak_synchronizuj(&z->p)) != 0)
        return r;
    if (!z->czysty) /* it was left half done before us: not ours to say it is fine */
        return 0;
    if ((r = k1_nosnik_czytaj(&z->p.n, z->f.start + 106, b, 2)) != 0)
        return r;
    b[0] = (uint8_t)(trwa ? b[0] | BRUDNY : b[0] & ~BRUDNY);
    if ((r = pisz(z, 106, b, 2)) != 0 || (r = pisz(z, 112, &nieznane, 1)) != 0)
        return r;
    return k1_pisak_synchronizuj(&z->p);
}

/* ---- clusters ---- */

static int ustaw(struct exfat_zapis *z, uint32_t k, uint32_t v)
{
    uint8_t *w;
    int r = k1_tablica_daj(&z->p, &z->fat, (uint64_t)k * 4, 4, 1, &w);
    if (r == 0)
        k1_z32(w, v);
    return r;
}

/* The bit of cluster `k`: its value before in *bylo; set to `ma` (-1: only read). */
static int bit(struct exfat_zapis *z, uint32_t k, int ma, int *bylo)
{
    uint8_t *w, maska = (uint8_t)(1u << ((k - 2) % 8));
    int r = k1_tablica_daj(&z->p, &z->mapa, (k - 2) / 8, 1, ma >= 0, &w);
    if (r != 0)
        return r;
    *bylo = (*w & maska) != 0;
    if (ma >= 0)
        *w = (uint8_t)(ma ? *w | maska : *w & ~maska);
    return 0;
}

static int oddaj(struct exfat_zapis *z)
{
    int r = k1_tablica_oproznij(&z->p, &z->fat);
    z->f.bufor_jest = 0;
    return r != 0 ? r : k1_tablica_oproznij(&z->p, &z->mapa);
}

int exfat_z_przydziel(struct exfat_zapis *z, uint32_t ile, uint32_t *pierwszy)
{
    uint32_t poprz = 0, zostalo = ile;
    int r = 0, zajety;
    *pierwszy = 0;
    for (uint32_t i = 0; i < z->f.klastrow && zostalo > 0; i++) {
        uint32_t k = 2 + (z->szukaj - 2 + i) % z->f.klastrow;
        if ((r = bit(z, k, -1, &zajety)) != 0)
            break;
        if (zajety)
            continue;
        if ((r = ustaw(z, k, KONIEC_LANCUCHA)) != 0 || (r = bit(z, k, 1, &zajety)) != 0)
            break;
        *pierwszy = poprz == 0 ? k : *pierwszy;
        if (poprz != 0 && (r = ustaw(z, poprz, k)) != 0)
            break;
        poprz = k;
        zostalo--;
    }
    if (r == 0 && zostalo > 0)
        r = NOSNIK_BLAD_MIEJSCE;
    if (r != 0) {
        if (*pierwszy != 0)
            (void)exfat_z_zwolnij(z, &(struct exfat_plik){ *pierwszy, 0, 0, 0 });
        *pierwszy = 0;
        return r;
    }
    z->szukaj = poprz - 1 == z->f.klastrow ? 2 : poprz + 1;
    return oddaj(z);
}

int exfat_z_zwolnij(struct exfat_zapis *z, const struct exfat_plik *p)
{
    uint64_t ile = p->ciagly ? (p->rozmiar + z->f.klaster - 1) / z->f.klaster : z->f.klastrow;
    uint32_t k = p->klaster, nast;
    int r = oddaj(z), byl; /* the reader follows the chain on the stick */
    for (uint64_t i = 0; r == 0 && i < ile && poprawny(&z->f, k); i++, k = nast) {
        if ((r = bit(z, k, 0, &byl)) != 0)
            return r;
        if (!byl) /* free already: a damaged stick */
            break;
        nast = k + 1;
        if (!p->ciagly && exfat_nastepny(&z->f, k, &nast) != 0)
            break; /* a broken chain: what is behind it is lost anyway */
    }
    return r != 0 ? r : oddaj(z);
}

/* ---- names and sets of entries ---- */

int exfat_z_zajeta(struct exfat_zapis *z, const struct exfat_miejsce *folder, const char *nazwa, uint64_t oprocz)
{
    static struct exfat_spacer s;
    static struct exfat_zestaw zs;
    uint8_t e[EXFAT_WPIS];
    uint16_t u[K1_DOK_NAZWA], ich[255];
    uint64_t pol;
    int n = k1_zap_utf16(nazwa, u, K1_DOK_NAZWA), r;
    zs.ile = 0;
    exfat_spacer_od(&z->f, &s, co(folder));
    while ((r = exfat_spacer_wpis(&z->f, &s, e, &pol)) > 0 && e[0] != 0) {
        int i = 0;
        if (!exfat_zestaw_dodaj(&zs, e, pol) || zs.gdzie[0] == oprocz || exfat_zestaw_nazwa(&zs, ich) != n)
            continue;
        while (i < n && z->wielkie[u[i]] == z->wielkie[ich[i]])
            i++;
        if (i == n)
            return 1;
    }
    return r < 0 ? r : 0;
}

static uint16_t dodaj(uint16_t suma, uint8_t b)
{
    return (uint16_t)(((suma & 1) << 15) + (suma >> 1) + b);
}

/* The set's own sum, and all its entries to the stick. */
static int zapisz_zestaw(struct exfat_zapis *z, struct exfat_zestaw *zs)
{
    uint16_t suma = 0;
    int r = 0;
    for (int i = 0; i < zs->ile; i++)
        for (int j = 0; j < EXFAT_WPIS; j++)
            if (i > 0 || (j != 2 && j != 3))
                suma = dodaj(suma, zs->e[i][j]);
    k1_z16(zs->e[0] + 2, suma);
    for (int i = 0; i < zs->ile && r == 0; i++)
        r = pisz(z, zs->gdzie[i], zs->e[i], EXFAT_WPIS);
    return r;
}

/* The set of entries at `polozenie` of a folder: 0, or an error (BRAK: there is none). */
static int znajdz(struct exfat_zapis *z, const struct exfat_miejsce *folder, uint64_t polozenie, struct exfat_zestaw *zs)
{
    static struct exfat_spacer s;
    uint8_t e[EXFAT_WPIS];
    uint64_t pol;
    int r;
    zs->ile = 0;
    exfat_spacer_od(&z->f, &s, co(folder));
    while ((r = exfat_spacer_wpis(&z->f, &s, e, &pol)) > 0 && e[0] != 0)
        if (exfat_zestaw_dodaj(zs, e, pol) && zs->gdzie[0] == polozenie)
            return zs->e[1][0] == EXFAT_T_STRUMIEN ? 0 : NOSNIK_BLAD_USZKODZONY;
    return r < 0 ? r : NOSNIK_BLAD_BRAK;
}

/* The set gets the name (its file and stream entries stay as they are but for that). */
static void nazwij(const struct exfat_zapis *z, struct exfat_zestaw *zs, const char *nazwa)
{
    uint16_t u[K1_DOK_NAZWA], suma = 0;
    int n = k1_zap_utf16(nazwa, u, K1_DOK_NAZWA);
    zs->ile = 2 + (n + 14) / 15; /* at most 11: a K1 name has up to 127 characters, 15 in an entry */
    memset(zs->e[2], 0, sizeof zs->e - 2 * sizeof zs->e[0]);
    zs->e[0][1] = (uint8_t)(zs->ile - 1);
    zs->e[1][3] = (uint8_t)n;
    for (int i = 0; i < n; i++) {
        uint16_t w = z->wielkie[u[i]];
        zs->e[2 + i / 15][0] = EXFAT_T_NAZWA;
        k1_z16(zs->e[2 + i / 15] + 2 + 2 * (i % 15), u[i]);
        suma = dodaj(dodaj(suma, (uint8_t)w), (uint8_t)(w >> 8));
    }
    k1_z16(zs->e[1] + 4, suma);
}

static void nowy_zestaw(const struct exfat_zapis *z, struct exfat_zestaw *zs, const char *nazwa, int jest_folder,
                        uint32_t klaster, uint64_t rozmiar, const struct k1_zap_czas *c)
{
    uint8_t *p = zs->e[0], *s = zs->e[1];
    memset(zs, 0, sizeof *zs);
    p[0] = EXFAT_T_PLIK;
    k1_z16(p + 4, jest_folder ? EXFAT_ATR_FOLDER : ATR_ARCHIWUM);
    for (int i = 0; i < 3; i++) { /* made, changed, opened */
        k1_z16(p + 8 + 4 * i, c->t);
        k1_z16(p + 10 + 4 * i, c->d);
        p[22 + i] = c->strefa;
    }
    s[0] = EXFAT_T_STRUMIEN;
    s[1] = PRZYDZIELALNY;
    k1_z64(s + 8, rozmiar);
    k1_z32(s + 20, klaster);
    k1_z64(s + 24, rozmiar);
    nazwij(z, zs, nazwa);
}

/* ---- a new entry ---- */

/* The folder gets one more cluster `k` after `ostatni`; one written without a chain (NoFatChain) gets its chain now. */
static int dolacz(struct exfat_zapis *z, struct exfat_miejsce *m, uint32_t ostatni, uint32_t k)
{
    static struct exfat_zestaw zs;
    int r;
    if (m->rodzic != NULL && m->plik.ciagly)
        for (uint32_t i = m->plik.klaster; i < ostatni; i++)
            if ((r = ustaw(z, i, i + 1)) != 0)
                return r;
    if ((r = ustaw(z, ostatni, k)) != 0 || (r = oddaj(z)) != 0 || (r = k1_pisak_synchronizuj(&z->p)) != 0)
        return r;
    if (m->rodzic == NULL)
        return 0;
    if ((r = znajdz(z, m->rodzic, m->polozenie, &zs)) != 0)
        return r;
    m->plik.ciagly = 0;
    m->plik.rozmiar += z->f.klaster;
    m->plik.zapisane = m->plik.rozmiar;
    zs.e[1][1] &= (uint8_t)~EXFAT_CIAGLY;
    k1_z64(zs.e[1] + 8, m->plik.rozmiar);
    k1_z64(zs.e[1] + 24, m->plik.rozmiar);
    return zapisz_zestaw(z, &zs);
}

static int powieksz(struct exfat_zapis *z, struct exfat_miejsce *m, uint32_t ostatni, struct exfat_zestaw *zs, int n)
{
    uint32_t k;
    int r;
    if (m->rodzic != NULL && m->plik.rozmiar + z->f.klaster > EXFAT_FOLDER_MAKS)
        return NOSNIK_BLAD_MIEJSCE;
    if ((r = exfat_z_przydziel(z, 1, &k)) != 0)
        return r;
    if ((r = exfat_z_pusty_folder(z, k)) != 0 || (r = dolacz(z, m, ostatni, k)) != 0)
        return r; /* the cluster is lost at most: the volume stays marked as being changed */
    for (int i = 0; n < zs->ile; i++)
        zs->gdzie[n++] = exfat_gdzie(&z->f, k) + (uint64_t)i * EXFAT_WPIS;
    return 0;
}

/* Where the entries of the set go (zs->gdzie): free ones one after another; the folder grows when it has none. */
static int miejsce(struct exfat_zapis *z, struct exfat_miejsce *m, struct exfat_zestaw *zs)
{
    static struct exfat_spacer s;
    static const uint8_t zero = 0;
    uint8_t e[EXFAT_WPIS];
    uint64_t pol;
    int n = 0, za_koncem = 0, r;
    exfat_spacer_od(&z->f, &s, co(m));
    while ((r = exfat_spacer_wpis(&z->f, &s, e, &pol)) > 0) {
        if (n == zs->ile) /* the entry after them ends the folder, if they were behind its end */
            return za_koncem ? pisz(z, pol, &zero, 1) : 0;
        za_koncem |= e[0] == 0;
        if (za_koncem || !(e[0] & W_UZYCIU))
            zs->gdzie[n++] = pol;
        else
            n = 0;
    }
    return r < 0 || n == zs->ile ? r : powieksz(z, m, s.ostatni, zs, n);
}

int exfat_z_pusty_folder(struct exfat_zapis *z, uint32_t klaster)
{
    return k1_pisak_zera(&z->p, z->f.start + exfat_gdzie(&z->f, klaster), z->f.klaster);
}

int exfat_z_wpisz(struct exfat_zapis *z, struct exfat_miejsce *folder, const char *nazwa, int jest_folder, uint32_t klaster,
                  uint64_t rozmiar, const struct k1_zap_czas *c, uint64_t *polozenie)
{
    static struct exfat_zestaw zs;
    int r;
    nowy_zestaw(z, &zs, nazwa, jest_folder, klaster, rozmiar, c);
    if ((r = miejsce(z, folder, &zs)) != 0)
        return r;
    *polozenie = zs.gdzie[0];
    return zapisz_zestaw(z, &zs);
}

/* ---- deleting ---- */

/* The clusters of a folder no entry names any more, and of everything in it. */
static int zwolnij_drzewo(struct exfat_zapis *z, const struct exfat_plik *folder)
{
    static struct exfat_spacer s[GLEBOKOSC];
    static struct exfat_plik p[GLEBOKOSC];
    static struct exfat_zestaw zs;
    int n = 1, r = 0;
    p[0] = *folder;
    exfat_spacer_od(&z->f, &s[0], folder);
    zs.ile = 0;
    for (uint32_t wpisow = 0; n > 0 && r == 0; wpisow++) {
        uint8_t e[EXFAT_WPIS];
        struct exfat_plik t;
        uint64_t pol;
        if (wpisow == WPISOW_DRZEWA)
            return NOSNIK_BLAD_USZKODZONY;
        if (exfat_spacer_wpis(&z->f, &s[n - 1], e, &pol) <= 0 || e[0] == 0) { /* its end, or as far as it can be read */
            r = exfat_z_zwolnij(z, &p[--n]);
            zs.ile = 0;
            continue;
        }
        if (!exfat_zestaw_dodaj(&zs, e, pol) || zs.e[1][0] != EXFAT_T_STRUMIEN)
            continue;
        t = exfat_zestaw_plik(&zs);
        if (!poprawny(&z->f, t.klaster) || t.rozmiar == 0)
            continue;
        if ((k1_c16(zs.e[0] + 4) & EXFAT_ATR_FOLDER) && n < GLEBOKOSC) {
            p[n] = t;
            exfat_spacer_od(&z->f, &s[n++], &t);
        } else {
            r = exfat_z_zwolnij(z, &t);
        }
    }
    return r;
}

static int skresl(struct exfat_zapis *z, const struct exfat_zestaw *zs)
{
    int r = 0;
    for (int i = zs->ile - 1; i >= 0 && r == 0; i--) { /* the file's own entry last: without its parts it is none */
        uint8_t t = zs->e[i][0] & (uint8_t)~W_UZYCIU;
        r = pisz(z, zs->gdzie[i], &t, 1);
    }
    return r != 0 ? r : k1_pisak_synchronizuj(&z->p);
}

int exfat_z_nazwij(struct exfat_zapis *z, struct exfat_miejsce *folder, uint64_t polozenie, const char *nazwa, uint64_t *nowe)
{
    static struct exfat_zestaw stary, nowy;
    int r = znajdz(z, folder, polozenie, &stary);
    if (r != 0)
        return r;
    nowy = stary;
    nazwij(z, &nowy, nazwa);
    if ((r = miejsce(z, folder, &nowy)) != 0 || (r = zapisz_zestaw(z, &nowy)) != 0)
        return r;
    *nowe = nowy.gdzie[0];
    return skresl(z, &stary);
}

int exfat_z_usun(struct exfat_zapis *z, const struct exfat_miejsce *folder, uint64_t polozenie)
{
    static struct exfat_zestaw zs;
    struct exfat_plik p;
    int r = znajdz(z, folder, polozenie, &zs);
    if (r != 0 || (r = skresl(z, &zs)) != 0)
        return r;
    p = exfat_zestaw_plik(&zs);
    if (!poprawny(&z->f, p.klaster) || p.rozmiar == 0)
        return 0;
    return k1_c16(zs.e[0] + 4) & EXFAT_ATR_FOLDER ? zwolnij_drzewo(z, &p) : exfat_z_zwolnij(z, &p);
}
