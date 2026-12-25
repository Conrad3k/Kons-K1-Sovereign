/* K1 — the exFAT file system of a USB stick, read only. See k1_exfat.h.
 * Source of the rules: Microsoft "exFAT file system specification" (1.00): the boot sector (3.1), the FAT (4.1), the
 * folders' entries (6, 7): 0x85 a file, 0xC0 its stream (bit 1 of the flags: NoFatChain), 0xC1 parts of its name, 0x83 the
 * label; an entry of type 0 ends the folder. */
#include "k1_exfat.h"

#include <string.h>

#include "k1_bajty.h"
#include "k1_fat.h"

#define ATR_UKRYTY 0x02
#define ATR_SYSTEMOWY 0x04
#define T_ETYKIETA 0x83
#define KAWALEK (64u << 10)

static uint8_t kawalek[KAWALEK];

static int czytaj(struct exfat *f, uint64_t od, void *buf, uint32_t n) /* `od` from the volume's start */
{
    return od > UINT64_MAX - f->start ? NOSNIK_BLAD_USZKODZONY : k1_nosnik_czytaj(&f->n, f->start + od, buf, n);
}

static int poprawny(const struct exfat *f, uint32_t k)
{
    return k >= 2 && k - 2 < f->klastrow;
}

int exfat_otworz_w(struct exfat *f, const struct k1_nosnik *n, uint64_t start)
{
    uint8_t b[512];
    uint32_t fat_od, fat_dl, dane_od, ps, pk;
    int r;
    memset(f, 0, sizeof *f);
    f->n = *n;
    if ((r = k1_nosnik_czytaj(n, start, b, sizeof b)) != 0)
        return r == NOSNIK_BLAD_ODCZYT ? r : NOSNIK_BLAD_FORMAT;
    ps = b[108];
    pk = b[109];
    if (b[0] != 0xeb || memcmp(b + 3, "EXFAT   ", 8) != 0 || !k1_same_zera(b + 11, 53) || b[510] != 0x55 || b[511] != 0xaa ||
        ps < 9 || ps > 12 || pk > 25 - ps || b[110] < 1 || b[110] > 2)
        return NOSNIK_BLAD_FORMAT;
    fat_od = k1_c32(b + 80);
    fat_dl = k1_c32(b + 84);
    dane_od = k1_c32(b + 88);
    f->start = start;
    f->sektor = 1u << ps;
    f->klaster = 1u << (ps + pk);
    f->klastrow = k1_c32(b + 92);
    f->korzen = k1_c32(b + 96);
    if (b[110] == 2 && (k1_c16(b + 106) & 1)) /* two FATs (TexFAT): the second is the active one */
        fat_od += fat_dl;
    f->fat_od = (uint64_t)fat_od * f->sektor;
    f->dane_od = (uint64_t)dane_od * f->sektor;
    if (fat_od < 24 || f->klastrow == 0 || f->klastrow > 0xfffffff5u ||
        ((uint64_t)f->klastrow + 2) * 4 > (uint64_t)fat_dl * f->sektor || (uint64_t)fat_od + fat_dl > dane_od ||
        !poprawny(f, f->korzen) || f->dane_od > n->rozmiar - start)
        return NOSNIK_BLAD_FORMAT;
    return 0;
}

uint64_t exfat_gdzie(const struct exfat *f, uint32_t k)
{
    return f->dane_od + (uint64_t)(k - 2) * f->klaster;
}

int exfat_nastepny(struct exfat *f, uint32_t k, uint32_t *nast)
{
    uint64_t od = f->fat_od + (uint64_t)k * 4, blok = od - od % f->sektor;
    uint32_t v;
    int r;
    *nast = 0;
    if (!poprawny(f, k))
        return NOSNIK_BLAD_USZKODZONY;
    if (!f->bufor_jest || f->bufor_od != blok) {
        f->bufor_jest = 0;
        if ((r = czytaj(f, blok, f->bufor, f->sektor)) != 0)
            return r;
        f->bufor_od = blok;
        f->bufor_jest = 1;
    }
    v = k1_c32(f->bufor + (od - blok));
    if (v == 0xffffffffu)
        return 0;
    if (!poprawny(f, v)) /* free, bad, or beyond the volume */
        return NOSNIK_BLAD_USZKODZONY;
    *nast = v;
    return 0;
}

/* The cluster after `k` of `p`: by the FAT, or simply the next one. */
static int dalej(struct exfat *f, const struct exfat_plik *p, uint32_t k, uint32_t *nast)
{
    if (!p->ciagly)
        return exfat_nastepny(f, k, nast);
    *nast = k + 1;
    return poprawny(f, k + 1) ? 0 : NOSNIK_BLAD_USZKODZONY;
}

/* ---- folders ---- */

void exfat_spacer_od(struct exfat *f, struct exfat_spacer *s, const struct exfat_plik *folder)
{
    memset(s, 0, sizeof *s);
    if (folder != NULL)
        s->folder = *folder;
    else
        s->folder.klaster = f->korzen;
    s->klaster = s->folder.klaster;
}

