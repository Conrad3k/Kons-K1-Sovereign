/* K1 — text files in the encodings of old programs (k1_tekst_kod.h). */
#include "k1_tekst_kod.h"

#include "k1_dokument.h"

/* Windows-1250, 0x80–0xFF (0: no such character). */
static const uint16_t WIN1250[128] = {
    0x20ac, 0x0000, 0x201a, 0x0000, 0x201e, 0x2026, 0x2020, 0x2021, 0x0000, 0x2030, 0x0160, 0x2039, 0x015a, 0x0164, 0x017d, 0x0179,
    0x0000, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x0000, 0x2122, 0x0161, 0x203a, 0x015b, 0x0165, 0x017e, 0x017a,
    0x00a0, 0x02c7, 0x02d8, 0x0141, 0x00a4, 0x0104, 0x00a6, 0x00a7, 0x00a8, 0x00a9, 0x015e, 0x00ab, 0x00ac, 0x00ad, 0x00ae, 0x017b,
    0x00b0, 0x00b1, 0x02db, 0x0142, 0x00b4, 0x00b5, 0x00b6, 0x00b7, 0x00b8, 0x0105, 0x015f, 0x00bb, 0x013d, 0x02dd, 0x013e, 0x017c,
    0x0154, 0x00c1, 0x00c2, 0x0102, 0x00c4, 0x0139, 0x0106, 0x00c7, 0x010c, 0x00c9, 0x0118, 0x00cb, 0x011a, 0x00cd, 0x00ce, 0x010e,
    0x0110, 0x0143, 0x0147, 0x00d3, 0x00d4, 0x0150, 0x00d6, 0x00d7, 0x0158, 0x016e, 0x00da, 0x0170, 0x00dc, 0x00dd, 0x0162, 0x00df,
    0x0155, 0x00e1, 0x00e2, 0x0103, 0x00e4, 0x013a, 0x0107, 0x00e7, 0x010d, 0x00e9, 0x0119, 0x00eb, 0x011b, 0x00ed, 0x00ee, 0x010f,
    0x0111, 0x0144, 0x0148, 0x00f3, 0x00f4, 0x0151, 0x00f6, 0x00f7, 0x0159, 0x016f, 0x00fa, 0x0171, 0x00fc, 0x00fd, 0x0163, 0x02d9,
};
/* ISO 8859-2, 0xA0–0xBF; from 0xC0 on it is the same as Windows-1250, below 0xA0 it has no characters. */
static const uint16_t ISO2[32] = {
    0x00a0, 0x0104, 0x02d8, 0x0141, 0x00a4, 0x013d, 0x015a, 0x00a7, 0x00a8, 0x0160, 0x015e, 0x0164, 0x0179, 0x00ad, 0x017d, 0x017b,
    0x00b0, 0x0105, 0x02db, 0x0142, 0x00b4, 0x013e, 0x015b, 0x02c7, 0x00b8, 0x0161, 0x015f, 0x0165, 0x017a, 0x02dd, 0x017e, 0x017c,
};

static int sterujacy(uint32_t k) /* a control character no text has */
{
    return (k < 0x20 && k != '\t' && k != '\n' && k != '\r' && k != '\f') || k == 0x7f;
}

static int utf8(const uint8_t *p, size_t n, uint64_t calosc)
{
    size_t i = 0;
    while (i < n) {
        uint32_t k;
        size_t d = k1_dok_utf8(p + i, n - i, &k);
        if (d == 0)
            return calosc > n && n - i < 4 && (p[i] & 0xc0) == 0xc0;
        if (sterujacy(k))
            return 0;
        i += d;
    }
    return 1;
}

/* One character of UTF-16 at p[0..n): its bytes (0: cut off) and its code (0xFFFD: a half of a pair alone). */
static size_t utf16(const uint8_t *p, size_t n, int be, uint32_t *k)
{
    uint32_t a, b;
    if (n < 2)
        return 0;
    a = be ? (uint32_t)p[0] << 8 | p[1] : (uint32_t)p[1] << 8 | p[0];
    *k = a;
    if (a < 0xd800 || a > 0xdfff)
        return 2;
    *k = 0xfffd;
    if (a > 0xdbff)
        return 2;
    if (n < 4)
        return 0;
    b = be ? (uint32_t)p[2] << 8 | p[3] : (uint32_t)p[3] << 8 | p[2];
    if (b < 0xdc00 || b > 0xdfff)
        return 2;
    *k = 0x10000 + ((a - 0xd800) << 10) + (b - 0xdc00);
    return 4;
}

static int poprawny_utf16(const uint8_t *p, size_t n, uint64_t calosc, int be)
{
    size_t i = 2; /* past the mark */
    while (i < n) {
        uint32_t k;
        size_t d = utf16(p + i, n - i, be, &k);
        if (d == 0)
            return calosc > n;
        if (sterujacy(k) || k == 0xfffd || k == 0xfffe)
            return 0;
        i += d;
    }
    return 1;
}

