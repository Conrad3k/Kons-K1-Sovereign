/* Host test of the Sklep's catalog (0.14.0 step 2a, ADR 0066 pkt 5, T5, T6; format 2: 0.25.0, ADR 0094): k1_sklep.c and
 * its signature — built and read back field by field; empty catalog; NEGATIVE: a changed byte, a signature of another
 * key, unsigned, a wrong length, an unknown format, entries out of order, zone 0, a line that is not an image line, a
 * line with bytes after it (a slot's image), a NUL inside the line, bytes after the line, reserved bytes, too many
 * entries; fresh for 7 days (a time ahead counts as fresh); the base image's hash. 0.22.0 step 3 (ADR 0090 pkt 8): the
 * flag of the Beta branch (bytes 68–71) read back; NEGATIVE: an unknown flag; the frozen reader of K1 0.21.5
 * (testy/host/zgodnosc/) reads a catalog of format 1 of the Main branch and refuses one of the Beta branch and every one
 * of format 2. Format 2: each entry with the application's own version, the oldest K1 and its base — the entry for this
 * K1 (k1_sklep_dla: the same zone for two bases during a change of the base; a newer K1 needed) and the address of its
 * image (k1_sklep_cel_obrazu); NEGATIVE: version 0 or past 0xffffff, the same zone twice for one base, a base in the
 * header, a name of an image that is not one. */
#include <string.h>

#include "k1_bajty.h"
#include "k1_komunikat.h"
#include "k1_manifest.h"
#include "k1_ogloszenie.h"
#include "k1_sklep.h"
#include "k1_sklep_podpis.h"
#include "k1_test_host.h"
#include "k1_uslugi.h"
#include "sklep_0215.h"
#include "monocypher.h"

#define LINIA_A "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef 768 3158016 0\n"
#define LINIA_B "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210 2 12288 0\n"
#define BAZA "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"

static uint8_t tajny[64], pub[32], tajny2[64], pub2[32];

static void klucze(void)
{
    uint8_t z[32];
    memset(z, 7, sizeof z);
    crypto_eddsa_key_pair(tajny, pub, z);
    memset(z, 9, sizeof z);
    crypto_eddsa_key_pair(tajny2, pub2, z);
}

static struct k1_sklep_wpis *wpis(struct k1_sklep *s, uint32_t nr, const char *linia)
{
    struct k1_sklep_wpis *w = &s->w[s->n++];
    w->nr = nr;
    w->dl = (uint32_t)strlen(linia);
    memcpy(w->linia, linia, w->dl);
    return w;
}

static uint32_t flagi; /* of the catalog zbuduj makes */

/* a catalog of format 1 (K1 up to 0.24.x) of release 0.14.0 with two entries, signed by `klucz` (NULL: unsigned); its
 * bytes */
static size_t zbuduj(uint8_t *b, size_t maks, const uint8_t *klucz_tajny, const uint8_t *klucz_pub)
{
    struct k1_sklep s;
    size_t n;
    int i;
    memset(&s, 0, sizeof s);
    s.format = 1;
    s.wersja = 0x000e00;
    s.podpisano = 1800000000;
    for (i = 0; i < 32; i++)
        s.baza[i] = (uint8_t)(i % 16 * 0x11);
    if (klucz_pub != NULL)
        k1_klucz_id(klucz_pub, s.klucz_id);
    wpis(&s, 6, LINIA_A);
    wpis(&s, 7, LINIA_B);
    s.flagi = flagi;
    n = k1_sklep_zbuduj(&s, b, maks);
    if (n > 0)
        k1_sklep_podpisz(b, n, klucz_tajny);
    return n > 0 ? n + 64 : 0;
}

