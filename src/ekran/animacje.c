/* K1 ekran — how the windows come and go (0.30.0, ADR 0113). Part of ekran (ekran.h).
 *
 * Two light movements, each a fraction of a second, over the scene ekran composes anyway:
 *   the entry — a window shown for the first time or brought back from the bar comes up a little from below while it gets
 *       opaque: it is drawn whole (its shadow, a zone's frame, its picture) over a kept copy of what was under it, band by
 *       band, and the two are mixed;
 *   the trace — a window that closes or goes to the bar, and a zone's start screen that gives way to its program, leave
 *       the picture they had on the screen: it fades over the scene as it is now.
 * The window itself stands in its final place from the first moment: clicks, keys and the description of the screen know
 * nothing of the movement. While something moves, no window is on the card's layer (warstwa.c) and none hides another one
 * (klatki_stref_lita). Without motion when a test reads the screen (K1_UST_OPIS), under the curtain, in the dark and
 * while K1 powers off. */
#include <stdlib.h>
#include <string.h>

#include "ekran.h"
#include "ruch.h"

#define WEJSCIE_S 0.22
#define WEJSCIE_RUCH 14 /* interface px a window comes up by */
#define SLAD_S 0.15
#define ZMIANA_S 0.30   /* the start screen → the zone's program */
#define PAS_WYS 64      /* rows composed at a time: the copy of what is under them stays small */

static struct ruch wejscia[MAKS_POW]; /* cel PELNA: surface i comes in; all zero: it stands */
static int n_wejsc;
static struct {
    uint32_t *px;
    struct prost r;
    struct ruch moc;
} slad;
static uint32_t *pod; /* what is under a band: s.W x PAS_WYS, held while something comes in */
static int32_t pod_w;
static double chwila; /* one moment for the whole frame: all its pieces have the same strength */

static int wolno(void)
{
    return !s.ust[K1_UST_OPIS] && !kurtyna_zaslania() && !kurtyna_ciemno() && !wylaczanie_trwa() && !sen_ekran_zgaszony();
}

/* A window with its frame and its shadow, on the screen; 0: nothing of it. */
static int obszar_okna(const struct pow *p, struct prost *r)
{
    struct prost ekran = { 0, 0, s.W, s.H };
    *r = okno_strefy(p) ? strefa_obszar(p) : (struct prost){ p->x, p->y, p->w, p->h };
    r->x -= CIEN, r->y -= CIEN, r->w += 2 * CIEN, r->h += 2 * CIEN;
    return przetnij(r, &ekran);
}

static void uszkodz_wejscie(int i)
{
    struct prost r;
    s.p[i].y += na_ekran(WEJSCIE_RUCH); /* where it comes from, and where it stands */
    if (obszar_okna(&s.p[i], &r))
        uszkodz(r.x, r.y, r.w, r.h);
    s.p[i].y -= na_ekran(WEJSCIE_RUCH);
    uszkodz_pow(&s.p[i]);
}

static void stoi(int i)
{
    if (wejscia[i].czas <= 0)
        return;
    wejscia[i] = (struct ruch){ 0 };
    if (--n_wejsc == 0) {
        free(pod);
        pod = NULL;
    }
}

void animacja_wejscie(int i)
{
    if (!wolno() || s.p[i].srodek || pelny_jest(&s.p[i]))
        return;
    if (pod == NULL || pod_w != s.W) {
        free(pod);
        pod = malloc((size_t)s.W * PAS_WYS * sizeof *pod);
        pod_w = s.W;
    }
    if (pod == NULL)
        return; /* no memory: it is simply there */
    n_wejsc += wejscia[i].czas <= 0;
    wejscia[i] = (struct ruch){ 0, PELNA, k1_teraz(), WEJSCIE_S };
    uszkodz_wejscie(i);
}

static void slad_koniec(void)
{
    if (slad.px == NULL)
        return;
    uszkodz(slad.r.x, slad.r.y, slad.r.w, slad.r.h);
    free(slad.px);
    memset(&slad, 0, sizeof slad);
}

