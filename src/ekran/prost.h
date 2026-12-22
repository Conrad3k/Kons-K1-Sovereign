/* K1 ekran — a rectangle of the screen (ekran.h; also the pure parts tested on the host: pas_warstwy.c). */
#ifndef K1_PROST_H
#define K1_PROST_H

#include <stdint.h>

struct prost {
    int32_t x, y, w, h;
};

/* The whole of a lies inside b. */
static inline int prost_w(const struct prost *a, const struct prost *b)
{
    return a->x >= b->x && a->y >= b->y && a->x + a->w <= b->x + b->w && a->y + a->h <= b->y + b->h;
}

#endif
