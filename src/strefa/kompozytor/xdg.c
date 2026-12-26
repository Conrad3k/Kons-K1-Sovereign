/* K1 kompozytor — xdg-shell (kompozytor.h): xdg_wm_base, xdg_positioner, xdg_surface, xdg_toplevel, xdg_popup.
 * The zone shows one application: its first toplevel fills the display (maximized, activated); a toplevel with a
 * parent (a dialog) is centred at its own size — since 0.11.4 never larger than the display and never above its top
 * (dopasuj); popups are placed by their positioner and kept on the display. The
 * windows are in `okna`, bottom to top, in the order they were mapped. */
#include <stdlib.h>
#include <string.h>

#include "kompozytor.h"

#define OKNA_MAKS 16
#define PRZYPOMNIEN 5 /* a main window too large hears its size again this many times (przypomnij_rozmiar) */
#define PRZYPOMNIENIE_CO_MS 500u

/* xdg_wm_base.error, xdg_surface.error (xdg-shell.xml) */
enum { WM_ROLA = 0, WM_NIE_NAJWYZSZE = 2, WM_ZLY_POZYCJONER = 5, XS_NIESKONFIGUROWANA = 3 };
enum { STAN_ZMAKSYMALIZOWANE = 1, STAN_PELNY = 2, STAN_AKTYWNE = 4 };

static struct xdg_pow *okna[OKNA_MAKS];
static unsigned n_okien;
int32_t xdg_pasek; /* 0.15.0: the height of the application's own top bar that K1 hides (main.c, K1_UKRYJ_PASEK) */
static int pelny_zgloszony; /* 0.11.0 step 1: what gosc heard last — a main window full screen (1) or none (0) */

/* 0.11.0 step 1 (D1): "pelny 1" to gosc when a shown main window asks for full screen, "pelny 0" when none does any
 * more (unset_fullscreen, the window gone); gosc tells the VMM, ekran decides. Only changes. */
static void pelny_zglos(void)
{
    unsigned i;
    int jest = 0;
    for (i = 0; i < n_okien; i++)
        jest |= okna[i]->okno == 1 && okna[i]->rodzic == NULL && okna[i]->pelny;
    if (jest == pelny_zgloszony)
        return;
    pelny_zgloszony = jest;
    zglos(jest ? "pelny 1\n" : "pelny 0\n", 8);
    kloguj("pełny ekran: %s", jest ? "okno prosi" : "koniec");
}

struct xdg_pow *xdg_okno(unsigned i)
{
    return i < n_okien ? okna[i] : NULL;
}

struct xdg_pow *xdg_fokus(void)
{
    unsigned i;
    for (i = n_okien; i-- > 0;)
        if (okna[i]->okno == 1 || okna[i]->chwyt)
            return okna[i];
    return NULL;
}

static void schowaj(struct xdg_pow *x)
{
    unsigned i;
    if (!x->zmapowana)
        return;
    for (i = 0; i < n_okien; i++)
        if (okna[i] == x) {
            memmove(okna + i, okna + i + 1, (n_okien - i - 1) * sizeof okna[0]);
            n_okien--;
            break;
        }
    x->zmapowana = 0;
    if (x->pow != NULL)
        scena_zmiana_powierzchni(x->pow);
    scena_zmiana(0, 0, ekran.szer, ekran.wys);
    wejscie_okno_zmiana();
    pelny_zglos();
}

/* The main window x belongs to: up through the parents that are shown (a parent not shown may be gone by now). */
static struct xdg_pow *glowne(struct xdg_pow *x)
{
    for (unsigned i = 0; i < OKNA_MAKS && x->rodzic != NULL && x->rodzic->zmapowana; i++)
        x = x->rodzic;
    return x;
}

