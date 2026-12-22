/* K1 przybornik — a part of a window that scrolls (k1_przewijane.h; 0.26.0, ADR 0097). */
#include "k1_przewijane.h"

#include "k1_komunikat.h"
#include "k1_opis_klient.h"
#include "k1_skala.h"
#include "k1_wycinek.h"

#define ZANIK 16     /* px that fade at an edge with more beyond it, as in the Start menu */
#define PASEK_ODST 6 /* the bar beside the content */
#define PASEK_W 3
#define KCIUK_MIN 24

int32_t k1_przewijane_maks(const struct k1_przewijane *p)
{
    return p->tresc > p->wys ? p->tresc - p->wys : 0;
}

static int32_t w_granicach(const struct k1_przewijane *p, int32_t przes)
{
    int32_t maks = k1_przewijane_maks(p);
    return przes < 0 ? 0 : przes > maks ? maks : przes;
}

void k1_przewijane_ustaw(struct k1_przewijane *p, int32_t x, int32_t y, int32_t w, int32_t wys, int32_t tresc)
{
    p->x = x, p->y = y, p->w = w, p->wys = wys;
    p->tresc = tresc;
    p->przes = w_granicach(p, p->przes);
}

int k1_przewijane_ruch(struct k1_przewijane *p, int32_t d, int32_t krok)
{
    int32_t byl = p->przes, suma = d * krok + p->reszta; /* d ≤ K1_PRZEWIN_MAKS: no overflow */
    p->reszta = suma % K1_PRZEWIN_ZABEK;
    p->przes = w_granicach(p, byl + suma / K1_PRZEWIN_ZABEK);
    return p->przes != byl;
}

int32_t k1_przewijane_y(const struct k1_przewijane *p, int32_t y)
{
    return y >= p->y && y < p->y + p->wys ? y - p->y + p->przes : -1;
}

struct k1_obraz k1_przewijane_poczatek(const struct k1_obraz *o, struct k1_przewijane *p)
{
    struct k1_obraz l = k1_wycinek(o, 0, p->y, k1_obraz_szer(o), p->wys);
    int32_t srodek = k1_na_ekran(p->x + p->w / 2);
    p->tlo = srodek >= 0 && srodek < (int32_t)l.szer ? l.px[srodek] : 0;
    k1_el_widok(p->y, p->wys);
    return l;
}

void k1_przewijane_koniec(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przewijane *p)
{
    int32_t maks = k1_przewijane_maks(p), kciuk;
    struct k1_obraz l;
    k1_el_widok(0, 0);
    if (maks == 0)
        return;
    l = k1_wycinek(o, p->x, p->y, p->w, p->wys);
    k1_zanik(&l, p->tlo, p->przes > 0, p->przes < maks, ZANIK);
    kciuk = p->wys * p->wys / p->tresc;
    kciuk = kciuk < KCIUK_MIN ? KCIUK_MIN : kciuk;
    k1_zaokraglony(o, (float)(p->x + p->w + PASEK_ODST), (float)(p->y + (p->wys - kciuk) * p->przes / maks), PASEK_W,
                   (float)kciuk, PASEK_W / 2.0f, k1_kolor(m->tekst3, 140));
}
