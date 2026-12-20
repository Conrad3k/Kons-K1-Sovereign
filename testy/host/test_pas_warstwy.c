/* K1 — host test of pas_warstwy.c (0.25.0): which rows of a zone window's picture go on the layer when something
 * covers part of it. The cases of the screen (a maximized window under the bottom panel's margin, a menu, a window
 * partly below the screen) and a comparison with a plain row-by-row count over many random layouts; then the parts of a
 * damaged rectangle outside the band (what the processor still composes). */
#include <stdint.h>
#include <stdlib.h>

#include "k1_test_host.h"
#include "pas_warstwy.h"

#define WYS_MAKS 256

/* The reference: every row of the picture marked by hand, the longest free run (the upper of two as long). */
static int wzor(const struct prost *o, const struct prost *nad, int n, int32_t ew, int32_t eh, struct pas_warstwy *p)
{
    char zajety[WYS_MAKS];
    int32_t y, od = 0, dl = 0, naj = 0, naj_od = 0;
    if (o->x < 0 || o->x + o->w > ew)
        return -1;
    for (y = 0; y < o->h; y++) {
        int32_t ey = o->y + y;
        zajety[y] = ey < 0 || ey >= eh;
        for (int i = 0; i < n; i++)
            if (nad[i].w > 0 && nad[i].h > 0 && nad[i].x < o->x + o->w && nad[i].x + nad[i].w > o->x && ey >= nad[i].y &&
                ey < nad[i].y + nad[i].h)
                zajety[y] = 1;
    }
    for (y = 0; y <= o->h; y++) {
        if (y < o->h && !zajety[y]) {
            if (dl++ == 0)
                od = y;
            continue;
        }
        if (dl > naj)
            naj = dl, naj_od = od;
        dl = 0;
    }
    if (naj * 2 < o->h)
        return -1;
    p->od = naj_od, p->wys = naj;
    return 0;
}

static int32_t los(int32_t a, int32_t b)
{
    return a + (int32_t)(rand() % (b - a + 1));
}

static void losowe(void)
{
    int zle = 0, z_pasem = 0, bez = 0;
    srand(2025);
    for (int t = 0; t < 20000; t++) {
        struct prost o = { los(-20, 120), los(-60, 160), los(1, 200), los(1, WYS_MAKS) }, nad[8];
        struct pas_warstwy a = { -7, -7 }, b = { -7, -7 };
        int n = los(0, 8), ra, rb;
        for (int i = 0; i < n; i++)
            nad[i] = (struct prost){ los(-40, 320), los(-80, 420), los(-2, 220), los(-2, 120) };
        ra = pas_warstwy(&o, nad, n, 320, 300, &a);
        rb = wzor(&o, nad, n, 320, 300, &b);
        zle += ra != rb || (ra == 0 && (a.od != b.od || a.wys != b.wys));
        z_pasem += ra == 0, bez += ra != 0;
    }
    EXPECT(zle == 0);
    EXPECT(z_pasem > 1000 && bez > 1000); /* both answers really met */
}

