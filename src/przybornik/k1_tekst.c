/* K1 przybornik — text: UTF-8, the fonts compiled into the programs (k1_czcionka.h) and the spare characters for the rest
 * (k1_znaki.h, ADR 0123), its width and the cut with "…". */
#include "k1_rysuj.h"

#include <string.h>

#include "k1_jezyk.h"
#include "k1_rysuj_wew.h"
#include "k1_znaki_rys.h"

const struct k1_glif *k1_glif(const struct k1_czcionka *c, uint32_t kod)
{
    uint32_t lo = 0, hi = c->n;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2;
        if (c->glify[m].kod == kod)
            return &c->glify[m];
        if (c->glify[m].kod < kod)
            lo = m + 1;
        else
            hi = m;
    }
    return NULL;
}

int k1_utf8(const char *s, uint32_t n, uint32_t *kod)
{
    const unsigned char *u = (const unsigned char *)s;
    uint32_t c, len, i, min;
    *kod = 0xfffd;
    if (n == 0)
        return 1;
    if (u[0] < 0x80) {
        *kod = u[0];
        return 1;
    }
    if ((u[0] & 0xe0) == 0xc0) {
        len = 2;
        c = u[0] & 0x1f;
        min = 0x80;
    } else if ((u[0] & 0xf0) == 0xe0) {
        len = 3;
        c = u[0] & 0x0f;
        min = 0x800;
    } else if ((u[0] & 0xf8) == 0xf0) {
        len = 4;
        c = u[0] & 0x07;
        min = 0x10000;
    } else {
        return 1;
    }
    if (len > n)
        return 1;
    for (i = 1; i < len; i++) {
        if ((u[i] & 0xc0) != 0x80)
            return 1;
        c = (c << 6) | (u[i] & 0x3f);
    }
    if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
        return 1;
    *kod = c;
    return (int)len;
}

size_t k1_utf8_poczatek(const char *s, size_t p)
{
    while (p > 0 && ((unsigned char)s[p] & 0xc0) == 0x80)
        p--;
    return p;
}

size_t k1_utf8_znaki(const char *s, size_t n)
{
    size_t z = 0, i;
    for (i = 0; i < n; i++)
        z += ((unsigned char)s[i] & 0xc0) != 0x80;
    return z;
}

int k1_utf8_zapisz(uint32_t kod, char *dst, uint32_t miejsce)
{
    unsigned char *d = (unsigned char *)dst;
    if (kod < 0x80 && miejsce >= 1) {
        d[0] = (unsigned char)kod;
        return 1;
    }
    if (kod < 0x800 && miejsce >= 2) {
        d[0] = (unsigned char)(0xc0 | (kod >> 6));
        d[1] = (unsigned char)(0x80 | (kod & 0x3f));
        return 2;
    }
    if (kod >= 0x800 && kod < 0x10000 && (kod < 0xd800 || kod > 0xdfff) && miejsce >= 3) {
        d[0] = (unsigned char)(0xe0 | (kod >> 12));
        d[1] = (unsigned char)(0x80 | ((kod >> 6) & 0x3f));
        d[2] = (unsigned char)(0x80 | (kod & 0x3f));
        return 3;
    }
    return 0;
}

/* The sizes of the styles at 100 %, px. */
static const int32_t PX_STYLU[] = {
#define STYL(nazwa, plik, px, cyfry) px,
    K1_STYLE(STYL)
#undef STYL
};

/* The font of style `cz` at the process's scale. */
static const struct k1_czcionka *czcionka(enum k1_cz cz)
{
    return &k1_czcionki[k1_skala_nr()][cz];
}

/* A character as it is drawn: a letter of the font, else a spare one, else '?'; its advance in 1/64 screen px. */
struct litera {
    const struct k1_glif *g;
    const struct k1_znak *z;
    int32_t krok;
};

static struct litera litera(enum k1_cz cz, uint32_t kod)
{
    struct litera l = { k1_glif(czcionka(cz), kod), NULL, 0 };
    if (l.g == NULL)
        l.z = k1_znaki_szukaj(k1_skala_nr(), cz, kod);
    if (l.z != NULL) {
        l.krok = l.z->krok;
        if (l.z->rodzaj != K1_ZN_DOKLADNY) /* the pattern's advance in the size of this text */
            l.krok = (l.krok * PX_STYLU[cz] * k1_skala() + 50 * K1_ZNAKI_EM) / (100 * K1_ZNAKI_EM);
        return l;
    }
    if (l.g == NULL)
        l.g = k1_glif(czcionka(cz), '?');
    l.krok = l.g != NULL ? l.g->krok : 0;
    return l;
}

