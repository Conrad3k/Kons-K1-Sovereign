/* K1 — what K1 changes on a USB stick. See k1_zapis.h. */
#include "k1_zapis.h"

#include <string.h>
#include <strings.h>

#include "k1_czas.h"
#include "k1_ntfs.h"

struct k1_zap_czas k1_zap_czas_z(int64_t utc)
{
    struct k1_data d;
    int odstep = k1_czas_lokalny(utc < 315532800 ? 315532800 : utc, &d); /* 1980: neither knows an earlier time */
    if (d.rok < 1980) { /* negative UTC offset near 1980-01-01 00:00 UTC */
        d.rok = 1980;
        d.miesiac = 1;
        d.dzien = 1;
        d.godzina = d.minuta = d.sekunda = 0;
    }
    if (d.rok > 2107)
        d.rok = 2107;
    return (struct k1_zap_czas){ (uint16_t)(d.godzina << 11 | d.minuta << 5 | d.sekunda / 2),
                                 (uint16_t)((d.rok - 1980) << 9 | d.miesiac << 5 | d.dzien),
                                 (uint8_t)(0x80u | ((unsigned)(odstep / 15) & 0x7fu)) };
}

/* ---- opening ---- */

struct szukanie {
    struct k1_zapis *z;
    const struct k1_pisak *p;
};

static int proba(void *ctx, uint64_t start)
{
    static struct ntfs n; /* which it is, no more: K1 only reads it */
    struct szukanie *s = ctx;
    int r = fat_z_otworz(&s->z->u.fat, s->p, start);
    if (r == 0)
        s->z->rodzaj = s->z->u.fat.f.typ;
    if (r != NOSNIK_BLAD_FORMAT)
        return r;
    if ((r = exfat_z_otworz(&s->z->u.exfat, s->p, start)) == 0)
        s->z->rodzaj = K1_WOL_EXFAT;
    if (r != NOSNIK_BLAD_FORMAT)
        return r;
    r = ntfs_otworz_w(&n, &s->p->n, start);
    return r == 0 ? NOSNIK_BLAD_TYLKO : r;
}

int k1_zapis_otworz(struct k1_zapis *z, const struct k1_pisak *p)
{
    struct szukanie s = { z, p };
    memset(z, 0, sizeof *z);
    return k1_partycje_kazda(&p->n, proba, &s);
}

static int fat(const struct k1_zapis *z)
{
    return z->rodzaj != K1_WOL_EXFAT;
}

static const struct k1_pisak *pisak(const struct k1_zapis *z)
{
    return fat(z) ? &z->u.fat.p : &z->u.exfat.p;
}

/* An error that is the stick's leaves the volume marked. */
static int wynik(struct k1_zapis *z, int r)
{
    z->zepsuty |= r == NOSNIK_BLAD_ODCZYT || r == NOSNIK_BLAD_ZAPIS || r == NOSNIK_BLAD_USZKODZONY;
    return r;
}

static int zacznij(struct k1_zapis *z)
{
    int r;
    if (z->trwa)
        return 0;
    if ((r = fat(z) ? fat_z_trwa(&z->u.fat, 1) : exfat_z_trwa(&z->u.exfat, 1)) == 0)
        z->trwa = 1;
    return r;
}

int k1_zapis_zamknij(struct k1_zapis *z)
{
    if (z->plik.jest)
        k1_zapis_porzuc(z);
    if (!z->trwa || z->zepsuty)
        return z->trwa ? k1_pisak_synchronizuj(pisak(z)) : 0;
    z->trwa = 0;
    return fat(z) ? fat_z_trwa(&z->u.fat, 0) : exfat_z_trwa(&z->u.exfat, 0);
}

/* ---- the way to a folder ---- */

struct krok {
    uint64_t szukane;
    struct exfat_plik plik;
    int jest;
};

