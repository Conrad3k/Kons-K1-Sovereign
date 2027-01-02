/* K1 — host test of the shadows and of the movements (0.33.8): under a window (src/ekran/cien.c) and under a panel or a menu (k1_cien,
 * src/przybornik/k1_rysuj.c). Both take their opacities from a few distances instead of one for every pixel; here is the
 * formula for every pixel, as it was before, and the two pictures are the same to the bit — for windows of every size, at every
 * place, cut in every way, and for panels at every scale. ASan/UBSan. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "cien.h"
#include "k1_grafika.h"
#include "k1_rysuj.h"
#include "k1_test_host.h"
#include "ruch.h"

enum { W = 420, H = 360 };
static uint32_t przed[W * H], mamy[W * H], wzor[W * H];
static unsigned ziarno = 11;

static int32_t los(int32_t od, int32_t do_)
{
    return od + rand_r(&ziarno) % (do_ - od + 1);
}

static float odleglosc(float px, float py, float cx, float cy, float hx, float hy, float r)
{
    float qx = fabsf(px - cx) - hx + r, qy = fabsf(py - cy) - hy + r;
    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.0f) - r;
}

static uint32_t mnoz255(uint32_t x, uint32_t a)
{
    uint32_t t = x * a + 128;
    return (t + (t >> 8)) >> 8;
}

/* The shadow of a window, pixel by pixel. */
static void okno_wzor(const struct prost *o, int mocny, const struct prost *k)
{
    float cx = (float)o->x + (float)o->w / 2, cy = (float)o->y + (float)o->h / 2 + 6;
    uint32_t sila = mocny ? 70 : 46;
    for (int32_t j = k->y; j < k->y + k->h; j++)
        for (int32_t i = k->x; i < k->x + k->w; i++) {
            uint32_t *px = &wzor[j * W + i], a = sila, ia;
            float d = odleglosc((float)i + 0.5f, (float)j + 0.5f, cx, cy, (float)o->w / 2 - 4, (float)o->h / 2 - 4, 14);
            if (i < o->x - CIEN || i >= o->x + o->w + CIEN || j < o->y - CIEN || j >= o->y + o->h + CIEN || d < -14 ||
                (j >= o->y + 12 && j < o->y + o->h - 12 && i >= o->x && i < o->x + o->w))
                continue;
            if (d >= 0) {
                int n = (int)(d * 8.0f);
                float e = (float)n / 8.0f;
                a = n >= CIEN * 8 + 64 ? 0 : (uint8_t)((float)sila * expf(-(e + 4) * (e + 4) / 200.0f));
            }
            if (a == 0)
                continue;
            ia = 255 - a;
            *px = mnoz255((*px >> 16) & 0xff, ia) << 16 | mnoz255((*px >> 8) & 0xff, ia) << 8 | mnoz255(*px & 0xff, ia);
        }
}

static void nowe_piksele(void)
{
    for (int i = 0; i < W * H; i++)
        przed[i] = (uint32_t)rand_r(&ziarno) * 3u;
}

static void t_okno(void)
{
    unsigned long zle = 0;
    for (int proba = 0; proba < 1200; proba++) {
        int32_t maly = proba % 10 == 0; /* smaller than its own corners */
        struct prost o = { los(-120, W), los(-120, H), los(1, maly ? 40 : 360), los(1, maly ? 40 : 300) };
        struct prost k = { los(0, W - 1), los(0, H - 1), 0, 0 };
        k = proba % 3 == 0 ? (struct prost){ 0, 0, W, H } : (struct prost){ k.x, k.y, los(1, W - k.x), los(1, H - k.y) };
        if (proba % 20 == 0)
            nowe_piksele();
        memcpy(mamy, przed, sizeof mamy);
        memcpy(wzor, przed, sizeof wzor);
        cien_okna(mamy, W, &o, proba % 2, &k);
        okno_wzor(&o, proba % 2, &k);
        zle += memcmp(mamy, wzor, sizeof mamy) != 0;
    }
    EXPECT(zle == 0);
}

