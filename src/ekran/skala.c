/* K1 ekran — the interface scale on this screen (ADR 0089): the scale in force and how the clients learn it (0.21.0
 * step 3), and ekran's own elements drawn at it (step 6). A client converts with the scale that came just before its
 * WITAJ (src/przybornik/k1_klient.c), so K1_UST_SKALA_EKRANU always goes first and a new scale goes out as a new WITAJ;
 * an application then gives its window again in the new size (zamiana, powierzchnie.c).
 *
 * ekran itself composes in screen px at 100 % (the windows, the wallpaper, the shadows); what it draws itself — the
 * frame of a zone's window, the pills, the outline of a resize, the sign of a drag, „Wyłączanie” — it draws in interface
 * px at the scale, through element_rysuj: the element's place is in screen px, its inside in interface px, and every
 * part of the scene it is drawn into gets the same pixels — the element's origin always lands on a whole interface
 * pixel of 4 (3, 4, 5 or 6 screen px), whatever rectangle of the screen is composed. */
#include <stdlib.h>
#include <string.h>

#include "ekran.h"

#include "k1_log.h"
#include "k1_rysuj.h"

#define PAS 64 /* the rows of the scene an element is drawn into at once at a scale: the working copy stays small */

/* The scale in force: the user's choice (K1_UST_SKALA), with 0 the automatic one of this screen and mode (step 8);
 * a step above 100 % the screen has no room for goes down to one it has (k1_skala_miesci). */
static int32_t obowiazujaca(void)
{
    int32_t p = s.ust[K1_UST_SKALA] != 0 ? s.ust[K1_UST_SKALA] : s.ust[K1_UST_SKALA_AUTO];
    while (p > 100 && !k1_skala_miesci(s.W, s.H, p))
        p -= 25;
    return k1_skala_jest(p) ? p : 100;
}

static void loguj(int32_t p)
{
    if (s.ust[K1_UST_SKALA] == 0)
        k1_log(TAG, "skala interfejsu: %d %% (automatycznie)", (int)p);
    else if (p != s.ust[K1_UST_SKALA])
        k1_log(TAG, "skala interfejsu: %d %% (wybrana %d %% nie mieści się na ekranie %dx%d)", (int)p,
               (int)s.ust[K1_UST_SKALA], (int)s.W, (int)s.H);
    else
        k1_log(TAG, "skala interfejsu: %d %%", (int)p);
}

void skala_start(void)
{
    s.ust[K1_UST_SKALA_EKRANU] = obowiazujaca();
    loguj(s.ust[K1_UST_SKALA_EKRANU]);
}

int32_t na_ekran(int32_t v)
{
    return k1_na_ekran_w(v, s.ust[K1_UST_SKALA_EKRANU]);
}

int32_t na_interfejs(int32_t v)
{
    return k1_na_interfejs_w(v, s.ust[K1_UST_SKALA_EKRANU]);
}

struct prost na_ekranie(int32_t ex, int32_t ey, int32_t x, int32_t y, int32_t w, int32_t h)
{
    int32_t x0 = na_ekran(x), y0 = na_ekran(y);
    return (struct prost){ ex + x0, ey + y0, na_ekran(x + w) - x0, na_ekran(y + h) - y0 };
}

/* Leaves the scale it found: an element measures its texts also while it is being drawn (at the scale, in pas). */
int32_t szer_tekstu(enum k1_cz cz, const char *t)
{
    int32_t w;
    int byla = k1_skala();
    k1_skala_ustaw(s.ust[K1_UST_SKALA_EKRANU]);
    w = k1_tekst_szer(cz, t);
    k1_skala_ustaw(byla);
    return w;
}

/* The cursor's sprites at the scale in force, and their size and hotspots (s.kursor_wym). */
void kursor_przygotuj(void)
{
    int i;
    k1_skala_ustaw(s.ust[K1_UST_SKALA_EKRANU]);
    s.kursor_wym = k1_kursor_wymiary();
    k1_rysuj_kursor(s.kursor[0], 0);
    k1_rysuj_kursor(s.kursor[1], 1);
    for (i = 0; i < 4; i++)
        k1_rysuj_kursor_rozmiar(s.kursor_rozm[i], K1_KURSOR_POZIOMO + i);
    k1_skala_ustaw(100);
}

