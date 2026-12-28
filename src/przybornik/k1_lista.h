/* K1 przybornik — a dropdown list (0.21.0 step 8, D3; the owner's wish of 2026-12-11: a choice from a list instead of a
 * row of buttons). Closed, it is a field: the chosen row's text and a chevron. A click opens its rows in a panel under
 * the field (above it when there is no room below) in the look of the menu under the right button (k1_menu): a
 * rounded panel with a shadow, rows of 36 px, the chosen row with a tick. A muted row (e.g. a scale the screen has no
 * room for) shows its note at the right edge and cannot be chosen. More rows than fit: the panel scrolls with the
 * wheel and fades at the edge with more beyond it (k1_zanik). The caller draws the field where it lays out its content
 * and the panel last (over everything), and passes the pointer, the wheel and Esc to it first while it is open.
 * Interface px throughout (ADR 0089). Pure functions without system calls (host tests: testy/host/test_lista.c). */
#ifndef K1_LISTA_H
#define K1_LISTA_H

#include <stdint.h>

#include "k1_grafika.h"
#include "k1_okno.h"

#define K1_LISTA_MAKS 48     /* rows at most (time zones: 34, screen modes: K1_TRYBY_MAKS) */
#define K1_LISTA_POLE_H 36   /* the field's height */
#define K1_LISTA_WIERSZ 36   /* a row of the panel */
#define K1_LISTA_MARG 6      /* the panel's padding around its rows */
#define K1_LISTA_ODST 4      /* between the field and the panel */
#define K1_LISTA_KRAWEDZ 8   /* the panel keeps this far from the window's edges */

struct k1_lista_poz {
    char tekst[40];   /* "1920 × 1080", "Automatycznie (125 %)" */
    char dopisek[64]; /* small, after the text: "zalecana", "nowości wcześniej, mogą mieć błędy" */
    int wartosc;      /* what the caller gets when it is chosen */
    uint8_t wyszarzona;
};

struct k1_lista {
    const char *nazwa;     /* the field in the screen's description (k1_el): "Skala" — never the user's text */
    int32_t x, y, szer;    /* the field */
    struct k1_lista_poz p[K1_LISTA_MAKS];
    int n, wybrana;        /* the chosen row, -1: none */
    int otwarta, najechana, pierwsza; /* open; the row under the pointer (-1); the first row shown when it scrolls */
    int najechane_pole;    /* the pointer over the closed field */
};

/* An empty list with its field at (x, y), szer wide; closed. A list keeps its state between frames (open, scrolled,
 * the row under the pointer); its rows may come again before every frame: k1_lista_wiersze, k1_lista_dodaj for each,
 * then k1_lista_wybierz. */
void k1_lista_zacznij(struct k1_lista *l, const char *nazwa, int32_t x, int32_t y, int32_t szer);
/* Rows again: none yet and none chosen; the list stays as it is (open or closed). */
void k1_lista_wiersze(struct k1_lista *l);
/* A row (never NULL: a full list returns a row nobody sees). */
struct k1_lista_poz *k1_lista_dodaj(struct k1_lista *l, const char *tekst, int wartosc);
/* The row with `wartosc` becomes the chosen one (-1 when there is none); after the rows were given again. */
void k1_lista_wybierz(struct k1_lista *l, int wartosc);

/* The panel's place in a window `wys` high: below the field, or above it when fewer than 3 rows fit below; how many
 * rows it shows (`*widoczne`) and its height. */
void k1_lista_panel_miejsce(const struct k1_lista *l, int32_t wys, int32_t *y, int32_t *h, int *widoczne);

/* The field (closed or open), with its element in the screen's description: K1_EL_POLE named `nazwa`. */
void k1_lista_pole(struct k1_obraz *o, const struct k1_motyw *mt, const struct k1_lista *l);
/* The open panel (nothing when closed), its rows as K1_EL_WIERSZ elements; `wys`: the window's height. */
void k1_lista_panel(struct k1_obraz *o, const struct k1_motyw *mt, const struct k1_lista *l, int32_t wys);

enum k1_lista_wynik {
    K1_LW_NIC = 0,   /* not the list's: the caller handles it */
    K1_LW_ZMIANA,    /* the list took it (opened, closed, scrolled, hover): redraw */
    K1_LW_WYBRANA,   /* a row was chosen (*wartosc); the list closed: redraw */
};
/* A click at (x, y): on the field it opens / closes; on a row it chooses; anywhere else, while open, it only closes
 * (the click goes nowhere else — as a menu). `wys`: the window's height. */
enum k1_lista_wynik k1_lista_klik(struct k1_lista *l, int32_t x, int32_t y, int32_t wys, int *wartosc);
/* The pointer at (x, y) (x < 0: gone): the row or the field under it. */
enum k1_lista_wynik k1_lista_najechanie(struct k1_lista *l, int32_t x, int32_t y, int32_t wys);
/* The wheel over the open panel: rows (`wiersze` > 0: down). */
enum k1_lista_wynik k1_lista_przewin(struct k1_lista *l, int32_t x, int32_t y, int wiersze, int32_t wys);
/* Esc closes it. */
enum k1_lista_wynik k1_lista_zamknij(struct k1_lista *l);

#endif