static void czytanie(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS], c[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    size_t n = zbuduj(b, sizeof b, tajny, pub);
    const struct k1_sklep_wpis *w;
    EXPECT(n == K1_SKLEP_NAGLOWEK + 2 * K1_SKLEP_WPIS1 + 64);
    EXPECT(k1_sklep_czytaj(b, n, &s) == 0);
    EXPECT(s.format == 1 && s.wersja == 0x000e00 && s.podpisano == 1800000000 && s.n == 2 && s.dl == n - 64 &&
           s.flagi == 0);
    EXPECT(k1_sklep_ta_sama_baza(BAZA, s.baza) && !k1_sklep_ta_sama_baza(LINIA_A, s.baza));
    w = &s.w[0]; /* format 1: no version, the header's base in every entry */
    EXPECT(w->nr == 6 && strcmp(w->linia, LINIA_A) == 0 && w->o.bloki == 768 && w->o.bajty == 3158016 &&
           w->wersja == 0 && w->min_k1 == 0 && memcmp(w->baza, s.baza, 32) == 0);
    EXPECT(s.w[1].nr == 7 && strcmp(s.w[1].linia, LINIA_B) == 0);
    EXPECT(k1_sklep_sprawdz_podpis(b, n, pub) == 0);
    EXPECT(k1_sklep_sprawdz_podpis(b, n, pub2) != 0); /* NEGATIVE: another key */
    memcpy(c, b, n);
    c[K1_SKLEP_NAGLOWEK + 10] ^= 1; /* NEGATIVE: a changed byte of a line (still a line: a hex digit) */
    EXPECT(k1_sklep_sprawdz_podpis(c, n, pub) != 0);
    memcpy(c, b, n);
    c[n - 1] ^= 1;
    EXPECT(k1_sklep_czytaj(c, n, &s) == 0 && k1_sklep_sprawdz_podpis(c, n, pub) != 0);
    EXPECT(k1_sklep_czytaj(b, n - 1, &s) != 0 && k1_sklep_czytaj(b, n + 1, &s) != 0); /* NEGATIVE: lengths */
    n = zbuduj(c, sizeof c, NULL, NULL); /* NEGATIVE: unsigned (a developer build) */
    EXPECT(n > 0 && k1_sklep_czytaj(c, n, &s) == 0 && k1_sklep_sprawdz_podpis(c, n, pub) != 0);
}