static void ekran(void)
{
    /* 1920 × 1080: a maximized picture from under the window's bar down to the panel's visible edge + 16 px margin */
    struct prost o = { 0, 76, 1920, 964 }, panel = { 0, 1024, 1920, 56 }, pasek_gorny = { 0, 0, 1920, 36 };
    struct prost nad[PAS_NAD_MAKS + 1];
    struct pas_warstwy p = { 0 };
    EXPECT(pas_warstwy(&o, NULL, 0, 1920, 1080, &p) == 0 && p.od == 0 && p.wys == 964); /* nothing above: all of it */
    nad[0] = panel, nad[1] = pasek_gorny;
    EXPECT(pas_warstwy(&o, nad, 2, 1920, 1080, &p) == 0 && p.od == 0 && p.wys == 948); /* all but the margin's rows */
    /* a centred panel narrower than the picture still takes whole rows */
    nad[0] = (struct prost){ 600, 1024, 720, 56 };
    EXPECT(pas_warstwy(&o, nad, 1, 1920, 1080, &p) == 0 && p.od == 0 && p.wys == 948);
    /* beside the picture, not over it: ignored */
    nad[0] = (struct prost){ 1920, 500, 300, 100 };
    EXPECT(pas_warstwy(&o, nad, 1, 1920, 1080, &p) == 0 && p.wys == 964);
    /* a menu of the top bar over the picture's top: the rows under it */
    nad[0] = panel, nad[1] = (struct prost){ 1500, 0, 380, 300 };
    EXPECT(pas_warstwy(&o, nad, 2, 1920, 1080, &p) == 0 && p.od == 224 && p.wys == 724);
    /* the Start menu from the bottom over most of the picture: under half left, no band */
    nad[1] = (struct prost){ 660, 300, 600, 724 };
    EXPECT(pas_warstwy(&o, nad, 2, 1920, 1080, &p) != 0);
    /* a window in the middle: the longer side; two as long — the upper */
    o = (struct prost){ 100, 100, 400, 400 };
    nad[0] = (struct prost){ 0, 200, 600, 10 };
    EXPECT(pas_warstwy(&o, nad, 1, 1920, 1080, &p) == 0 && p.od == 110 && p.wys == 290);
    nad[0] = (struct prost){ 0, 290, 600, 20 };
    EXPECT(pas_warstwy(&o, nad, 1, 1920, 1080, &p) != 0); /* 190 + 190 rows: neither half */
    o.h = 380;
    EXPECT(pas_warstwy(&o, nad, 1, 1920, 1080, &p) == 0 && p.od == 0 && p.wys == 190); /* exactly half: the upper */
    /* rectangles one in another, touching, in any order */
    o = (struct prost){ 0, 0, 100, 100 };
    nad[0] = (struct prost){ 0, 50, 10, 30 }, nad[1] = (struct prost){ 0, 55, 10, 5 }, nad[2] = (struct prost){ 0, 80, 10, 20 };
    EXPECT(pas_warstwy(&o, nad, 3, 1920, 1080, &p) == 0 && p.od == 0 && p.wys == 50);
    /* partly below the screen: only rows on it; sideways out: none */
    o = (struct prost){ 0, 900, 800, 300 };
    EXPECT(pas_warstwy(&o, NULL, 0, 1920, 1080, &p) == 0 && p.od == 0 && p.wys == 180);
    o.y = 950;
    EXPECT(pas_warstwy(&o, NULL, 0, 1920, 1080, &p) != 0);
    o = (struct prost){ -1, 0, 800, 300 };
    EXPECT(pas_warstwy(&o, NULL, 0, 1920, 1080, &p) != 0);
    o = (struct prost){ 1200, 0, 721, 300 };
    EXPECT(pas_warstwy(&o, NULL, 0, 1920, 1080, &p) != 0);
    /* empty rectangles count for nothing; too many — no band; an empty picture — none */
    o = (struct prost){ 0, 0, 100, 100 };
    nad[0] = (struct prost){ 0, 0, 0, 100 }, nad[1] = (struct prost){ 0, 0, 100, -5 };
    EXPECT(pas_warstwy(&o, nad, 2, 1920, 1080, &p) == 0 && p.wys == 100);
    for (int i = 0; i <= PAS_NAD_MAKS; i++)
        nad[i] = (struct prost){ 5000, 0, 1, 1 };
    EXPECT(pas_warstwy(&o, nad, PAS_NAD_MAKS, 1920, 1080, &p) == 0);
    EXPECT(pas_warstwy(&o, nad, PAS_NAD_MAKS + 1, 1920, 1080, &p) != 0);
    EXPECT(pas_warstwy(&o, nad, -1, 1920, 1080, &p) != 0);
    o.h = 0;
    EXPECT(pas_warstwy(&o, NULL, 0, 1920, 1080, &p) != 0);
    /* extreme coordinates: no overflow (UBSan) */
    o = (struct prost){ 0, INT32_MAX - 10, 10, 10 };
    nad[0] = (struct prost){ INT32_MAX - 5, INT32_MAX - 5, INT32_MAX, INT32_MAX };
    EXPECT(pas_warstwy(&o, nad, 1, 1920, 1080, &p) != 0);
}

/* The parts outside the band, with the band's own rows, cover r exactly once. */
static int dokladnie(const struct prost *r, int32_t y, int32_t wys)
{
    struct prost cz[2];
    int n = pas_poza(r, y, wys, cz);
    int64_t wiersze = 0;
    int64_t g = r->y > y ? r->y : y, d = (int64_t)r->y + r->h < (int64_t)y + wys ? (int64_t)r->y + r->h : (int64_t)y + wys;
    for (int i = 0; i < n; i++) {
        if (cz[i].x != r->x || cz[i].w != r->w || cz[i].h <= 0 || cz[i].y < r->y || cz[i].y + cz[i].h > r->y + r->h)
            return 0;
        if (cz[i].y < y + wys && cz[i].y + cz[i].h > y) /* never a row of the band */
            return 0;
        wiersze += cz[i].h;
    }
    if (n == 2 && cz[0].y >= cz[1].y)
        return 0;
    return wiersze + (d > g ? d - g : 0) == r->h;
}

static void poza(void)
{
    struct prost cz[2], r = { 10, 100, 50, 200 };
    int zle = 0;
    EXPECT(pas_poza(&r, 50, 400, cz) == 0); /* inside the band: nothing for the processor */
    EXPECT(pas_poza(&r, 150, 50, cz) == 2 && cz[0].y == 100 && cz[0].h == 50 && cz[1].y == 200 && cz[1].h == 100);
    EXPECT(pas_poza(&r, 0, 50, cz) == 1 && cz[0].y == 100 && cz[0].h == 200);  /* band above: all of r */
    EXPECT(pas_poza(&r, 400, 50, cz) == 1 && cz[0].y == 100 && cz[0].h == 200); /* band below: all of r */
    EXPECT(pas_poza(&r, 100, 150, cz) == 1 && cz[0].y == 250 && cz[0].h == 50); /* from the band's bottom */
    r.h = 0;
    EXPECT(pas_poza(&r, 0, 10, cz) == 0);
    srand(7);
    for (int t = 0; t < 20000; t++) {
        struct prost q = { los(-50, 50), los(-100, 100), los(1, 80), los(1, 200) };
        zle += !dokladnie(&q, los(-150, 250), los(0, 200));
    }
    EXPECT(zle == 0);
}

int main(void)
{
    ekran();
    losowe();
    poza();
    return K1_TEST_KONIEC("test_pas_warstwy");
}
