/* K1 — host tools that draw pictures for GRUB (ekran_startowy.c, ekran_klucza.c): PNG and text. Built only on the host. */
#ifndef K1_OBRAZ_PNG_H
#define K1_OBRAZ_PNG_H

#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdint.h>

#include "k1_grafika.h"

/* The picture as an RGB PNG (opaque: premultiplied = plain); fixed zlib settings: the same picture, the same bytes. */
int obraz_png_zapisz(const struct k1_obraz *o, const char *sciezka);
/* `utf8` `px` pixels high at baseline y (the same hinting as K1's fonts: narzedzia/czcionki.c), from x or, with `srodek`,
 * centred at x; the picture under it is opaque. 0, or -1. */
int obraz_png_napis(struct k1_obraz *o, FT_Face f, unsigned px, int x, int y, int srodek, const char *utf8, uint32_t kolor);
/* Its width in px, -1 on an error. */
int obraz_png_szer(FT_Face f, unsigned px, const char *utf8);

#endif
