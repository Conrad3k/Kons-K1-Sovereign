/* K1 Podgląd — the view of the picture (0.8.2 step 4): turned (R, a quarter at a time), fitted to the window (never
 * enlarged above 100 %), zoomed in and out (− +, the owner's wish: levels of the fitted size, each change a short
 * animation; 0.30.0: the wheel and two fingers of a touchpad, at the pointer) and, when zoomed in, moved by dragging. The picture from dekoder is at most BOK × BOK
 * pixels; zooming in shows those pixels larger (up to 4 × — beyond that only blocks would grow). The file stays as it
 * is. Part of Podgląd (podglad.h).
 *
 * A photo larger than that picture (0.30.0, ADR 0117): once the view stands still, the part of the photo in it comes from
 * dekoder in the photo's own pixels (`ostry`, fragment.h) and takes the place of the enlarged ones; until then, and while
 * the view leaves it, the picture is there. The limit of 4 × is of the photo's pixels.
 *
 * Smooth (0.8.5 step 2): zooming and dragging only change the state; the pixels are computed once per frame, when the
 * window is drawn. While the picture moves they come from a smaller copy, bilinearly (skala.c: about 1/8 of the time);
 * ZOSTAJE after the last move the exact filter (k1_skaluj) draws it once more — sharp. The animation follows the clock,
 * not the frames: a slow frame skips ahead instead of making it longer.
 *
 * The view is in screen pixels (0.21.0, ADR 0089): at 150 % the window has 1.5 × the pixels and a photo fills them —
 * sharp, never a picture of 958 pixels stretched; "never enlarged above 100 %" means one pixel of the photo on one pixel
 * of the screen. */
#include <math.h>
#include <string.h>
#include <sys/mman.h>

#include "fragment.h"
#include "k1_dekoder.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_skala.h"
#include "k1_skaluj.h"
#include "k1_teraz.h"
#include "podglad.h"
#include "skala.h"

#define ANIMACJA 0.18     /* s: one change of the zoom */
#define ZABEK 1.25        /* × the zoom: one notch of the wheel */
#define KLATKA 15         /* ms between frames of it */
#define ZOSTAJE 0.12      /* s without a move: the exact view */
#define MAKS_PIKSEL 4.0   /* a pixel of the photo is never shown larger than this many pixels of the screen */

static const double POZIOMY[] = { 1, 1.5, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48 }; /* × the fitted size */
#define N_POZIOMOW (int)(sizeof POZIOMY / sizeof POZIOMY[0])

#define WIDOK_MAKS ((OKNO_SZER * 3 / 2) * (OKNO_WYS * 3 / 2)) /* the area in screen px at 150 % at most: less than the window */

static uint32_t obrocony[BOK * BOK], polowa[(BOK / 2) * (BOK / 2)], cwierc[(BOK / 4) * (BOK / 4)], widok[WIDOK_MAKS];
static struct sk_obraz kopie[SK_KOPIE] = { { obrocony, 0, 0 }, { polowa, 0, 0 }, { cwierc, 0, 0 } };
static const uint32_t *obraz_px; /* the picture as dekoder gave it (NULL: none) */
static int32_t zw, zh;         /* its size */
static int32_t pw, ph;         /* the photo itself */
static int obrot, pelne;       /* quarter turns to the right, 0..3; every pixel opaque */
static int32_t ow, oh;         /* obrocony: the picture turned */
static double skala = 1;       /* × the fitted size, as shown now */
static double cel = 1, od = 1, t0 = -1; /* the zoom wanted, where the animation started and when (-1: none) */
static double cx, cy;          /* the middle of the view, in pixels of obrocony */
static struct {
    int jest;
    double x, y, ex, ey; /* a point of obrocony, and where it stays: screen px from the middle of the area */
} kotwica;                     /* 0.30.0: zooming at the pointer; none: around the middle of the view */
static double szczyp_od = 1;   /* the zoom when the fingers of a pinch came down */
static int32_t ww, wh;         /* the view: widok, ww × wh screen px */
static double vx, vy, vw, vh;  /* the part of obrocony it shows */
static int nieaktualny, szybki; /* widok must be computed again; widok was computed the fast way */
static int przy_skali;         /* the interface scale ww, wh were computed at (another: computed again) */
static uint32_t ostry[K1_DEK_MAKS_W * K1_DEK_MAKS_H]; /* the part of the photo in view, turned as the picture */
static struct {
    struct fr_czesc cz;        /* which part (w 0: none) */
    struct fr_prost gdzie;     /* in pixels of obrocony */
    int32_t w, h;              /* in ostry */
} fr;
static double ruch = -1;       /* when the view last moved (zoom or drag) */
static struct {
    unsigned long klatki;
    double najdluzsza, od;
} pomiar; /* frames of one zoom or drag, for the log */

