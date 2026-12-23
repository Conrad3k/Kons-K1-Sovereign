/* K1 kompozytor — xdg_positioner (kompozytor.h): where a menu or a list of a program opens. The program says the size of
 * the popup, the rectangle it belongs to and the side; wyskakujace_umiesc counts the place and keeps it on the display. */
#include <stdlib.h>

#include "kompozytor.h"

static void nic(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)o, (void)a;
}

void wm_pozycjoner(struct klient *k, struct obiekt *o, union arg *a)
{
    struct obiekt *n = obiekt_nowy(k, a[0].u, IF_POSITIONER, o->wersja);
    struct pozycjoner *p = n != NULL ? calloc(1, sizeof *p) : NULL;
    if (p != NULL)
        n->dane = p;
}

static void po_rozmiar(struct klient *k, struct obiekt *o, union arg *a)
{
    struct pozycjoner *p = o->dane;
    if (a[0].i <= 0 || a[1].i <= 0 || a[0].i > POWIERZCHNIA_MAKS || a[1].i > POWIERZCHNIA_MAKS) {
        blad(k, o, 0, R_POZ_ROZMIAR);
        return;
    }
    p->szer = a[0].i, p->wys = a[1].i;
}

static void po_kotwica_prost(struct klient *k, struct obiekt *o, union arg *a)
{
    struct pozycjoner *p = o->dane;
    if (a[2].i < 0 || a[3].i < 0 || a[2].i > POWIERZCHNIA_MAKS || a[3].i > POWIERZCHNIA_MAKS ||
        a[0].i < -POWIERZCHNIA_MAKS || a[0].i > POWIERZCHNIA_MAKS || a[1].i < -POWIERZCHNIA_MAKS ||
        a[1].i > POWIERZCHNIA_MAKS) {
        blad(k, o, 0, R_POZ_KOTWICA_PROST);
        return;
    }
    p->ax = a[0].i, p->ay = a[1].i, p->aw = a[2].i, p->ah = a[3].i;
}

static void po_kotwica(struct klient *k, struct obiekt *o, union arg *a)
{
    if (a[0].u > 8)
        blad(k, o, 1, R_POZ_KOTWICA);
    else
        ((struct pozycjoner *)o->dane)->kotwica = a[0].u;
}

static void po_grawitacja(struct klient *k, struct obiekt *o, union arg *a)
{
    if (a[0].u > 8)
        blad(k, o, 1, R_POZ_GRAWITACJA);
    else
        ((struct pozycjoner *)o->dane)->grawitacja = a[0].u;
}

static void po_dopasowanie(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k;
    ((struct pozycjoner *)o->dane)->dopasowanie = a[0].u;
}

static void po_przesun(struct klient *k, struct obiekt *o, union arg *a)
{
    struct pozycjoner *p = o->dane;
    (void)k;
    if (a[0].i >= -POWIERZCHNIA_MAKS && a[0].i <= POWIERZCHNIA_MAKS && a[1].i >= -POWIERZCHNIA_MAKS &&
        a[1].i <= POWIERZCHNIA_MAKS)
        p->dx = a[0].i, p->dy = a[1].i;
}

/* x along one axis: the anchor point on the rectangle, then the gravity (1 towards the start, 2 the end, 0 centred). */
static int32_t os(int32_t a0, int32_t aw, int kotw, int graw, int32_t rozmiar)
{
    int32_t p = kotw == 1 ? a0 : kotw == 2 ? a0 + aw : a0 + aw / 2;
    return graw == 1 ? p - rozmiar : graw == 2 ? p : p - rozmiar / 2;
}

/* The anchor/gravity value (none, top, bottom, left, right, corners) on the x axis (1 left, 2 right) and on y. */
static int na_x(uint32_t v) { return v == 3 || v == 5 || v == 6 ? 1 : v == 4 || v == 7 || v == 8 ? 2 : 0; }
static int na_y(uint32_t v) { return v == 1 || v == 5 || v == 7 ? 1 : v == 2 || v == 6 || v == 8 ? 2 : 0; }

void wyskakujace_umiesc(struct xdg_pow *x, const struct pozycjoner *p)
{
    int32_t bx = x->rodzic->x, by = x->rodzic->y, px, py;
    px = bx + os(p->ax, p->aw, na_x(p->kotwica), na_x(p->grawitacja), p->szer) + p->dx;
    py = by + os(p->ay, p->ah, na_y(p->kotwica), na_y(p->grawitacja), p->wys) + p->dy;
    if ((p->dopasowanie & 8) && py + p->wys > ekran.wys && na_y(p->grawitacja) == 2) /* flip_y */
        py = by + os(p->ay, p->ah, na_y(p->kotwica) == 2 ? 1 : na_y(p->kotwica), 1, p->wys) - p->dy;
    if (px + p->szer > ekran.szer) /* slide: always keep it on the display */
        px = ekran.szer - p->szer;
    if (py + p->wys > ekran.wys)
        py = ekran.wys - p->wys;
    x->x = px < 0 ? 0 : px;
    x->y = py < 0 ? 0 : py;
    x->gw = p->szer;
    x->gh = p->wys;
}

static void po_zwolnij(struct obiekt *o)
{
    free(o->dane);
    o->dane = NULL;
}

static const struct zadanie z_po[] = { { "destroy", "", nic, 1 },        { "set_size", "ii", po_rozmiar, 0 },
                                       { "set_anchor_rect", "iiii", po_kotwica_prost, 0 },
                                       { "set_anchor", "u", po_kotwica, 0 }, { "set_gravity", "u", po_grawitacja, 0 },
                                       { "set_constraint_adjustment", "u", po_dopasowanie, 0 },
                                       { "set_offset", "ii", po_przesun, 0 } };
const struct obsluga ob_positioner = OBSLUGA(z_po, po_zwolnij, NULL);
