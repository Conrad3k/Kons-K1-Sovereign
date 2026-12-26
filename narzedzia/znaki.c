/* Build-time tool (host only, never in the image): the spare characters of K1 (src/grafika/k1_znaki.h, ADR 0123) — what the
 * fonts compiled into the programs lack: the other alphabets of IBM Plex at every size K1 draws, and patterns of Chinese,
 * Japanese and Korean (Noto Sans CJK, its Japanese forms) and of emoji (Noto Color Emoji), scaled when drawn.
 *   znaki KATALOG_IBM_PLEX NotoSansCJK-Regular.ttc NotoColorEmoji.ttf > znaki
 * Deterministic: the same FreeType and font files → the same file. */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/grafika/k1_znaki.h"
#include "czcionki_kody.h"

#define ZNAKOW 65536
struct tablica {
    struct k1_znak z[ZNAKOW];
    uint32_t n;
};
static struct tablica dokladne[K1_SKALE_LICZBA][K1_ZNAKI_STYLE], wspolne;
static uint8_t *dane; /* the pictures; `dane` of a character counts from here until zapisz() */
static size_t dl, miejsce;

static const struct {
    const char *plik;
    int px;
} style[] = {
#define STYL(nazwa, plik, px, cyfry) { plik, px },
    K1_STYLE(STYL)
#undef STYL
};
static const int skale[] = {
#define SKALA(nr, procent) procent,
    K1_SKALE(SKALA)
#undef SKALA
};

struct zakres {
    uint32_t od, do_;
};
/* What IBM Plex draws: the other Latin letters, Cyrillic, marks over letters, punctuation, currencies, arrows, frames */
static const struct zakres PLEX[] = { { 0xa0, 0x52f }, { 0x1e00, 0x1fff }, { 0x2010, 0x2027 }, { 0x2030, 0x205e },
                                      { 0x2070, 0x2bff }, { 0xfb00, 0xfb04 } };
/* What Noto Sans CJK draws besides: Greek (this IBM Plex has none), radicals, punctuation, kana, bopomofo, jamo, signs in circles, ideographs, hangul, wide forms */
static const struct zakres CJK[] = { { 0x370, 0x3ff }, { 0x1100, 0x11ff }, { 0x2010, 0x2027 }, { 0x2030, 0x205e }, { 0x2070, 0x2bff },
                                     { 0x2e80, 0x2fdf }, { 0x3000, 0x33ff }, { 0x4e00, 0x9fff }, { 0xac00, 0xd7a3 },
                                     { 0xf900, 0xfaff }, { 0xfe30, 0xfe4f }, { 0xff01, 0xffee } };
/* Emoji: from here on, except the signs a text more often means as letters (when one of the fonts above has them) */
#define EMOJI_OD 0x2300u
static const struct zakres NIE_EMOJI[] = { { 0x24c2, 0x24c2 }, { 0x25aa, 0x25c0 }, { 0x25fb, 0x25fc }, { 0x2640, 0x2642 },
                                           { 0x2660, 0x2667 }, { 0x2714, 0x2716 }, { 0x2733, 0x2734 }, { 0x2747, 0x2747 },
                                           { 0x3030, 0x303d }, { 0x3297, 0x3299 } };
/* Joined to the character before them, or to nothing: no place of their own (which look an emoji takes, the skin's colour) */
static const struct zakres NIEWIDOCZNE[] = { { 0x200b, 0x200d }, { 0x2060, 0x2060 }, { 0xfe00, 0xfe0f }, { 0xfeff, 0xfeff },
                                             { 0x1f3fb, 0x1f3ff }, { 0xe0020, 0xe007f } };
#define W_ZAKRESACH(kod, t) w_zakresach(kod, t, sizeof(t) / sizeof(t)[0])

static int w_zakresach(uint32_t kod, const struct zakres *z, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (kod >= z[i].od && kod <= z[i].do_)
            return 1;
    return 0;
}

static void koniec(const char *co, uint32_t kod)
{
    fprintf(stderr, "znaki: %s (U+%04X)\n", co, (unsigned)kod);
    exit(1);
}

