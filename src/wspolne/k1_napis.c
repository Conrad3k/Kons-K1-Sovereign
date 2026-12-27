/* K1 — a text from outside that K1 shows: see k1_napis.h. */
#include "k1_napis.h"

size_t k1_napis_znak(const unsigned char *s, size_t n, uint32_t *k)
{
    size_t d = s[0] < 0x80 ? 1 : (s[0] & 0xe0) == 0xc0 ? 2 : (s[0] & 0xf0) == 0xe0 ? 3 : (s[0] & 0xf8) == 0xf0 ? 4 : 0;
    static const uint32_t min[5] = { 0, 0, 0x80, 0x800, 0x10000 };
    if (d == 0 || d > n)
        return 0;
    *k = d == 1 ? s[0] : s[0] & (0x7fu >> d);
    for (size_t i = 1; i < d; i++) {
        if ((s[i] & 0xc0) != 0x80)
            return 0;
        *k = *k << 6 | (s[i] & 0x3fu);
    }
    return *k < min[d] || *k > 0x10ffff || (*k >= 0xd800 && *k <= 0xdfff) ? 0 : d;
}

/* Characters no such text has: control (C0, DEL, C1), invisible and those that turn the text's direction. */
static int zly_znak(uint32_t k)
{
    return k < 0x20 || (k >= 0x7f && k <= 0x9f) || k == 0xad || (k >= 0x200b && k <= 0x200f) ||
           (k >= 0x2028 && k <= 0x202e) || (k >= 0x2060 && k <= 0x206f) || k == 0xfeff || (k >= 0xfff0 && k <= 0xffff) ||
           (k >= 0xe000 && k <= 0xf8ff) || k >= 0xf0000;
}

int k1_napis_dobry(const char *n, size_t dl)
{
    const unsigned char *u = (const unsigned char *)n;
    size_t i = 0;
    while (i < dl) {
        uint32_t k = 0;
        size_t d = k1_napis_znak(u + i, dl - i, &k);
        if (d == 0 || zly_znak(k))
            return 0;
        i += d;
    }
    return 1;
}