/* obraz_px turned `obrot` quarters into obrocony, and its smaller copies. */
static void obroc(void)
{
    ow = obrot % 2 ? zh : zw;
    oh = obrot % 2 ? zw : zh;
    fr_obroc(obraz_px, zw, zh, obrot, obrocony);
    fr.cz.w = 0;
    kopie[0].w = ow;
    kopie[0].h = oh;
    sk_polowa(kopie[0], polowa, &kopie[1].w, &kopie[1].h);
    sk_polowa(kopie[1], cwierc, &kopie[2].w, &kopie[2].h);
    pelne = sk_nieprzezroczysty(kopie[0]);
    cx = ow / 2.0;
    cy = oh / 2.0;
}

/* Where the picture may be, in screen px: the edges of the area as the window draws them. */
static int32_t obszar_x(void) { return k1_na_ekran(OBSZAR_X); }
static int32_t obszar_y(void) { return k1_na_ekran(OBSZAR_Y); }
static int32_t obszar_w(void) { return k1_na_ekran(OBSZAR_X + OBSZAR_W) - obszar_x(); }
static int32_t obszar_h(void) { return k1_na_ekran(OBSZAR_Y + OBSZAR_H) - obszar_y(); }

/* Screen pixels per pixel of obrocony when fitted (never above 1). */
static double dopasowanie(void)
{
    double f = fmin((double)obszar_w() / ow, (double)obszar_h() / oh);
    return f < 1 ? f : 1;
}

/* The largest zoom, screen pixels per pixel of the picture. */
static double najwiecej(void)
{
    return MAKS_PIKSEL * pw / zw;
}

static double ogranicz(double v, double polowa_, double calosc)
{
    return polowa_ * 2 >= calosc ? calosc / 2 : v < polowa_ ? polowa_ : v > calosc - polowa_ ? calosc - polowa_ : v;
}

/* The size of the view at `skala` and the part of obrocony around (cx, cy) it shows; the pixels come later. */
static void geometria(void)
{
    double s = dopasowanie() * skala;
    ww = wh = 0;
    if (obraz_px == NULL)
        return;
    if (kotwica.jest) {
        cx = kotwica.x - kotwica.ex / s;
        cy = kotwica.y - kotwica.ey / s;
    }
    ww = (int32_t)fmin(floor(ow * s + 0.5), obszar_w());
    wh = (int32_t)fmin(floor(oh * s + 0.5), obszar_h());
    ww = ww < 1 ? 1 : ww;
    wh = wh < 1 ? 1 : wh;
    vw = fmin(ww / s, ow);
    vh = fmin(wh / s, oh);
    cx = ogranicz(cx, vw / 2, ow);
    cy = ogranicz(cy, vh / 2, oh);
    vx = cx - vw / 2;
    vy = cy - vh / 2;
    przy_skali = k1_skala();
    nieaktualny = 1;
}

/* The scale changed (Ustawienia → Ekran): the window has other screen px, the view is fitted to them again. */
static void w_skali(void)
{
    if (obraz_px != NULL && przy_skali != k1_skala())
        geometria();
}

