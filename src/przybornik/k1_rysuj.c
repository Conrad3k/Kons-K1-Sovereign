#include "k1_rysuj.h"

#include "k1_rysuj_wew.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "k1_nakladanie.h"

#define CIEN_SZER 8192 /* the widest shadow, px: wider than any screen */

uint32_t k1_kolor(uint32_t rgb, uint32_t alfa)
{
    uint32_t a = alfa > 255 ? 255 : alfa;
    uint32_t r = (((rgb >> 16) & 0xff) * a + 127) / 255, g = (((rgb >> 8) & 0xff) * a + 127) / 255,
             b = ((rgb & 0xff) * a + 127) / 255;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

void k1_wyczysc(struct k1_obraz *o, uint32_t kolor)
{
    for (uint32_t y = 0; y < o->wys; y++)
        k1_ustaw_wiersz(o->px + (size_t)y * o->krok, kolor, o->szer);
}

/* Bounding box of [x0,x1)×[y0,y1) clipped to the image; returns 0 if empty. */
int k1_rw_ramka(const struct k1_obraz *o, float fx0, float fy0, float fx1, float fy1, int32_t *x0, int32_t *y0,
                 int32_t *x1, int32_t *y1)
{
    *x0 = (int32_t)floorf(fx0);
    *y0 = (int32_t)floorf(fy0);
    *x1 = (int32_t)ceilf(fx1);
    *y1 = (int32_t)ceilf(fy1);
    if (*x0 < 0)
        *x0 = 0;
    if (*y0 < 0)
        *y0 = 0;
    if (*x1 > (int32_t)o->szer)
        *x1 = (int32_t)o->szer;
    if (*y1 > (int32_t)o->wys)
        *y1 = (int32_t)o->wys;
    return *x0 < *x1 && *y0 < *y1;
}

/* ---- the scale (ADR 0089): the public functions take interface px and draw screen px; at 100 % they are equal ---- */

/* A rectangle's edges in screen px: each rounded on its own, so neighbours meet without a gap; at least 1 px each way. */
static void krawedzie(float *x, float *y, float *w, float *h)
{
    float x0 = krawedz(*x), y0 = krawedz(*y), x1 = krawedz(*x + *w), y1 = krawedz(*y + *h);
    *x = x0;
    *y = y0;
    *w = x1 - x0 < 1 ? 1 : x1 - x0;
    *h = y1 - y0 < 1 ? 1 : y1 - y0;
}

/* An outline's width in screen px: whole pixels (the edges are whole too), at least 1. */
static float grubosc(float g)
{
    return g > 0 ? fmaxf(1.0f, roundf(k1_na_ekran_f(g))) : g;
}

void k1_prostokat(struct k1_obraz *o, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t kolor)
{
    int32_t x0, y0, x1, y1;
    if (w > 0 && h > 0 && k1_skala() != 100) {
        x0 = k1_na_ekran(x);
        y0 = k1_na_ekran(y);
        x1 = k1_na_ekran(x + w);
        y1 = k1_na_ekran(y + h);
        x = x0;
        y = y0;
        w = x1 - x0 < 1 ? 1 : x1 - x0;
        h = y1 - y0 < 1 ? 1 : y1 - y0;
    }
    if (w <= 0 || h <= 0 || !k1_rw_ramka(o, (float)x, (float)y, (float)x + (float)w, (float)y + (float)h, &x0, &y0, &x1, &y1))
        return;
    for (int32_t j = y0; j < y1; j++)
        k1_naloz_kolor(o->px + (size_t)j * o->krok + x0, kolor, x1 - x0);
}

/* The password screen's background (0.29.0, ADR 0110: any of the wallpapers): opaque, in every pixel of `o`, under a night
 * shade — the lighter the wallpaper, the deeper, so that the cream letters read the same on each. */
void k1_tlo_hasla(struct k1_obraz *o, int wariant)
{
    static const uint8_t noc[K1_TAPETY] = { 58, 70, 58, 128, 70 };
    uint32_t cien = k1_kolor(K1_NOC, noc[wariant]);
    k1_rysuj_tlo(o, wariant);
    for (uint32_t y = 0; y < o->wys; y++) {
        uint32_t *r = o->px + (size_t)y * o->krok;
        for (uint32_t x = 0; x < o->szer; x++)
            r[x] = mieszaj(r[x] | 0xff000000u, cien, 256);
    }
}

/* Signed distance to a rounded box centred at (cx, cy) with half sizes (hx, hy), radius r. */
float k1_rw_sd_box(float px, float py, float cx, float cy, float hx, float hy, float r)
{
    float qx = fabsf(px - cx) - hx + r, qy = fabsf(py - cy) - hy + r;
    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.0f) - r;
}

