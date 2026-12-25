/* K1 Podgląd — the part of a large photo in view: the geometry (fragment.h). */
#include "fragment.h"

#include <math.h>

#include "k1_dekoder.h"

#define MARGINES 1.5 /* × the view: this much of the photo around it comes along */

void fr_obroc(const uint32_t *z, int32_t zw, int32_t zh, int obrot, uint32_t *c)
{
    int32_t ow = obrot % 2 ? zh : zw, oh = obrot % 2 ? zw : zh;
    for (int32_t y = 0; y < oh; y++)
        for (int32_t x = 0; x < ow; x++) {
            int32_t sx = obrot == 0 ? x : obrot == 1 ? y : obrot == 2 ? zw - 1 - x : zw - 1 - y;
            int32_t sy = obrot == 0 ? y : obrot == 1 ? zh - 1 - x : obrot == 2 ? zh - 1 - y : x;
            *c++ = z[(size_t)sy * (size_t)zw + (size_t)sx];
        }
}

struct fr_prost fr_na_zdjecie(struct fr_prost v, int32_t ow, int32_t oh, int obrot, int32_t pw, int32_t ph)
{
    double sx = (double)(obrot % 2 ? ph : pw) / ow, sy = (double)(obrot % 2 ? pw : ph) / oh;
    double x = v.x * sx, y = v.y * sy, w = v.w * sx, h = v.h * sy; /* in the photo turned */
    switch (obrot) {
    case 1: return (struct fr_prost){ y, ph - x - w, h, w };
    case 2: return (struct fr_prost){ pw - x - w, ph - y - h, w, h };
    case 3: return (struct fr_prost){ pw - y - h, x, h, w };
    default: return (struct fr_prost){ x, y, w, h };
    }
}

struct fr_prost fr_ze_zdjecia(struct fr_prost v, int32_t ow, int32_t oh, int obrot, int32_t pw, int32_t ph)
{
    double sx = (double)ow / (obrot % 2 ? ph : pw), sy = (double)oh / (obrot % 2 ? pw : ph);
    struct fr_prost t = v;
    if (obrot == 1)
        t = (struct fr_prost){ ph - v.y - v.h, v.x, v.h, v.w };
    else if (obrot == 2)
        t = (struct fr_prost){ pw - v.x - v.w, ph - v.y - v.h, v.w, v.h };
    else if (obrot == 3)
        t = (struct fr_prost){ v.y, pw - v.x - v.w, v.h, v.w };
    return (struct fr_prost){ t.x * sx, t.y * sy, t.w * sx, t.h * sy };
}

/* One axis: the view (od, ile) with its margin, at most `maks` pixels of the photo, inside 0..calosc. */
static void os(double od, double ile, double maks, int32_t calosc, int32_t *x, int32_t *w)
{
    double chce = fmin(fmin(ile * MARGINES, maks), calosc), p = od + ile / 2 - chce / 2;
    int32_t a, b;
    p = p < 0 ? 0 : p > calosc - chce ? calosc - chce : p;
    a = (int32_t)floor(p);
    b = (int32_t)ceil(p + chce);
    *x = a;
    *w = (b > calosc ? calosc : b) - a;
}

void fr_popros(struct fr_prost v, double s, int32_t pw, int32_t ph, struct fr_czesc *cz, int32_t *mw, int32_t *mh)
{
    double r = s < 1 ? s : 1; /* pixels wanted for one of the photo */
    os(v.x, v.w, K1_DEK_MAKS_W / r, pw, &cz->x, &cz->w);
    os(v.y, v.h, K1_DEK_MAKS_H / r, ph, &cz->y, &cz->h);
    *mw = (int32_t)fmin(ceil(cz->w * r), K1_DEK_MAKS_W);
    *mh = (int32_t)fmin(ceil(cz->h * r), K1_DEK_MAKS_H);
}

int fr_wystarczy(struct fr_prost v, double s, const struct fr_czesc *cz, int32_t w)
{
    const double eps = 1.0; /* the part has whole pixels, the view has not */
    return cz->w > 0 && v.x >= cz->x - eps && v.y >= cz->y - eps && v.x + v.w <= cz->x + cz->w + eps &&
           v.y + v.h <= cz->y + cz->h + eps && (double)w / cz->w >= 0.9 * (s < 1 ? s : 1);
}
