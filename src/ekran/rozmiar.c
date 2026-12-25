/* K1 ekran — the size of a zone's window (0.10.5 step 4, T12–T14; the owner's D8: sketches accepted 2026-11-18).
 * Only ekran changes it, on the user's gesture on K1's frame: dragging an edge or a corner (grips 6 px, corners 16 px),
 * the button "maksymalizuj / przywróć" on the title bar, a double click on the title bar. While dragging, an outline in
 * the session's colour with the size shows the new rectangle; the zone gets only the final size (ROZMIAR), answers
 * with a surface of exactly that size (powierzchnie.c) — until then its old picture stays. A maximized window fills the
 * work area (the screen without the top and the bottom bar — from the shell's panels ekran composes, T13), without the
 * side outline; it cannot be moved or resized until restored. The zone has no message to change its size or place.
 * The size and maximization of each session are kept in skarbiec (ekran's object K1_OB_OKNA_STREF), in interface px
 * (0.21.0 step 6, ADR 0089: a window keeps its size in the interface when the scale changes; a record of a K1 before
 * 0.21 was written at 100 %, where the two units are the same). Part of ekran. */
#include <stdio.h>
#include <string.h>

#include "ekran.h"
#include "k1_log.h"
#include "k1_okno.h"
#include "k1_rysuj.h"
#include "k1_skarb_klient.h"

#define CHWYT 3          /* interface px on each side of the frame's edge that grab it (6 in all) */
#define ROG 16           /* interface px along an edge from a corner that grab the corner */
#define DWUKLIK_S 0.45   /* two presses on the title bar within this: maximize / restore */
#define ZARYS 3          /* the outline's width while dragging (interface px) */
#define ZARYS_PAS 16     /* how far into the frame the outline and its rounded corners reach (interface px) */
#define FD_SKARBIEC 5
#define MAGIA "K1O1"

static struct {
    int okno, kraw;      /* the window being resized (-1: none), its edges (K_*) */
    int32_t sx, sy;      /* the pointer at the start */
    struct prost start, zarys; /* the picture at the start; the outline now (the new picture) */
} r = { -1, 0, 0, 0, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } };
static struct prost obszar;        /* the work area last seen */
static int tytul_okno = -1;        /* the last press on a title bar: its window and when */
static double tytul_t;

/* Each session's window as the user left it: picture size in interface px and maximized (saved in skarbiec). */
struct okno_sesji {
    int32_t w, h, maks;
};
static struct {
    char magia[4];
    struct okno_sesji o[K1_STREFY_MAKS];
} zapis;
static int wczytane;

struct prost obszar_roboczy(void)
{
    int32_t gora = na_ekran(K1_PASEK_GORNY), dol = s.H, margines = na_ekran(K1_PANEL_MARGINES), i;
    for (i = 0; i < MAKS_POW; i++) {
        const struct pow *p = &s.p[i];
        if (!widac(p) || p->rodzaj != K1_POW_PANEL)
            continue;
        if (p->x == 0 && p->y == 0 && p->w == s.W && p->h < s.H / 4)
            gora = p->h; /* the top bar */
        else if (p->y > s.H / 2 && p->y + p->h >= s.H - margines && p->y + margines < dol)
            dol = p->y + margines; /* the bottom bar: its visible edge (inside its shadow's margin, P3) */
    }
    return (struct prost){ 0, gora, s.W, dol - gora };
}