/* The pixels of row `j` surely `m` px inside the box (0.8.5 step 2): their distance to the edge is at most -m, so a
 * fill covers them fully and an outline not at all — no distance to compute. [*a, *b) (empty when *a >= *b). */
static void wnetrze(int32_t j, float cx, float cy, float hx, float hy, float r, float m, int32_t *a, int32_t *b)
{
    float dy = fabsf((float)j + 0.5f - cy) - hy, hw = dy <= -r ? hx - m : hx - r; /* corner rows: inside the corners */
    *a = 1;
    *b = 0;
    if (dy > -m || hw < 0)
        return;
    *a = (int32_t)ceilf(cx - hw - 0.5f);
    *b = (int32_t)floorf(cx + hw - 0.5f) + 1;
}

static void box(struct k1_obraz *o, float x, float y, float w, float h, float r, float g, uint32_t kolor)
{
    int32_t x0, y0, x1, y1, i, j;
    float cx = x + w / 2, cy = y + h / 2;
    if (w <= 0 || h <= 0 || !k1_rw_ramka(o, x - 1, y - 1, x + w + 1, y + h + 1, &x0, &y0, &x1, &y1))
        return;
    r = ogr(r, 0.0f, fminf(w, h) / 2);
    for (j = y0; j < y1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        int32_t a, b;
        wnetrze(j, cx, cy, w / 2, h / 2, r, (g > 0 ? g + 0.5f : 0.5f) + 0.01f, &a, &b); /* + rounding */
        for (i = x0; i < x1; i++) {
            float d;
            uint32_t c;
            if (i >= a && i < b) { /* inside: a fill covers it, an outline does not touch it */
                int32_t k = b < x1 ? b : x1;
                if (g <= 0)
                    k1_naloz_kolor(row + i, kolor, k - i);
                i = k - 1;
                continue;
            }
            d = k1_rw_sd_box((float)i + 0.5f, (float)j + 0.5f, cx, cy, w / 2, h / 2, r);
            if (g > 0)
                d = fabsf(d + g / 2) - g / 2; /* outline inside the edge */
            c = pokr(d);
            if (c)
                row[i] = mieszaj(row[i], kolor, c);
        }
    }
}

void k1_zaokraglony(struct k1_obraz *o, float x, float y, float w, float h, float r, uint32_t kolor)
{
    k1_obrys(o, x, y, w, h, r, 0, kolor);
}

void k1_obrys(struct k1_obraz *o, float x, float y, float w, float h, float r, float g, uint32_t kolor)
{
    if (w > 0 && h > 0 && k1_skala() != 100) {
        krawedzie(&x, &y, &w, &h);
        r = k1_na_ekran_f(r);
        g = grubosc(g);
    }
    box(o, x, y, w, h, r, g, kolor);
}

/* A box and its shadow, `dy` lower. */
struct cien {
    float cx, cy, hx, hy, r, dy, rozmycie;
    uint32_t alfa;
};

/* The shadow's opacity in one pixel. Only outside the box itself: a translucent panel must not show its shadow through
 * itself (and an offset shadow must stay solid under the box's edge). */
static uint8_t cien_w(const struct cien *c, int32_t i, int32_t j)
{
    float px = (float)i + 0.5f, py = (float)j + 0.5f;
    float d = k1_rw_sd_box(px, py, c->cx, c->cy + c->dy, c->hx, c->hy, c->r);
    float poza = ogr(k1_rw_sd_box(px, py, c->cx, c->cy, c->hx, c->hy, c->r) + 0.5f, 0.0f, 1.0f);
    float a = d <= 0 ? (float)c->alfa : (float)c->alfa * expf(-(d * d) / (0.25f * c->rozmycie * c->rozmycie));
    return (uint8_t)(a * poza);
}

