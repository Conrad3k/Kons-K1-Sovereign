/* Build-time tool (host only, never in the image): rasterises the K1 GUI fonts with FreeType into a
 * C file with 8-bit coverage bitmaps (src/grafika/k1_czcionka.h, ADR 0009).
 *   czcionki KATALOG_Z_CZCIONKAMI > k1_czcionki_dane.c
 * Deterministic: same FreeType and font files → same output. */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/grafika/k1_czcionka.h" /* the tables: K1_STYLE, K1_SKALE */

struct styl {
    const char *plik;
    int px; /* at 100 % */
    int tylko_cyfry;
};

#define STYL(nazwa, plik, px, cyfry) { plik, px, cyfry },
static const struct styl style[] = { K1_STYLE(STYL) };
#undef STYL
#define SKALA(nr, procent) procent,
static const int skale[] = { K1_SKALE(SKALA) };
#undef SKALA

/* ASCII, Polish letters and a few typographic signs used by the interface. */
static const unsigned dodatkowe[] = { 0x104, 0x105, 0x106, 0x107, 0x118, 0x119, 0x141, 0x142, 0x143, 0x144, 0xd3, 0xf3,
                                      0x15a, 0x15b, 0x179, 0x17a, 0x17b, 0x17c, 0xb0, 0xb7, 0xd7, 0x2013, 0x2014, 0x2026,
                                      0x201e, 0x201d, 0x201c /* “ (English, 0.28.0) */, 0x2022, 0x2190, 0x2192, 0x203a /* › (the path in Pliki) */,
                                      0xf7, 0xb1, 0x2212 /* Kalkulator: ÷ ± − */ };

static int por(const void *a, const void *b)
{
    unsigned x = *(const unsigned *)a, y = *(const unsigned *)b;
    return x < y ? -1 : x > y;
}

/* The code points of a style: ASCII and the extras, or the clock's digits. Returns their number, sorted. */
static unsigned kody_stylu(const struct styl *st, unsigned *kody)
{
    unsigned n = 0, i;
    if (st->tylko_cyfry) {
        for (i = '0'; i <= '9'; i++)
            kody[n++] = i;
        kody[n++] = ':';
        kody[n++] = ' ';
        kody[n++] = ','; /* Kalkulator: 1 234,5  -7  1,5e20 — in English 1,234.5 (0.28.0) */
        kody[n++] = '.';
        kody[n++] = '-';
        kody[n++] = 'e';
    } else {
        for (i = 0x20; i < 0x7f; i++)
            kody[n++] = i;
        for (i = 0; i < sizeof dodatkowe / sizeof dodatkowe[0]; i++)
            kody[n++] = dodatkowe[i];
    }
    qsort(kody, n, sizeof kody[0], por);
    return n;
}

/* The advances (1/64 px) of the style's glyphs at its 100 % size, scaled to `procent`. Hinting rounds every advance to
 * a whole pixel, so the advances of a glyph rasterised at the scaled size are up to 7 % wider or narrower than the
 * scaled 100 % ones: "Przeglądarka" took 82 interface px at 150 % and 78 at 100 %, and no longer fitted its 80 px
 * desktop label. With the scaled 100 % advances a text is as wide at every scale as at 100 % (0.21.0, ADR 0089). */