static int krok_fat(void *ctx, const struct fat_wpis *w)
{
    struct krok *k = ctx;
    if (!w->folder || w->polozenie != k->szukane)
        return 0;
    k->plik = (struct exfat_plik){ w->klaster, 0, 0, 0 };
    return k->jest = 1;
}

static int krok_exfat(void *ctx, const struct exfat_wpis *w)
{
    struct krok *k = ctx;
    if (!w->folder || w->polozenie != k->szukane)
        return 0;
    k->plik = w->plik;
    return k->jest = 1;
}

/* z->droga[0..poziom]: the main folder, then the `n` folders of the way. */
static int idz(struct k1_zapis *z, const uint64_t *droga, int n)
{
    memset(&z->droga[0], 0, sizeof z->droga[0]);
    z->poziom = 0;
    if (n < 0 || n > K1_PEN_GLEBOKOSC)
        return NOSNIK_BLAD_BRAK;
    for (int i = 0; i < n; i++) {
        struct exfat_miejsce *m = &z->droga[i];
        struct krok k = { droga[i], { 0, 0, 0, 0 }, 0 };
        int r = fat(z) ? fat_folder(&z->u.fat.f, m->plik.klaster, krok_fat, &k)
                       : exfat_folder(&z->u.exfat.f, i > 0 ? &m->plik : NULL, krok_exfat, &k);
        if (r != 0 || !k.jest)
            return r != 0 ? r : NOSNIK_BLAD_BRAK;
        z->droga[i + 1] = (struct exfat_miejsce){ k.plik, droga[i], m };
        z->poziom = i + 1;
    }
    return 0;
}

static uint32_t klaster_folderu(const struct k1_zapis *z) /* FAT: 0 the main one */
{
    return z->droga[z->poziom].plik.klaster;
}

/* ---- new entries ---- */

static int zajeta(void *ctx, const char *nazwa)
{
    struct k1_zapis *z = ctx;
    return fat(z) ? fat_z_zajeta(&z->u.fat, klaster_folderu(z), nazwa, 0)
                  : exfat_z_zajeta(&z->u.exfat, &z->droga[z->poziom], nazwa, 0);
}

/* Every name K1 has is one Windows takes too, but for its devices: "CON", "nul.txt", "COM1"… — a file it could neither open
 * nor delete. Such a name gets a "_": "nul_.txt". 0, or -1: not a name of K1. */
static int nazwa_na_nosnik(const char *nazwa, char out[K1_DOK_NAZWA])
{
    static const char urzadzenia[][4] = { "CON", "PRN", "AUX", "NUL", "COM", "LPT" };
    size_t n = strnlen(nazwa, K1_DOK_NAZWA), rdzen = strcspn(nazwa, ".");
    if (!k1_dok_nazwa_poprawna(nazwa, n))
        return -1;
    memcpy(out, nazwa, n + 1);
    while (rdzen > 0 && nazwa[rdzen - 1] == ' ')
        rdzen--;
    for (size_t i = 0; i < sizeof urzadzenia / sizeof *urzadzenia; i++)
        if (rdzen == (i < 4 ? 3 : 4) && strncasecmp(nazwa, urzadzenia[i], 3) == 0 &&
            (i < 4 || (nazwa[3] >= '0' && nazwa[3] <= '9'))) {
            if (n + 1 >= K1_DOK_NAZWA)
                return -1;
            memmove(out + rdzen + 1, out + rdzen, n + 1 - rdzen);
            out[rdzen] = '_';
        }
    return 0;
}

/* The folder found, a free name for `nazwa` in it, the volume marked. */
static int przygotuj(struct k1_zapis *z, const uint64_t *droga, int n, const char *nazwa, char out[K1_DOK_NAZWA])
{
    char moja[K1_DOK_NAZWA];
    int r;
    if (z->plik.jest || nazwa_na_nosnik(nazwa, moja) != 0)
        return NOSNIK_BLAD_BRAK;
    if ((r = idz(z, droga, n)) != 0 || (r = k1_dok_nazwa_wolna(moja, 1000, zajeta, z, out)) != 0)
        return r > 0 ? NOSNIK_BLAD_MIEJSCE : r;
    return zacznij(z);
}

