/* K1 — one set of functions over the file systems of a USB stick. See k1_wolumin.h. */
#include "k1_wolumin.h"

#include <string.h>

#include "k1_czas.h"

/* The stick keeps local time; K1 keeps UTC and shows Polish time (k1_czas): the time that shows as written. */
static int64_t na_utc(int64_t lokalny)
{
    struct k1_data d;
    int64_t u;
    if (lokalny <= 0)
        return 0;
    k1_czas_warszawa(lokalny - 3600, &d);
    u = lokalny - (d.letni ? 7200 : 3600);
    return u < 0 ? 0 : u;
}

struct szukanie {
    struct k1_wolumin *v;
    const struct k1_nosnik *n;
};

/* Every kind at one place (their boot sectors exclude one another). */
static int proba(void *ctx, uint64_t start)
{
    struct szukanie *s = ctx;
    int r = fat_otworz_w(&s->v->u.fat, s->n, start);
    if (r == 0)
        s->v->rodzaj = s->v->u.fat.typ;
    if (r != NOSNIK_BLAD_FORMAT)
        return r;
    if ((r = exfat_otworz_w(&s->v->u.exfat, s->n, start)) == 0)
        s->v->rodzaj = K1_WOL_EXFAT;
    if (r != NOSNIK_BLAD_FORMAT)
        return r;
    if ((r = ntfs_otworz_w(&s->v->u.ntfs, s->n, start)) == 0)
        s->v->rodzaj = K1_WOL_NTFS;
    return r;
}

int k1_wolumin_otworz(struct k1_wolumin *v, const struct k1_nosnik *n)
{
    struct szukanie s = { v, n };
    memset(v, 0, sizeof *v);
    return k1_partycje_kazda(n, proba, &s);
}

uint32_t k1_wolumin_klaster(const struct k1_wolumin *v)
{
    return v->rodzaj == K1_WOL_NTFS ? v->u.ntfs.klaster : v->rodzaj == K1_WOL_EXFAT ? v->u.exfat.klaster : v->u.fat.klaster;
}

int k1_wolumin_etykieta(struct k1_wolumin *v, char out[K1_DOK_NAZWA])
{
    return v->rodzaj == K1_WOL_NTFS    ? ntfs_etykieta(&v->u.ntfs, out)
           : v->rodzaj == K1_WOL_EXFAT ? exfat_etykieta(&v->u.exfat, out)
                                       : fat_etykieta(&v->u.fat, out);
}

/* ---- folders: each kind's entry into ours ---- */

struct przekaz {
    int (*kazdy)(void *ctx, const struct k1_wol_wpis *w);
    void *ctx;
};

static int z_fat(void *ctx, const struct fat_wpis *f)
{
    const struct przekaz *p = ctx;
    struct k1_wol_wpis w = { f->polozenie, f->folder, { f->klaster, f->rozmiar, f->rozmiar, 0 }, na_utc(f->czas), "" };
    memcpy(w.nazwa, f->nazwa, sizeof w.nazwa);
    return p->kazdy(p->ctx, &w);
}

static int z_exfat(void *ctx, const struct exfat_wpis *f)
{
    const struct przekaz *p = ctx;
    struct k1_wol_wpis w = { f->polozenie, f->folder, { f->plik.klaster, f->plik.rozmiar, f->plik.zapisane, f->plik.ciagly },
                             f->czas_utc ? (f->czas > 0 ? f->czas : 0) : na_utc(f->czas), "" };
    memcpy(w.nazwa, f->nazwa, sizeof w.nazwa);
    return p->kazdy(p->ctx, &w);
}

static int z_ntfs(void *ctx, const struct ntfs_wpis *f)
{
    const struct przekaz *p = ctx;
    struct k1_wol_wpis w = { f->polozenie, f->folder, { f->rekord, f->rozmiar, f->rozmiar, 0 }, f->czas, "" };
    memcpy(w.nazwa, f->nazwa, sizeof w.nazwa);
    return p->kazdy(p->ctx, &w);
}

static struct exfat_plik na_exfat(const struct k1_wol_plik *p)
{
    return (struct exfat_plik){ (uint32_t)p->poczatek, p->ciagly, p->rozmiar, p->zapisane };
}

int k1_wolumin_folder(struct k1_wolumin *v, const struct k1_wol_plik *folder,
                      int (*kazdy)(void *ctx, const struct k1_wol_wpis *w), void *ctx)
{
    struct przekaz p = { kazdy, ctx };
    if (v->rodzaj == K1_WOL_NTFS)
        return ntfs_folder(&v->u.ntfs, folder != NULL ? folder->poczatek : NTFS_KORZEN, z_ntfs, &p);
    if (v->rodzaj == K1_WOL_EXFAT) {
        struct exfat_plik e = folder != NULL ? na_exfat(folder) : (struct exfat_plik){ 0, 0, 0, 0 };
        return exfat_folder(&v->u.exfat, folder != NULL ? &e : NULL, z_exfat, &p);
    }
    return fat_folder(&v->u.fat, folder != NULL ? (uint32_t)folder->poczatek : 0, z_fat, &p);
}

int k1_wolumin_czytaj(struct k1_wolumin *v, const struct k1_wol_plik *p, uint64_t od, uint32_t ile,
                      int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx)
{
    if (v->rodzaj == K1_WOL_NTFS)
        return ntfs_czytaj_od(&v->u.ntfs, p->poczatek, od, ile, pisz, ctx);
    if (v->rodzaj == K1_WOL_EXFAT) {
        struct exfat_plik e = na_exfat(p);
        return exfat_czytaj_od(&v->u.exfat, &v->kursor.exfat, &e, od, ile, pisz, ctx);
    }
    if (od > UINT32_MAX) /* no file of FAT is that long */
        return 0;
    return fat_czytaj_od(&v->u.fat, &v->kursor.fat, (uint32_t)p->poczatek, (uint32_t)p->rozmiar, (uint32_t)od, ile, pisz, ctx);
}

void k1_wolumin_zapomnij(struct k1_wolumin *v)
{
    memset(&v->kursor, 0, sizeof v->kursor);
    if (v->rodzaj == K1_WOL_NTFS)
        v->u.ntfs.dane_jest = 0;
    else if (v->rodzaj == K1_WOL_EXFAT)
        v->u.exfat.bufor_jest = 0;
    else
        v->u.fat.bufor_jest = 0;
}