/* the bytes `b` (n) with one change at `od` (32 bits): read back -1 */
static int zle_po_zmianie(const uint8_t *b, size_t n, size_t od, uint32_t wartosc)
{
    static uint8_t c[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    memcpy(c, b, n);
    c[od] = (uint8_t)wartosc, c[od + 1] = (uint8_t)(wartosc >> 8), c[od + 2] = (uint8_t)(wartosc >> 16),
    c[od + 3] = (uint8_t)(wartosc >> 24);
    return k1_sklep_czytaj(c, n, &s) != 0;
}

static void negatywne(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    size_t n = zbuduj(b, sizeof b, tajny, pub), w1 = K1_SKLEP_NAGLOWEK, w2 = w1 + K1_SKLEP_WPIS1;
    EXPECT(zle_po_zmianie(b, n, 4, 2));              /* format 2 with the entries of format 1 */
    EXPECT(zle_po_zmianie(b, n, 4, 3) && zle_po_zmianie(b, n, 4, 0)); /* an unknown format */
    EXPECT(zle_po_zmianie(b, n, 8, 0));              /* version 0 */
    EXPECT(zle_po_zmianie(b, n, 12, 3));             /* n against the length */
    EXPECT(zle_po_zmianie(b, n, 16, 0) && zle_po_zmianie(b, n, 20, 0) == 0); /* signed at 0; its high half may be 0 */
    EXPECT(zle_po_zmianie(b, n, 64, (uint32_t)(n - 60))); /* dl */
    EXPECT(zle_po_zmianie(b, n, 100, 1));            /* reserved */
    EXPECT(zle_po_zmianie(b, n, 72, 1));             /* reserved, right after the flags */
    EXPECT(zle_po_zmianie(b, n, 68, 2));             /* an unknown flag */
    EXPECT(zle_po_zmianie(b, n, w2, 6));             /* the same zone twice */
    EXPECT(zle_po_zmianie(b, n, w2, 5));             /* out of order */
    EXPECT(zle_po_zmianie(b, n, w1, 0));             /* zone 0 */
    EXPECT(zle_po_zmianie(b, n, w1, 256));           /* past 255 */
    EXPECT(zle_po_zmianie(b, n, w1 + 4, 0));         /* an empty line */
    EXPECT(zle_po_zmianie(b, n, w1 + 4, K1_SKLEP_LINIA_MAKS + 1));
    EXPECT(zle_po_zmianie(b, n, w1 + 4, (uint32_t)strlen(LINIA_A) - 1)); /* the line without its end */
    EXPECT(zle_po_zmianie(b, n, w1 + 8 + 70, 0x20202020u)); /* the numbers broken */
    EXPECT(zle_po_zmianie(b, n, w1 + 120, 1));       /* bytes after the line */
    EXPECT(zle_po_zmianie(b, n, w1 + 8, 0x41414141u)); /* not hex lowercase */
    {
        struct k1_sklep t;
        static uint8_t c[K1_SKLEP_BAJTY_MAKS];
        memset(&t, 0, sizeof t);
        t.format = 1, t.wersja = 1, t.podpisano = 1;
        wpis(&t, 6, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef 768 3158016 4096\n");
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* NEGATIVE: an image of a slot (bytes after it) */
        memset(&t, 0, sizeof t);
        t.format = 1, t.wersja = 1, t.podpisano = 1;
        wpis(&t, 6, LINIA_A);
        t.w[0].linia[3] = '\0';
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* NEGATIVE: a NUL in the line */
        memset(&t, 0, sizeof t);
        t.format = 1, t.wersja = 1, t.podpisano = 1;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == K1_SKLEP_NAGLOWEK); /* empty: the Sklep before its first application */
        k1_sklep_podpisz(c, K1_SKLEP_NAGLOWEK, tajny);
        EXPECT(k1_sklep_czytaj(c, K1_SKLEP_NAGLOWEK + 64, &s) == 0 && s.n == 0);
        t.n = K1_SKLEP_MAKS1 + 1; /* format 1: 16 at most */
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0);
        t.n = 0, t.podpisano = 0;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* never without the time of signing */
        t.podpisano = 1;
        EXPECT(k1_sklep_zbuduj(&t, c, K1_SKLEP_NAGLOWEK + 63) == 0); /* no room for the signature */
    }
}

/* 0.25.0 (ADR 0094): a catalog of format 2 — zone 6 for two bases (1.0.0 on base A, 1.1.0 on base B for K1 0.25.1 on),
 * zone 7 on base A; signed by `klucz`; its bytes */
static size_t zbuduj2(uint8_t *b, size_t maks, const uint8_t *klucz_tajny, const uint8_t *klucz_pub)
{
    struct k1_sklep s;
    struct k1_sklep_wpis *w;
    size_t n;
    memset(&s, 0, sizeof s);
    s.format = 2;
    s.podpisano = 1800000000;
    if (klucz_pub != NULL)
        k1_klucz_id(klucz_pub, s.klucz_id);
    w = wpis(&s, 6, LINIA_A);
    w->wersja = 0x010000;
    memset(w->baza, 0xaa, 32);
    w = wpis(&s, 6, LINIA_B);
    w->wersja = 0x010100, w->min_k1 = 0x001901;
    memset(w->baza, 0xbb, 32);
    w = wpis(&s, 7, LINIA_B);
    w->wersja = 0x020304;
    memset(w->baza, 0xaa, 32);
    s.flagi = flagi;
    n = k1_sklep_zbuduj(&s, b, maks);
    if (n > 0)
        k1_sklep_podpisz(b, n, klucz_tajny);
    return n > 0 ? n + 64 : 0;
}