static int przydziel(struct k1_zapis *z, uint32_t ile, uint32_t *k)
{
    return fat(z) ? fat_z_przydziel(&z->u.fat, ile, k) : exfat_z_przydziel(&z->u.exfat, ile, k);
}

static void zwolnij(struct k1_zapis *z, uint32_t k)
{
    if (k != 0)
        (void)(fat(z) ? fat_z_zwolnij(&z->u.fat, k) : exfat_z_zwolnij(&z->u.exfat, &(struct exfat_plik){ k, 0, 0, 0 }));
}

/* The entry, once all it names is on the stick; without room for it nothing is kept. */
static int wpisz(struct k1_zapis *z, const char *nazwa, int folder, uint32_t klaster, uint64_t rozmiar,
                 const struct k1_zap_czas *c)
{
    int r = k1_pisak_synchronizuj(pisak(z));
    if (r == 0)
        r = fat(z) ? fat_z_wpisz(&z->u.fat, klaster_folderu(z), nazwa, folder, klaster, folder ? 0 : (uint32_t)rozmiar, c,
                                 &z->polozenie)
                   : exfat_z_wpisz(&z->u.exfat, &z->droga[z->poziom], nazwa, folder, klaster, rozmiar, c, &z->polozenie);
    if (r == NOSNIK_BLAD_MIEJSCE)
        zwolnij(z, klaster);
    return r != 0 ? r : k1_pisak_synchronizuj(pisak(z));
}

int k1_zapis_folder(struct k1_zapis *z, const uint64_t *droga, int n, const char *nazwa, int64_t czas)
{
    struct k1_zap_czas c = k1_zap_czas_z(czas);
    char wolna[K1_DOK_NAZWA];
    uint32_t k;
    int r = przygotuj(z, droga, n, nazwa, wolna);
    if (r != 0 || (r = przydziel(z, 1, &k)) != 0)
        return wynik(z, r);
    r = fat(z) ? fat_z_pusty_folder(&z->u.fat, k, klaster_folderu(z), &c) : exfat_z_pusty_folder(&z->u.exfat, k);
    if (r == 0)
        r = wpisz(z, wolna, 1, k, fat(z) ? 0 : z->u.exfat.f.klaster, &c);
    return wynik(z, r);
}

static uint32_t klaster_bajty(const struct k1_zapis *z)
{
    return fat(z) ? z->u.fat.f.klaster : z->u.exfat.f.klaster;
}

int k1_zapis_plik(struct k1_zapis *z, const uint64_t *droga, int n, const char *nazwa, uint64_t rozmiar, int64_t czas)
{
    uint64_t ile = rozmiar / klaster_bajty(z) + (rozmiar % klaster_bajty(z) != 0);
    char wolna[K1_DOK_NAZWA];
    int r;
    if (fat(z) && rozmiar > UINT32_MAX)
        return NOSNIK_BLAD_DUZY;
    if ((r = przygotuj(z, droga, n, nazwa, wolna)) != 0)
        return wynik(z, r);
    if (ile > UINT32_MAX)
        return NOSNIK_BLAD_MIEJSCE;
    memset(&z->plik, 0, sizeof z->plik);
    z->plik.rozmiar = rozmiar;
    z->plik.czas = k1_zap_czas_z(czas);
    memcpy(z->plik.nazwa, wolna, sizeof wolna);
    if (rozmiar == 0)
        return wynik(z, wpisz(z, wolna, 0, 0, 0, &z->plik.czas));
    if ((r = przydziel(z, (uint32_t)ile, &z->plik.pierwszy)) != 0)
        return wynik(z, r);
    z->plik.klaster = z->plik.pierwszy;
    z->plik.jest = 1;
    return 0;
}

