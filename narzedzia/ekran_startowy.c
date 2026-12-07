/* The boot screen of K1 (0.5.8): the K1 mark and "Kons K1" on black (like the firmware's screen before
 * it; GRUB's text cursor, black too, stays invisible), written as PNGs for GRUB (background_image). The kernel keeps
 * the picture (gfxpayload=keep, simpledrm) until the screen process draws its first frame, so it
 * is what the owner sees from the firmware logo to the desktop — no text.
 *     ekran_startowy KATALOG_CZCIONEK KATALOG
 * 0.20.7 (the owner's wish: a sharper logo on larger screens): one picture per screen mode of the table below, drawn in
 * exactly that size — GRUB sets the mode (grub.cfg tries the table: scripts/wspolne.sh, grub_poczatek) and shows the
 * picture of that mode without stretching it, so the mark is round and sharp on every screen and in every aspect
 * ratio. The mark and the text keep their share of the height (88 and 24 px at 780 lines); the text is rasterised
 * here with FreeType in that size (IBM Plex Serif, like K1_CZ_TYTUL). Written into KATALOG:
 *     WxH.png     — the picture of each mode;
 *     start.png   — 1320×780 for a mode outside the table (GRUB's "auto"), stretched by GRUB as before 0.20.7
 *                   (between 16:10 and 16:9: at most ~5 % out of shape either way);
 *     tryby.txt   — the modes for a computer, largest first (its firmware offers the panel's own mode and smaller);
 *     tryby-vm.txt — the modes for a virtual machine, in its order (its firmware offers many larger ones).
 * Drawn on the build host with the same code as K1 (k1_rysuj_znak). The same input gives the same bytes (zlib and
 * FreeType with fixed settings). */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "k1_grafika.h"
#include "k1_okno.h"
#include "k1_rysuj.h"

#define TLO 0x000000u
#define NAPIS "Kons K1"
#define WYS_WZORU 780.0f /* the height the sizes below are for (the picture before 0.20.7) */
#define ZNAK 88.0f
#define ZNAK_Y (-28.0f)  /* the mark's centre from the middle of the screen */
#define NAPIS_PX 24.0f   /* Plex Serif, like K1_CZ_TYTUL */
#define NAPIS_Y 56.0f    /* the text's baseline from the middle */

/* The screen modes, largest first: the order for a computer. vm = the place in a virtual machine's order (1 first;
 * 0: not tried there) — 1280×800 first as before 0.20.7 (QEMU's own mode; 1366×768 is shown crooked there). */
static const struct tryb {
    unsigned szer, wys, vm;
} TRYBY[] = {
    { 3840, 2400, 0 }, { 3840, 2160, 0 }, { 3200, 2000, 0 }, { 2880, 1920, 0 }, { 2880, 1800, 0 }, { 3440, 1440, 0 },
    { 2560, 1600, 0 }, { 2560, 1440, 0 }, { 2256, 1504, 0 }, { 2560, 1080, 0 }, { 1920, 1200, 0 }, { 1920, 1080, 0 },
    { 1680, 1050, 0 }, { 1600, 900, 0 },  { 1440, 900, 0 },  { 1366, 768, 2 },  { 1280, 800, 1 },  { 1280, 720, 3 },
    { 1024, 768, 4 },
};
#define N_TRYBOW (sizeof TRYBY / sizeof TRYBY[0])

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

/* The picture as an RGB PNG (opaque: premultiplied = plain). */
static int zapisz_png(const struct k1_obraz *o, const char *sciezka)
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

/* "Kons K1" centred at baseline y, `px` pixels high (the same hinting as K1's fonts: narzedzia/czcionki.c). */
static int napis(struct k1_obraz *o, FT_Face f, unsigned px, int y, uint32_t kolor)
{
    const char *s;
    long szer = 0, pen;
    if (FT_Set_Pixel_Sizes(f, 0, px) != 0)
        return -1;
    for (s = NAPIS; *s; s++) {
        if (FT_Load_Char(f, (unsigned char)*s, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT) != 0)
            return -1;
        szer += f->glyph->advance.x;
    }
    pen = (long)o->szer * 64 / 2 - szer / 2;
    for (s = NAPIS; *s; s++) {
        if (FT_Load_Char(f, (unsigned char)*s, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
            return -1;
        glif(o, &f->glyph->bitmap, (int)((pen + 32) / 64) + f->glyph->bitmap_left, y - f->glyph->bitmap_top, kolor);
        pen += f->glyph->advance.x;
    }
    return 0;
}

/* The boot picture w×h: the mark and the text in their share of the height. */
static int obraz(FT_Face f, unsigned w, unsigned h, const char *sciezka)
{
    struct k1_obraz o = { NULL, w, h, w };
    const float s = (float)h / WYS_WZORU;
    int wynik;
    if ((o.px = malloc((size_t)w * h * sizeof *o.px)) == NULL)
        return -1;
    k1_wyczysc(&o, k1_kolor(TLO, 255));
    k1_rysuj_znak(&o, (float)w / 2.0f, (float)h / 2.0f + ZNAK_Y * s, ZNAK * s);
    wynik = napis(&o, f, (unsigned)(NAPIS_PX * s + 0.5f), (int)((float)h / 2.0f + NAPIS_Y * s + 0.5f),
                  k1_motyw(1)->tekst);
    if (wynik == 0)
        wynik = zapisz_png(&o, sciezka);
    free(o.px);
    return wynik;
}

int main(int argc, char **argv)
{
    char sciezka[1024];
    FT_Library ft;
    FT_Face f;
    FILE *komp, *vm;
    size_t i;
    unsigned nr;
    if (argc != 3 || FT_Init_FreeType(&ft) != 0)
        return 1;
    snprintf(sciezka, sizeof sciezka, "%s/IBMPlexSerif-Regular.ttf", argv[1]);
    if (FT_New_Face(ft, sciezka, 0, &f) != 0) {
        fprintf(stderr, "ekran_startowy: nie można wczytać %s\n", sciezka);
        return 1;
    }
    snprintf(sciezka, sizeof sciezka, "%s/start.png", argv[2]);
    if (obraz(f, 1320, 780, sciezka) != 0)
        return 1;
    snprintf(sciezka, sizeof sciezka, "%s/tryby.txt", argv[2]);
    if ((komp = fopen(sciezka, "w")) == NULL)
        return 1;
    for (i = 0; i < N_TRYBOW; i++) {
        snprintf(sciezka, sizeof sciezka, "%s/%ux%u.png", argv[2], TRYBY[i].szer, TRYBY[i].wys);
        if (obraz(f, TRYBY[i].szer, TRYBY[i].wys, sciezka) != 0)
            return 1;
        fprintf(komp, "%s%ux%u", i > 0 ? " " : "", TRYBY[i].szer, TRYBY[i].wys);
    }
    fprintf(komp, "\n");
    snprintf(sciezka, sizeof sciezka, "%s/tryby-vm.txt", argv[2]);
    if (fclose(komp) != 0 || (vm = fopen(sciezka, "w")) == NULL)
        return 1;
    for (nr = 1; nr <= N_TRYBOW; nr++)
        for (i = 0; i < N_TRYBOW; i++)
            if (TRYBY[i].vm == nr)
                fprintf(vm, "%s%ux%u", nr > 1 ? " " : "", TRYBY[i].szer, TRYBY[i].wys);
    fprintf(vm, "\n");
    FT_Done_Face(f);
    FT_Done_FreeType(ft);
    return fclose(vm) == 0 ? 0 : 1;
}
