/* K1 Podgląd — the part of a large photo that is in view, in its own pixels (0.30.0, ADR 0117): what to ask dekoder for and
 * where it lies in the picture. Pure functions, host test (test_podglad.c).
 *
 * The picture dekoder gives for the window has at most BOK × BOK pixels. Zoomed in further, it has nothing more to show, so
 * once the view stands still Podgląd asks for that part of the photo alone, with a margin for a little dragging. "The
 * photo" is as dekoder gives it (turned as the camera says), "the picture" is that one turned by the user (R). */
#ifndef K1_PODGLAD_FRAGMENT_H
#define K1_PODGLAD_FRAGMENT_H

#include <stddef.h>
#include <stdint.h>

struct fr_prost {
    double x, y, w, h;
};
struct fr_czesc { /* a part of the photo, whole pixels */
    int32_t x, y, w, h;
};

/* `z` (zw × zh) turned `obrot` quarters to the right into `c`. */
void fr_obroc(const uint32_t *z, int32_t zw, int32_t zh, int obrot, uint32_t *c);

/* A rectangle of the turned picture (ow × oh) in the photo (pw × ph), and back. */
struct fr_prost fr_na_zdjecie(struct fr_prost v, int32_t ow, int32_t oh, int obrot, int32_t pw, int32_t ph);
struct fr_prost fr_ze_zdjecia(struct fr_prost v, int32_t ow, int32_t oh, int obrot, int32_t pw, int32_t ph);

/* What to ask for: `v` is the view in the photo, at `s` screen pixels per pixel of the photo; the part with its margin into
 * *cz, the largest size worth having (never more than the photo has, nor than dekoder gives) into *mw × *mh. */
void fr_popros(struct fr_prost v, double s, int32_t pw, int32_t ph, struct fr_czesc *cz, int32_t *mw, int32_t *mh);

/* 1 when the part `cz`, w pixels wide, covers the view `v` and is sharp enough at `s`. */
int fr_wystarczy(struct fr_prost v, double s, const struct fr_czesc *cz, int32_t w);

#endif