static void czytanie2(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS], c[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    uint8_t a[32], bb[32];
    size_t n = zbuduj2(b, sizeof b, tajny, pub);
    EXPECT(n == K1_SKLEP_NAGLOWEK + 3 * K1_SKLEP_WPIS + 64);
    EXPECT(k1_sklep_czytaj(b, n, &s) == 0 && k1_sklep_sprawdz_podpis(b, n, pub) == 0);
    EXPECT(s.format == 2 && s.wersja == 0 && s.n == 3 && s.dl == n - 64 && s.podpisano == 1800000000 &&
           k1_same_zera(s.baza, 32));
    memset(a, 0xaa, 32), memset(bb, 0xbb, 32);
    EXPECT(s.w[0].nr == 6 && s.w[0].wersja == 0x010000 && s.w[0].min_k1 == 0 && memcmp(s.w[0].baza, a, 32) == 0 &&
           strcmp(s.w[0].linia, LINIA_A) == 0 && s.w[0].o.bloki == 768);
    EXPECT(s.w[1].nr == 6 && s.w[1].wersja == 0x010100 && s.w[1].min_k1 == 0x001901 && memcmp(s.w[1].baza, bb, 32) == 0);
    EXPECT(s.w[2].nr == 7 && s.w[2].wersja == 0x020304 && strcmp(s.w[2].linia, LINIA_B) == 0);
    EXPECT(b[4] == 2 && b[K1_SKLEP_NAGLOWEK + 4] == 0 && b[K1_SKLEP_NAGLOWEK + 6] == 1 && /* the layout of the header */
           b[K1_SKLEP_NAGLOWEK + K1_SKLEP_WPIS + 8] == 1 && b[K1_SKLEP_NAGLOWEK + K1_SKLEP_WPIS + 9] == 0x19 &&
           b[K1_SKLEP_NAGLOWEK + 16] == 0xaa && b[K1_SKLEP_NAGLOWEK + 48] == '0');
    memcpy(c, b, n);
    c[K1_SKLEP_NAGLOWEK + 4] ^= 1; /* NEGATIVE: another version, the signature no longer fits */
    EXPECT(k1_sklep_czytaj(c, n, &s) == 0 && k1_sklep_sprawdz_podpis(c, n, pub) != 0);
    EXPECT(k1_sklep_sprawdz_podpis(b, n, pub2) != 0);
}