static uint8_t *dodaj_dane(size_t n)
{
    if (dl + n > miejsce) {
        miejsce = (dl + n) * 2;
        dane = realloc(dane, miejsce);
        if (dane == NULL)
            koniec("brak pamięci", 0);
    }
    memset(dane + dl, 0, n);
    dl += n;
    return dane + dl - n;
}

static struct k1_znak *dodaj(struct tablica *t, uint32_t kod, long lewo, long gora, unsigned szer, unsigned wys, long krok, int rodzaj)
{
    struct k1_znak *z = &t->z[t->n];
    if (t->n++ == ZNAKOW || lewo < -128 || lewo > 127 || gora < -128 || gora > 127 || szer > 255 || wys > 255 || krok < 0 || krok > 65535)
        koniec("znak nie mieści się w tabeli", kod);
    *z = (struct k1_znak){ kod, (int8_t)lewo, (int8_t)gora, (uint8_t)szer, (uint8_t)wys, (uint16_t)krok, (uint8_t)rodzaj, 0,
                           (uint32_t)dl };
    return z;
}

static FT_Face czcionka(FT_Library ft, const char *plik)
{
    FT_Face f;
    if (FT_New_Face(ft, plik, 0, &f) != 0) {
        fprintf(stderr, "znaki: nie można wczytać %s\n", plik);
        exit(1);
    }
    return f;
}

static int w_programach(uint32_t kod) /* in the fonts compiled in (narzedzia/czcionki.c) */
{
    if (kod >= 0x20 && kod < 0x7f)
        return 1;
    for (size_t i = 0; i < sizeof dodatkowe / sizeof dodatkowe[0]; i++)
        if (dodatkowe[i] == kod)
            return 1;
    return 0;
}

static FT_Face f_plex[K1_ZNAKI_STYLE], f_cjk, f_emoji;

static int ma(FT_Face f, uint32_t kod)
{
    return FT_Get_Char_Index(f, kod) != 0;
}

/* In IBM Plex of every style (the serif one has a few letters more or fewer): then no pattern is needed. */
static int ma_plex(uint32_t kod)
{
    for (int c = 0; c < K1_ZNAKI_STYLE; c++)
        if (!ma(f_plex[c], kod))
            return 0;
    return W_ZAKRESACH(kod, PLEX);
}

static int jest_emoji(uint32_t kod)
{
    return kod >= EMOJI_OD && ma(f_emoji, kod) && (!W_ZAKRESACH(kod, NIE_EMOJI) || (!ma_plex(kod) && !ma(f_cjk, kod)));
}