/* Row j's opacities into al[] (its pixel 0 is column x0), but those of [*a, *b) — inside the box, no shadow there. 0.33.8:
 * between the corners (`od`..`do_`) one value serves the whole row. */
static void cien_wiersz(const struct cien *c, int32_t j, int32_t x0, int32_t x1, int32_t od, int32_t do_, uint8_t *al, int32_t *a,
                        int32_t *b)
{
    wnetrze(j, c->cx, c->cy, c->hx, c->hy, c->r, 0.51f, a, b); /* half a px inside (`poza` is 0 there) + rounding */
    *a = *a < x0 ? x0 : *a;
    *b = *b > x1 ? x1 : *b;
    if (*a >= *b)
        *a = *b = x1;
    for (int32_t i = x0; i < x1; i++) {
        if (i == *a) {
            i = *b - 1;
        } else if (i >= od && i < do_) {
            int32_t k = do_ < x1 ? do_ : x1;
            k = i < *a && *a < k ? *a : k;
            memset(al + (i - x0), cien_w(c, i, j), (size_t)(k - i));
            i = k - 1;
        } else {
            al[i - x0] = cien_w(c, i, j);
        }
    }
}

void k1_cien(struct k1_obraz *o, float x, float y, float w, float h, float r, float dy, float rozmycie, uint32_t alfa)
{
    static uint8_t al[CIEN_SZER];
    struct cien c;
    int32_t x0, y0, x1, y1, od, do_, a = 0, b = 0;
    int bok = 0;
    if (w > 0 && h > 0 && k1_skala() != 100) {
        krawedzie(&x, &y, &w, &h);
        r = k1_na_ekran_f(r);
        dy = k1_na_ekran_f(dy);
        rozmycie = k1_na_ekran_f(rozmycie);
    }
    r = ogr(r, 0.0f, fminf(w, h) / 2);
    c = (struct cien){ x + w / 2, y + h / 2, w / 2, h / 2, r, dy, rozmycie, alfa > 255 ? 255 : alfa };
    if (w <= 0 || h <= 0 ||
        !k1_rw_ramka(o, x - rozmycie, y + dy - rozmycie, x + w + rozmycie, y + dy + h + rozmycie, &x0, &y0, &x1, &y1))
        return;
    x1 = x1 - x0 > CIEN_SZER ? x0 + CIEN_SZER : x1;
    od = (int32_t)ceilf(c.cx - c.hx + r) + 1; /* surely between the corners, whatever the rounding */
    do_ = (int32_t)floorf(c.cx + c.hx - r) - 1;
    if (r < 1) /* sharp corners: pixel by pixel */
        od = do_ = x1;
    for (int32_t j = y0; j < y1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        /* beside both boxes' straight sides the distance is that of the column: the row above had the same */
        int teraz = r >= 1 && fabsf((float)j + 0.5f - c.cy) <= c.hy - r - 1 && fabsf((float)j + 0.5f - c.cy - dy) <= c.hy - r - 1;
        if (!teraz || !bok)
            cien_wiersz(&c, j, x0, x1, od, do_, al, &a, &b);
        bok = teraz;
        k1_naloz_cien(row + x0, al, a - x0);
        k1_naloz_cien(row + b, al + (b - x0), x1 - b);
    }
}

/* Circles keep their exact centre and radius (rounded edges would make a small one an ellipse). */
void k1_kolo(struct k1_obraz *o, float cx, float cy, float r, uint32_t kolor)
{
    cx = k1_na_ekran_f(cx);
    cy = k1_na_ekran_f(cy);
    r = k1_na_ekran_f(r);
    box(o, cx - r, cy - r, 2 * r, 2 * r, r, 0, kolor);
}

