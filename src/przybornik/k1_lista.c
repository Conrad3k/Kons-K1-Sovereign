/* K1 przybornik — a dropdown list (k1_lista.h). */
#include <string.h>

#include "k1_lista.h"
#include "k1_okno.h"
#include "k1_opis_klient.h"
#include "k1_rysuj.h"
#include "k1_wycinek.h"

#define TEKST_X 16 /* the text's left edge in the field and in a row (k1_menu's) */
#define ZNAK_W 26  /* the tick's column in the panel */
#define ZANIK 16   /* the faded band at an edge with more rows beyond it */

void k1_lista_zacznij(struct k1_lista *l, const char *nazwa, int32_t x, int32_t y, int32_t szer)
{
    memset(l, 0, sizeof *l);
    l->nazwa = nazwa;
    l->x = x;
    l->y = y;
    l->szer = szer;
    l->wybrana = l->najechana = -1;
}

void k1_lista_wiersze(struct k1_lista *l)
{
    l->n = 0;
    l->wybrana = -1;
}

/* After the rows came again: what pointed past them points nowhere. */
static void po_wierszach(struct k1_lista *l)
{
    if (l->najechana >= l->n)
        l->najechana = -1;
    if (l->pierwsza >= l->n)
        l->pierwsza = 0;
}

struct k1_lista_poz *k1_lista_dodaj(struct k1_lista *l, const char *tekst, int wartosc)
{
    static struct k1_lista_poz zbedna;
    struct k1_lista_poz *p = l->n < K1_LISTA_MAKS ? &l->p[l->n++] : &zbedna;
    memset(p, 0, sizeof *p);
    strncpy(p->tekst, tekst, sizeof p->tekst - 1);
    p->wartosc = wartosc;
    return p;
}

void k1_lista_wybierz(struct k1_lista *l, int wartosc)
{
    po_wierszach(l);
    l->wybrana = -1;
    for (int i = 0; i < l->n; i++)
        if (l->p[i].wartosc == wartosc)
            l->wybrana = i;
}

void k1_lista_panel_miejsce(const struct k1_lista *l, int32_t wys, int32_t *y, int32_t *h, int *widoczne)
{
    int32_t pod = l->y + K1_LISTA_POLE_H + K1_LISTA_ODST, gora = K1_OKNO_TYTUL + K1_LISTA_KRAWEDZ;
    int na_dole = (int)((wys - K1_LISTA_KRAWEDZ - pod - 2 * K1_LISTA_MARG) / K1_LISTA_WIERSZ);
    int na_gorze = (int)((l->y - K1_LISTA_ODST - gora - 2 * K1_LISTA_MARG) / K1_LISTA_WIERSZ);
    int w = l->n, nad = 0;
    if (na_dole < w && na_dole < 3 && na_gorze > na_dole) /* too little room below: above the field */
        nad = 1;
    if (w > (nad ? na_gorze : na_dole))
        w = nad ? na_gorze : na_dole;
    w = w < 1 ? 1 : w;
    *widoczne = w;
    *h = w * K1_LISTA_WIERSZ + 2 * K1_LISTA_MARG;
    *y = nad ? l->y - K1_LISTA_ODST - *h : pod;
}

/* The chevron at the field's right edge, pointing down (up when open). */
static void szewron(struct k1_obraz *o, int32_t x, int32_t y, int w_gore, uint32_t kolor)
{
    float cx = (float)x, cy = (float)y, d = w_gore ? -2.5f : 2.5f;
    k1_kreska(o, cx - 5, cy - d, cx, cy + d, 1.5f, kolor);
    k1_kreska(o, cx, cy + d, cx + 5, cy - d, 1.5f, kolor);
}