int exfat_spacer_wpis(struct exfat *f, struct exfat_spacer *s, uint8_t e[EXFAT_WPIS], uint64_t *polozenie)
{
    uint64_t gdzie, blok;
    int r;
    if (s->klaster == 0 || (s->folder.rozmiar != 0 && s->od >= s->folder.rozmiar))
        return 0;
    if (!poprawny(f, s->klaster) || s->od >= EXFAT_FOLDER_MAKS)
        return NOSNIK_BLAD_USZKODZONY;
    gdzie = exfat_gdzie(f, s->klaster) + s->w;
    blok = gdzie - gdzie % f->sektor;
    if (!s->blok_jest || s->blok_od != blok) {
        s->blok_jest = 0;
        if ((r = czytaj(f, blok, s->blok, f->sektor)) != 0)
            return r;
        s->blok_od = blok;
        s->blok_jest = 1;
    }
    memcpy(e, s->blok + (gdzie - blok), EXFAT_WPIS);
    *polozenie = gdzie;
    s->od += EXFAT_WPIS;
    s->w += EXFAT_WPIS;
    s->ostatni = s->klaster;
    if (s->w == f->klaster) {
        s->w = 0;
        if (++s->krokow > f->klastrow)
            return NOSNIK_BLAD_USZKODZONY; /* a loop in the chain */
        if (s->folder.rozmiar != 0 && s->od >= s->folder.rozmiar)
            s->klaster = 0;
        else if ((r = dalej(f, &s->folder, s->klaster, &s->klaster)) != 0)
            return r;
    }
    return 1;
}

int exfat_zestaw_dodaj(struct exfat_zestaw *z, const uint8_t e[EXFAT_WPIS], uint64_t polozenie)
{
    if (z->ile != 0 && z->n == z->ile) /* the one before was whole */
        z->ile = 0;
    if (e[0] == EXFAT_T_PLIK) {
        z->n = 0;
        z->ile = e[1] + 1;
    } else if (z->ile == 0 || (e[0] & 0xc0) != 0xc0) { /* a deleted entry, the label, the bitmap… */
        z->ile = 0;
        return 0;
    }
    if (z->ile < 3 || z->ile > EXFAT_ZESTAW_MAKS) {
        z->ile = 0;
        return 0;
    }
    z->gdzie[z->n] = polozenie;
    memcpy(z->e[z->n++], e, EXFAT_WPIS);
    return z->n == z->ile;
}

int exfat_zestaw_nazwa(const struct exfat_zestaw *z, uint16_t nazwa[255])
{
    int znakow = z->e[1][3];
    if (z->e[1][0] != EXFAT_T_STRUMIEN || znakow == 0 || z->ile < 2 + (znakow + 14) / 15)
        return -1;
    for (int i = 0; i < znakow; i++) {
        const uint8_t *c = z->e[2 + i / 15];
        if (c[0] != EXFAT_T_NAZWA)
            return -1;
        nazwa[i] = k1_c16(c + 2 + 2 * (i % 15));
    }
    return znakow;
}

struct exfat_plik exfat_zestaw_plik(const struct exfat_zestaw *z)
{
    const uint8_t *s = z->e[1];
    return (struct exfat_plik){ k1_c32(s + 20), (s[1] & EXFAT_CIAGLY) != 0, k1_c64(s + 24), k1_c64(s + 8) };
}

/* A whole set into `w`: 0 when it is to be shown (not hidden, not of the system, with its stream and name). */
static int z_zestawu(const struct exfat *f, const struct exfat_zestaw *z, struct exfat_wpis *w)
{
    const uint8_t *p = z->e[0];
    uint16_t atr = k1_c16(p + 4), nazwa[255];
    int znakow, przes = (int8_t)(p[23] << 1) / 2; /* the offset from UTC: 7 bits with a sign, quarters of an hour */
    memset(w, 0, sizeof *w);
    if ((atr & (ATR_UKRYTY | ATR_SYSTEMOWY)) || (znakow = exfat_zestaw_nazwa(z, nazwa)) < 0)
        return -1;
    w->polozenie = z->gdzie[0];
    w->folder = (atr & EXFAT_ATR_FOLDER) != 0;
    w->plik = exfat_zestaw_plik(z);
    w->czas = fat_czas(k1_c16(p + 12), k1_c16(p + 14));
    if (w->czas != 0 && (p[23] & 0x80)) {
        w->czas -= przes * 900;
        w->czas_utc = 1;
    }
    fat_nazwa_dluga(nazwa, znakow, w->nazwa);
    if (w->nazwa[0] == '.') /* ".Trashes", "._photo.jpg": hidden on the stick's other systems */
        return -1;
    if (w->plik.zapisane > w->plik.rozmiar || w->plik.rozmiar > (uint64_t)f->klastrow * f->klaster ||
        ((w->folder || w->plik.rozmiar > 0) && !poprawny(f, w->plik.klaster)) || (w->folder && w->plik.rozmiar == 0))
        return -1; /* a damaged entry: nothing to read */
    return 0;
}