void k1_okrag(struct k1_obraz *o, float cx, float cy, float r, float g, uint32_t kolor)
{
    cx = k1_na_ekran_f(cx);
    cy = k1_na_ekran_f(cy);
    r = k1_na_ekran_f(r);
    if (k1_skala() != 100)
        g = grubosc(g);
    box(o, cx - r - g / 2, cy - r - g / 2, 2 * r + g, 2 * r + g, r + g / 2, g, kolor);
}

void k1_luk(struct k1_obraz *o, float cx, float cy, float r, float g, float od, float ile, uint32_t kolor)
{
    const float obrot = 6.28318531f;
    float ax, ay, bx, by;
    int32_t x0, y0, x1, y1;
    cx = k1_na_ekran_f(cx), cy = k1_na_ekran_f(cy), r = k1_na_ekran_f(r);
    if (k1_skala() != 100)
        g = grubosc(g);
    ile = ogr(ile, 0.0f, 1.0f);
    if (ile <= 0 || !k1_rw_ramka(o, cx - r - g, cy - r - g, cx + r + g, cy + r + g, &x0, &y0, &x1, &y1))
        return;
    ax = cx + r * sinf(od * obrot), ay = cy - r * cosf(od * obrot); /* its ends */
    bx = cx + r * sinf((od + ile) * obrot), by = cy - r * cosf((od + ile) * obrot);
    for (int32_t j = y0; j < y1; j++)
        for (int32_t i = x0; i < x1; i++) {
            float dx = (float)i + 0.5f - cx, dy = (float)j + 0.5f - cy, d = fabsf(sqrtf(dx * dx + dy * dy) - r) - g / 2, u;
            uint32_t c;
            if (d >= 0.5f)
                continue;
            u = atan2f(dx, -dy) / obrot - od;
            if (u - floorf(u) > ile) /* past an end: its round cap */
                d = fminf(hypotf(dx + cx - ax, dy + cy - ay), hypotf(dx + cx - bx, dy + cy - by)) - g / 2;
            if ((c = pokr(d)) != 0)
                o->px[(size_t)j * o->krok + (size_t)i] = mieszaj(o->px[(size_t)j * o->krok + (size_t)i], kolor, c);
        }
}

float k1_rw_sd_kreska(float px, float py, float ax, float ay, float bx, float by)
{
    float pax = px - ax, pay = py - ay, bax = bx - ax, bay = by - ay;
    float dd = bax * bax + bay * bay, h = dd > 0 ? ogr((pax * bax + pay * bay) / dd, 0.0f, 1.0f) : 0.0f;
    float qx = pax - bax * h, qy = pay - bay * h;
    return sqrtf(qx * qx + qy * qy);
}

void k1_kreska(struct k1_obraz *o, float x0f, float y0f, float x1f, float y1f, float g, uint32_t kolor)
{
    int32_t x0, y0, x1, y1, i, j;
    if (k1_skala() != 100) { /* exactly: a chevron or a chart's line keeps its shape; at least 1 px wide */
        x0f = k1_na_ekran_f(x0f);
        y0f = k1_na_ekran_f(y0f);
        x1f = k1_na_ekran_f(x1f);
        y1f = k1_na_ekran_f(y1f);
        g = fmaxf(1.0f, k1_na_ekran_f(g));
    }
    if (!k1_rw_ramka(o, fminf(x0f, x1f) - g, fminf(y0f, y1f) - g, fmaxf(x0f, x1f) + g, fmaxf(y0f, y1f) + g, &x0, &y0, &x1, &y1))
        return;
    for (j = y0; j < y1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        for (i = x0; i < x1; i++) {
            uint32_t c = pokr(k1_rw_sd_kreska((float)i + 0.5f, (float)j + 0.5f, x0f, y0f, x1f, y1f) - g / 2);
            if (c)
                row[i] = mieszaj(row[i], kolor, c);
        }
    }
}

/* Signed distance from p to triangle a b c (negative inside; either winding): the nearest edge, the sign from the edges'
 * sides — as k1_rw_sd_kreska, but filled. */
static float sd_trojkat(float px, float py, const float *x, const float *y)
{
    float d = 1e30f, s = 1.0f;
    float w = (x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]);
    int wew = 1;
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        float c = (x[j] - x[i]) * (py - y[i]) - (y[j] - y[i]) * (px - x[i]);
        d = fminf(d, k1_rw_sd_kreska(px, py, x[i], y[i], x[j], y[j]));
        wew &= w >= 0 ? c >= 0 : c <= 0;
    }
    if (wew)
        s = -1.0f;
    return s * d;
}