int xdg_na_wierzch(struct powierzchnia *p)
{
    struct xdg_pow *g, *nowe[OKNA_MAKS];
    unsigned n = 0;
    if (p->xdg == NULL || !p->xdg->zmapowana)
        return 0;
    g = glowne(p->xdg);
    for (int swoje = 0; swoje < 2; swoje++) /* the others first, then this window and what belongs to it */
        for (unsigned i = 0; i < n_okien; i++)
            if ((glowne(okna[i]) == g) == swoje)
                nowe[n++] = okna[i];
    memcpy(okna, nowe, n * sizeof okna[0]);
    scena_zmiana(0, 0, ekran.szer, ekran.wys);
    wejscie_okno_zmiana();
    pelny_zglos();
    return 1;
}

/* xdg_toplevel.close to every window (gosc asks, when the VMM says "zamknij"): the browser quits as if its window
 * were closed by hand — and saves its profile (cookies, logins) on the way; SIGTERM ends it at once without that
 * (CI run 136: it ended 0.3 s after SIGTERM and the session forgot the cookie). The number of windows asked. */
unsigned xdg_zamknij_okna(void)
{
    unsigned i, n = 0;
    for (i = 0; i < n_okien; i++)
        if (okna[i]->okno == 1 && okna[i]->rola != NULL) {
            zdarzenie(okna[i]->rola, 1, ""); /* xdg_toplevel.close */
            n++;
        }
    return n;
}

void xdg_wyskakujace_zamknij(void)
{
    unsigned i;
    for (i = n_okien; i-- > 0;)
        if (okna[i]->okno == 2 && okna[i]->rola != NULL) {
            struct xdg_pow *x = okna[i];
            zdarzenie(x->rola, 1, ""); /* xdg_popup.popup_done */
            schowaj(x);
        }
}

/* 0.15.0 (the owner's decision B): an application from the Sklep that draws its own top bar with minimise, maximise
 * and close (Discord: its window has no frame, the bar is its page) — K1's frame has those already. Its main window is
 * made taller by the bar and starts above the display, so the bar is never shown (nor clicked); not in full screen,
 * where the application shows no bar of its own. 0: every other zone. */
static int32_t ukryj(const struct xdg_pow *x)
{
    return x->okno == 1 && x->rodzic == NULL && !x->pelny && !x->stala ? xdg_pasek : 0;
}

/* Where the window geometry starts on the display: a dialog centred, but its top-left corner always on the display —
 * GTK's window "Zapisz obraz jako…" is taller than a laptop's session window, and centred its top row with "Zapisz"
 * was above the display (the owner's report after 0.11.3). */
static void umiesc(struct xdg_pow *x)
{
    int32_t gw = x->gw > 0 ? x->gw : x->pow->szer, gh = x->gh > 0 ? x->gh : x->pow->wys;
    if (x->okno == 1 && x->rodzic == NULL) {
        x->x = x->stala && gw < ekran.szer ? (ekran.szer - gw) / 2 : 0;
        x->y = x->stala && gh < ekran.wys ? (ekran.wys - gh) / 2 : -ukryj(x);
    } else if (x->okno == 1) {
        x->x = gw < ekran.szer ? (ekran.szer - gw) / 2 : 0;
        x->y = gh < ekran.wys ? (ekran.wys - gh) / 3 : 0;
    }
}

/* 0.11.4: a dialog larger than the display is asked to fit it (a configure with that size; GTK takes it down to its
 * minimum) — once for each size, so a dialog that cannot be smaller is not asked again and again. */
static void dopasuj(struct xdg_pow *x)
{
    int32_t gw = x->gw > 0 ? x->gw : x->pow->szer, gh = x->gh > 0 ? x->gh : x->pow->wys;
    int32_t w = gw < ekran.szer ? gw : ekran.szer, h = gh < ekran.wys ? gh : ekran.wys;
    uint32_t stan = STAN_AKTYWNE;
    if (x->okno != 1 || x->rodzic == NULL || x->rola == NULL || (w == gw && h == gh) ||
        (w == x->prosba_w && h == x->prosba_h))
        return;
    x->prosba_w = w, x->prosba_h = h;
    kloguj("okno dialogowe %d×%d większe niż ekran %d×%d — prośba o %d×%d", gw, gh, ekran.szer, ekran.wys, w, h);
    zdarzenie(x->rola, 0, "iia", w, h, &stan, (uint32_t)sizeof stan);
    zdarzenie(x->o, 0, "u", kolejny_serial());
}