static void glif(struct k1_obraz *o, const struct k1_czcionka *c, const struct k1_glif *g, int32_t x, int32_t y,
                 uint32_t kolor)
{
    int32_t i, j, gx = x + g->lewo, gy = y - g->gora;
    for (j = 0; j < (int32_t)g->wys; j++) {
        int32_t py = gy + j;
        if (py < 0 || py >= (int32_t)o->wys)
            continue;
        for (i = 0; i < (int32_t)g->szer; i++) {
            int32_t px = gx + i;
            uint32_t a;
            if (px < 0 || px >= (int32_t)o->szer)
                continue;
            a = c->piksele[g->dane + (uint32_t)j * g->szer + (uint32_t)i];
            if (a)
                o->px[(size_t)py * o->krok + (size_t)px] =
                    mieszaj(o->px[(size_t)py * o->krok + (size_t)px], kolor, a + (a >> 7));
        }
    }
}

static void rysuj_litere(struct k1_obraz *o, enum k1_cz cz, const struct litera *l, int32_t x, int32_t y, uint32_t kolor)
{
    if (l->g != NULL)
        glif(o, czcionka(cz), l->g, x, y, kolor);
    else if (l->z != NULL)
        k1_znaki_rysuj(o, l->z, x, y, (float)(PX_STYLU[cz] * k1_skala()) / 100.0f, kolor);
}

int32_t k1_znak_krok(enum k1_cz cz, uint32_t kod)
{
    int32_t krok = litera(cz, kod).krok, s = k1_skala();
    return s == 100 ? krok : (int32_t)(((int64_t)krok * 100 + s / 2) / s);
}

/* The width of `s` in screen px. */
static int32_t szer_ekranu(enum k1_cz cz, const char *s)
{
    uint32_t n = (uint32_t)strlen(s), kod;
    int32_t w = 0;
    while (n > 0) {
        int l = k1_utf8(s, n, &kod);
        w += litera(cz, kod).krok;
        s += l;
        n -= (uint32_t)l;
    }
    return (w + 32) / 64;
}

int32_t k1_tekst_szer(enum k1_cz cz, const char *s)
{
    return k1_na_interfejs(szer_ekranu(cz, s));
}

/* Text in screen px: from the pen at (x, y), cut with "…" to `max_szer` (> 0). Returns the width drawn. */
static int32_t tekst_ekranu(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, const char *s,
                            uint32_t kolor, int32_t max_szer)
{
    const struct k1_glif *kropki = k1_glif(czcionka(cz), 0x2026);
    uint32_t n = (uint32_t)strlen(s), kod;
    int32_t pen = 0, limit = -1;
    if (max_szer > 0 && szer_ekranu(cz, s) > max_szer) {
        limit = (max_szer - (kropki ? (kropki->krok + 32) / 64 : 0)) * 64;
        if (limit < 0) /* not even "…" fits: nothing (it used to draw the whole text past the box) */
            return 0;
    }
    while (n > 0) {
        int l = k1_utf8(s, n, &kod);
        struct litera lit = litera(cz, kod);
        if (limit >= 0 && pen + lit.krok > limit) {
            if (kropki)
                glif(o, czcionka(cz), kropki, x + (pen + 32) / 64, y, kolor);
            return (pen + 32) / 64 + (kropki ? (kropki->krok + 32) / 64 : 0);
        }
        rysuj_litere(o, cz, &lit, x + (pen + 32) / 64, y, kolor);
        pen += lit.krok;
        s += l;
        n -= (uint32_t)l;
    }
    return (pen + 32) / 64;
}