/* The other letters of a style at a scale, as czcionki.c makes the first ones: the advance of 100 % scaled. */
static void plex(int skala, int styl)
{
    FT_Face f = f_plex[styl];
    struct tablica *t = &dokladne[skala][styl];
    FT_UInt g;
    for (FT_ULong kod = FT_Get_First_Char(f, &g); g != 0; kod = FT_Get_Next_Char(f, kod, &g)) {
        const FT_Bitmap *b = &f->glyph->bitmap;
        long krok;
        uint8_t *d;
        uint32_t k = (uint32_t)kod;
        if (!W_ZAKRESACH(k, PLEX) || w_programach(k) || W_ZAKRESACH(k, NIEWIDOCZNE) || jest_emoji(k))
            continue;
        if (FT_Set_Pixel_Sizes(f, 0, (FT_UInt)style[styl].px) != 0 || FT_Load_Char(f, kod, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
            koniec("brak znaku", k);
        krok = (f->glyph->advance.x * skale[skala] + 50) / 100;
        if (FT_Set_Char_Size(f, 0, (FT_F26Dot6)((style[styl].px * 64 * skale[skala] + 50) / 100), 72, 72) != 0 ||
            FT_Load_Char(f, kod, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) != 0)
            koniec("brak znaku", k);
        dodaj(t, k, f->glyph->bitmap_left, f->glyph->bitmap_top, b->width, b->rows, krok, K1_ZN_DOKLADNY);
        d = dodaj_dane((size_t)b->width * b->rows);
        for (unsigned y = 0; y < b->rows; y++)
            memcpy(d + (size_t)y * b->width, b->buffer + (long)y * b->pitch, b->width);
    }
}

static void cjk(void)
{
    FT_Face f = f_cjk;
    FT_UInt g;
    if (FT_Set_Pixel_Sizes(f, 0, K1_ZNAKI_EM) != 0)
        koniec("rozmiar wzoru", 0);
    for (FT_ULong kod = FT_Get_First_Char(f, &g); g != 0; kod = FT_Get_Next_Char(f, kod, &g)) {
        const FT_Bitmap *b = &f->glyph->bitmap;
        uint32_t k = (uint32_t)kod;
        uint8_t *d;
        if (!W_ZAKRESACH(k, CJK) || w_programach(k) || W_ZAKRESACH(k, NIEWIDOCZNE) || jest_emoji(k) || ma_plex(k))
            continue;
        if (FT_Load_Char(f, kod, FT_LOAD_RENDER | FT_LOAD_NO_HINTING) != 0)
            koniec("brak znaku", k);
        dodaj(&wspolne, k, f->glyph->bitmap_left, f->glyph->bitmap_top, b->width, b->rows, f->glyph->advance.x, K1_ZN_WZOR);
        d = dodaj_dane((size_t)((b->width + 1) / 2) * b->rows);
        for (unsigned y = 0; y < b->rows; y++)
            for (unsigned x = 0; x < b->width; x++) {
                unsigned a = (b->buffer[(long)y * b->pitch + (long)x] * 15u + 127) / 255;
                d[(size_t)y * ((b->width + 1) / 2) + x / 2] |= (uint8_t)(x % 2 == 0 ? a << 4 : a);
            }
    }
}

/* The font's pictures are 136 × 128 for a line of 109 px: a quarter of that is what fits a pattern of K1_ZNAKI_EM. */
#define EMOJI_DZIEL 4
static void emoji(void)
{
    FT_Face f = f_emoji;
    FT_UInt g;
    if (FT_Select_Size(f, 0) != 0)
        koniec("rozmiar emoji", 0);
    for (FT_ULong kod = FT_Get_First_Char(f, &g); g != 0; kod = FT_Get_Next_Char(f, kod, &g)) {
        const FT_Bitmap *b = &f->glyph->bitmap;
        uint32_t k = (uint32_t)kod;
        uint8_t *d;
        unsigned w, h;
        if (!jest_emoji(k) || W_ZAKRESACH(k, NIEWIDOCZNE))
            continue;
        if (FT_Load_Char(f, kod, FT_LOAD_RENDER | FT_LOAD_COLOR) != 0 || b->pixel_mode != FT_PIXEL_MODE_BGRA)
            koniec("brak emoji", k);
        w = b->width / EMOJI_DZIEL, h = b->rows / EMOJI_DZIEL;
        dodaj(&wspolne, k, f->glyph->bitmap_left / EMOJI_DZIEL, (f->glyph->bitmap_top + EMOJI_DZIEL / 2) / EMOJI_DZIEL, w, h,
              f->glyph->advance.x / EMOJI_DZIEL, K1_ZN_KOLOR);
        d = dodaj_dane((size_t)w * h * 4);
        for (unsigned y = 0; y < h; y++)
            for (unsigned x = 0; x < w; x++)
                for (unsigned c = 0; c < 4; c++) {
                    unsigned s = EMOJI_DZIEL * EMOJI_DZIEL / 2;
                    for (unsigned i = 0; i < EMOJI_DZIEL * EMOJI_DZIEL; i++)
                        s += b->buffer[(long)(y * EMOJI_DZIEL + i / EMOJI_DZIEL) * b->pitch +
                                       (long)((x * EMOJI_DZIEL + i % EMOJI_DZIEL) * 4 + c)];
                    d[((size_t)y * w + x) * 4 + c] = (uint8_t)(s / (EMOJI_DZIEL * EMOJI_DZIEL));
                }
    }
}

static int po_kodzie(const void *a, const void *b)
{
    uint32_t x = ((const struct k1_znak *)a)->kod, y = ((const struct k1_znak *)b)->kod;
    return x < y ? -1 : x > y;
}

/* A font package that lost its characters ends the build, not a note full of '?': one of each kind. */
static void wymagane(void)
{
    static const uint32_t KODY[] = { 0x3042, 0x30ab, 0x65e5, 0x672c, 0x4f60, 0x9ad4, 0xd55c, 0xff01, 0x3002, 0x2764, 0x1f600, 0x1f44d,
                                     0x1f1f5, 0xfe0f, 0x3a9, 0x3b2, 0x2714 };
    static const uint32_t LITERY[] = { 0xe4, 0xe9, 0xdf, 0x10d, 0x416, 0x44f, 0x20ac };
    for (size_t i = 0; i < sizeof KODY / sizeof KODY[0]; i++)
        if (bsearch(&(struct k1_znak){ .kod = KODY[i] }, wspolne.z, wspolne.n, sizeof wspolne.z[0], po_kodzie) == NULL)
            koniec("czcionki nie mają znaku", KODY[i]);
    for (int s = 0; s < K1_SKALE_LICZBA; s++)
        for (int c = 0; c < K1_ZNAKI_STYLE; c++)
            for (size_t i = 0; i < sizeof LITERY / sizeof LITERY[0]; i++)
                if (bsearch(&(struct k1_znak){ .kod = LITERY[i] }, dokladne[s][c].z, dokladne[s][c].n, sizeof(struct k1_znak), po_kodzie) == NULL)
                    koniec("IBM Plex nie ma znaku", LITERY[i]);
}

static void zapisz_tablice(struct tablica *t, uint32_t obrazy)
{
    qsort(t->z, t->n, sizeof t->z[0], po_kodzie);
    for (uint32_t i = 0; i < t->n; i++) {
        if (i > 0 && t->z[i].kod == t->z[i - 1].kod)
            koniec("znak dwa razy", t->z[i].kod);
        t->z[i].dane += obrazy;
    }
    fwrite(t->z, sizeof t->z[0], t->n, stdout);
}

int main(int argc, char **argv)
{
    static struct k1_znaki_nagl g = { .znak = K1_ZNAKI_ZNAK };
    char sciezka[512];
    uint32_t od = sizeof g;
    FT_Library ft;
    if (argc != 4 || FT_Init_FreeType(&ft) != 0) {
        fprintf(stderr, "użycie: znaki KATALOG_IBM_PLEX NotoSansCJK-Regular.ttc NotoColorEmoji.ttf > znaki\n");
        return 2;
    }
    f_cjk = czcionka(ft, argv[2]);
    f_emoji = czcionka(ft, argv[3]);
    for (int c = 0; c < K1_ZNAKI_STYLE; c++) {
        snprintf(sciezka, sizeof sciezka, "%s/%s", argv[1], style[c].plik);
        f_plex[c] = czcionka(ft, sciezka);
    }
    for (int c = 0; c < K1_ZNAKI_STYLE; c++)
        for (int s = 0; s < K1_SKALE_LICZBA; s++)
            plex(s, c);
    cjk();
    emoji();
    for (size_t i = 0; i < sizeof NIEWIDOCZNE / sizeof NIEWIDOCZNE[0]; i++)
        for (uint32_t k = NIEWIDOCZNE[i].od; k <= NIEWIDOCZNE[i].do_; k++)
            dodaj(&wspolne, k, 0, 0, 0, 0, 0, K1_ZN_WZOR);
    for (int s = 0; s < K1_SKALE_LICZBA; s++)
        for (int c = 0; c < K1_ZNAKI_STYLE; c++) {
            g.dokladne[s][c] = (struct k1_znaki_tablica){ od, dokladne[s][c].n };
            od += dokladne[s][c].n * (uint32_t)sizeof(struct k1_znak);
        }
    g.wspolne = (struct k1_znaki_tablica){ od, wspolne.n };
    od += wspolne.n * (uint32_t)sizeof(struct k1_znak);
    g.rozmiar = od + (uint32_t)dl;
    fwrite(&g, sizeof g, 1, stdout);
    for (int s = 0; s < K1_SKALE_LICZBA; s++)
        for (int c = 0; c < K1_ZNAKI_STYLE; c++)
            zapisz_tablice(&dokladne[s][c], od);
    zapisz_tablice(&wspolne, od);
    wymagane();
    fwrite(dane, 1, dl, stdout);
    fprintf(stderr, "znaki: %u innych liter w każdym rozmiarze, %u wzorów, %u KiB\n", dokladne[K1_SKALA_100][K1_CZ_TEKST].n, wspolne.n,
            g.rozmiar >> 10);
    return fflush(stdout) == 0 && !ferror(stdout) ? 0 : 1;
}