/* The configure of a main window (a toplevel without a parent): the whole display, maximized — or full screen when it
 * asked (0.10.5 step 4, T14: the zone's display is all it ever gets; K1's bars and frame stay), active. One of a single
 * size (0.31.0) keeps it and stands in the middle: Discord's welcome window was in the display's corner. */
static void konfiguruj_glowne(struct xdg_pow *x)
{
    uint32_t stany[2] = { x->pelny ? STAN_PELNY : STAN_ZMAKSYMALIZOWANE, STAN_AKTYWNE };
    if (x->stala)
        zdarzenie(x->rola, 0, "iia", 0, 0, stany + 1, (uint32_t)sizeof stany[0]);
    else
        zdarzenie(x->rola, 0, "iia", ekran.szer, ekran.wys + ukryj(x), stany, (uint32_t)sizeof stany);
    zdarzenie(x->o, 0, "u", kolejny_serial());
}

/* 0.28.5: LibreOffice's start window needs more than a low display has, and the same window becomes the document — at
 * the old size, its status bar below the edge until K1 resizes it. A main window larger than the display hears its size
 * again when it draws: a few times from its start and from each new app_id (another kind of window), then never. */
static void przypomnij_rozmiar(struct xdg_pow *x)
{
    int32_t gw = x->gw > 0 ? x->gw : x->pow->szer, gh = x->gh > 0 ? x->gh : x->pow->wys;
    uint32_t t = teraz_ms();
    if (x->rodzic != NULL || (gw <= ekran.szer && gh <= ekran.wys + ukryj(x)) || x->przypomnienia >= PRZYPOMNIEN ||
        (x->przypomnienia > 0 && t - x->przypomnienie_ms < PRZYPOMNIENIE_CO_MS))
        return;
    x->przypomnienia++;
    x->przypomnienie_ms = t;
    konfiguruj_glowne(x);
}

/* The least and the greatest size are the state of a commit: whether the main window has one size now. When it no longer
 * has (the same window goes on as the application's), it takes the whole display. */
static void sprawdz_stala(struct xdg_pow *x)
{
    int byla = x->stala;
    x->stala = x->okno == 1 && x->rodzic == NULL && !x->pelny && x->najm_w > 0 && x->najm_h > 0 && x->najm_w == x->najw_w &&
               x->najm_h == x->najw_h;
    if (byla && !x->stala && x->zmapowana)
        konfiguruj_glowne(x);
}

void xdg_nowy_rozmiar(void)
{
    unsigned i;
    for (i = 0; i < n_okien; i++)
        if (okna[i]->okno == 1 && okna[i]->rodzic == NULL && okna[i]->rola != NULL) {
            konfiguruj_glowne(okna[i]);
            if (okna[i]->stala)
                umiesc(okna[i]);
        } else if (okna[i]->okno == 1) {
            umiesc(okna[i]); /* a dialog: in the middle of the new display, fitting it */
            dopasuj(okna[i]);
        }
    scena_zmiana(0, 0, ekran.szer, ekran.wys);
}