int32_t k1_tekst(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, const char *s, uint32_t kolor,
                 int32_t max_szer)
{
    int32_t max_ekranu = max_szer;
    if (k1_tekst_proba != NULL)
        k1_tekst_proba(s, max_szer > 0 && k1_tekst_szer(cz, s) > max_szer);
    if (k1_skala() == 100)
        return tekst_ekranu(o, cz, x, y, s, kolor, max_szer);
    if (max_szer > 0) { /* the limit rounded down: the text never reaches past `max_szer` interface px */
        max_ekranu = (int32_t)((int64_t)max_szer * k1_skala() / 100);
        if (max_ekranu == 0)
            return 0;
    }
    return k1_na_interfejs(tekst_ekranu(o, cz, k1_na_ekran(x), k1_na_ekran(y), s, kolor, max_ekranu));
}

/* ---- signs of several characters, lines without spaces (0.31.0) ---- */

#define LACZNIK 0x200du /* the emoji after it belongs to the one before it */

/* Belongs to the character before it: a mark over a letter, the look of an emoji, the colour of its skin, the joiner. */
static int doczepiony(uint32_t kod)
{
    return (kod >= 0x300 && kod <= 0x36f) || (kod >= 0x3099 && kod <= 0x309a) || kod == LACZNIK || kod == 0x20e3 ||
           (kod >= 0xfe00 && kod <= 0xfe0f) || (kod >= 0x1f3fb && kod <= 0x1f3ff) || (kod >= 0xe0020 && kod <= 0xe007f);
}

size_t k1_znak_koniec(const char *s, size_t n, size_t p)
{
    uint32_t kod, byl = 0;
    int pierwszy = 1;
    while (p < n) {
        int l = k1_utf8(s + p, (uint32_t)(n - p), &kod);
        if (!pierwszy && !doczepiony(kod) && !(byl == LACZNIK && kod > 0xff))
            break;
        pierwszy = 0;
        byl = kod;
        p += (size_t)l;
    }
    return p;
}

size_t k1_znak_poczatek(const char *s, size_t p)
{
    while (p > 0) {
        size_t przed;
        uint32_t kod, byl = 0;
        p = k1_utf8_poczatek(s, p - 1);
        k1_utf8(s + p, 4, &kod); /* the text ends with a zero: never past it */
        if (p == 0)
            break;
        przed = k1_utf8_poczatek(s, p - 1);
        k1_utf8(s + przed, (uint32_t)(p - przed), &byl);
        if (byl == '\n' || byl == '\t' || (!doczepiony(kod) && !(byl == LACZNIK && kod > 0xff)))
            break;
    }
    return p;
}

static int bez_spacji(uint32_t k) /* a script written without spaces */
{
    return (k >= 0x2e80 && k <= 0x9fff) || (k >= 0xf900 && k <= 0xfaff) || (k >= 0xff00 && k <= 0xffef) ||
           (k >= 0x1f300 && k <= 0x1faff);
}

static int w_spisie(uint32_t kod, const uint16_t *t, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (t[i] == kod)
            return 1;
    return 0;
}

int k1_mozna_lamac(uint32_t a, uint32_t b)
{
    /* the closing signs, the small kana and the long mark; the opening signs (JIS X 4051, the common ones) */
    static const uint16_t NIE_NA_POCZATKU[] = { '!', ')', ',', '.', ':', ';', '?', ']', '}', 0x2019, 0x201d, 0x2026, 0x3001, 0x3002,
        0x3005, 0x3009, 0x300b, 0x300d, 0x300f, 0x3011, 0x3015, 0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085,
        0x3087, 0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3, 0x30e5, 0x30e7, 0x30fb, 0x30fc, 0xff01, 0xff09, 0xff0c,
        0xff0e, 0xff1a, 0xff1b, 0xff1f, 0xff3d, 0xff5d };
    static const uint16_t NIE_NA_KONCU[] = { '(', '[', '{', 0x2018, 0x201c, 0x201e, 0x3008, 0x300a, 0x300c, 0x300e, 0x3010, 0x3014,
        0xff08, 0xff3b, 0xff5b };
    if (!bez_spacji(a) && !bez_spacji(b))
        return 0;
    return !doczepiony(b) && a != LACZNIK && !w_spisie(b, NIE_NA_POCZATKU, sizeof NIE_NA_POCZATKU / sizeof(uint16_t)) &&
           !w_spisie(a, NIE_NA_KONCU, sizeof NIE_NA_KONCU / sizeof(uint16_t));
}
