/* K1 — the NTFS file system of a USB disk, read only: the volume, folders, files. See k1_ntfs.h (records: k1_ntfs_rekord.c).
 * Source of the layout: Linux fs/ntfs/layout.h (NTFS_BOOT_SECTOR, INDEX_ROOT, INDEX_BLOCK, INDEX_ENTRY, FILE_NAME_ATTR).
 * A folder is a tree of names; its blocks in use hold every name once, so they are read one after another, never by the
 * links of the tree (a crafted loop leads nowhere). */
#include "k1_ntfs.h"

#include <string.h>

#include "k1_bajty.h"
#include "k1_fat.h"

#define A_ETYKIETA 0x60u
#define A_DANE 0x80u
#define A_INDEKS 0x90u      /* the root of a folder's tree, in its record */
#define A_INDEKS_DALEJ 0xa0u /* the blocks of the tree */
#define A_BITMAPA 0xb0u     /* which of the blocks are in use */
#define R_ETYKIETA 3        /* the record of $Volume */
#define R_SYSTEMOWE 16      /* the records of the file system itself */
#define ATR_POMIJANE 0x406u /* hidden, system, a link (reparse point) */
#define ATR_FOLDER 0x10000000u
#define NAZWA_DOS 2
#define WPIS_KONIEC 2
#define KAWALEK (64u << 10)
#define BITMAPA_MAKS 8192u /* 65 536 blocks: 256 MiB of names */

static uint8_t kawalek[KAWALEK];

static int potega2(uint32_t v)
{
    return v != 0 && (v & (v - 1)) == 0;
}

/* "Clusters per record": a small number, or minus the power of two of its bytes. */
static uint32_t bajtow(int8_t v, uint32_t klaster)
{
    return v > 0 ? (uint32_t)v * klaster : v >= -16 && v < 0 ? 1u << -v : 0;
}

int ntfs_otworz_w(struct ntfs *f, const struct k1_nosnik *n, uint64_t start)
{
    uint8_t b[512];
    uint32_t sektor, na_klaster;
    int r;
    memset(f, 0, sizeof *f);
    f->n = *n;
    f->start = start;
    if ((r = k1_nosnik_czytaj(n, start, b, sizeof b)) != 0)
        return r == NOSNIK_BLAD_ODCZYT ? r : NOSNIK_BLAD_FORMAT;
    sektor = k1_c16(b + 11);
    na_klaster = b[13] > 0xf0 ? 1u << (256 - b[13]) : b[13]; /* over 64 KiB: minus the power of two */
    if (memcmp(b + 3, "NTFS    ", 8) != 0 || b[510] != 0x55 || b[511] != 0xaa || sektor < 512 || sektor > 4096 ||
        !potega2(sektor) || !potega2(na_klaster) || na_klaster > (2u << 20) / sektor)
        return NOSNIK_BLAD_FORMAT;
    f->klaster = sektor * na_klaster;
    f->klastrow = k1_c64(b + 40) / na_klaster;
    f->rekord = bajtow((int8_t)b[64], f->klaster);
    if (f->klastrow == 0 || f->klastrow > (n->rozmiar - start) / f->klaster || f->rekord < 1024 ||
        f->rekord > NTFS_REKORD_MAKS || !potega2(f->rekord))
        return NOSNIK_BLAD_FORMAT;
    return ntfs_mft_otworz(f, k1_c64(b + 48));
}

int ntfs_etykieta(struct ntfs *f, char out[K1_DOK_NAZWA])
{
    static uint8_t b[NTFS_REKORD_MAKS];
    uint16_t z[128];
    const uint8_t *v;
    uint32_t dl = 0;
    int r = ntfs_rekord(f, R_ETYKIETA, b);
    out[0] = '\0';
    if (r != 0 || (v = ntfs_wartosc(f, b, A_ETYKIETA, &dl)) == NULL || dl < 2)
        return r;
    for (uint32_t i = 0; i < dl / 2 && i < 128; i++)
        z[i] = k1_c16(v + 2 * i);
    fat_nazwa_dluga(z, dl / 2 < 128 ? (int)(dl / 2) : 128, out);
    return 0;
}

/* ---- folders ---- */

struct spis {
    struct ntfs *f;
    uint64_t folder;
    int (*kazdy)(void *ctx, const struct ntfs_wpis *w);
    void *ctx;
    uint32_t wpisow;
};

/* NTFS counts 100 ns from 1601. */
static int64_t czas(uint64_t t)
{
    uint64_t s = t / 10000000;
    return s > 11644473600ull && s < 11644473600ull + (1ull << 40) ? (int64_t)(s - 11644473600ull) : 0;
}

/* The size of a file: its content's (the index keeps an older one). */
static int rozmiar(struct ntfs *f, uint64_t rekord, uint64_t *ile)
{
    static struct ntfs_strumien s;
    int r = ntfs_strumien_otworz(f, &s, rekord, A_DANE, 0);
    *ile = r == 0 ? s.rozmiar : 0;
    return r;
}