/* The edges of zone window p's frame under (x, y): K_* bits, 0 none. */
int rozmiar_brzeg(const struct pow *p, int32_t x, int32_t y)
{
    struct prost f = strefa_obszar(p);
    int32_t chwyt = na_ekran(CHWYT), rog = na_ekran(ROG);
    int k = 0;
    if (p->maks || x < f.x - chwyt || y < f.y - chwyt || x >= f.x + f.w + chwyt || y >= f.y + f.h + chwyt)
        return 0;
    if (x < f.x + chwyt)
        k |= K_LEWA;
    else if (x >= f.x + f.w - chwyt)
        k |= K_PRAWA;
    if (y < f.y + chwyt)
        k |= K_GORA;
    else if (y >= f.y + f.h - chwyt)
        k |= K_DOL;
    if ((k & (K_LEWA | K_PRAWA)) && !(k & (K_GORA | K_DOL)))
        k |= y < f.y + rog ? K_GORA : y >= f.y + f.h - rog ? K_DOL : 0;
    else if ((k & (K_GORA | K_DOL)) && !(k & (K_LEWA | K_PRAWA)))
        k |= x < f.x + rog ? K_LEWA : x >= f.x + f.w - rog ? K_PRAWA : 0;
    return k;
}

/* The cursor's shape over edges k (K1_KURSOR_* of k1_grafika.h). */
int rozmiar_ksztalt(int k)
{
    if ((k & (K_LEWA | K_GORA)) == (K_LEWA | K_GORA) || (k & (K_PRAWA | K_DOL)) == (K_PRAWA | K_DOL))
        return K1_KURSOR_UKOS_LG;
    if (k & (K_LEWA | K_PRAWA))
        return (k & (K_GORA | K_DOL)) ? K1_KURSOR_UKOS_PG : K1_KURSOR_POZIOMO;
    return k ? K1_KURSOR_PIONOWO : K1_KURSOR_STRZALKA;
}

/* ---- saved sizes ---- */

static void zapisz(void)
{
    memcpy(zapis.magia, MAGIA, 4);
    if (ustawienia_fd() >= 0 && k1_skarb_zapisz(ustawienia_fd(), K1_OB_OKNA_STREF, &zapis, sizeof zapis) != 0)
        k1_log(TAG, "zapis rozmiarów okien stref nieudany");
}

/* The shortest interface length a window side of v screen px can be saved as: at the largest of K1_SKALE. */
static int32_t najkrotszy(int32_t v)
{
    int32_t n = v;
#define K1_NAJKROTSZY(nr, procent) n = k1_na_interfejs_w(v, procent) < n ? k1_na_interfejs_w(v, procent) : n;
    K1_SKALE(K1_NAJKROTSZY)
#undef K1_NAJKROTSZY
    return n;
}

static int dobre(const struct okno_sesji *o)
{
    return (o->w == 0 && o->h == 0 && o->maks == 0) ||
           (o->w >= najkrotszy(K1_OKNO_MIN_SZER) && o->w <= K1_POW_MAKS_BOK && o->h >= najkrotszy(K1_OKNO_MIN_WYS) &&
            o->h <= K1_POW_MAKS_BOK && (o->maks == 0 || o->maks == 1));
}

/* A saved side (interface px) on the screen now: the window's limits in screen px (ROZMIAR's range) hold. */
static int32_t na_ekran_bok(int32_t v, int32_t min)
{
    int32_t e = na_ekran(v);
    return e < min ? min : e > K1_POW_MAKS_BOK ? K1_POW_MAKS_BOK : e;
}

/* Once, when the first zone window comes (the settings are read by then): what skarbiec keeps, each row checked. */
static void wczytaj(void)
{
    int tryb, n, i;
    if (wczytane++ || ustawienia_fd() < 0)
        return;
    n = k1_skarb_czytaj(ustawienia_fd(), K1_OB_OKNA_STREF, &zapis, sizeof zapis, 1000, &tryb);
    /* a record of a K1 with fewer zones (0.14.0 step 1b: 5 before the test application) is shorter: its rows stay, the
     * new zones' rows are empty (the sessions keep their window size across the update) */
    if (n < (int)(sizeof zapis.magia + 5 * sizeof zapis.o[0]) || n > (int)sizeof zapis ||
        (n - (int)sizeof zapis.magia) % (int)sizeof zapis.o[0] != 0 || memcmp(zapis.magia, MAGIA, 4) != 0) {
        memset(&zapis, 0, sizeof zapis);
        return;
    }
    memset((char *)&zapis + n, 0, sizeof zapis - (size_t)n);
    for (i = 0; i < K1_STREFY_MAKS; i++)
        if (!dobre(&zapis.o[i]))
            zapis.o[i] = (struct okno_sesji){ 0, 0, 0 };
}

