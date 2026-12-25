#include "k1_rysuj.h"

#include "k1_jezyk.h"
#include "k1_rysuj_wew.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

uint32_t k1_kolor(uint32_t rgb, uint32_t alfa)
{
    uint32_t a = alfa > 255 ? 255 : alfa;
    uint32_t r = (((rgb >> 16) & 0xff) * a + 127) / 255, g = (((rgb >> 8) & 0xff) * a + 127) / 255,
             b = ((rgb & 0xff) * a + 127) / 255;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

void k1_wyczysc(struct k1_obraz *o, uint32_t kolor)
{
    uint32_t x, y;
    for (y = 0; y < o->wys; y++)
        for (x = 0; x < o->szer; x++)
            o->px[(size_t)y * o->krok + x] = kolor;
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
    int32_t x0, y0, x1, y1, i, j;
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
    for (j = y0; j < y1; j++) {
        uint32_t *r = o->px + (size_t)j * o->krok;
        for (i = x0; i < x1; i++)
            r[i] = (kolor >> 24) == 255 ? kolor : mieszaj(r[i], kolor, 256);
    }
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
                if (g <= 0)
                    row[i] = (kolor >> 24) == 255 ? kolor : mieszaj(row[i], kolor, 256);
                else
                    i = b - 1;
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

void k1_cien(struct k1_obraz *o, float x, float y, float w, float h, float r, float dy, float rozmycie, uint32_t alfa)
{
    int32_t x0, y0, x1, y1, i, j;
    float cx, cy;
    if (w > 0 && h > 0 && k1_skala() != 100) {
        krawedzie(&x, &y, &w, &h);
        r = k1_na_ekran_f(r);
        dy = k1_na_ekran_f(dy);
        rozmycie = k1_na_ekran_f(rozmycie);
    }
    cx = x + w / 2;
    cy = y + h / 2;
    r = ogr(r, 0.0f, fminf(w, h) / 2);
    if (w <= 0 || h <= 0 ||
        !k1_rw_ramka(o, x - rozmycie, y + dy - rozmycie, x + w + rozmycie, y + dy + h + rozmycie, &x0, &y0, &x1, &y1))
        return;
    for (j = y0; j < y1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        for (i = x0; i < x1; i++) {
            float px = (float)i + 0.5f, py = (float)j + 0.5f;
            float d = k1_rw_sd_box(px, py, cx, cy + dy, w / 2, h / 2, r);
            /* Only outside the box itself: a translucent panel must not show its shadow through
             * itself (and an offset shadow must stay solid under the box's edge). */
            float poza = ogr(k1_rw_sd_box(px, py, cx, cy, w / 2, h / 2, r) + 0.5f, 0.0f, 1.0f);
            float a = d <= 0 ? (float)alfa : (float)alfa * expf(-(d * d) / (0.25f * rozmycie * rozmycie));
            a *= poza;
            if (a >= 1.0f)
                row[i] = mieszaj(row[i], (uint32_t)a << 24, 256);
        }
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

/* ---- text ---- */

const struct k1_glif *k1_glif(const struct k1_czcionka *c, uint32_t kod)
{
    uint32_t lo = 0, hi = c->n;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2;
        if (c->glify[m].kod == kod)
            return &c->glify[m];
        if (c->glify[m].kod < kod)
            lo = m + 1;
        else
            hi = m;
    }
    return NULL;
}

int k1_utf8(const char *s, uint32_t n, uint32_t *kod)
{
    const unsigned char *u = (const unsigned char *)s;
    uint32_t c, len, i, min;
    *kod = 0xfffd;
    if (n == 0)
        return 1;
    if (u[0] < 0x80) {
        *kod = u[0];
        return 1;
    }
    if ((u[0] & 0xe0) == 0xc0) {
        len = 2;
        c = u[0] & 0x1f;
        min = 0x80;
    } else if ((u[0] & 0xf0) == 0xe0) {
        len = 3;
        c = u[0] & 0x0f;
        min = 0x800;
    } else if ((u[0] & 0xf8) == 0xf0) {
        len = 4;
        c = u[0] & 0x07;
        min = 0x10000;
    } else {
        return 1;
    }
    if (len > n)
        return 1;
    for (i = 1; i < len; i++) {
        if ((u[i] & 0xc0) != 0x80)
            return 1;
        c = (c << 6) | (u[i] & 0x3f);
    }
    if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
        return 1;
    *kod = c;
    return (int)len;
}

size_t k1_utf8_poczatek(const char *s, size_t p)
{
    while (p > 0 && ((unsigned char)s[p] & 0xc0) == 0x80)
        p--;
    return p;
}

size_t k1_utf8_znaki(const char *s, size_t n)
{
    size_t z = 0, i;
    for (i = 0; i < n; i++)
        z += ((unsigned char)s[i] & 0xc0) != 0x80;
    return z;
}

int k1_utf8_zapisz(uint32_t kod, char *dst, uint32_t miejsce)
{
    unsigned char *d = (unsigned char *)dst;
    if (kod < 0x80 && miejsce >= 1) {
        d[0] = (unsigned char)kod;
        return 1;
    }
    if (kod < 0x800 && miejsce >= 2) {
        d[0] = (unsigned char)(0xc0 | (kod >> 6));
        d[1] = (unsigned char)(0x80 | (kod & 0x3f));
        return 2;
    }
    if (kod >= 0x800 && kod < 0x10000 && (kod < 0xd800 || kod > 0xdfff) && miejsce >= 3) {
        d[0] = (unsigned char)(0xe0 | (kod >> 12));
        d[1] = (unsigned char)(0x80 | ((kod >> 6) & 0x3f));
        d[2] = (unsigned char)(0x80 | (kod & 0x3f));
        return 3;
    }
    return 0;
}

static const struct k1_glif *znak(const struct k1_czcionka *c, uint32_t kod)
{
    const struct k1_glif *g = k1_glif(c, kod);
    return g != NULL ? g : k1_glif(c, '?');
}

static void glif(struct k1_obraz *o, const struct k1_czcionka *c, const struct k1_glif *g, int32_t x, int32_t y,
                 uint32_t kolor)
{
    int32_t i, j, gx = x + g->lewo, gy = y - g->gora;
    for (j = 0; j < (int32_t)g->wys; j++) {
        int32_t py = gy + j;
        if (py < 0 || py >= (int32_t)o->wys)
            continue;
        for (i = 0; i < (int32_t)g->szer; i++) {
            int32_t px = gx + i;
            uint32_t a;
            if (px < 0 || px >= (int32_t)o->szer)
                continue;
            a = c->piksele[g->dane + (uint32_t)j * g->szer + (uint32_t)i];
            if (a)
                o->px[(size_t)py * o->krok + (size_t)px] =
                    mieszaj(o->px[(size_t)py * o->krok + (size_t)px], kolor, a + (a >> 7));
        }
    }
}

/* The font of style `cz` at the process's scale. */
static const struct k1_czcionka *czcionka(enum k1_cz cz)
{
    return &k1_czcionki[k1_skala_nr()][cz];
}

int32_t k1_znak_krok(enum k1_cz cz, uint32_t kod)
{
    const struct k1_glif *g = znak(czcionka(cz), kod);
    int s = k1_skala();
    if (g == NULL)
        return 0;
    return s == 100 ? (int32_t)g->krok : (int32_t)(((int64_t)g->krok * 100 + s / 2) / s);
}

/* The width of `s` in screen px. */
static int32_t szer_ekranu(const struct k1_czcionka *c, const char *s)
{
    uint32_t n = (uint32_t)strlen(s), kod;
    int32_t w = 0;
    while (n > 0) {
        int l = k1_utf8(s, n, &kod);
        const struct k1_glif *g = znak(c, kod);
        if (g)
            w += g->krok;
        s += l;
        n -= (uint32_t)l;
    }
    return (w + 32) / 64;
}

int32_t k1_tekst_szer(enum k1_cz cz, const char *s)
{
    return k1_na_interfejs(szer_ekranu(czcionka(cz), s));
}

/* Text in screen px: from the pen at (x, y), cut with "…" to `max_szer` (> 0). Returns the width drawn. */
static int32_t tekst_ekranu(struct k1_obraz *o, const struct k1_czcionka *c, int32_t x, int32_t y, const char *s,
                            uint32_t kolor, int32_t max_szer)
{
    const struct k1_glif *kropki = k1_glif(c, 0x2026);
    uint32_t n = (uint32_t)strlen(s), kod;
    int32_t pen = 0, limit = -1;
    if (max_szer > 0 && szer_ekranu(c, s) > max_szer) {
        limit = (max_szer - (kropki ? (kropki->krok + 32) / 64 : 0)) * 64;
        if (limit < 0) /* not even "…" fits: nothing (it used to draw the whole text past the box) */
            return 0;
    }
    while (n > 0) {
        int l = k1_utf8(s, n, &kod);
        const struct k1_glif *g = znak(c, kod);
        if (g) {
            if (limit >= 0 && pen + g->krok > limit) {
                if (kropki)
                    glif(o, c, kropki, x + (pen + 32) / 64, y, kolor);
                return (pen + 32) / 64 + (kropki ? (kropki->krok + 32) / 64 : 0);
            }
            glif(o, c, g, x + (pen + 32) / 64, y, kolor);
            pen += g->krok;
        }
        s += l;
        n -= (uint32_t)l;
    }
    return (pen + 32) / 64;
}

int32_t k1_tekst(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, const char *s, uint32_t kolor,
                 int32_t max_szer)
{
    int32_t max_ekranu = max_szer;
    if (k1_tekst_proba != NULL)
        k1_tekst_proba(s, max_szer > 0 && k1_tekst_szer(cz, s) > max_szer);
    if (k1_skala() == 100)
        return tekst_ekranu(o, czcionka(cz), x, y, s, kolor, max_szer);
    if (max_szer > 0) { /* the limit rounded down: the text never reaches past `max_szer` interface px */
        max_ekranu = (int32_t)((int64_t)max_szer * k1_skala() / 100);
        if (max_ekranu == 0)
            return 0;
    }
    return k1_na_interfejs(tekst_ekranu(o, czcionka(cz), k1_na_ekran(x), k1_na_ekran(y), s, kolor, max_ekranu));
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