/* The view from the sharp part of the photo, when it has all of it (0: it has not). */
static int z_ostrego(int szybko)
{
    double f = fr.cz.w > 0 ? fr.w / fr.gdzie.w : 0, g = fr.cz.w > 0 ? fr.h / fr.gdzie.h : 0;
    struct k1_wycinek c = { (vx - fr.gdzie.x) * f, (vy - fr.gdzie.y) * g, vw * f, vh * g };
    if (fr.cz.w == 0 || dopasowanie() * skala < 0.7 * f || c.x < -1 || c.y < -1 || c.x + c.w > fr.w + 1 || c.y + c.h > fr.h + 1)
        return 0;
    c.x = fmax(c.x, 0);
    c.y = fmax(c.y, 0);
    c.w = fmin(c.w, fr.w - c.x);
    c.h = fmin(c.h, fr.h - c.y);
    if (szybko)
        sk_szybko((struct sk_obraz){ ostry, fr.w, fr.h }, c.x, c.y, c.w, c.h, widok, ww, wh, ww);
    else if (k1_skaluj(ostry, (uint32_t)fr.w, (uint32_t)fr.h, (uint32_t)fr.w, c, widok, (uint32_t)ww, (uint32_t)wh, (uint32_t)ww) != 0)
        return 0;
    return 1;
}

/* The pixels of the view: fast from a copy while it moves, else exact. */
static void piksele(int szybko)
{
    if (z_ostrego(szybko)) {
        szybki = szybko;
        nieaktualny = 0;
        return;
    }
    if (szybko) {
        int k = sk_kopia(dopasowanie() * skala);
        double f = (double)kopie[k].w / ow;
        sk_szybko(kopie[k], vx * f, vy * f, vw * f, vh * f, widok, ww, wh, ww);
    } else if (k1_skaluj(obrocony, (uint32_t)ow, (uint32_t)oh, (uint32_t)ow, (struct k1_wycinek){ vx, vy, vw, vh }, widok,
                         (uint32_t)ww, (uint32_t)wh, (uint32_t)ww) != 0) {
        ww = wh = 0;
    }
    szybki = szybko;
    nieaktualny = 0;
}

static void ruszyl(void)
{
    double t = k1_teraz();
    if (ruch < 0 || t - ruch >= ZOSTAJE) {
        pomiar.klatki = 0;
        pomiar.najdluzsza = 0;
        pomiar.od = t;
    }
    ruch = t;
    k1_apl_odswiez(&apl);
}

void widok_nowy(const uint32_t *px, int32_t w, int32_t h, int32_t zdj_w, int32_t zdj_h)
{
    obraz_px = px;
    zw = w;
    zh = h;
    pw = zdj_w;
    ph = zdj_h;
    fr.cz.w = 0;
    obrot = 0;
    skala = cel = 1;
    t0 = ruch = -1;
    kotwica.jest = 0;
    if (px != NULL)
        obroc();
    geometria();
    if (px != NULL)
        piksele(0);
}

void widok_obroc(void)
{
    if (obraz_px == NULL)
        return;
    obrot = (obrot + 1) % 4;
    skala = cel = 1; /* a turned picture starts fitted again */
    t0 = ruch = -1;
    kotwica.jest = 0;
    obroc();
    geometria();
    piksele(0);
    k1_log(TAG, "obrót %d°: widok %dx%d", obrot * 90, (int)ww, (int)wh);
}

int widok_mozna(int krok)
{
    if (obraz_px == NULL)
        return 0;
    if (krok < 0)
        return cel > 1;
    if (krok == 0)
        return cel != 1;
    for (int i = 0; i < N_POZIOMOW; i++)
        if (POZIOMY[i] > cel && dopasowanie() * POZIOMY[i] <= najwiecej())
            return 1;
    return 0;
}

void widok_powieksz(int krok)
{
    double nowy = 1;
    if (!widok_mozna(krok))
        return;
    if (krok > 0) /* from the level wanted, not the one shown: quick clicks go on from the last one */
        for (int i = N_POZIOMOW - 1; i >= 0; i--)
            nowy = POZIOMY[i] > cel && dopasowanie() * POZIOMY[i] <= najwiecej() ? POZIOMY[i] : nowy;
    else if (krok < 0)
        for (int i = 0; i < N_POZIOMOW; i++)
            nowy = POZIOMY[i] < cel ? POZIOMY[i] : nowy;
    kotwica.jest = 0;
    od = skala;
    cel = nowy;
    t0 = k1_teraz();
    ruszyl();
}