static struct okno_sesji *sesja_klienta(int kl)
{
    int nr = s.kl[kl].apl;
    return nr >= 1 && nr <= K1_STREFY_MAKS ? &zapis.o[nr - 1] : NULL;
}

static struct okno_sesji *sesja(const struct pow *p)
{
    return sesja_klienta(p->kl);
}

/* The picture of a maximized window in the work area a. */
static struct prost zmaksymalizowany(struct prost a)
{
    int32_t tytul = na_ekran(K1_STREFA_TYTUL), h = a.h - tytul;
    return (struct prost){ a.x, a.y + tytul, a.w, h < K1_OKNO_MIN_WYS ? K1_OKNO_MIN_WYS : h };
}

/* 0.30.0 (ADR 0113): with the greeting — the size the session's window had, for the first surface of its VMM. The guest
 * starts with that screen and the window opens as it was left; before, it opened small and grew after its first frame. */
void rozmiar_sesji(int kl)
{
    const struct okno_sesji *z;
    struct prost m = { 0, 0, 0, 0 };
    wczytaj();
    z = sesja_klienta(kl);
    if (z != NULL && z->w != 0 && z->maks)
        m = zmaksymalizowany(obszar_roboczy());
    else if (z != NULL && z->w != 0)
        m.w = na_ekran_bok(z->w, K1_OKNO_MIN_SZER), m.h = na_ekran_bok(z->h, K1_OKNO_MIN_WYS);
    if (m.w > s.W || m.h > s.H - na_ekran(K1_PASEK_GORNY)) /* a smaller screen than then: the zone's own choice */
        m.w = m.h = 0;
    wyslij(kl, k1_komunikat_nowy(K1_KOM_OKNO_SESJI, 0, m.w, m.h, 0, 0, 0));
}

/* ---- the size to the zone ---- */

static void wyslij_rozmiar(int i, int32_t w, int32_t h)
{
    struct pow *p = &s.p[i];
    struct okno_sesji *z = sesja(p);
    int pelny = pelny_jest(p);
    p->zadany_w = w;
    p->zadany_h = h;
    wyslij(p->kl, k1_komunikat_nowy(K1_KOM_ROZMIAR, p->id, w, h, pelny ? K1_ROZMIAR_PELNY : p->maks, 0, 0));
    k1_log(TAG, "okno %u: nowy rozmiar %dx%d%s", p->okno, (int)w, (int)h,
           pelny ? " (pełny ekran)" : p->maks ? " (zmaksymalizowane)" : "");
    if (z != NULL && !pelny) { /* the full screen is never saved */
        struct okno_sesji n = { p->maks ? z->w : na_interfejs(w), p->maks ? z->h : na_interfejs(h), p->maks };
        if (n.w == 0) /* maximized before it was ever resized: restored to its first size */
            n.w = na_interfejs(p->przed.w), n.h = na_interfejs(p->przed.h);
        if (n.w != z->w || n.h != z->h || n.maks != z->maks) {
            *z = n;
            zapisz();
        }
    }
}

/* Window i maximized: the work area to the pixel (0.11.0 step 1: any width — the zone's mode comes from the EDID,
 * edid.c in the VMM), its title bar right under the top bar, no side outline. */
static void maksymalizuj(int i)
{
    struct pow *p = &s.p[i];
    struct prost a = obszar_roboczy(), m = zmaksymalizowany(a);
    uszkodz_pow(p);
    if (!p->maks)
        p->przed = (struct prost){ p->x, p->y, p->zadany_w ? p->zadany_w : p->w, p->zadany_h ? p->zadany_h : p->h };
    p->maks = 1;
    p->x = m.x;
    p->y = m.y;
    obszar = a;
    k1_log(TAG, "obszar roboczy %d,%d %dx%d", (int)a.x, (int)a.y, (int)a.w, (int)a.h);
    uszkodz_pow(p);
    wyslij_rozmiar(i, m.w, m.h);
}