void xdg_po_zatwierdzeniu(struct powierzchnia *p)
{
    struct xdg_pow *x = p->xdg;
    if (x == NULL || x->rola == NULL)
        return;
    sprawdz_stala(x);
    if (!x->skonfigurowana && x->okno != 0 && !x->zmapowana && p->obraz == NULL) {
        uint32_t s, aktywne = STAN_AKTYWNE;
        if (x->okno == 1 && x->rodzic == NULL) {
            konfiguruj_glowne(x);
            return;
        }
        s = kolejny_serial();
        if (x->okno == 1) {
            zdarzenie(x->rola, 0, "iia", 0, 0, &aktywne, (uint32_t)sizeof aktywne);
        } else {
            zdarzenie(x->rola, 0, "iiii", x->x - (x->rodzic != NULL ? x->rodzic->x : 0),
                      x->y - (x->rodzic != NULL ? x->rodzic->y : 0), x->gw, x->gh);
        }
        zdarzenie(x->o, 0, "u", s);
        return;
    }
    if (p->obraz == NULL) {
        schowaj(x);
        return;
    }
    if (!x->zmapowana && x->skonfigurowana && n_okien < OKNA_MAKS) {
        umiesc(x);
        okna[n_okien++] = x;
        x->zmapowana = 1;
        if (x->okno == 1)
            zglos_okno();
        wejscie_okno_zmiana();
        pelny_zglos();
        dopasuj(x);
    } else if (x->zmapowana && x->okno == 1) {
        umiesc(x);
        dopasuj(x);
        przypomnij_rozmiar(x);
    }
    scena_zmiana_powierzchni(p);
}

void xdg_zapomnij(struct powierzchnia *p)
{
    struct xdg_pow *x = p->xdg;
    unsigned i;
    if (x == NULL)
        return;
    schowaj(x);
    for (i = 0; i < n_okien; i++) /* popups of this window go with it */
        if (okna[i]->rodzic == x && okna[i]->okno == 2 && okna[i]->rola != NULL) {
            zdarzenie(okna[i]->rola, 1, "");
            schowaj(okna[i]);
            i = (unsigned)-1;
        }
    x->pow = NULL;
    p->xdg = NULL;
}

/* --- xdg_wm_base --- */
static void nic(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)o, (void)a;
}

static void wm_powierzchnia(struct klient *k, struct obiekt *o, union arg *a)
{
    struct powierzchnia *p;
    struct obiekt *n;
    struct xdg_pow *x;
    if (obiekt_typu(k, a[1].o, IF_SURFACE, 0) == NULL)
        return;
    p = a[1].o->dane;
    if ((p->rola != ROLA_BRAK && p->rola != ROLA_XDG) || p->xdg != NULL || p->obraz != NULL) {
        blad(k, o, WM_ROLA, R_XDG_ROLA); /* the same role again is allowed, as for a subsurface (powierzchnia.c) */
        return;
    }
    n = obiekt_nowy(k, a[0].u, IF_XDG_SURFACE, o->wersja);
    x = n != NULL ? calloc(1, sizeof *x) : NULL;
    if (x == NULL)
        return;
    x->o = n;
    x->pow = p;
    n->dane = x;
    p->rola = ROLA_XDG;
    p->xdg = x;
}

/* --- xdg_surface --- */
static void xs_okno(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    struct obiekt *n;
    if (x == NULL || x->okno != 0) {
        blad(k, o, WM_ROLA, R_XDG_SURFACE_ROLA);
        return;
    }
    n = obiekt_nowy(k, a[0].u, IF_TOPLEVEL, o->wersja);
    if (n == NULL)
        return;
    n->dane = x;
    x->rola = n;
    x->okno = 1;
}

static void xs_wyskakujace(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    struct pozycjoner *p;
    struct obiekt *n;
    if (x == NULL || x->okno != 0) {
        blad(k, o, WM_ROLA, R_XDG_SURFACE_ROLA);
        return;
    }
    if (obiekt_typu(k, a[2].o, IF_POSITIONER, 0) == NULL ||
        (a[1].o != NULL && obiekt_typu(k, a[1].o, IF_XDG_SURFACE, 0) == NULL))
        return;
    p = a[2].o->dane;
    if (a[1].o == NULL || a[1].o->dane == NULL || p->szer <= 0) {
        blad(k, o, WM_ZLY_POZYCJONER, R_WYSKAKUJACE);
        return;
    }
    n = obiekt_nowy(k, a[0].u, IF_POPUP, o->wersja);
    if (n == NULL)
        return;
    n->dane = x;
    x->rola = n;
    x->okno = 2;
    x->rodzic = a[1].o->dane;
    wyskakujace_umiesc(x, p);
}

