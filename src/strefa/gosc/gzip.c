/* K1 gosc — the gzip part of the reader of an application's package (rozpakuj.h): Wuffs' gzip decoder (ADR 0032 —
 * the same generated C K1's picture decoder uses, src/zewnetrzne/wuffs/, unchanged; here only the modules gzip needs).
 * Pure, in pieces of 64 KiB (0.32.6: Spotify's package is 180 MB, unpacked nearly 400): one gzip member, its CRC-32 and
 * length checked by Wuffs, nothing after it, at most `maks` bytes out. */
#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__STATIC_FUNCTIONS
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__CRC32
#define WUFFS_CONFIG__MODULE__DEFLATE
#define WUFFS_CONFIG__MODULE__GZIP
#include "wuffs-v0.4.c"

#include <stdlib.h>
#include <string.h>

#include "rozpakuj.h"

#define KAWALEK 65536u
_Static_assert(WUFFS_GZIP__DECODER_DST_HISTORY_RETAIN_LENGTH_MAX_INCL_WORST_CASE == 0, "Wuffs keeps the window itself");

struct rozp_gzip {
    struct rozp_zrodlo z;
    uint64_t poz, koniec;           /* the source's bytes not read yet: [poz, koniec) */
    uint64_t wydane, maks;          /* bytes that came out so far, at most `maks` */
    wuffs_gzip__decoder *d;
    wuffs_base__io_buffer we;       /* over b_we */
    size_t wy_od, wy_do;            /* unpacked and not taken yet: b_wy[wy_od, wy_do) */
    int gotowe, blad;               /* the member ended / the first error (every next call gives it again) */
    uint8_t praca[WUFFS_GZIP__DECODER_WORKBUF_LEN_MAX_INCL_WORST_CASE];
    uint8_t b_we[KAWALEK], b_wy[KAWALEK];
};

struct rozp_gzip *gzip_otworz(const struct rozp_zrodlo *z, uint64_t od, uint64_t n, uint64_t maks)
{
    struct rozp_gzip *g = calloc(1, sizeof *g);
    if (g == NULL)
        return NULL;
    g->d = wuffs_gzip__decoder__alloc();
    if (g->d == NULL) {
        free(g);
        return NULL;
    }
    g->z = *z;
    g->poz = od;
    g->koniec = od + n;
    g->maks = maks;
    g->we = wuffs_base__slice_u8__writer(wuffs_base__make_slice_u8(g->b_we, sizeof g->b_we));
    if (n == 0 || od > z->n || n > z->n - od)
        g->blad = ROZP_GZIP;
    return g;
}

/* More of the source into b_we. */
static int dolej(struct rozp_gzip *g)
{
    size_t miejsce, chce;
    ssize_t r;
    wuffs_base__io_buffer__compact(&g->we);
    miejsce = sizeof g->b_we - g->we.meta.wi;
    chce = g->koniec - g->poz < miejsce ? (size_t)(g->koniec - g->poz) : miejsce;
    if (chce == 0)
        return ROZP_GZIP; /* cut short */
    r = g->z.czytaj(g->z.u, g->poz, g->b_we + g->we.meta.wi, chce);
    if (r <= 0 || (size_t)r > chce)
        return ROZP_ODCZYT;
    g->we.meta.wi += (size_t)r;
    g->poz += (uint64_t)r;
    g->we.meta.closed = g->poz == g->koniec;
    return ROZP_OK;
}

/* The next piece into b_wy (empty before): ROZP_OK — some bytes, or none and `gotowe`. */
static int rozwin(struct rozp_gzip *g)
{
    wuffs_base__io_buffer cel = wuffs_base__slice_u8__writer(wuffs_base__make_slice_u8(g->b_wy, sizeof g->b_wy));
    cel.meta.pos = g->wydane; /* Wuffs keeps the last 32 KiB itself and finds them by the place in the stream */
    for (;;) {
        wuffs_base__status st = wuffs_gzip__decoder__transform_io(g->d, &cel, &g->we,
                                                                  wuffs_base__make_slice_u8(g->praca, sizeof g->praca));
        int r;
        if (cel.meta.wi > g->maks - g->wydane)
            return ROZP_ZA_DUZA;
        if (st.repr == NULL) { /* the whole member; a byte after it (a second member): rejected */
            if (g->poz != g->koniec || g->we.meta.ri != g->we.meta.wi)
                return ROZP_GZIP;
            g->gotowe = 1;
        } else if (st.repr == wuffs_base__suspension__short_read) {
            if ((r = dolej(g)) != ROZP_OK)
                return r;
            if (cel.meta.wi < sizeof g->b_wy)
                continue;
        } else if (st.repr != wuffs_base__suspension__short_write) {
            return ROZP_GZIP;
        }
        g->wydane += cel.meta.wi;
        g->wy_od = 0;
        g->wy_do = cel.meta.wi;
        return ROZP_OK;
    }
}

int gzip_czytaj(struct rozp_gzip *g, uint8_t *b, size_t n, size_t *ile)
{
    size_t m = 0;
    *ile = 0;
    while (m < n && g->blad == ROZP_OK) {
        size_t k = g->wy_do - g->wy_od;
        if (k == 0) {
            if (g->gotowe)
                break;
            g->blad = rozwin(g);
            continue;
        }
        if (k > n - m)
            k = n - m;
        memcpy(b + m, g->b_wy + g->wy_od, k);
        g->wy_od += k;
        m += k;
    }
    if (g->blad != ROZP_OK)
        return g->blad;
    *ile = m;
    return ROZP_OK;
}

void gzip_zamknij(struct rozp_gzip *g)
{
    if (g == NULL)
        return;
    free(g->d);
    free(g);
}