static uint32_t czarny(uint32_t d, uint32_t a) /* black with opacity a over d */
{
    uint32_t w = a + ((d >> 24) * (255 - a) + 127) / 255;
    return w << 24 | (((d >> 16) & 255) * (255 - a) + 127) / 255 << 16 | (((d >> 8) & 255) * (255 - a) + 127) / 255 << 8 |
           ((d & 255) * (255 - a) + 127) / 255;
}

/* The shadow of a panel in screen px (the edges are rounded already), pixel by pixel. */
static void panel_wzor(float x, float y, float w, float h, float r, float dy, float rozmycie, uint32_t alfa)
{
    r = fminf(r, fminf(w, h) / 2);
    for (int32_t j = 0; j < H; j++)
        for (int32_t i = 0; i < W; i++) {
            float px = (float)i + 0.5f, py = (float)j + 0.5f, cx = x + w / 2, cy = y + h / 2, d, poza, a;
            if ((float)i < floorf(x - rozmycie) || (float)i >= ceilf(x + w + rozmycie) || (float)j < floorf(y + dy - rozmycie) ||
                (float)j >= ceilf(y + dy + h + rozmycie))
                continue;
            d = odleglosc(px, py, cx, cy + dy, w / 2, h / 2, r);
            poza = fminf(fmaxf(odleglosc(px, py, cx, cy, w / 2, h / 2, r) + 0.5f, 0.0f), 1.0f);
            a = d <= 0 ? (float)alfa : (float)alfa * expf(-(d * d) / (0.25f * rozmycie * rozmycie));
            a *= poza;
            if (a >= 1.0f)
                wzor[j * W + i] = czarny(wzor[j * W + i], (uint32_t)a);
        }
}

static void t_panel(void)
{
    static const float promienie[] = { 0, 1, 3, 8, 14, 16, 18 }, rozmycia[] = { 4, 10, 14, 16, 28 };
    struct k1_obraz o = { mamy, W, H, W };
    unsigned long zle = 0;
    for (int proba = 0; proba < 900; proba++) {
        float x = (float)los(-40, W), y = (float)los(-40, H), w = (float)los(1, 360), h = (float)los(1, 300);
        float r = promienie[proba % 7], rozmycie = rozmycia[proba % 5], dy = (float)los(0, 6);
        uint32_t alfa = (uint32_t)los(0, 120);
        if (proba % 4 == 3)
            x += 0.5f, w += 0.25f, y += 0.375f; /* a panel in movement */
        if (proba % 20 == 0)
            nowe_piksele();
        memcpy(mamy, przed, sizeof mamy);
        memcpy(wzor, przed, sizeof wzor);
        k1_cien(&o, x, y, w, h, r, dy, rozmycie, alfa);
        panel_wzor(x, y, w, h, r, dy, rozmycie, alfa);
        zle += memcmp(mamy, wzor, sizeof mamy) != 0;
    }
    EXPECT(zle == 0);
}

static uint32_t przenik1(uint32_t d, uint32_t z, uint32_t a)
{
    uint32_t w = 0;
    for (int k = 0; k < 32; k += 8)
        w |= (((d >> k & 255) * (256 - a) + (z >> k & 255) * a) >> 8) << k;
    return w;
}

/* One picture turning into another, one going dark (src/ekran/ruch.h): every strength, rows of every length. */
static void t_przenikanie(void)
{
    unsigned long zle = 0;
    for (uint32_t a = 0; a <= PELNA; a++)
        for (int32_t n = 0; n < 40; n++) {
            memcpy(mamy, przed, 200 * sizeof *mamy);
            ruch_przenik(mamy + 3, przed + 100, n, a);
            ruch_oslab(mamy + 103, mamy + 103, n, a);
            for (int i = 0; i < 200; i++) {
                int pierwszy = i >= 3 && i < 3 + n, drugi = i >= 103 && i < 103 + n;
                uint32_t w = pierwszy ? przenik1(przed[i], przed[100 + i - 3], a) : drugi ? przenik1(0, przed[i], a) : przed[i];
                zle += mamy[i] != w;
            }
        }
    EXPECT(zle == 0);
}

int main(void)
{
    nowe_piksele();
    t_przenikanie();
    t_okno();
    t_panel();
    return K1_TEST_KONIEC("test_cien");
}
