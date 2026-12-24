/* K1 — host tools: a picture as PNG and text rasterised with FreeType (0.29.0: from ekran_startowy.c, which shares them
 * with ekran_klucza.c). See obraz_png.h. */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "k1_rysuj.h"
#include "obraz_png.h"

static void be32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

static int fragment(FILE *f, const char *typ, const unsigned char *dane, uint32_t dl)
{
    unsigned char n[8];
    uLong crc = crc32(0L, (const Bytef *)typ, 4);
    if (dl > 0)
        crc = crc32(crc, dane, dl);
    be32(n, dl);
    memcpy(n + 4, typ, 4);
    if (fwrite(n, 1, 8, f) != 8 || (dl > 0 && fwrite(dane, 1, dl, f) != dl))
        return -1;
    be32(n, (uint32_t)crc);
    return fwrite(n, 1, 4, f) == 4 ? 0 : -1;
}

int obraz_png_zapisz(const struct k1_obraz *o, const char *sciezka)
{
    static const unsigned char sygnatura[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    const size_t wiersz = 1 + (size_t)o->szer * 3, surowe_dl = wiersz * o->wys;
    unsigned char ihdr[13], *surowe = malloc(surowe_dl), *spak;
    uLongf spak_dl = compressBound((uLong)surowe_dl);
    size_t x, y;
    FILE *f;
    int wynik = -1;
    spak = malloc(spak_dl);
    if (surowe == NULL || spak == NULL)
        goto koniec;
    for (y = 0; y < o->wys; y++) {
        unsigned char *w = surowe + y * wiersz;
        w[0] = 0; /* filter: none */
        for (x = 0; x < o->szer; x++) {
            uint32_t p = o->px[y * o->krok + x];
            w[1 + x * 3] = (unsigned char)(p >> 16);
            w[2 + x * 3] = (unsigned char)(p >> 8);
            w[3 + x * 3] = (unsigned char)p;
        }
    }
    if (compress2(spak, &spak_dl, surowe, (uLong)surowe_dl, 9) != Z_OK)
        goto koniec;
    be32(ihdr, o->szer);
    be32(ihdr + 4, o->wys);
    ihdr[8] = 8;  /* bits per channel */
    ihdr[9] = 2;  /* RGB */
    ihdr[10] = 0; /* deflate */
    ihdr[11] = 0; /* adaptive filtering */
    ihdr[12] = 0; /* no interlace */
    if ((f = fopen(sciezka, "wb")) == NULL)
        goto koniec;
    if (fwrite(sygnatura, 1, 8, f) == 8 && fragment(f, "IHDR", ihdr, 13) == 0 &&
        fragment(f, "IDAT", spak, (uint32_t)spak_dl) == 0 && fragment(f, "IEND", NULL, 0) == 0)
        wynik = 0;
    if (fclose(f) != 0)
        wynik = -1;
koniec:
    free(surowe);
    free(spak);
    return wynik;
}

/* One glyph's coverage over the picture, in `kolor` (the background is opaque). */
static void glif(struct k1_obraz *o, const FT_Bitmap *b, int x0, int y0, uint32_t kolor)
{
    unsigned i, j;
    for (j = 0; j < b->rows; j++)
        for (i = 0; i < b->width; i++) {
            int x = x0 + (int)i, y = y0 + (int)j;
            unsigned a = b->buffer[j * (unsigned)b->pitch + i], k;
            uint32_t *p, w = 0xff000000u;
            if (a == 0 || x < 0 || y < 0 || x >= (int)o->szer || y >= (int)o->wys)
                continue;
            p = &o->px[(size_t)y * o->krok + (size_t)x];
            for (k = 0; k < 24; k += 8) {
                unsigned tlo = (*p >> k) & 0xff, z = (kolor >> k) & 0xff;
                w |= (uint32_t)((tlo * (255 - a) + z * a + 127) / 255) << k;
            }
            *p = w;
        }
}

/* The advance of `utf8` in 1/64 px (-1: a glyph that does not load). */
static long szerokosc(FT_Face f, const char *utf8)
{
    long szer = 0;
    while (*utf8) {
        uint32_t kod;
        utf8 += k1_utf8(utf8, (uint32_t)strlen(utf8), &kod);
        if (FT_Load_Char(f, kod, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) != 0)
            return -1;
        szer += f->glyph->advance.x;
    }
    return szer;
}

int obraz_png_szer(FT_Face f, unsigned px, const char *utf8)
{
    long s = FT_Set_Pixel_Sizes(f, 0, px) != 0 ? -1 : szerokosc(f, utf8);
    return s < 0 ? -1 : (int)((s + 63) / 64);
}

int obraz_png_napis(struct k1_obraz *o, FT_Face f, unsigned px, int x, int y, int srodek, const char *utf8, uint32_t kolor)
{
    long pen = (long)x * 64, szer;
    if (FT_Set_Pixel_Sizes(f, 0, px) != 0 || (szer = szerokosc(f, utf8)) < 0)
        return -1;
    if (srodek)
        pen -= szer / 2;
    while (*utf8) {
        uint32_t kod;
        utf8 += k1_utf8(utf8, (uint32_t)strlen(utf8), &kod);
        if (FT_Load_Char(f, kod, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
            return -1;
        glif(o, &f->glyph->bitmap, (int)((pen + 32) / 64) + f->glyph->bitmap_left, y - f->glyph->bitmap_top, kolor);
        pen += f->glyph->advance.x;
    }
    return 0;
}