/* An entry of the index (`e`, `dl` bytes) at `polozenie`: 0 to go on, 1 when `kazdy` stopped. */
static int wpis(struct spis *s, const uint8_t *e, uint32_t dl, uint64_t polozenie)
{
    const uint8_t *k = e + 16; /* the name's attribute */
    struct ntfs_wpis w;
    uint16_t z[255];
    int znakow;
    if (dl < 16 + 66 || k1_c16(e + 10) < 66 || (uint32_t)k1_c16(e + 10) + 16 > dl)
        return 0;
    znakow = k[64];
    if (znakow == 0 || 66 + 2 * znakow > k1_c16(e + 10) || k[65] == NAZWA_DOS || (k1_c32(k + 56) & ATR_POMIJANE))
        return 0; /* the short name of a file that has a long one too; hidden, system, a link */
    memset(&w, 0, sizeof w);
    w.polozenie = polozenie;
    w.rekord = k1_c64(e) & 0xffffffffffffull;
    w.folder = (k1_c32(k + 56) & ATR_FOLDER) != 0;
    w.czas = czas(k1_c64(k + 16));
    if (w.rekord < R_SYSTEMOWE)
        return 0; /* $MFT, $Bitmap…, the root itself */
    for (int i = 0; i < znakow; i++)
        z[i] = k1_c16(k + 66 + 2 * i);
    fat_nazwa_dluga(z, znakow, w.nazwa);
    if (w.nazwa[0] == '.')
        return 0;
    if (!w.folder && rozmiar(s->f, w.rekord, &w.rozmiar) != 0)
        return 0; /* a damaged file: nothing to read */
    return s->kazdy(s->ctx, &w) != 0;
}

/* The entries behind an index header at `h` (`dl` bytes to the end of what holds it). 0, 1 stopped, NOSNIK_BLAD_*. */
static int wpisy(struct spis *s, const uint8_t *h, uint32_t dl, uint64_t polozenie)
{
    uint32_t od, koniec;
    if (dl < 16)
        return NOSNIK_BLAD_USZKODZONY;
    od = k1_c32(h);
    koniec = k1_c32(h + 4);
    if (od < 16 || koniec > dl || od > koniec)
        return NOSNIK_BLAD_USZKODZONY;
    while (koniec - od >= 16) {
        const uint8_t *e = h + od;
        uint32_t n = k1_c16(e + 8);
        if (n < 16 || n % 8 != 0 || n > koniec - od)
            return NOSNIK_BLAD_USZKODZONY;
        if (k1_c16(e + 12) & WPIS_KONIEC)
            return 0;
        if (++s->wpisow > FAT_FOLDER_MAKS)
            return 1;
        if (wpis(s, e, n, polozenie + od) != 0)
            return 1;
        od += n;
    }
    return 0;
}

int ntfs_folder(struct ntfs *f, uint64_t rekord, int (*kazdy)(void *ctx, const struct ntfs_wpis *w), void *ctx)
{
    static struct ntfs_strumien s;
    static uint8_t b[NTFS_BLOK_MAKS], mapa[BITMAPA_MAKS];
    struct spis sp = { f, rekord, kazdy, ctx, 0 };
    uint32_t blok, n_mapy;
    int r = rekord >= 1ull << 34 ? NOSNIK_BLAD_USZKODZONY : ntfs_strumien_otworz(f, &s, rekord, A_INDEKS, 1);
    if (r != 0)
        return r == NOSNIK_BLAD_FORMAT ? NOSNIK_BLAD_USZKODZONY : r;
    if (!s.maly || s.rozmiar < 32 || k1_c32(s.b) != 0x30)
        return NOSNIK_BLAD_USZKODZONY;
    blok = k1_c32(s.b + 8);
    if (blok < 1024 || blok > sizeof b || !potega2(blok))
        return NOSNIK_BLAD_USZKODZONY;
    memcpy(b, s.b, (size_t)s.rozmiar);
    if ((r = wpisy(&sp, b + 16, (uint32_t)s.rozmiar - 16, rekord << 29)) != 0)
        return r > 0 ? 0 : r;
    if ((r = ntfs_strumien_otworz(f, &s, rekord, A_BITMAPA, 1)) != 0)
        return r == NOSNIK_BLAD_FORMAT ? 0 : r; /* a small folder: all of it in its record */
    n_mapy = s.rozmiar < sizeof mapa ? (uint32_t)s.rozmiar : (uint32_t)sizeof mapa;
    if ((r = ntfs_strumien_czytaj(f, &s, 0, mapa, n_mapy)) != 0)
        return r;
    if ((r = ntfs_strumien_otworz(f, &s, rekord, A_INDEKS_DALEJ, 1)) != 0)
        return r == NOSNIK_BLAD_FORMAT ? 0 : r;
    for (uint32_t i = 0; i < n_mapy * 8 && (uint64_t)(i + 1) * blok <= s.rozmiar; i++) {
        if (!(mapa[i / 8] & 1u << i % 8))
            continue;
        if ((r = ntfs_strumien_czytaj(f, &s, (uint64_t)i * blok, b, blok)) != 0 || (r = ntfs_poprawki(b, blok, "INDX")) != 0 ||
            (r = wpisy(&sp, b + 24, blok - 24, rekord << 29 | 1ull << 28 | ((uint64_t)i * blok & 0xfffffff))) != 0)
            return r > 0 ? 0 : r;
    }
    return 0;
}

/* ---- files ---- */

int ntfs_czytaj_od(struct ntfs *f, uint64_t rekord, uint64_t od, uint32_t ile,
                   int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx)
{
    struct ntfs_strumien *s = &f->dane;
    uint64_t koniec;
    int r;
    if (!f->dane_jest || s->rekord != rekord) {
        f->dane_jest = 0;
        if ((r = ntfs_strumien_otworz(f, s, rekord, A_DANE, 0)) != 0)
            return r == NOSNIK_BLAD_FORMAT ? NOSNIK_BLAD_USZKODZONY : r;
        f->dane_jest = 1;
    }
    koniec = od >= s->rozmiar ? od : (ile < s->rozmiar - od ? od + ile : s->rozmiar);
    while (od < koniec) {
        uint32_t n = koniec - od < KAWALEK ? (uint32_t)(koniec - od) : KAWALEK;
        if ((r = ntfs_strumien_czytaj(f, s, od, kawalek, n)) != 0)
            return r;
        if (pisz(ctx, kawalek, n) != 0)
            return NOSNIK_BLAD_ODCZYT;
        od += n;
    }
    return 0;
}