/* The point of the picture at (x, y) of the window stays there while the zoom changes. */
static void zakotwicz(int32_t x, int32_t y)
{
    double s = dopasowanie() * skala;
    kotwica.jest = 1;
    kotwica.ex = k1_na_ekran(x) - obszar_x() - obszar_w() / 2.0;
    kotwica.ey = k1_na_ekran(y) - obszar_y() - obszar_h() / 2.0;
    kotwica.x = cx + kotwica.ex / s;
    kotwica.y = cy + kotwica.ey / s;
}

static double w_granicach(double z) /* from the fitted size to the largest */
{
    double maks = fmax(1, najwiecej() / dopasowanie());
    return z < 1 ? 1 : z > maks ? maks : z;
}

void widok_kolko(int32_t x, int32_t y, double zabki)
{
    double nowy;
    if (obraz_px == NULL || (nowy = w_granicach(cel * pow(ZABEK, zabki))) == cel)
        return;
    zakotwicz(x, y);
    od = skala;
    cel = nowy;
    t0 = k1_teraz();
    ruszyl();
}

void widok_szczypanie(int faza, int32_t x, int32_t y, double razy)
{
    if (obraz_px == NULL)
        return;
    if (faza == K1_SZCZYP_START) {
        t0 = -1;
        szczyp_od = cel = skala;
        zakotwicz(x, y);
        return;
    }
    skala = cel = w_granicach(szczyp_od * razy);
    geometria();
    ruszyl();
    if (faza == K1_SZCZYP_KONIEC) {
        kotwica.jest = 0;
        k1_log(TAG, "szczypanie: powiększenie %d%%", (int)(skala * 100 + 0.5));
    }
}

int widok_powiekszony(void)
{
    return obraz_px != NULL && skala > 1;
}

void widok_przesun(int32_t dx, int32_t dy)
{
    double s = dopasowanie() * skala * 100.0 / k1_skala(); /* dx, dy are interface px */
    if (!widok_powiekszony())
        return;
    kotwica.jest = 0;
    cx -= dx / s;
    cy -= dy / s;
    geometria(); /* only the numbers: the pixels once per frame (widok_rysuj) */
    ruszyl();
}

int widok_zegar(void)
{
    double t = k1_teraz(), postep;
    if (t0 >= 0) {
        postep = (t - t0) / ANIMACJA;
        if (postep >= 1) {
            skala = cel;
            t0 = -1;
        } else {
            skala = od + (cel - od) * (1 - pow(1 - postep, 3)); /* fast, then slower: ease-out */
        }
        geometria();
        ruch = t;
        k1_apl_odswiez(&apl);
        if (t0 < 0) /* the tests follow the zoom by this line */
            k1_log(TAG, "powiększenie %d%%: widok %dx%d", (int)(skala * 100 + 0.5), (int)ww, (int)wh);
        return t0 < 0 ? (int)(ZOSTAJE * 1000.0) + 1 : KLATKA;
    }
    if (ruch >= 0 && (szybki || nieaktualny)) { /* moving: wait; standing still: once more, exact */
        if (t - ruch < ZOSTAJE)
            return (int)((ruch + ZOSTAJE - t) * 1000.0) + 1;
        nieaktualny = 1;
        k1_apl_odswiez(&apl);
    }
    return -1;
}