static void xs_geometria(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    if (a[2].i <= 0 || a[3].i <= 0) /* 0.20.0 (the GPU report, R5): GTK sends an empty geometry in the middle of a
                                     * resize — ignored (the last one stays), not a protocol error that ends the client */
        return;
    if (a[2].i > POWIERZCHNIA_MAKS || a[3].i > POWIERZCHNIA_MAKS || a[0].i < -POWIERZCHNIA_MAKS ||
        a[0].i > POWIERZCHNIA_MAKS || a[1].i < -POWIERZCHNIA_MAKS || a[1].i > POWIERZCHNIA_MAKS) {
        blad(k, o, 0, R_GEOMETRIA);
        return;
    }
    if (x != NULL && x->okno != 2)
        x->gx = a[0].i, x->gy = a[1].i, x->gw = a[2].i, x->gh = a[3].i;
    else if (x != NULL)
        x->gx = a[0].i, x->gy = a[1].i;
}

static void xs_potwierdz(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    (void)k, (void)a;
    if (x != NULL)
        x->skonfigurowana = 1;
}

static void xs_zwolnij(struct obiekt *o)
{
    struct xdg_pow *x = o->dane;
    unsigned i;
    if (x == NULL)
        return;
    schowaj(x);
    if (x->rola != NULL)
        x->rola->dane = NULL;
    if (x->pow != NULL) { /* unmapped: what it showed is gone, a new xdg_surface may come on it */
        x->pow->xdg = NULL;
        zawartosc_pusc(x->pow, 1);
    }
    for (i = 0; i < n_okien; i++)
        if (okna[i]->rodzic == x)
            okna[i]->rodzic = NULL;
    free(x);
    o->dane = NULL;
}

/* --- xdg_toplevel, xdg_popup --- */
static void rola_zwolnij(struct obiekt *o)
{
    struct xdg_pow *x = o->dane;
    if (x == NULL)
        return;
    schowaj(x);
    x->rola = NULL;
    x->okno = 0;
    x->skonfigurowana = 0;
    o->dane = NULL;
}

static void t_rodzic(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    if (a[0].o != NULL && obiekt_typu(k, a[0].o, IF_TOPLEVEL, 0) == NULL)
        return;
    if (x != NULL)
        x->rodzic = a[0].o != NULL ? a[0].o->dane : NULL;
}

static void t_napis(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)o, (void)a; /* the title is K1's: the frame shows the zone's own */
}

static void t_program(struct klient *k, struct obiekt *o, union arg *a) /* set_app_id: another kind of window */
{
    struct xdg_pow *x = o->dane;
    (void)k, (void)a;
    if (x != NULL)
        x->przypomnienia = 0;
}

static void t_seat(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)o;
    obiekt_typu(k, a[0].o, IF_SEAT, 0);
}

/* set_fullscreen / unset_fullscreen (T14): the state changes, the size does not — the zone's display. Since 0.11.0
 * step 1 (D1) gosc hears it ("pelny 1/0"): when K1's ekran agrees, the display becomes the whole screen (a new size
 * from the VMM, xdg_nowy_rozmiar). */
static void pelny(struct obiekt *o, int tak)
{
    struct xdg_pow *x = o->dane;
    if (x == NULL || x->pelny == tak)
        return;
    x->pelny = tak;
    if (x->skonfigurowana && x->rodzic == NULL)
        konfiguruj_glowne(x);
    pelny_zglos();
}

/* K1 ended the full screen (gosc: SIGUSR2 after "pelny 0" from the VMM — the user's way out, drawn by K1): every main
 * window leaves it, as after unset_fullscreen. How many. */
