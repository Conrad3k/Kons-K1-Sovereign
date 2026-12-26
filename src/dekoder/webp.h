/* K1 dekoder — the picture of an extended WebP file, the first frame of an animated one (webp.c). Pure functions on memory, also built on the host
 * (test_dekoder.c, fuzz_dekoder.c). */
#ifndef K1_DEKODER_WEBP_H
#define K1_DEKODER_WEBP_H

#include <stddef.h>
#include <stdint.h>

struct webp_klatka {
    uint32_t cw, ch;     /* the whole picture */
    uint32_t x, y, w, h; /* where the frame is in it (inside, checked) */
    uint8_t *plik;       /* the frame as a plain WebP file; free() it */
    size_t dl;
};

/* 1 and *k when `d` (n bytes) is an extended WebP file (VP8X) with a picture in it — a still one is a frame as large as the
 * picture; 0: a plain one, or damaged (k->plik NULL). */
int webp_pierwsza_klatka(const uint8_t *d, size_t n, struct webp_klatka *k);

#endif