int widok_rysuj(struct k1_obraz *o)
{
    int32_t x, y;
    double t0_ = k1_teraz(), t;
    w_skali();
    x = obszar_x() + (obszar_w() - ww) / 2;
    y = obszar_y() + (obszar_h() - wh) / 2;
    if (obraz_px == NULL || ww == 0)
        return 0;
    if (nieaktualny) {
        int szybko = t0 >= 0 || (ruch >= 0 && t0_ - ruch < ZOSTAJE);
        piksele(szybko);
        if (ww == 0)
            return 0;
        t = k1_teraz() - t0_;
        pomiar.klatki += szybko ? 1u : 0u;
        pomiar.najdluzsza = szybko && t > pomiar.najdluzsza ? t : pomiar.najdluzsza;
        if (!szybko && ruch >= 0 && pomiar.klatki > 0) /* at most once per zoom or drag (≤ 2 lines a second) */
            k1_log(TAG, "ruch: klatek %lu w %.0f ms, najdłuższa %.1f ms, ostra %.1f ms", pomiar.klatki,
                   (t0_ - pomiar.od) * 1000.0, pomiar.najdluzsza * 1000.0, t * 1000.0);
        if (!szybko)
            pomiar.klatki = 0;
    }
    if (pelne) /* opaque: rows copied, no blending */
        for (int32_t r = 0; r < wh; r++)
            memcpy(o->px + (size_t)(y + r) * o->krok + (size_t)x, widok + (size_t)r * (size_t)ww, (size_t)ww * 4);
    else
        k1_naloz_sprite(o, widok, (uint32_t)ww, (uint32_t)wh, x, y);
    return 1;
}

void widok_rozmiar(int32_t *w, int32_t *h)
{
    *w = ww;
    *h = wh;
}

int widok_prostokat(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    int32_t ex, ey;
    w_skali();
    ex = obszar_x() + (obszar_w() - ww) / 2;
    ey = obszar_y() + (obszar_h() - wh) / 2;
    /* the interface px whose screen px all lie under the picture: what is drawn around it then covers the rest */
    *x = k1_na_interfejs(ex);
    *y = k1_na_interfejs(ey);
    *w = k1_punkt_interfejsu(ex + ww) - *x;
    *h = k1_punkt_interfejsu(ey + wh) - *y;
    return obraz_px != NULL && ww > 0 && pelne && *w > 0 && *h > 0;
}

int widok_fragment(struct fr_czesc *cz, int32_t *mw, int32_t *mh)
{
    double s = dopasowanie() * skala, zdj = s * zw / pw; /* screen pixels per pixel: of the picture, of the photo */
    struct fr_prost v;
    if (obraz_px == NULL || ww == 0 || pw <= zw || s <= 1 || t0 >= 0 || szybki || nieaktualny)
        return 0;
    v = fr_na_zdjecie((struct fr_prost){ vx, vy, vw, vh }, ow, oh, obrot, pw, ph);
    if (fr_wystarczy(v, zdj, &fr.cz, obrot % 2 ? fr.h : fr.w))
        return 0;
    fr_popros(v, zdj, pw, ph, cz, mw, mh);
    return 1;
}

void widok_ostry(const struct fr_czesc *cz, int32_t w, int32_t h, int fd)
{
    size_t n = (size_t)w * (size_t)h * 4;
    void *m;
    if (obraz_px == NULL || w < 1 || h < 1 || w > K1_DEK_MAKS_W || h > K1_DEK_MAKS_H || k1_memfd_sprawdz(fd, n) != 0 ||
        (m = mmap(NULL, n, PROT_READ, MAP_SHARED, fd, 0)) == MAP_FAILED) {
        k1_log(TAG, "ostry fragment: odrzucono obraz od dekodera");
        return;
    }
    fr_obroc(m, w, h, obrot, ostry);
    munmap(m, n);
    fr.cz = *cz;
    fr.w = obrot % 2 ? h : w;
    fr.h = obrot % 2 ? w : h;
    fr.gdzie = fr_ze_zdjecia((struct fr_prost){ cz->x, cz->y, cz->w, cz->h }, ow, oh, obrot, pw, ph);
    nieaktualny = 1;
    k1_log(TAG, "ostry fragment: %dx%d ze zdjęcia %dx%d", (int)w, (int)h, (int)pw, (int)ph);
    k1_apl_odswiez(&apl);
}
