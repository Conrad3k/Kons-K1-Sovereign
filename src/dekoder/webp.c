/* K1 dekoder — the picture of an extended WebP file (0.30.2). Wuffs does not read all of them: an animation is "damaged" for
 * it, and so is a lossless picture with a color profile, EXIF or XMP — while every sticker is an animation, and many
 * programs save such pictures. The chunks of the picture itself (ALPH, VP8, VP8L — the container spec of WebP), of an
 * animation those of its first frame (as for a GIF), are written out as a plain file, which Wuffs then reads and checks
 * like any other. Here only sizes are looked at, each against the bytes there are. */
#include <stdlib.h>
#include <string.h>

#include "webp.h"

#define KAWALEK 8u  /* a chunk's name and size */
#define VP8X 10u    /* bytes of a VP8X chunk */
#define ANMF 16u    /* bytes of an ANMF chunk before the frame's own chunks */
#define ALFA 16u    /* the flag of VP8X: transparency */

static uint32_t le24(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
}

static uint32_t le32(const uint8_t *p)
{
    return le24(p) | (uint32_t)p[3] << 24;
}

static void zapisz32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

/* The chunk at *i of d (n bytes): its bytes (*dl of them) and *i past it; NULL: no whole chunk there. */
static const uint8_t *kawalek(const uint8_t *d, size_t n, size_t *i, size_t *dl)
{
    const uint8_t *p;
    if (*i > n || n - *i < KAWALEK || le32(d + *i + 4) > n - *i - KAWALEK)
        return NULL;
    p = d + *i;
    *dl = le32(p + 4);
    *i += KAWALEK + *dl + (*dl & 1); /* the padding of the last one may be missing: *i > n then ends the walk */
    return p;
}

/* The picture's chunks `r` (n bytes) as a still file: RIFF, WEBP, for one with an ALPH chunk VP8X with its size (the
 * others are a simple file: Wuffs takes VP8L only there), the chunks. */
static int nieruchomy(const uint8_t *r, size_t n, struct webp_klatka *k)
{
    uint8_t *w;
    int alfa = n >= 4 && memcmp(r, "ALPH", 4) == 0;
    size_t naglowek = alfa ? 12 + KAWALEK + VP8X : 12;
    if (n > UINT32_MAX - naglowek || (w = calloc(1, naglowek + n)) == NULL)
        return 0;
    memcpy(w, "RIFF", 4);
    zapisz32(w + 4, (uint32_t)(naglowek + n - KAWALEK));
    memcpy(w + 8, "WEBP", 4);
    if (alfa) {
        memcpy(w + 12, "VP8X", 4);
        zapisz32(w + 16, VP8X);
        w[20] = ALFA;
        zapisz32(w + 24, k->w - 1); /* three bytes each: what the fourth touches is written after it */
        zapisz32(w + 27, k->h - 1);
    }
    memcpy(w + naglowek, r, n);
    k->plik = w;
    k->dl = naglowek + n;
    return 1;
}

static int to(const uint8_t *p, const char *nazwa)
{
    return memcmp(p, nazwa, 4) == 0;
}

/* The place of an animation's frame, from its ANMF chunk: 1, or 0 when it sticks out of the picture (damaged). */
static int miejsce(const uint8_t *p, struct webp_klatka *k)
{
    k->x = le24(p) * 2;
    k->y = le24(p + 3) * 2;
    k->w = le24(p + 6) + 1;
    k->h = le24(p + 9) + 1;
    return k->w <= k->cw && k->x <= k->cw - k->w && k->h <= k->ch && k->y <= k->ch - k->h;
}

int webp_pierwsza_klatka(const uint8_t *d, size_t n, struct webp_klatka *k)
{
    size_t i = 12, dl;
    const uint8_t *p;
    memset(k, 0, sizeof *k);
    if (n < i || !to(d, "RIFF") || !to(d + 8, "WEBP") || (p = kawalek(d, n, &i, &dl)) == NULL || !to(p, "VP8X") || dl < VP8X)
        return 0;
    k->w = k->cw = le24(p + KAWALEK + 4) + 1;
    k->h = k->ch = le24(p + KAWALEK + 7) + 1;
    while ((p = kawalek(d, n, &i, &dl)) != NULL) {
        if (to(p, "ALPH") || to(p, "VP8 ") || to(p, "VP8L"))
            return nieruchomy(p, n - (size_t)(p - d), k);
        if (to(p, "ANMF"))
            return dl >= ANMF && miejsce(p + KAWALEK, k) && nieruchomy(p + KAWALEK + ANMF, dl - ANMF, k);
    }
    return 0;
}