static void przywroc(int i)
{
    struct pow *p = &s.p[i];
    uszkodz_pow(p);
    p->maks = 0;
    p->x = p->przed.x;
    p->y = p->przed.y;
    uszkodz_pow(p);
    wyslij_rozmiar(i, p->przed.w, p->przed.h);
}

void rozmiar_przelacz(int i)
{
    if (s.p[i].maks)
        przywroc(i);
    else
        maksymalizuj(i);
}

/* A press on window i's title bar: 1 when it was the second of a double click (maximize / restore done). */
int rozmiar_tytul(int i)
{
    double t = k1_teraz();
    int dwa = tytul_okno == i && t - tytul_t < DWUKLIK_S;
    tytul_okno = dwa ? -1 : i;
    tytul_t = t;
    if (dwa)
        rozmiar_przelacz(i);
    return dwa;
}

/* The first commit of zone window i: the size and maximization its session had. */
void rozmiar_nowe_okno(int i)
{
    struct pow *p = &s.p[i];
    const struct okno_sesji *z;
    int32_t w, h;
    wczytaj();
    if ((z = sesja(p)) == NULL || z->w == 0)
        return;
    w = na_ekran_bok(z->w, K1_OKNO_MIN_SZER);
    h = na_ekran_bok(z->h, K1_OKNO_MIN_WYS);
    k1_log(TAG, "okno %u: rozmiar sesji %dx%d%s", p->okno, (int)w, (int)h, z->maks ? ", zmaksymalizowane" : "");
    p->przed = (struct prost){ p->x, p->y, w, h };
    if (w != p->w || h != p->h) /* where it goes when it is restored: as a window of that size opens */
        miejsce_okna(p, w, h, &p->przed.x, &p->przed.y);
    if (z->maks)
        maksymalizuj(i);
    else if (w != p->w || h != p->h)
        wyslij_rozmiar(i, w, h);
}

/* ---- dragging an edge ---- */

/* The outline's rectangle on the screen: the frame the window would have (its title bar and the outline around). */
static struct prost ramka_zarysu(void)
{
    struct prost z = r.zarys;
    int32_t b = na_ekran(ZARYS), t = na_ekran(K1_STREFA_TYTUL);
    return (struct prost){ z.x - b, z.y - t - b, z.w + 2 * b, z.h + t + 2 * b };
}

static void uszkodz_zarys(void)
{
    struct prost f = ramka_zarysu();
    uszkodz(f.x - 2, f.y - 2, f.w + 4, f.h + 4);
}

void rozmiar_start(int i, int kraw)
{
    struct pow *p = &s.p[i];
    r.okno = i;
    r.kraw = kraw;
    r.sx = s.x;
    r.sy = s.y;
    r.start = (struct prost){ p->x, p->y, p->zadany_w ? p->zadany_w : p->w, p->zadany_h ? p->zadany_h : p->h };
    r.zarys = r.start;
    obszar = obszar_roboczy();
    uszkodz_zarys();
}

int rozmiar_trwa(void)
{
    return r.okno >= 0;
}