void k1_lista_pole(struct k1_obraz *o, const struct k1_motyw *mt, const struct k1_lista *l)
{
    const struct k1_lista_poz *p = l->wybrana >= 0 ? &l->p[l->wybrana] : NULL;
    float x = (float)l->x, y = (float)l->y, w = (float)l->szer;
    int32_t tx = l->x + TEKST_X, miejsce = l->szer - TEKST_X - 36;
    k1_zaokraglony(o, x, y, w, K1_LISTA_POLE_H, 8,
                   k1_kolor(l->najechane_pole && !l->otwarta ? mt->najechanie : mt->pole, 255));
    if (l->otwarta)
        k1_obrys(o, x, y, w, K1_LISTA_POLE_H, 8, 1.5f, k1_kolor(mt->akcent, 255));
    else
        k1_obrys(o, x, y, w, K1_LISTA_POLE_H, 8, 1.0f, k1_kolor(mt->tekst, 24));
    if (p != NULL) {
        int32_t tw = k1_tekst_szer(K1_CZ_TEKST, p->tekst);
        k1_tekst(o, K1_CZ_TEKST, tx, l->y + 23, p->tekst, k1_kolor(mt->tekst, 255), miejsce);
        if (p->dopisek[0] && tw + 8 < miejsce)
            k1_tekst(o, K1_CZ_MALA, tx + tw + 8, l->y + 23, p->dopisek, k1_kolor(mt->tekst2, 255), miejsce - tw - 8);
    }
    szewron(o, l->x + l->szer - 20, l->y + K1_LISTA_POLE_H / 2, l->otwarta, k1_kolor(mt->tekst2, 255));
    k1_el(K1_EL_POLE, l->nazwa, l->x, l->y, l->szer, K1_LISTA_POLE_H, l->otwarta ? K1_EL_WYBRANY : 0);
}

/* Row i of the panel with its top at y (inside the clipped part v, at x 0). */
static void wiersz(struct k1_obraz *v, const struct k1_motyw *mt, const struct k1_lista *l, int i, int32_t y)
{
    const struct k1_lista_poz *p = &l->p[i];
    int32_t tx = TEKST_X + ZNAK_W, dw = p->dopisek[0] ? k1_tekst_szer(K1_CZ_MALA, p->dopisek) : 0;
    int32_t prawa = l->szer - TEKST_X, miejsce = prawa - tx - (dw ? dw + 12 : 0);
    uint32_t kolor = k1_kolor(p->wyszarzona ? mt->tekst3 : mt->tekst, 255);
    if (i == l->najechana && !p->wyszarzona)
        k1_zaokraglony(v, K1_LISTA_MARG, (float)y, (float)(l->szer - 2 * K1_LISTA_MARG), K1_LISTA_WIERSZ - 4, 8,
                       k1_kolor(mt->najechanie, 255));
    if (i == l->wybrana) { /* the tick, as k1_menu's */
        uint32_t k = k1_kolor(mt->akcent_tekst, 255);
        k1_kreska(v, TEKST_X + 3.5f, (float)y + 17, TEKST_X + 6.5f, (float)y + 20, 1.75f, k);
        k1_kreska(v, TEKST_X + 6.5f, (float)y + 20, TEKST_X + 12.5f, (float)y + 13, 1.75f, k);
    }
    k1_tekst(v, i == l->wybrana ? K1_CZ_TEKST_MOCNA : K1_CZ_TEKST, tx, y + 22, p->tekst, kolor, miejsce);
    if (dw)
        k1_tekst(v, K1_CZ_MALA, prawa - dw, y + 22, p->dopisek, k1_kolor(p->wyszarzona ? mt->tekst3 : mt->tekst2, 255),
                 0);
}

void k1_lista_panel(struct k1_obraz *o, const struct k1_motyw *mt, const struct k1_lista *l, int32_t wys)
{
    int32_t py, ph;
    int widoczne, i;
    struct k1_obraz v;
    if (!l->otwarta || l->n == 0)
        return;
    k1_lista_panel_miejsce(l, wys, &py, &ph, &widoczne);
    k1_cien(o, (float)l->x, (float)py, (float)l->szer, (float)ph, 12, 6, 20, 80);
    k1_zaokraglony(o, (float)l->x, (float)py, (float)l->szer, (float)ph, 12, k1_kolor(mt->tlo, 250));
    k1_obrys(o, (float)l->x, (float)py, (float)l->szer, (float)ph, 12, 1.0f, k1_kolor(mt->tekst, 24));
    v = k1_wycinek(o, l->x, py + K1_LISTA_MARG, l->szer, widoczne * K1_LISTA_WIERSZ);
    for (i = l->pierwsza; i < l->n && i < l->pierwsza + widoczne; i++) {
        int32_t y = (i - l->pierwsza) * K1_LISTA_WIERSZ;
        wiersz(&v, mt, l, i, y);
        k1_el(K1_EL_WIERSZ, l->p[i].tekst, l->x + K1_LISTA_MARG, py + K1_LISTA_MARG + y, l->szer - 2 * K1_LISTA_MARG,
              K1_LISTA_WIERSZ - 4, (i == l->wybrana ? K1_EL_WYBRANY : 0) | (l->p[i].wyszarzona ? K1_EL_NIEDOSTEPNY : 0));
    }
    k1_zanik(&v, k1_kolor(mt->tlo, 255), l->pierwsza > 0, l->pierwsza + widoczne < l->n, ZANIK);
}

