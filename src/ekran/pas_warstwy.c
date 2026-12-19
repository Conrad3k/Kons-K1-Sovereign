/* K1 ekran — the band of the layer (0.25.0; pas_warstwy.h). Pure: no state of ekran, tested on the host
 * (testy/host/test_pas_warstwy.c). Until 0.24 a zone's window went on the layer only when nothing at all covered its
 * picture — a maximized window never did, because its bottom rows lie under the bottom panel's margin (rozmiar.c:
 * K1_PANEL_MARGINES), and ekran read the whole picture from the card's memory with the processor every frame. */
#include "pas_warstwy.h"

static int64_t wiecej(int64_t a, int64_t b)
{
    return a > b ? a : b;
}

static int64_t mniej(int64_t a, int64_t b)
{
    return a < b ? a : b;
}

int pas_warstwy(const struct prost *obraz, const struct prost *nad, int n, int32_t ekran_w, int32_t ekran_h,
                struct pas_warstwy *pas)
{
    int64_t od[PAS_NAD_MAKS], do_[PAS_NAD_MAKS], gora, dol, y, x0 = obraz->x, x1 = (int64_t)obraz->x + obraz->w;
    int64_t najlepszy = 0, najlepszy_od = 0;
    int m = 0;
    if (obraz->w <= 0 || obraz->h <= 0 || n < 0 || n > PAS_NAD_MAKS || x0 < 0 || x1 > ekran_w)
        return -1;
    gora = wiecej(obraz->y, 0), dol = mniej((int64_t)obraz->y + obraz->h, ekran_h);
    for (int i = 0; i < n; i++) { /* the rows each rectangle touches, kept in order of their top */
        int64_t a = wiecej(nad[i].y, gora), b = mniej((int64_t)nad[i].y + nad[i].h, dol), k;
        if (nad[i].w <= 0 || nad[i].h <= 0 || nad[i].x >= x1 || (int64_t)nad[i].x + nad[i].w <= x0 || a >= b)
            continue;
        for (k = m++; k > 0 && od[k - 1] > a; k--)
            od[k] = od[k - 1], do_[k] = do_[k - 1];
        od[k] = a, do_[k] = b;
    }
    y = gora;
    for (int i = 0; i <= m; i++) { /* the gaps between them: the longest, the upper of two as long */
        int64_t koniec = i < m ? od[i] : dol;
        if (koniec - y > najlepszy)
            najlepszy = koniec - y, najlepszy_od = y;
        if (i < m)
            y = wiecej(y, do_[i]);
    }
    if (najlepszy * 2 < obraz->h)
        return -1;
    pas->od = (int32_t)(najlepszy_od - obraz->y), pas->wys = (int32_t)najlepszy;
    return 0;
}

int pas_poza(const struct prost *r, int32_t y, int32_t wys, struct prost cz[2])
{
    int64_t g = r->y, d = (int64_t)r->y + r->h, a = mniej(d, y), b = wiecej(g, (int64_t)y + wys);
    int n = 0;
    if (r->w <= 0 || r->h <= 0)
        return 0;
    if (a > g)
        cz[n++] = (struct prost){ r->x, r->y, r->w, (int32_t)(a - g) };
    if (d > b)
        cz[n++] = (struct prost){ r->x, (int32_t)b, r->w, (int32_t)(d - b) };
    return n;
}