static void negatywne2(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    size_t n = zbuduj2(b, sizeof b, tajny, pub), w1 = K1_SKLEP_NAGLOWEK, w2 = w1 + K1_SKLEP_WPIS, w3 = w2 + K1_SKLEP_WPIS;
    EXPECT(zle_po_zmianie(b, n, 4, 1));              /* format 1 with the entries of format 2 */
    EXPECT(zle_po_zmianie(b, n, 8, 0x000e00));       /* a release's version in the header */
    EXPECT(zle_po_zmianie(b, n, 12, 2));             /* n against the length */
    EXPECT(zle_po_zmianie(b, n, 16, 0));             /* signed at 0 */
    EXPECT(zle_po_zmianie(b, n, 32, 1) && zle_po_zmianie(b, n, 60, 1)); /* a base in the header */
    EXPECT(zle_po_zmianie(b, n, 64, (uint32_t)(n - 60)));
    EXPECT(zle_po_zmianie(b, n, 68, 2) && zle_po_zmianie(b, n, 72, 1) && zle_po_zmianie(b, n, 124, 1));
    EXPECT(zle_po_zmianie(b, n, w1, 0) && zle_po_zmianie(b, n, w1, 256)); /* zone 0, past 255 */
    EXPECT(zle_po_zmianie(b, n, w3, 5));             /* out of order */
    EXPECT(zle_po_zmianie(b, n, w2 + 16, 0xaaaaaaaau) == 0); /* only a part of the base: still another one */
    {
        static uint8_t c[K1_SKLEP_BAJTY_MAKS];
        struct k1_sklep s;
        memcpy(c, b, n);
        memset(c + w2 + 16, 0xaa, 32); /* NEGATIVE: zone 6 twice for base A */
        EXPECT(k1_sklep_czytaj(c, n, &s) != 0);
    }
    EXPECT(zle_po_zmianie(b, n, w1 + 4, 0));         /* version 0 */
    EXPECT(zle_po_zmianie(b, n, w1 + 4, 0x01000000u) && zle_po_zmianie(b, n, w1 + 8, 0x01000000u));
    EXPECT(zle_po_zmianie(b, n, w1 + 12, 0) && zle_po_zmianie(b, n, w1 + 12, K1_SKLEP_LINIA_MAKS + 1));
    EXPECT(zle_po_zmianie(b, n, w1 + 12, (uint32_t)strlen(LINIA_A) - 1)); /* the line without its end */
    EXPECT(zle_po_zmianie(b, n, w1 + 48 + strlen(LINIA_A), 1) && zle_po_zmianie(b, n, w1 + 188, 1)); /* after the line */
    EXPECT(zle_po_zmianie(b, n, w1 + 48, 0x41414141u)); /* not hex lowercase */
    {
        struct k1_sklep t;
        static uint8_t c[K1_SKLEP_BAJTY_MAKS];
        memset(&t, 0, sizeof t);
        t.format = 2, t.podpisano = 1;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == K1_SKLEP_NAGLOWEK); /* empty: a Sklep before its first application */
        t.n = K1_SKLEP_MAKS + 1;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0);
        t.n = 0, t.format = 0;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* never without a format */
        t.format = 2, t.wersja = 0x000e00;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* NEGATIVE: a release's version in format 2 */
        t.wersja = 0;
        wpis(&t, 6, LINIA_A); /* version 0 */
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0);
        t.w[0].wersja = 1;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == K1_SKLEP_NAGLOWEK + K1_SKLEP_WPIS);
    }
}

/* the entry for this K1: k1_sklep_dla */
static void dla(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    uint8_t a[32], bb[32], c[32];
    const struct k1_sklep_wpis *w;
    int inna = 7;
    size_t n = zbuduj2(b, sizeof b, tajny, pub);
    EXPECT(n > 0 && k1_sklep_czytaj(b, n, &s) == 0);
    memset(a, 0xaa, 32), memset(bb, 0xbb, 32), memset(c, 0xcc, 32);
    w = k1_sklep_dla(&s, 6, a, 0x001900, &inna);
    EXPECT(w == &s.w[0] && inna == 0);
    w = k1_sklep_dla(&s, 6, bb, 0x001901, &inna); /* a new base of K1 0.25.1: its own entry */
    EXPECT(w == &s.w[1] && inna == 0);
    w = k1_sklep_dla(&s, 6, bb, 0x001900, &inna); /* NEGATIVE: an older K1 than the entry wants */
    EXPECT(w == NULL && inna == 1);
    w = k1_sklep_dla(&s, 6, c, 0x010000, &inna); /* NEGATIVE: no entry for this base */
    EXPECT(w == NULL && inna == 1);
    w = k1_sklep_dla(&s, 7, bb, 0x001901, &inna);
    EXPECT(w == NULL && inna == 1);
    w = k1_sklep_dla(&s, 5, a, 0x001900, &inna); /* NEGATIVE: not in the catalog */
    EXPECT(w == NULL && inna == 0);
}