static int zwykly(uint8_t z) /* what most of any text of ours is made of */
{
    return (z >= 'a' && z <= 'z') || (z >= 'A' && z <= 'Z') || (z >= '0' && z <= '9') || z == ' ' || z == '\t' || z == '\n' ||
           z == '\r' || z == '.' || z == ',';
}

/* UTF-8 that is broken somewhere (cut, or damaged): more of its letters are whole than not. In no one-byte encoding it
 * would make sense — a file K1 does not read rather than one shown (and then saved) as nonsense. */
static int popsuty_utf8(const uint8_t *p, size_t n)
{
    size_t dobre = 0, zle = 0;
    for (size_t i = 0; i < n;) {
        uint32_t k;
        size_t d = k1_dok_utf8(p + i, n - i, &k);
        dobre += d > 1;
        zle += d == 0;
        i += d > 0 ? d : 1;
    }
    return dobre > zle;
}

/* A one-byte encoding: no control characters, only bytes that are characters, and at least two in five plain ones — a text
 * in Cyrillic or in a DOS encoding would be shown as nonsense, so it stays a file K1 does not read. The two encodings of
 * Polish differ in ą ś ź: 0x80–0x9F are characters only in Windows-1250 (ś ź „ ” –); else what decides is which of them
 * makes letters of the bytes that are a sign in the other. */
static enum k1_kod jednobajtowy(const uint8_t *p, size_t n)
{
    size_t zwykle = 0, iso = 0, win = 0;
    int c1 = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t z = p[i];
        if (sterujacy(z) || (z >= 0x80 && WIN1250[z - 0x80] == 0))
            return K1_KOD_INNY;
        zwykle += (size_t)zwykly(z);
        c1 |= z >= 0x80 && z < 0xa0;
        iso += z == 0xa1 || z == 0xa6 || z == 0xac || z == 0xb1 || z == 0xb6 || z == 0xbc; /* Ą Ś Ź ą ś ź */
        win += z == 0xa5 || z == 0xb9;                                                     /* Ą ą */
    }
    if (zwykle < n - n * 3 / 5 || popsuty_utf8(p, n))
        return K1_KOD_INNY;
    return !c1 && iso > win ? K1_KOD_ISO2 : K1_KOD_WIN1250;
}

enum k1_kod k1_kod_tekstu(const uint8_t *p, size_t n, uint64_t calosc)
{
    if (n >= 2 && ((p[0] == 0xff && p[1] == 0xfe) || (p[0] == 0xfe && p[1] == 0xff))) {
        int be = p[0] == 0xfe;
        return poprawny_utf16(p, n, calosc, be) ? (be ? K1_KOD_UTF16BE : K1_KOD_UTF16LE) : K1_KOD_INNY;
    }
    return utf8(p, n, calosc) ? K1_KOD_UTF8 : jednobajtowy(p, n);
}

/* The next character of p[0..n) in `kod`: its bytes, 0 when it is cut off. */
static size_t nastepny(enum k1_kod kod, const uint8_t *p, size_t n, uint32_t *k)
{
    size_t d;
    if (kod == K1_KOD_UTF16LE || kod == K1_KOD_UTF16BE)
        return utf16(p, n, kod == K1_KOD_UTF16BE, k);
    if (kod == K1_KOD_WIN1250 || kod == K1_KOD_ISO2) {
        *k = p[0] < 0x80 ? p[0] : kod == K1_KOD_ISO2 && p[0] >= 0xa0 && p[0] < 0xc0 ? ISO2[p[0] - 0xa0] : WIN1250[p[0] - 0x80];
        *k = *k == 0 && p[0] != 0 ? 0xfffd : *k;
        return 1;
    }
    if ((d = k1_dok_utf8(p, n, k)) > 0)
        return d;
    if (n < 4 && (p[0] & 0xc0) == 0xc0)
        return 0;
    *k = 0xfffd;
    return 1;
}

static size_t zapisz(uint32_t k, char *c)
{
    size_t n = k < 0x80 ? 1 : k < 0x800 ? 2 : k < 0x10000 ? 3 : 4;
    static const uint8_t poczatek[] = { 0, 0, 0xc0, 0xe0, 0xf0 };
    for (size_t i = n - 1; i > 0; i--, k >>= 6)
        c[i] = (char)(0x80 | (k & 0x3f));
    c[0] = (char)(poczatek[n] | k);
    return n;
}

size_t k1_na_utf8(enum k1_kod kod, const uint8_t *p, size_t n, char *c, size_t miejsce)
{
    size_t i = 0, d = 0;
    while (i < n) {
        uint32_t k;
        char u[4];
        size_t b = nastepny(kod, p + i, n - i, &k), l;
        if (b == 0)
            break;
        i += b;
        if (i == b && k == 0xfeff) /* the mark at the start */
            continue;
        l = zapisz(k, u);
        if (l > miejsce - d)
            return SIZE_MAX;
        for (size_t j = 0; j < l; j++)
            c[d++] = u[j];
    }
    return d;
}

const char *k1_kod_nazwa(enum k1_kod kod)
{
    static const char *const nazwy[] = { "", "UTF-8", "UTF-16", "UTF-16", "Windows-1250", "ISO 8859-2" };
    return nazwy[kod];
}