unsigned xdg_bez_pelnego(void)
{
    unsigned i, n = 0;
    for (i = 0; i < n_okien; i++)
        if (okna[i]->okno == 1 && okna[i]->rodzic == NULL && okna[i]->pelny) {
            okna[i]->pelny = 0;
            if (okna[i]->skonfigurowana)
                konfiguruj_glowne(okna[i]);
            n++;
        }
    pelny_zgloszony = 0; /* K1 knows: nothing to tell */
    return n;
}

static void t_pelny(struct klient *k, struct obiekt *o, union arg *a)
{
    if (a[0].o != NULL && obiekt_typu(k, a[0].o, IF_OUTPUT, 0) == NULL)
        return;
    pelny(o, 1);
}

static void t_bez_pelnego(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)a;
    pelny(o, 0);
}

/* set_max_size, set_min_size (0.31.0): a window of one size is asked for nothing else (sprawdz_stala). */
static void t_najwieksze(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    (void)k;
    if (x != NULL)
        x->najw_w = a[0].i, x->najw_h = a[1].i;
}

static void t_najmniejsze(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    (void)k;
    if (x != NULL)
        x->najm_w = a[0].i, x->najm_h = a[1].i;
}

static void w_chwyt(struct klient *k, struct obiekt *o, union arg *a)
{
    struct xdg_pow *x = o->dane;
    if (obiekt_typu(k, a[0].o, IF_SEAT, 0) == NULL || x == NULL)
        return;
    if (x->zmapowana) {
        blad(k, o, 0, R_CHWYT); /* xdg_popup.error.invalid_grab */
        return;
    }
    x->chwyt = 1;
}

static void wm_zywy(struct klient *k, struct obiekt *o, union arg *a) /* 0.28.5 */
{
    (void)k, (void)o;
    zywy_odpowiedz(a[0].u);
}

static const struct zadanie z_wm[] = { { "destroy", "", nic, 1 }, { "create_positioner", "n", wm_pozycjoner, 0 },
                                       { "get_xdg_surface", "no", wm_powierzchnia, 0 }, { "pong", "u", wm_zywy, 0 } };
static const struct zadanie z_xs[] = { { "destroy", "", nic, 1 }, { "get_toplevel", "n", xs_okno, 0 },
                                       { "get_popup", "n?oo", xs_wyskakujace, 0 },
                                       { "set_window_geometry", "iiii", xs_geometria, 0 },
                                       { "ack_configure", "u", xs_potwierdz, 0 } };
static const struct zadanie z_t[] = {
    { "destroy", "", nic, 1 },          { "set_parent", "?o", t_rodzic, 0 },   { "set_title", "s", t_napis, 0 },
    { "set_app_id", "s", t_program, 0 }, { "show_window_menu", "ouii", t_seat, 0 }, { "move", "ou", t_seat, 0 },
    { "resize", "ouu", t_seat, 0 },     { "set_max_size", "ii", t_najwieksze, 0 }, { "set_min_size", "ii", t_najmniejsze, 0 },
    { "set_maximized", "", nic, 0 },    { "unset_maximized", "", nic, 0 },    { "set_fullscreen", "?o", t_pelny, 0 },
    { "unset_fullscreen", "", t_bez_pelnego, 0 }, { "set_minimized", "", nic, 0 },
};
static const struct zadanie z_w[] = { { "destroy", "", nic, 1 }, { "grab", "ou", w_chwyt, 0 } };
const struct obsluga ob_wm_base = OBSLUGA(z_wm, NULL, NULL);
const struct obsluga ob_xdg_surface = OBSLUGA(z_xs, xs_zwolnij, NULL);
const struct obsluga ob_toplevel = OBSLUGA(z_t, rola_zwolnij, NULL);
const struct obsluga ob_popup = OBSLUGA(z_w, rola_zwolnij, NULL);