/* where an image is: download/k1-sklep/k1-sklep-<obraz>-<16 hex digits>.img */
static void cel_obrazu(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    char t[96];
    size_t n = zbuduj2(b, sizeof b, tajny, pub);
    EXPECT(n > 0 && k1_sklep_czytaj(b, n, &s) == 0);
    n = k1_sklep_cel_obrazu(t, sizeof t, "discord", &s.w[0]);
    EXPECT(n == strlen(t) && strcmp(t, "download/k1-sklep/k1-sklep-discord-0123456789abcdef.img") == 0);
    EXPECT(k1_sklep_cel_obrazu(t, sizeof t, "aplikacja-probna", &s.w[2]) > 0 &&
           strcmp(t, "download/k1-sklep/k1-sklep-aplikacja-probna-fedcba9876543210.img") == 0);
    EXPECT(n < K1_STREFA_CEL_MAKS); /* the zone of downloads takes it */
    EXPECT(k1_sklep_cel_obrazu(t, n, "discord", &s.w[0]) == 0); /* NEGATIVE: no room for its end */
    EXPECT(k1_sklep_cel_obrazu(t, sizeof t, "", &s.w[0]) == 0);
    EXPECT(k1_sklep_cel_obrazu(t, sizeof t, "Discord", &s.w[0]) == 0);
    EXPECT(k1_sklep_cel_obrazu(t, sizeof t, "a/../b", &s.w[0]) == 0 && k1_sklep_cel_obrazu(t, sizeof t, "a.b", &s.w[0]) == 0);
    EXPECT(k1_sklep_cel_obrazu(t, sizeof t, "abcdefghijabcdefghijabcdefghijabc", &s.w[0]) == 0); /* 33 characters */
}

/* 64 lowercase hex digits as bytes */
static void szesnastkowe(void)
{
    uint8_t b[32];
    EXPECT(k1_sklep_hex(BAZA, b) == 0 && b[0] == 0x00 && b[1] == 0x11 && b[31] == 0xff && k1_sklep_ta_sama_baza(BAZA, b));
    EXPECT(k1_sklep_hex("00112233445566778899AABBCCDDEEFF00112233445566778899aabbccddeeff", b) != 0 &&
           k1_same_zera(b, 32)); /* NEGATIVE: uppercase */
    EXPECT(k1_sklep_hex("0011", b) != 0 && k1_same_zera(b, 32)); /* NEGATIVE: too short */
}

static void swiezosc(void)
{
    struct k1_sklep s;
    memset(&s, 0, sizeof s);
    s.podpisano = 1000000;
    EXPECT(k1_sklep_swiezy(&s, 1000000) && k1_sklep_swiezy(&s, 1000000 + K1_OGL_WAZNE));
    EXPECT(!k1_sklep_swiezy(&s, 1000000 + K1_OGL_WAZNE + 1));
    EXPECT(k1_sklep_swiezy(&s, 1000000 - K1_OGL_PRZED)); /* K1's clock a little behind */
    EXPECT(!k1_sklep_swiezy(&s, 5));                      /* audit 0.16.0 (N4): signed far "in the future": not */
    s.podpisano = UINT64_MAX - 100;
    EXPECT(k1_sklep_swiezy(&s, UINT64_MAX));
    s.podpisano = 1000;
    EXPECT(!k1_sklep_swiezy(&s, UINT64_MAX));
    s.podpisano = 0;
    EXPECT(!k1_sklep_swiezy(&s, 0));
}

/* 0.14.0 step 2b: the two places after a start — every state a stopped job can leave (the order of sklep_obrazy.c). */
static int miejsca(int l0, int l1, int nowy, int biezace, int nowe, int s0, int s1, int znacznik)
{
    const int l[2] = { l0, l1 };
    struct k1_sklep_miejsca m;
    k1_sklep_miejsca(l, nowy, &m);
    return m.biezace == biezace && m.nowe == nowe && m.sprzatac[0] == s0 && m.sprzatac[1] == s1 && m.znacznik == znacznik;
}