/* The outline follows the pointer: the moving edges only, from the smallest size to the work area. */
void rozmiar_ruch(void)
{
    struct prost n = r.start, a = obszar;
    int32_t b = na_ekran(ZARYS), dx = s.x - r.sx, dy = s.y - r.sy, maks_w = a.w - 2 * b,
            maks_h = a.h - na_ekran(K1_STREFA_TYTUL) - 2 * b;
    if (r.okno < 0)
        return;
    if (r.kraw & K_PRAWA)
        n.w = r.start.w + dx;
    if (r.kraw & K_LEWA)
        n.w = r.start.w - dx;
    if (r.kraw & K_DOL)
        n.h = r.start.h + dy;
    if (r.kraw & K_GORA)
        n.h = r.start.h - dy;
    n.w = n.w < K1_OKNO_MIN_SZER ? K1_OKNO_MIN_SZER : n.w > maks_w ? maks_w : n.w;
    n.h = n.h < K1_OKNO_MIN_WYS ? K1_OKNO_MIN_WYS : n.h > maks_h ? maks_h : n.h;
    if (r.kraw & K_LEWA)
        n.x = r.start.x + r.start.w - n.w;
    if (r.kraw & K_GORA)
        n.y = r.start.y + r.start.h - n.h;
    if (n.y - strefa_nad() < a.y) /* never above the top bar */
        n.y = a.y + strefa_nad();
    if (n.x == r.zarys.x && n.y == r.zarys.y && n.w == r.zarys.w && n.h == r.zarys.h)
        return;
    uszkodz_zarys();
    r.zarys = n;
    uszkodz_zarys();
}

/* The button released: the window goes to the outline's place, the zone gets its size. */
void rozmiar_koniec(void)
{
    struct pow *p;
    if (r.okno < 0)
        return;
    p = &s.p[r.okno];
    uszkodz_zarys();
    if (p->uzyta && (r.zarys.w != r.start.w || r.zarys.h != r.start.h)) {
        uszkodz_pow(p);
        p->x = r.zarys.x;
        p->y = r.zarys.y;
        uszkodz_pow(p);
        wyslij_rozmiar(r.okno, r.zarys.w, r.zarys.h);
    }
    r.okno = -1;
}

/* Window i goes away (or the security screen shows): its outline goes, no size is sent (audit 0.16.0, B4). */
void rozmiar_usun(int i)
{
    if (r.okno < 0 || (i >= 0 && r.okno != i))
        return;
    uszkodz_zarys();
    r.okno = -1;
}

/* What the outline's elements draw: its frame in interface px (fractional at a scale), the colour, the size. */
struct rysunek {
    float w, h;
    uint32_t kolor;
    char t[32];
};

/* The outline: an element whose origin is the frame's corner. */
static void rysuj_obrys(struct k1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *n = d;
    k1_obrys(o, (float)x + 1.5f, (float)y + 1.5f, n->w - 3, n->h - 3, 10, ZARYS, k1_kolor(n->kolor, 255));
    k1_obrys(o, (float)x + ZARYS + 0.5f, (float)y + ZARYS + 0.5f, n->w - 2 * ZARYS - 1, n->h - 2 * ZARYS - 1, 8, 1,
             k1_kolor(0xffffff, 200));
}

/* The size in a pill at the bottom right corner (the same origin). */
static void rysuj_rozmiar(struct k1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *n = d;
    int32_t tw = k1_tekst_szer(K1_CZ_TEKST, n->t);
    float px = (float)x + n->w - (float)tw - 44, py = (float)y + n->h - 46;
    k1_zaokraglony(o, px, py, (float)tw + 20, 28, 8, k1_kolor(0x2b2520, 235));
    k1_tekst(o, K1_CZ_TEKST, (int32_t)(px + 10), (int32_t)(py + 19), n->t, k1_kolor(0xffffff, 255), 0);
}

/* Into the scene inside k (after the windows and panels): the outline and the size. The size is the picture's in
 * screen px — what the zone gets. */
void rozmiar_rysuj(const struct prost *k)
{
    struct prost f = ramka_zarysu();
    int32_t pas = na_ekran(ZARYS_PAS), tw;
    struct rysunek n;
    if (r.okno < 0)
        return;
    n.w = (float)f.w * 100.0f / (float)s.ust[K1_UST_SKALA_EKRANU];
    n.h = (float)f.h * 100.0f / (float)s.ust[K1_UST_SKALA_EKRANU];
    n.kolor = k1_strefa(s.kl[s.p[r.okno].kl].apl)->kolor;
    snprintf(n.t, sizeof n.t, "%d × %d", (int)r.zarys.w, (int)r.zarys.h);
    element_pasy(k, f, (struct prost){ f.x + pas, f.y + pas, f.w - 2 * pas, f.h - 2 * pas }, f.x, f.y, rysuj_obrys, &n);
    tw = szer_tekstu(K1_CZ_TEKST, n.t);
    element_rysuj(k, (struct prost){ f.x + f.w - na_ekran(tw + 46), f.y + f.h - na_ekran(48), na_ekran(tw + 24),
                                     na_ekran(32) }, f.x, f.y, rysuj_rozmiar, &n);
}