void animacja_slad(int i, int zmiana)
{
    struct prost r;
    uint32_t *px;
    if (!wolno() || !widac(&s.p[i]) || s.p[i].rodzaj != K1_POW_OKNO || !obszar_okna(&s.p[i], &r))
        return;
    slad_koniec(); /* one at a time: the last one that went */
    if ((px = malloc((size_t)r.w * (size_t)r.h * sizeof *px)) == NULL)
        return;
    warstwa_do_sceny(i); /* what the card shows by itself is not in the scene */
    for (int32_t y = 0; y < r.h; y++)
        memcpy(px + (size_t)y * (size_t)r.w, s.scena.px + (size_t)(r.y + y) * s.scena.krok + (size_t)r.x,
               (size_t)r.w * sizeof *px);
    slad.px = px;
    slad.r = r;
    slad.moc = (struct ruch){ PELNA, 0, k1_teraz(), zmiana ? ZMIANA_S : SLAD_S };
    uszkodz(r.x, r.y, r.w, r.h);
}

void animacje_koniec(void)
{
    slad_koniec();
    for (int i = 0; i < MAKS_POW; i++)
        stoi(i);
}

void animacja_usun(int i)
{
    stoi(i);
}

int animacja_trwa(void)
{
    return slad.px != NULL || n_wejsc > 0;
}

int animacja_wchodzi(int i)
{
    return wejscia[i].czas > 0;
}

void animacja_wejscie_rysuj(int i, const struct prost *r, void (*rysuj)(int i, const struct prost *r))
{
    struct prost k;
    int moc = ruch_w(&wejscia[i], chwila), x_ok;
    int32_t y0 = s.p[i].y;
    s.p[i].y += na_ekran(WEJSCIE_RUCH) * (PELNA - moc) / PELNA; /* only while it is drawn */
    x_ok = obszar_okna(&s.p[i], &k) && przetnij(&k, r);
    for (int32_t y = 0; x_ok && moc > 0 && y < k.h; y += PAS_WYS) {
        struct prost b = { k.x, k.y + y, k.w, k.h - y < PAS_WYS ? k.h - y : PAS_WYS };
        for (int32_t j = 0; j < b.h; j++)
            memcpy(pod + (size_t)j * (size_t)b.w, s.scena.px + (size_t)(b.y + j) * s.scena.krok + (size_t)b.x,
                   (size_t)b.w * sizeof *pod);
        rysuj(i, &b);
        for (int32_t j = 0; j < b.h; j++)
            ruch_przenik(s.scena.px + (size_t)(b.y + j) * s.scena.krok + (size_t)b.x, pod + (size_t)j * (size_t)b.w, b.w,
                         (uint32_t)(PELNA - moc));
    }
    s.p[i].y = y0;
}

void animacja_slad_rysuj(const struct prost *r)
{
    struct prost k = slad.r;
    int moc = ruch_w(&slad.moc, chwila);
    if (slad.px == NULL || moc <= 0 || !przetnij(&k, r))
        return;
    for (int32_t y = k.y; y < k.y + k.h; y++)
        ruch_przenik(s.scena.px + (size_t)y * s.scena.krok + (size_t)k.x,
                     slad.px + (size_t)(y - slad.r.y) * (size_t)slad.r.w + (size_t)(k.x - slad.r.x), k.w, (uint32_t)moc);
}

void animacje_klatka(void)
{
    chwila = k1_teraz();
}

int animacje_czas_ms(void)
{
    double t = k1_teraz();
    if (!animacja_trwa())
        return -1;
    if (!wolno() || s.ciagniete >= 0 || rozmiar_trwa()) /* the user took a window: it follows the hand at once */
        animacje_koniec();
    for (int i = 0; i < MAKS_POW && n_wejsc > 0; i++)
        if (animacja_wchodzi(i)) {
            uszkodz_wejscie(i);
            if (t - wejscia[i].t0 >= WEJSCIE_S)
                stoi(i); /* its last frame: where it stands */
        }
    if (slad.px != NULL) {
        if (t - slad.moc.t0 >= slad.moc.czas)
            slad_koniec();
        else
            uszkodz(slad.r.x, slad.r.y, slad.r.w, slad.r.h);
    }
    return s.flip_w_toku ? -1 : s.brak_flip ? 16 : 0; /* the flip's event wakes the loop */
}