void skala_przestaw(int witaj_teraz)
{
    int32_t nowa = obowiazujaca();
    int i;
    if (nowa == s.ust[K1_UST_SKALA_EKRANU])
        return;
    s.ust[K1_UST_SKALA_EKRANU] = nowa;
    loguj(nowa);
    kursor_przygotuj();
    uszkodz(0, 0, s.W, s.H); /* the frames, the pills: everything ekran draws itself, in the new size */
    for (i = 0; i < MAKS_POW; i++) /* an application's window comes again, in its size at the new scale */
        if (s.p[i].uzyta && s.p[i].rodzaj == K1_POW_OKNO && s.kl[s.p[i].kl].rola == K1_ROLA_APLIKACJA)
            s.p[i].po_skali = 1;
    for (i = 0; i < MAKS_KLIENTOW && witaj_teraz; i++)
        if (s.kl[i].fd >= 0 && s.kl[i].rola != K1_ROLA_WEJSCIE)
            witaj(i);
}

/* floor(a / b) for b > 0 */
static int32_t podloga(int32_t a, int32_t b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* The working copy: room for n pixels (NULL: no memory — the element is not drawn this time). */
static uint32_t *kopia(size_t n)
{
    static uint32_t *px;
    static size_t ma;
    if (n > ma) {
        uint32_t *nowy = realloc(px, n * sizeof *px);
        if (nowy == NULL)
            return NULL;
        px = nowy;
        ma = n;
    }
    return px;
}

/* The rows [y, y + h) of c at a scale: into the working copy (from the screen pixel o_x, o_y — the element's origin
 * plus whole steps of 4 interface px — so that c lies in it), drawn there, back into the scene. */
static void pas(const struct prost *c, int32_t y, int32_t h, int32_t ex, int32_t ey, rysuj_elementu f, const void *dane)
{
    int32_t g = na_ekran(4), nx = podloga(c->x - ex, g), ny = podloga(y - ey, g);
    int32_t ox = ex + nx * g, oy = ey + ny * g, szer = c->x + c->w - ox, wys = y + h - oy, j;
    uint32_t *px = kopia((size_t)szer * (size_t)wys);
    struct k1_obraz o = { px, (uint32_t)szer, (uint32_t)wys, (uint32_t)szer };
    if (px == NULL)
        return;
    for (j = y; j < y + h; j++)
        memcpy(px + (size_t)(j - oy) * (size_t)szer + (size_t)(c->x - ox),
               s.scena.px + (size_t)j * s.scena.krok + (size_t)c->x, (size_t)c->w * sizeof *px);
    k1_skala_ustaw(s.ust[K1_UST_SKALA_EKRANU]);
    f(&o, -4 * nx, -4 * ny, dane);
    k1_skala_ustaw(100);
    for (j = y; j < y + h; j++)
        memcpy(s.scena.px + (size_t)j * s.scena.krok + (size_t)c->x,
               px + (size_t)(j - oy) * (size_t)szer + (size_t)(c->x - ox), (size_t)c->w * sizeof *px);
}

void element_rysuj(const struct prost *k, struct prost zasieg, int32_t ex, int32_t ey, rysuj_elementu f,
                   const void *dane)
{
    struct prost c = *k;
    int32_t y;
    if (!przetnij(&c, &zasieg) || !przetnij(&c, &(struct prost){ 0, 0, s.W, s.H }))
        return;
    if (s.ust[K1_UST_SKALA_EKRANU] == 100) { /* straight into the scene, as before the scale */
        struct k1_obraz o = { s.scena.px + (size_t)c.y * s.scena.krok + (size_t)c.x, (uint32_t)c.w, (uint32_t)c.h,
                              s.scena.krok };
        f(&o, ex - c.x, ey - c.y, dane);
        return;
    }
    for (y = c.y; y < c.y + c.h; y += PAS)
        pas(&c, y, c.y + c.h - y < PAS ? c.y + c.h - y : PAS, ex, ey, f, dane);
}

void element_pasy(const struct prost *k, struct prost zew, struct prost wew, int32_t ex, int32_t ey, rysuj_elementu f,
                  const void *dane)
{
    struct prost pasy[4] = { { zew.x, zew.y, zew.w, wew.y - zew.y },
                             { zew.x, wew.y, wew.x - zew.x, wew.h },
                             { wew.x + wew.w, wew.y, zew.x + zew.w - wew.x - wew.w, wew.h },
                             { zew.x, wew.y + wew.h, zew.w, zew.y + zew.h - wew.y - wew.h } };
    for (int i = 0; i < 4; i++)
        element_rysuj(k, pasy[i], ex, ey, f, dane);
}