/* 0.24.0 (#71): a filled triangle, every pixel by its coverage — no rows of lines (they overlapped into stripes and
 * stepped along the slanted edges, more so in a scale other than 100 %). */
void k1_trojkat(struct k1_obraz *o, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t kolor)
{
    float x[3] = { k1_na_ekran_f(x0), k1_na_ekran_f(x1), k1_na_ekran_f(x2) };
    float y[3] = { k1_na_ekran_f(y0), k1_na_ekran_f(y1), k1_na_ekran_f(y2) };
    int32_t a0, b0, a1, b1, i, j;
    if (!k1_rw_ramka(o, fminf(x[0], fminf(x[1], x[2])) - 1, fminf(y[0], fminf(y[1], y[2])) - 1,
                     fmaxf(x[0], fmaxf(x[1], x[2])) + 1, fmaxf(y[0], fmaxf(y[1], y[2])) + 1, &a0, &b0, &a1, &b1))
        return;
    for (j = b0; j < b1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        for (i = a0; i < a1; i++) {
            uint32_t c = pokr(sd_trojkat((float)i + 0.5f, (float)j + 0.5f, x, y));
            if (c)
                row[i] = mieszaj(row[i], kolor, c);
        }
    }
}

/* A battery's shape (interface px): the body with its outline, the terminal and the fill 'przerwa' inside the outline. */
struct bateria_ksztalt {
    float w, h, r, g, przerwa, r_wyp, min_wyp, kw, kh, kr;
};
static const struct bateria_ksztalt BATERIE[] = {
    [K1_BATERIA_PASEK] = { 22, 12, 3, 1.25f, 0.75f, 1.5f, 2, 2.5f, 4, 1 },
    [K1_BATERIA_DUZA] = { 30, 16, 4, 1.5f, 1, 2, 0, 3, 6, 1.2f },
};

/* At 100 % the shape is drawn as given. At another scale the outline's edges and width are whole screen px, and the
 * terminal and the fill are laid out inside the outline as rounded, so the gaps match on every side (0.23.0: the fill
 * sat a pixel off the middle at 125 %). */
void k1_bateria_rysuj(struct k1_obraz *o, enum k1_bateria_rodzaj rodzaj, float x, float y, int procent,
                      uint32_t kolor, uint32_t wypelnienie)
{
    const struct bateria_ksztalt *k = &BATERIE[rodzaj];
    float w = k->w, h = k->h, g = k->g, przerwa = k->przerwa, kh = k->kh, s = 1, pelna, wyp;
    if (k1_skala() != 100) {
        krawedzie(&x, &y, &w, &h);
        g = grubosc(g);
        przerwa = fmaxf(1.0f, roundf(k1_na_ekran_f(przerwa)));
        kh = roundf(k1_na_ekran_f(kh));
        if (fmodf(h - kh, 2) != 0) /* the terminal on the body's middle: the same parity */
            kh += 1;
        s = k1_na_ekran_f(1);
    }
    box(o, x, y, w, h, k->r * s, g, kolor);
    box(o, x + w + 0.5f * s, y + (h - kh) / 2, k->kw * s, kh, k->kr * s, 0, kolor);
    if (procent < 0)
        return;
    pelna = w - 2 * (g + przerwa);
    wyp = fmaxf(pelna * (float)(procent > 100 ? 100 : procent) / 100.0f, k->min_wyp * s);
    box(o, x + g + przerwa, y + g + przerwa, wyp, h - 2 * (g + przerwa), k->r_wyp * s, 0, wypelnienie);
}

void k1_bateria(struct k1_obraz *o, float x, float y, int procent, int niska, uint32_t alfa)
{
    const uint32_t krem = k1_kolor(K1_KREM, alfa);
    k1_bateria_rysuj(o, K1_BATERIA_PASEK, x, y, procent, krem, niska ? k1_kolor(K1_TERAKOTA, alfa) : krem);
}