static void dwa_miejsca(void)
{
    EXPECT(miejsca(0, 0, -1, -1, -1, 1, 1, 0)); /* not installed: whatever pieces there are, go */
    EXPECT(miejsca(1, 0, -1, 0, -1, 0, 1, 0));  /* installed in place 0: the other place is tidied */
    EXPECT(miejsca(0, 1, -1, 1, -1, 1, 0, 0));  /* after a switch it runs from place 1 */
    EXPECT(miejsca(1, 1, -1, 0, -1, 0, 1, 0));  /* NEGATIVE: two lines and no mark (never left) — place 0's stays */
    EXPECT(miejsca(1, 1, 1, 0, 1, 0, 0, 0));    /* an update downloaded into place 1: waits for its first start */
    EXPECT(miejsca(1, 1, 0, 1, 0, 0, 0, 0));    /* …into place 0, the application running from place 1 */
    EXPECT(miejsca(1, 0, 1, 0, -1, 0, 1, 1));   /* the download into place 1 stopped (or a rollback after its line) */
    EXPECT(miejsca(0, 1, 1, 1, -1, 1, 0, 1));   /* the switch stopped after the old line went: the new one is it */
    EXPECT(miejsca(0, 0, 1, -1, -1, 1, 1, 1));  /* NEGATIVE: a mark and no line at all */
    EXPECT(miejsca(1, 0, 2, 0, -1, 0, 1, 1));   /* NEGATIVE: a mark of no place — deleted */
    EXPECT(miejsca(0, 0, 2, -1, -1, 1, 1, 1));
}

/* 0.19.0: the list of installed applications only from an open skarbiec (Discord gone after a restart with a password) */
static void spis_mozna(void)
{
    EXPECT(k1_sklep_spis_mozna(K1_SKARB_TRWALY));
    EXPECT(k1_sklep_spis_mozna(K1_SKARB_RAM));
    EXPECT(!k1_sklep_spis_mozna(K1_SKARB_ZABLOKOWANY)); /* NEGATIVE: waits for the password — every read an error */
    EXPECT(!k1_sklep_spis_mozna(-1));                   /* NEGATIVE: skarbiec (a new one) has not reported yet */
    EXPECT(!k1_sklep_spis_mozna(3));
}

/* 0.22.0 step 3 (ADR 0090 pkt 8): the catalog of the Beta branch — its flag read back and signed; K1 0.21.5 (its reader,
 * frozen) reads the Main branch's catalog as before and refuses the Beta's. */
static void galaz(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s, t;
    static struct sklep0215 r;
    size_t n = zbuduj(b, sizeof b, tajny, pub);
    EXPECT(n > 0 && sklep0215_czytaj(b, n, &r) == 0 && r.n == 2 && r.wersja == 0x000e00 &&
           strcmp(r.w[0].linia, LINIA_A) == 0);
    flagi = K1_SKLEP_BETA;
    n = zbuduj(b, sizeof b, tajny, pub);
    flagi = 0;
    EXPECT(n > 0 && k1_sklep_czytaj(b, n, &s) == 0 && s.flagi == K1_SKLEP_BETA && s.n == 2 &&
           k1_sklep_sprawdz_podpis(b, n, pub) == 0);
    EXPECT(b[68] == 1 && sklep0215_czytaj(b, n, &r) != 0); /* NEGATIVE: K1 up to 0.21.x never takes it */
    flagi = K1_SKLEP_BETA;
    n = zbuduj2(b, sizeof b, tajny, pub);
    flagi = 0;
    EXPECT(n > 0 && k1_sklep_czytaj(b, n, &s) == 0 && s.flagi == K1_SKLEP_BETA);
    n = zbuduj2(b, sizeof b, tajny, pub);
    EXPECT(n > 0 && sklep0215_czytaj(b, n, &r) != 0); /* NEGATIVE: format 2 — K1 up to 0.24.x never takes it */
    memset(&t, 0, sizeof t);
    t.format = 1, t.wersja = 1, t.podpisano = 1, t.flagi = 2;
    EXPECT(k1_sklep_zbuduj(&t, b, sizeof b) == 0); /* NEGATIVE: an unknown flag is not built */
}

int main(void)
{
    spis_mozna();
    dwa_miejsca();
    klucze();
    czytanie();
    negatywne();
    czytanie2();
    negatywne2();
    dla();
    cel_obrazu();
    szesnastkowe();
    swiezosc();
    galaz();
    return K1_TEST_KONIEC("test_sklep");
}