static int kroki(FT_Face f, const struct styl *st, const unsigned *kody, unsigned n, int procent, long *krok)
{
    unsigned i;
    if (FT_Set_Pixel_Sizes(f, 0, (FT_UInt)st->px) != 0)
        return -1;
    for (i = 0; i < n; i++) {
        if (FT_Load_Char(f, kody[i], FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
            return -1;
        krok[i] = ((long)f->glyph->advance.x * procent + 50) / 100;
    }
    /* The glyphs themselves at the exact scaled size: 13 px at 150 % is 19.5 px (26.6 points at 72 dpi = pixels). */
    return FT_Set_Char_Size(f, 0, (FT_F26Dot6)((st->px * 64 * procent + 50) / 100), 72, 72) != 0 ? -1 : 0;
}

/* One style at one scale: its bitmaps px<k>_<s>[], glyphs gl<k>_<s>[] and the initialiser CZ<k>_<s>. Returns the bytes
 * of its bitmaps, or -1. */
static long styl(FT_Library ft, const char *katalog, size_t k, size_t s)
{
    char sciezka[512];
    FT_Face f;
    unsigned kody[256], n, i;
    long krok[256];
    unsigned long offset = 0;
    snprintf(sciezka, sizeof sciezka, "%s/%s", katalog, style[s].plik);
    n = kody_stylu(&style[s], kody);
    if (FT_New_Face(ft, sciezka, 0, &f) != 0 || kroki(f, &style[s], kody, n, skale[k], krok) != 0) {
        fprintf(stderr, "czcionki: nie można wczytać %s\n", sciezka);
        return -1;
    }
    printf("static const uint8_t px%zu_%zu[] = {", k, s);
    for (i = 0; i < n; i++) {
        unsigned x, y;
        if (FT_Load_Char(f, kody[i], FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
            return -1;
        for (y = 0; y < f->glyph->bitmap.rows; y++)
            for (x = 0; x < f->glyph->bitmap.width; x++, offset++)
                printf("%s%u,", offset % 32 == 0 ? "\n" : "", f->glyph->bitmap.buffer[y * (unsigned)f->glyph->bitmap.pitch + x]);
    }
    printf("\n0 };\n");
    printf("static const struct k1_glif gl%zu_%zu[] = {\n", k, s);
    offset = 0;
    for (i = 0; i < n; i++) {
        FT_Load_Char(f, kody[i], FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT);
        printf("  { 0x%x, %d, %d, %u, %u, %ld, %lu },\n", kody[i], f->glyph->bitmap_left, f->glyph->bitmap_top,
               f->glyph->bitmap.width, f->glyph->bitmap.rows, krok[i], offset);
        offset += (unsigned long)f->glyph->bitmap.width * f->glyph->bitmap.rows;
    }
    printf("};\n\n");
    printf("#define CZ%zu_%zu { gl%zu_%zu, %u, %ld, %ld, %ld, px%zu_%zu }\n", k, s, k, s, n,
           (long)(f->size->metrics.ascender >> 6), (long)(f->size->metrics.descender >> 6),
           (long)(f->size->metrics.height >> 6), k, s);
    FT_Done_Face(f);
    return (long)offset;
}

int main(int argc, char **argv)
{
    FT_Library ft;
    size_t k, s;
    unsigned long razem = 0;
    if (argc != 2 || FT_Init_FreeType(&ft) != 0)
        return 1;
    printf("/* Generated by narzedzia/czcionki.c from IBM Plex (OFL-1.1) — do not edit. */\n");
    printf("#include \"k1_czcionka.h\"\n\n");
    for (k = 0; k < sizeof skale / sizeof skale[0]; k++) {
        for (s = 0; s < sizeof style / sizeof style[0]; s++) {
            long b = styl(ft, argv[1], k, s);
            if (b < 0)
                return 1;
            razem += (unsigned long)b;
        }
    }
    printf("const struct k1_czcionka k1_czcionki[K1_SKALE_LICZBA][K1_CZ_LICZBA] = {\n");
    for (k = 0; k < sizeof skale / sizeof skale[0]; k++) {
        printf("    {");
        for (s = 0; s < sizeof style / sizeof style[0]; s++)
            printf(" CZ%zu_%zu,", k, s);
        printf(" },\n");
    }
    printf("};\n");
    fprintf(stderr, "czcionki: %zu stylów × %zu skale, %lu bajtów bitmap\n", sizeof style / sizeof style[0],
            sizeof skale / sizeof skale[0], razem);
    FT_Done_FreeType(ft);
    return 0;
}