int exfat_folder(struct exfat *f, const struct exfat_plik *folder, int (*kazdy)(void *ctx, const struct exfat_wpis *w), void *ctx)
{
    static struct exfat_spacer s;
    static struct exfat_zestaw z;
    uint8_t e[EXFAT_WPIS];
    uint64_t polozenie;
    int r;
    z.ile = 0;
    exfat_spacer_od(f, &s, folder);
    while ((r = exfat_spacer_wpis(f, &s, e, &polozenie)) > 0 && e[0] != 0) {
        struct exfat_wpis w;
        if (exfat_zestaw_dodaj(&z, e, polozenie) && z_zestawu(f, &z, &w) == 0 && kazdy(ctx, &w) != 0)
            return 0;
    }
    return r < 0 ? r : 0;
}

int exfat_etykieta(struct exfat *f, char out[K1_DOK_NAZWA])
{
    static struct exfat_spacer s;
    uint8_t e[EXFAT_WPIS];
    uint64_t polozenie;
    int r;
    out[0] = '\0';
    exfat_spacer_od(f, &s, NULL);
    while ((r = exfat_spacer_wpis(f, &s, e, &polozenie)) > 0 && e[0] != 0) {
        uint16_t z[11];
        if (e[0] != T_ETYKIETA)
            continue;
        if (e[1] == 0 || e[1] > 11)
            return 0;
        for (int i = 0; i < e[1]; i++)
            z[i] = k1_c16(e + 2 + 2 * i);
        fat_nazwa_dluga(z, e[1], out);
        return 0;
    }
    return r < 0 ? r : 0;
}

/* ---- files ---- */

/* The cluster number `nr` of `p`, from the cursor when it is on the way. */
static int do_klastra(struct exfat *f, const struct exfat_kursor *c, const struct exfat_plik *p, uint32_t nr, uint32_t *klaster)
{
    uint32_t k = p->klaster, i = 0;
    int r;
    if (p->ciagly) {
        if (!poprawny(f, k) || nr >= f->klastrow - (k - 2))
            return NOSNIK_BLAD_USZKODZONY;
        *klaster = k + nr;
        return 0;
    }
    if (c != NULL && c->pierwszy == k && c->nr <= nr && c->klaster != 0)
        k = c->klaster, i = c->nr;
    for (; i < nr; i++) {
        if (i > f->klastrow)
            return NOSNIK_BLAD_USZKODZONY; /* a loop in the chain */
        if ((r = exfat_nastepny(f, k, &k)) != 0)
            return r;
        if (k == 0)
            return NOSNIK_BLAD_USZKODZONY; /* the chain ends before the file does */
    }
    *klaster = k;
    return poprawny(f, k) ? 0 : NOSNIK_BLAD_USZKODZONY;
}

/* `n` bytes at `od` of the file, all in cluster `k`: what was never written reads as zeros. */
static int porcja(struct exfat *f, const struct exfat_plik *p, uint32_t k, uint64_t od, uint32_t n)
{
    uint32_t jest = od >= p->zapisane ? 0 : p->zapisane - od < n ? (uint32_t)(p->zapisane - od) : n;
    int r = jest == 0 ? 0 : czytaj(f, exfat_gdzie(f, k) + od % f->klaster, kawalek, jest);
    memset(kawalek + jest, 0, n - jest);
    return r;
}

int exfat_czytaj_od(struct exfat *f, struct exfat_kursor *c, const struct exfat_plik *p, uint64_t od, uint32_t ile,
                    int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx)
{
    uint64_t koniec = od >= p->rozmiar ? od : (ile < p->rozmiar - od ? od + ile : p->rozmiar);
    while (od < koniec) {
        uint64_t nr = od / f->klaster, do_konca = f->klaster - od % f->klaster;
        uint32_t k, w_klastrze = koniec - od < do_konca ? (uint32_t)(koniec - od) : (uint32_t)do_konca;
        int r;
        if (nr >= f->klastrow)
            return NOSNIK_BLAD_USZKODZONY;
        if ((r = do_klastra(f, c, p, (uint32_t)nr, &k)) != 0)
            return r;
        if (c != NULL)
            *c = (struct exfat_kursor){ p->klaster, (uint32_t)nr, k };
        for (uint32_t o = 0; o < w_klastrze; o += KAWALEK) {
            uint32_t n = w_klastrze - o < KAWALEK ? w_klastrze - o : KAWALEK;
            if ((r = porcja(f, p, k, od + o, n)) != 0)
                return r;
            if (pisz(ctx, kawalek, n) != 0)
                return NOSNIK_BLAD_ODCZYT;
        }
        od += w_klastrze;
    }
    return 0;
}