/* 0.11.0 step 1 (pelny.c): window i into the full screen — the whole screen, its rectangle and maximization kept — or
 * back to them. */
void rozmiar_pelny(int i, int tak)
{
    struct pow *p = &s.p[i];
    uszkodz_pow(p);
    if (tak) {
        p->przed_pelny = (struct prost){ p->x, p->y, p->zadany_w ? p->zadany_w : p->w, p->zadany_h ? p->zadany_h : p->h };
        p->pelny_maks = p->maks;
        p->maks = 0;
        p->x = 0;
        p->y = 0;
        wyslij_rozmiar(i, s.W, s.H);
        return;
    }
    if (p->pelny_maks) { /* maximized again; p->przed still holds its size from before the maximization */
        p->maks = 1;
        maksymalizuj(i);
        return;
    }
    p->x = p->przed_pelny.x;
    p->y = p->przed_pelny.y;
    uszkodz_pow(p);
    wyslij_rozmiar(i, p->przed_pelny.w, p->przed_pelny.h);
}

/* 0.21.0 step 6: window i (not maximized, not in full screen) into the work area a — its top (a zone's: its frame's)
 * never above it; with `caly` also its bottom above the bottom bar and its right edge on the screen where the window
 * fits (an application's window grown with a new scale), the top winning. */
static void dopasuj(int i, struct prost a, int caly)
{
    struct pow *p = &s.p[i];
    struct prost f = okno_strefy(p) ? strefa_obszar(p) : (struct prost){ p->x, p->y, p->w, p->h };
    int32_t dx = 0, dy = 0;
    if (!p->uzyta || p->rodzaj != K1_POW_OKNO || p->maks || pelny_jest(p))
        return;
    if (caly && f.y + f.h > a.y + a.h)
        dy = a.y + a.h - f.y - f.h;
    if (f.y + dy < a.y)
        dy = a.y - f.y;
    if (caly && f.x + f.w > s.W)
        dx = s.W - f.x - f.w;
    if (f.x + dx < 0 && caly)
        dx = -f.x;
    if (dx == 0 && dy == 0)
        return;
    uszkodz_pow(p);
    p->x += dx;
    p->y += dy;
    uszkodz_pow(p);
    k1_log(TAG, "okno %u w obszarze roboczym: %d,%d", p->okno, (int)p->x, (int)p->y);
}

void rozmiar_dopasuj(int i)
{
    dopasuj(i, obszar_roboczy(), 1);
}

/* Each frame: the work area changed (the resolution, the bars, the scale): maximized windows follow it, the others stay
 * under the top bar; a window in full screen follows the screen's size. */
void rozmiar_sprawdz(void)
{
    struct prost a = obszar_roboczy();
    int i;
    for (i = 0; i < MAKS_POW; i++)
        if (s.p[i].uzyta && pelny_jest(&s.p[i]) && (s.p[i].zadany_w != s.W || s.p[i].zadany_h != s.H))
            wyslij_rozmiar(i, s.W, s.H);
    if (a.x == obszar.x && a.y == obszar.y && a.w == obszar.w && a.h == obszar.h)
        return;
    obszar = a;
    for (i = 0; i < MAKS_POW; i++)
        if (s.p[i].uzyta && s.p[i].maks && okno_strefy(&s.p[i]))
            maksymalizuj(i);
        else
            dopasuj(i, a, 0);
}