static int w_polu(const struct k1_lista *l, int32_t x, int32_t y)
{
    return x >= l->x && x < l->x + l->szer && y >= l->y && y < l->y + K1_LISTA_POLE_H;
}

/* The row under (x, y) in the open panel: its number; -2 inside the panel between rows; -1 outside. */
static int pod(const struct k1_lista *l, int32_t x, int32_t y, int32_t wys)
{
    int32_t py, ph, dy;
    int widoczne, i;
    k1_lista_panel_miejsce(l, wys, &py, &ph, &widoczne);
    if (x < l->x || x >= l->x + l->szer || y < py || y >= py + ph)
        return -1;
    dy = y - py - K1_LISTA_MARG;
    if (dy < 0 || x < l->x + K1_LISTA_MARG || x >= l->x + l->szer - K1_LISTA_MARG)
        return -2;
    i = l->pierwsza + (int)(dy / K1_LISTA_WIERSZ);
    return i < l->n && i < l->pierwsza + widoczne && dy % K1_LISTA_WIERSZ < K1_LISTA_WIERSZ - 4 ? i : -2;
}

/* Opened: the chosen row in the middle of what is shown when the rows do not all fit. */
static void otworz(struct k1_lista *l, int32_t wys)
{
    int32_t py, ph;
    int widoczne, p;
    k1_lista_panel_miejsce(l, wys, &py, &ph, &widoczne);
    p = l->wybrana - widoczne / 2;
    p = p > l->n - widoczne ? l->n - widoczne : p;
    l->pierwsza = p < 0 ? 0 : p;
    l->otwarta = 1;
    l->najechana = -1;
}

enum k1_lista_wynik k1_lista_klik(struct k1_lista *l, int32_t x, int32_t y, int32_t wys, int *wartosc)
{
    int i;
    if (!l->otwarta) {
        if (!w_polu(l, x, y) || l->n == 0)
            return K1_LW_NIC;
        otworz(l, wys);
        return K1_LW_ZMIANA;
    }
    i = pod(l, x, y, wys);
    if (i == -2 || (i >= 0 && l->p[i].wyszarzona))
        return K1_LW_ZMIANA; /* the panel took it: it stays open */
    l->otwarta = 0;
    l->najechana = -1;
    if (i < 0)
        return K1_LW_ZMIANA; /* outside (or the field): closed */
    l->wybrana = i;
    *wartosc = l->p[i].wartosc;
    return K1_LW_WYBRANA;
}

enum k1_lista_wynik k1_lista_najechanie(struct k1_lista *l, int32_t x, int32_t y, int32_t wys)
{
    int najechana = l->otwarta && x >= 0 ? pod(l, x, y, wys) : -1, pole = x >= 0 && w_polu(l, x, y);
    najechana = najechana < 0 ? -1 : najechana;
    if (najechana == l->najechana && pole == l->najechane_pole)
        return K1_LW_NIC;
    l->najechana = najechana;
    l->najechane_pole = pole;
    return K1_LW_ZMIANA;
}

enum k1_lista_wynik k1_lista_przewin(struct k1_lista *l, int32_t x, int32_t y, int wiersze, int32_t wys)
{
    int32_t py, ph;
    int widoczne, p;
    if (!l->otwarta || pod(l, x, y, wys) == -1)
        return K1_LW_NIC;
    k1_lista_panel_miejsce(l, wys, &py, &ph, &widoczne);
    p = l->pierwsza + wiersze;
    p = p > l->n - widoczne ? l->n - widoczne : p;
    p = p < 0 ? 0 : p;
    if (p == l->pierwsza)
        return K1_LW_ZMIANA;
    l->pierwsza = p;
    k1_lista_najechanie(l, x, y, wys); /* another row under the pointer now */
    return K1_LW_ZMIANA;
}

enum k1_lista_wynik k1_lista_zamknij(struct k1_lista *l)
{
    if (!l->otwarta)
        return K1_LW_NIC;
    l->otwarta = 0;
    l->najechana = -1;
    return K1_LW_ZMIANA;
}