/* `n` bytes into the clusters of the file, from where the last ones ended. */
static int do_klastrow(struct k1_zapis *z, const uint8_t *b, uint32_t n)
{
    uint32_t kl = klaster_bajty(z);
    while (n > 0) {
        uint32_t ile;
        int r;
        if (z->plik.w == kl) {
            uint32_t k = z->plik.klaster;
            if ((r = fat(z) ? fat_nastepny(&z->u.fat.f, k, &z->plik.klaster) : exfat_nastepny(&z->u.exfat.f, k, &z->plik.klaster)) != 0)
                return r;
            if (z->plik.klaster == 0)
                return NOSNIK_BLAD_USZKODZONY; /* not possible: the chain was made for the whole file */
            z->plik.w = 0;
        }
        ile = n < kl - z->plik.w ? n : kl - z->plik.w;
        r = k1_pisak_pisz(pisak(z), (fat(z) ? z->u.fat.f.start + fat_gdzie(&z->u.fat.f, z->plik.klaster)
                                            : z->u.exfat.f.start + exfat_gdzie(&z->u.exfat.f, z->plik.klaster)) + z->plik.w, b, ile);
        if (r != 0)
            return r;
        b += ile;
        n -= ile;
        z->plik.w += ile;
        z->plik.zapisane += ile;
    }
    return 0;
}

int k1_zapis_dopisz(struct k1_zapis *z, const void *buf, uint32_t n)
{
    int r;
    if (!z->plik.jest || n > z->plik.rozmiar - z->plik.zapisane)
        return NOSNIK_BLAD_BRAK;
    r = do_klastrow(z, buf, n);
    if (r == 0 && z->plik.zapisane == z->plik.rozmiar) {
        z->plik.jest = 0;
        r = wpisz(z, z->plik.nazwa, 0, z->plik.pierwszy, z->plik.rozmiar, &z->plik.czas);
    } else if (r != 0) {
        k1_zapis_porzuc(z);
    }
    return wynik(z, r);
}

void k1_zapis_porzuc(struct k1_zapis *z)
{
    if (z->plik.jest)
        zwolnij(z, z->plik.pierwszy);
    z->plik.jest = 0;
}

int k1_zapis_nazwij(struct k1_zapis *z, const uint64_t *droga, int n, const char *nazwa)
{
    char moja[K1_DOK_NAZWA];
    int r;
    if (n < 1 || z->plik.jest || nazwa_na_nosnik(nazwa, moja) != 0)
        return NOSNIK_BLAD_BRAK;
    if ((r = idz(z, droga, n - 1)) != 0)
        return wynik(z, r);
    r = fat(z) ? fat_z_zajeta(&z->u.fat, klaster_folderu(z), moja, droga[n - 1])
               : exfat_z_zajeta(&z->u.exfat, &z->droga[z->poziom], moja, droga[n - 1]);
    if (r != 0 || (r = zacznij(z)) != 0)
        return r > 0 ? NOSNIK_BLAD_ZAJETA : wynik(z, r);
    return wynik(z, fat(z) ? fat_z_nazwij(&z->u.fat, klaster_folderu(z), droga[n - 1], moja, &z->polozenie)
                           : exfat_z_nazwij(&z->u.exfat, &z->droga[z->poziom], droga[n - 1], moja, &z->polozenie));
}

int k1_zapis_usun(struct k1_zapis *z, const uint64_t *droga, int n)
{
    int r;
    if (n < 1 || z->plik.jest)
        return NOSNIK_BLAD_BRAK;
    if ((r = idz(z, droga, n - 1)) != 0 || (r = zacznij(z)) != 0)
        return wynik(z, r);
    r = fat(z) ? fat_z_usun(&z->u.fat, klaster_folderu(z), droga[n - 1])
               : exfat_z_usun(&z->u.exfat, &z->droga[z->poziom], droga[n - 1]);
    return wynik(z, r != 0 ? r : k1_pisak_synchronizuj(pisak(z)));
}
