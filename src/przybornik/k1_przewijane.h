/* K1 przybornik — a part of a window with more content than room (0.26.0, ADR 0097): the wheel moves its content, the
 * edges with more beyond them fade, a thin bar says where in it one is. For the tiles of Sklep and the cards of
 * Ustawienia → Aplikacje — with few applications nothing scrolls and nothing is drawn beside the content. The caller
 * draws into the image of k1_przewijane_poczatek at y_in_the_content − przes (x stays the window's) and reads the pointer
 * with k1_przewijane_y; its elements for the screen's description (k1_el) come out at their place in the window by
 * themselves. All in interface px (ADR 0089). */
#ifndef K1_PRZEWIJANE_H
#define K1_PRZEWIJANE_H

#include <stdint.h>

#include "k1_grafika.h"
#include "k1_okno.h"

struct k1_przewijane {
    int32_t x, y, w, wys; /* the part of the window */
    int32_t tresc;        /* the height of the content */
    int32_t przes;        /* how far it is moved: 0..k1_przewijane_maks */
    int32_t reszta;       /* parts of a pixel of the wheel */
    uint32_t tlo;         /* the flat background under the content (k1_przewijane_poczatek reads it) */
};

/* The part of the window and the height of its content now (before every drawing and every look at the pointer): the
 * offset stays within the content, also when it got shorter. */
void k1_przewijane_ustaw(struct k1_przewijane *p, int32_t x, int32_t y, int32_t w, int32_t wys, int32_t tresc);
int32_t k1_przewijane_maks(const struct k1_przewijane *p); /* the largest offset; 0: everything fits */
/* The wheel: d in 1/K1_PRZEWIN_ZABEK of a notch (> 0: further down), `krok` px a notch. 1: the content moved. */
int k1_przewijane_ruch(struct k1_przewijane *p, int32_t d, int32_t krok);
/* The window's y as the content's; -1: outside the part (nothing is there). */
int32_t k1_przewijane_y(const struct k1_przewijane *p, int32_t y);

/* Drawing: the content's image (as wide as the window, clipped to the part's height), and after it the fades and the
 * bar at the part's right edge. */
struct k1_obraz k1_przewijane_poczatek(const struct k1_obraz *o, struct k1_przewijane *p);
void k1_przewijane_koniec(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przewijane *p);

#endif
