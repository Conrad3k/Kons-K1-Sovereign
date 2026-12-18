/* Host unit tests for the GUI toolkit (src/przybornik) and the renderer: Polish local time with the
 * DST switches, keyboard layout, UTF-8, text and shapes at the image borders, wallpaper variants
 * (determinism, tiny sizes), window frame hit testing, composition clipping. ASan/UBSan build. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "k1_czas.h"
#include "k1_grafika.h"
#include "k1_klawiatura.h"
#include "k1_komunikat.h"
#include "k1_okno.h"
#include "k1_rysuj.h"
#include "k1_test_host.h"
#include "k1_wachlarz.h"
#include "k1_wycinek.h"

static int czas(int64_t utc, int r, int m, int d, int g, int mi, int s, int dt, int letni)
{
    struct k1_data x;
    k1_czas_warszawa(utc, &x);
    return x.rok == r && x.miesiac == m && x.dzien == d && x.godzina == g && x.minuta == mi && x.sekunda == s &&
           x.dzien_tygodnia == dt && x.letni == letni;
}

static void t_czas(void)
{
    EXPECT(czas(1774745999, 2026, 3, 29, 1, 59, 59, 0, 0)); /* last second of CET */
    EXPECT(czas(1774746000, 2026, 3, 29, 3, 0, 0, 0, 1));   /* CEST starts: 02:00 → 03:00 */
    EXPECT(czas(1792889999, 2026, 10, 25, 2, 59, 59, 0, 1));
    EXPECT(czas(1792890000, 2026, 10, 25, 2, 0, 0, 0, 0));  /* back to CET */
    EXPECT(czas(1793989800, 2026, 11, 6, 19, 30, 0, 5, 0)); /* Friday */
    EXPECT(czas(1709249400, 2024, 3, 1, 0, 30, 0, 5, 0));   /* leap day + 1 h → 1 March */
    EXPECT(czas(-3600, 1970, 1, 1, 0, 0, 0, 4, 0));         /* before the epoch */
    EXPECT(czas(0, 1970, 1, 1, 1, 0, 0, 4, 0));
    EXPECT(strcmp(k1_dzien_tygodnia(5), "piątek") == 0 && strcmp(k1_dzien_tygodnia(7), "?") == 0);
    EXPECT(strcmp(k1_miesiac_dopelniacz(11), "listopada") == 0 && strcmp(k1_miesiac_skrot(0), "?") == 0);
    EXPECT(strcmp(k1_dzien_skrot(-1), "?") == 0);
}

/* 0.20.5: the second clock — city `klucz` at utc (values checked against the IANA database). */
static int miasto(const char *klucz, int64_t utc, int r, int m, int d, int g, int mi, int dt, int odstep)
{
    struct k1_data x;
    int i = k1_miasto_klucz(klucz, strlen(klucz));
    return i >= 0 && k1_czas_miasta(i, utc, &x) == odstep && x.rok == r && x.miesiac == m && x.dzien == d &&
           x.godzina == g && x.minuta == mi && x.dzien_tygodnia == dt && x.letni == (odstep != k1_miasta[i].odstep);
}

static void t_miasta(void)
{
    EXPECT(miasto("nowy-jork", 1772953199, 2026, 3, 8, 1, 59, 0, -300));  /* EST to the second Sunday of March */
    EXPECT(miasto("nowy-jork", 1772953200, 2026, 3, 8, 3, 0, 0, -240));   /* EDT */
    EXPECT(miasto("nowy-jork", 1793512799, 2026, 11, 1, 1, 59, 0, -240));
    EXPECT(miasto("nowy-jork", 1793512800, 2026, 11, 1, 1, 0, 0, -300)); /* the first Sunday of November */
    EXPECT(miasto("sydney", 1775318399, 2026, 4, 5, 2, 59, 0, 660));      /* southern summer ends in April */
    EXPECT(miasto("sydney", 1775318400, 2026, 4, 5, 2, 0, 0, 600));
    EXPECT(miasto("sydney", 1791043199, 2026, 10, 4, 1, 59, 0, 600));
    EXPECT(miasto("sydney", 1791043200, 2026, 10, 4, 3, 0, 0, 660));
    EXPECT(miasto("auckland", 1775311199, 2026, 4, 5, 2, 59, 0, 780));
    EXPECT(miasto("auckland", 1775311200, 2026, 4, 5, 2, 0, 0, 720));
    EXPECT(miasto("auckland", 1790431199, 2026, 9, 27, 1, 59, 0, 720));    /* the last Sunday of September */
    EXPECT(miasto("auckland", 1790431200, 2026, 9, 27, 3, 0, 0, 780));
    EXPECT(miasto("auckland", 1798714800, 2027, 1, 1, 0, 0, 5, 780));      /* already the next year */
    EXPECT(miasto("londyn", 1774745999, 2026, 3, 29, 0, 59, 0, 0));
    EXPECT(miasto("londyn", 1774746000, 2026, 3, 29, 2, 0, 0, 60));
    EXPECT(miasto("delhi", 1796673600, 2026, 12, 8, 1, 30, 2, 330));       /* half an hour */
    EXPECT(miasto("los-angeles", 1798759800, 2026, 12, 31, 15, 30, 4, -480));
    EXPECT(miasto("kijow", 1782907200, 2026, 7, 1, 15, 0, 3, 180));
    EXPECT(k1_miasto_klucz("nowy-jor", 8) < 0 && k1_miasto_klucz("nowy-jorkk", 10) < 0 && k1_miasto_klucz("", 0) < 0);
    for (int i = 0; i < k1_miasta_n; i++) { /* every key found back; west to east */
        EXPECT(k1_miasto_klucz(k1_miasta[i].klucz, strlen(k1_miasta[i].klucz)) == i);
        EXPECT(i == 0 || k1_miasta[i].odstep >= k1_miasta[i - 1].odstep);
    }
    {
        struct k1_data x;
        EXPECT(k1_czas_miasta(-1, 0, &x) == k1_miasta[0].odstep && k1_czas_miasta(k1_miasta_n, 0, &x) == k1_miasta[0].odstep);
    }
}

static void t_klawiatura(void)
{
    EXPECT(k1_znak_klawisza(KEY_A, 0) == 'a');
    EXPECT(k1_znak_klawisza(KEY_A, K1_MOD_SHIFT) == 'A');
    EXPECT(k1_znak_klawisza(KEY_A, K1_MOD_ALTGR) == 0x105);
    EXPECT(k1_znak_klawisza(KEY_Z, K1_MOD_ALTGR | K1_MOD_SHIFT) == 0x17b);
    EXPECT(k1_znak_klawisza(KEY_X, K1_MOD_ALTGR) == 0x17a);
    EXPECT(k1_znak_klawisza(KEY_O, K1_MOD_ALTGR) == 0xf3);
    EXPECT(k1_znak_klawisza(KEY_B, K1_MOD_ALTGR) == 0);
    EXPECT(k1_znak_klawisza(KEY_1, K1_MOD_SHIFT) == '!');
    EXPECT(k1_znak_klawisza(KEY_SLASH, 0) == '/');
    EXPECT(k1_znak_klawisza(KEY_SPACE, 0) == ' ');
    EXPECT(k1_znak_klawisza(KEY_A, K1_MOD_CTRL) == 0);
    EXPECT(k1_znak_klawisza(KEY_ENTER, 0) == 0 && k1_znak_klawisza(KEY_LEFTSHIFT, 0) == 0 &&
           k1_znak_klawisza(KEY_F1, 0) == 0 && k1_znak_klawisza(0x2ff, 0) == 0);
}

static void t_utf8(void)
{
    uint32_t k;
    char b[4];
    EXPECT(k1_utf8("\xc5\xbc", 2, &k) == 2 && k == 0x17c);
    EXPECT(k1_utf8("\xe2\x80\xa6", 3, &k) == 3 && k == 0x2026);
    EXPECT(k1_utf8_poczatek("a\xc5\xbc", 2) == 1 && k1_utf8_poczatek("a\xc5\xbc", 1) == 1);
    EXPECT(k1_utf8_poczatek("\xe2\x80\xa6", 2) == 0 && k1_utf8_poczatek("\x80\x80", 1) == 0);
    {
        char t[8] = "z\xc3\xb3";
        size_t dl = 3;
        EXPECT(k1_pole_klawisz(t, &dl, 7, KEY_BACKSPACE, 0) == 1 && dl == 1 && strcmp(t, "z") == 0); /* ó: both bytes */
        EXPECT(k1_pole_klawisz(t, &dl, 7, KEY_BACKSPACE, 0) == 1 && dl == 0 && t[0] == '\0');
        EXPECT(k1_pole_klawisz(t, &dl, 7, KEY_BACKSPACE, 0) == 1 && dl == 0); /* empty: stays empty */
        /* 0.11.0 step 5: pasted text — whole characters while they fit, new lines and tabs as spaces, \r skipped */
        k1_pole_wklej(t, &dl, 7, "a\r\nż\tb", 7);
        EXPECT(dl == 6 && strcmp(t, "a ż b") == 0);
        k1_pole_wklej(t, &dl, 7, "żż", 4);
        EXPECT(dl == 6 && strcmp(t, "a ż b") == 0); /* "ż" (2 B) does not fit in 7 any more */
    }
    EXPECT(k1_utf8("\xff", 1, &k) == 1 && k == 0xfffd);
    EXPECT(k1_utf8("\xc0\x80", 2, &k) == 1 && k == 0xfffd);     /* overlong */
    EXPECT(k1_utf8("\xed\xa0\x80", 3, &k) == 1 && k == 0xfffd); /* surrogate */
    EXPECT(k1_utf8("\xe2\x82", 2, &k) == 1 && k == 0xfffd);     /* truncated */
    EXPECT(k1_utf8("", 0, &k) == 1 && k == 0xfffd);
    EXPECT(k1_utf8_zapisz(0x105, b, 4) == 2 && memcmp(b, "\xc4\x85", 2) == 0);
    EXPECT(k1_utf8_zapisz(0x105, b, 1) == 0);
    EXPECT(k1_utf8_zapisz(0xd800, b, 4) == 0);
}

static void t_rysowanie(void)
{
    static uint32_t px[64 * 32], a[64 * 32];
    struct k1_obraz o = { px, 64, 32, 64 }, jeden = { px, 1, 1, 1 };
    int v;
    EXPECT(k1_tekst_szer(K1_CZ_TEKST, "") == 0);
    EXPECT(k1_tekst_szer(K1_CZ_TEKST, "Zażółć gęślą jaźń") > 100);
    EXPECT(k1_tekst_szer(K1_CZ_ZEGAR, "12:34") > 100);
    EXPECT(k1_tekst(&o, K1_CZ_TEKST, -30, 5, "Długi tekst, który nie mieści się", 0xffffffff, 50) <= 50);
    k1_tekst(&o, K1_CZ_TYTUL, 60, 40, "\xff\xfe zły UTF-8", 0xffffffff, 0);
    k1_zaokraglony(&o, -10, -10, 200, 100, 12, k1_kolor(0x123456, 128));
    k1_obrys(&o, 50, 20, 30, 30, 40, 1, 0xff000000u);
    k1_kreska(&o, -100, -100, 200, 200, 3, 0xffffffff);
    k1_cien(&o, 10, 10, 40, 10, 8, 4, 16, 60);
    k1_cien(&o, 10, 10, 0, 10, 8, 4, 16, 60);
    for (v = 1; v <= K1_IK_EKRAN; v++)
        k1_ikona(&o, (enum k1_ikona)v, 50, 20, 24, 0xffffffff);
    k1_ikona(&o, (enum k1_ikona)99, 0, 0, 24, 0xffffffff);
    k1_rysuj_znak(&o, 60, 30, 26);
    k1_wyczysc(&jeden, 0);
    k1_tekst(&jeden, K1_CZ_MALA, 0, 0, "Ą", 0xffffffff, 0);
    EXPECT(k1_kolor(0xffffff, 0) == 0 && k1_kolor(0xff8000, 255) == 0xffff8000u && (k1_kolor(0xffffff, 300) >> 24) == 255);
    /* wallpapers: every variant, odd and tiny sizes, deterministic */
    for (v = -1; v <= K1_TAPETY; v++) {
        struct k1_obraz t = { a, 13, 7, 13 }, t1 = { px, 13, 7, 13 };
        k1_rysuj_tlo(&t, v);
        k1_rysuj_tlo(&t1, v);
        EXPECT(memcmp(a, px, 13 * 7 * sizeof(uint32_t)) == 0);
    }
    {
        struct k1_obraz t = { a, 1, 1, 1 };
        k1_rysuj_tlo(&t, 0);
    }
    /* composition clipping: a source partly outside the destination */
    {
        struct k1_obraz d = { px, 64, 32, 64 }, s = { a, 13, 7, 13 };
        k1_skladaj(&d, &s, -5, -3, 0, 0, 64, 32);
        k1_skladaj(&d, &s, 60, 30, 0, 0, 64, 32);
        k1_skladaj(&d, &s, 10, 10, 12, 12, 2, 2);
        k1_skladaj(&d, &s, 1000, 1000, 0, 0, 64, 32);
    }
}

/* 0.8.5 step 2: rounded boxes skip the distance inside (k1_rysuj.c, wnetrze) — the picture must stay the same to the bit.
 * The reference: the per-pixel way of 0.8.3, copied here. */
static uint32_t ref_mieszaj(uint32_t dst, uint32_t src, uint32_t cov)
{
    uint32_t sa = ((src >> 24) * cov) >> 8, ia = 255 - sa;
    uint32_t a = sa + (((dst >> 24) * ia + 127) / 255);
    uint32_t r = ((((src >> 16) & 0xff) * cov) >> 8) + ((((dst >> 16) & 0xff) * ia + 127) / 255);
    uint32_t g = ((((src >> 8) & 0xff) * cov) >> 8) + ((((dst >> 8) & 0xff) * ia + 127) / 255);
    uint32_t b = (((src & 0xff) * cov) >> 8) + (((dst & 0xff) * ia + 127) / 255);
    return ((a > 255 ? 255 : a) << 24) | ((r > 255 ? 255 : r) << 16) | ((g > 255 ? 255 : g) << 8) | (b > 255 ? 255 : b);
}

static void ref_box(uint32_t *px, int32_t W, int32_t H, float x, float y, float w, float h, float r, float g, uint32_t kolor)
{
    float cx = x + w / 2, cy = y + h / 2;
    r = r < 0 ? 0 : (r > fminf(w, h) / 2 ? fminf(w, h) / 2 : r);
    for (int32_t j = 0; j < H; j++)
        for (int32_t i = 0; i < W; i++) {
            float qx = fabsf((float)i + 0.5f - cx) - w / 2 + r, qy = fabsf((float)j + 0.5f - cy) - h / 2 + r;
            float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0, d = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.0f) - r, v;
            if (i < (int32_t)floorf(x - 1) || j < (int32_t)floorf(y - 1) || i >= (int32_t)ceilf(x + w + 1) ||
                j >= (int32_t)ceilf(y + h + 1))
                continue;
            if (g > 0)
                d = fabsf(d + g / 2) - g / 2;
            v = 0.5f - d;
            v = v < 0 ? 0 : (v > 1 ? 1 : v);
            if ((uint32_t)(v * 256.0f))
                px[j * W + i] = ref_mieszaj(px[j * W + i], kolor, (uint32_t)(v * 256.0f));
        }
}

/* 0.24.0 (#71): a triangle — the same colour everywhere inside (no stripes of rows), soft only along the edges, nothing
 * outside; either winding; in a scale too. */
static void t_trojkat(void)
{
    static uint32_t px[48 * 48];
    struct k1_obraz o = { px, 48, 48, 48 };
    for (int nawijanie = 0; nawijanie < 2; nawijanie++) {
        int pelne = 0, czesciowe = 0, zle = 0;
        k1_wyczysc(&o, 0);
        if (nawijanie == 0)
            k1_trojkat(&o, 10, 6, 10, 40, 38, 23, 0xffffffffu);
        else
            k1_trojkat(&o, 38, 23, 10, 40, 10, 6, 0xffffffffu);
        for (int y = 0; y < 48; y++)
            for (int x = 0; x < 48; x++) {
                uint32_t a = px[y * 48 + x] >> 24;
                pelne += a == 255;
                czesciowe += a > 0 && a < 255;
                zle += a > 0 && (x < 9 || x > 39 || y < 5 || y > 41);
            }
        EXPECT(px[23 * 48 + 20] == 0xffffffffu && px[12 * 48 + 12] == 0xffffffffu); /* inside: whole */
        EXPECT(px[23 * 48 + 5] == 0 && px[4 * 48 + 20] == 0);                        /* outside: nothing */
        EXPECT(zle == 0 && pelne > 350 && czesciowe > 20 && czesciowe < 140);        /* the edges only are soft */
        for (int y = 10; y < 36; y++)                                                  /* a column inside: no stripes */
            EXPECT(px[y * 48 + 14] == 0xffffffffu);
    }
}

static void t_zaokraglone(void)
{
    static uint32_t a[97 * 61], b[97 * 61];
    struct k1_obraz o = { a, 97, 61, 97 };
    int zle = 0;
    srand(7);
    for (int n = 0; n < 400; n++) {
        float x = (float)(rand() % 1200) / 10.0f - 20, y = (float)(rand() % 800) / 10.0f - 10;
        float w = (float)(rand() % 1100) / 10.0f, h = (float)(rand() % 700) / 10.0f, r = (float)(rand() % 300) / 10.0f;
        float g = n % 3 == 0 ? (float)(rand() % 30) / 10.0f + 0.5f : 0;
        uint32_t kolor = k1_kolor((uint32_t)rand() & 0xffffffu, n % 2 ? 255u : (uint32_t)(rand() % 256));
        for (int i = 0; i < 97 * 61; i++)
            a[i] = b[i] = 0xff000000u | ((uint32_t)i * 2654435761u >> 8);
        if (g > 0)
            k1_obrys(&o, x, y, w, h, r, g, kolor);
        else
            k1_zaokraglony(&o, x, y, w, h, r, kolor);
        ref_box(b, 97, 61, x, y, w, h, r, g, kolor);
        zle += memcmp(a, b, sizeof a) != 0;
    }
    EXPECT(zle == 0);
    memset(a, 0, sizeof a);
    memset(b, 0, sizeof b);
    k1_kolo(&o, 48, 30, 20, 0xff102030u); /* a circle: a box with r = half the side */
    ref_box(b, 97, 61, 28, 10, 40, 40, 20, 0, 0xff102030u);
    EXPECT(memcmp(a, b, sizeof a) == 0);
}

static void t_okno(void)
{
    const char *const et[] = { "A", "B", "C" };
    int32_t r = 0;
    int i, n = 0;
    /* scrolling (0.10.0 step 4): a notch is 3 rows; a touchpad's small parts add up; a turn drops what waited */
    EXPECT(k1_przewin_wiersze(&r, K1_PRZEWIN_ZABEK) == K1_WIERSZE_NA_ZABEK && r == 0);
    EXPECT(k1_przewin_wiersze(&r, -2 * K1_PRZEWIN_ZABEK) == -2 * K1_WIERSZE_NA_ZABEK);
    for (i = 0; i < 45; i++)
        n += k1_przewin_wiersze(&r, 10); /* 450 parts of a notch: 11 rows and a part */
    EXPECT(n == 11 && r > 0);
    EXPECT(k1_przewin_wiersze(&r, -10) == 0 && r < 0); /* the turn: the 30 that waited are gone */
    EXPECT(k1_przewin_wiersze(&r, K1_PRZEWIN_MAKS) == 64 * K1_WIERSZE_NA_ZABEK);
    EXPECT(k1_trafienie_ramki(400, 300, 10, 10) == K1_TR_TYTUL);
    EXPECT(k1_trafienie_ramki(400, 300, 10, K1_OKNO_TYTUL) == K1_TR_TRESC);
    EXPECT(k1_trafienie_ramki(400, 300, 400 - 8 - 14, 22) == K1_TR_ZAMKNIJ);
    EXPECT(k1_trafienie_ramki(400, 300, 400 - 8 - 28 - 4 - 14, 22) == K1_TR_MINIMALIZUJ);
    EXPECT(k1_trafienie_ramki(400, 300, -1, 10) == K1_TR_BRAK && k1_trafienie_ramki(400, 300, 10, 300) == K1_TR_BRAK);
    EXPECT(k1_segment_trafienie(0, 0, 308, 36, 3, 5, 10) == 0);
    EXPECT(k1_segment_trafienie(0, 0, 308, 36, 3, 303, 10) == 2);
    EXPECT(k1_segment_trafienie(0, 0, 308, 36, 3, 150, 40) == -1);
    EXPECT(k1_segment_trafienie(0, 0, 308, 36, 0, 150, 10) == -1);
    EXPECT(k1_motyw(0) != k1_motyw(1) && k1_motyw(7) == k1_motyw(1));
    {
        static uint32_t px[200 * 100];
        struct k1_obraz o = { px, 200, 100, 200 };
        k1_ramka_okna(&o, k1_motyw(0), "Bardzo długi tytuł okna, który się nie zmieści", 1, K1_TR_ZAMKNIJ);
        k1_segment(&o, k1_motyw(1), 0, 50, 200, 36, et, 3, 1, 2);
        k1_przelacznik(&o, k1_motyw(0), 190, 90, 1, 0);
        EXPECT((px[0] >> 24) == 0 && (px[100 * 50] >> 24) == 255); /* rounded corner transparent, middle opaque */
    }
}

/* 0.9.1: the Wi-Fi fan — more bars cover more of it, nothing outside its square, faint part under the bars. */
static void t_wachlarz(void)
{
    static uint32_t px[32 * 32];
    struct k1_obraz o = { px, 32, 32, 32 };
    int poziom, pop = -1, i;
    for (poziom = 0; poziom <= 4; poziom++) {
        int jasne = 0;
        memset(px, 0, sizeof px);
        k1_wachlarz(&o, 8, 8, 16, poziom, 0xffffff, 0, 255);
        for (i = 0; i < 32 * 32; i++) {
            jasne += (px[i] >> 24) > 128;
            if ((px[i] >> 24) != 0 && (i % 32 < 7 || i % 32 > 25 || i / 32 < 7 || i / 32 > 23))
                jasne = -1000; /* outside the square of the icon */
        }
        EXPECT(poziom == 0 ? jasne == 0 : jasne > pop);
        pop = jasne;
    }
    memset(px, 0, sizeof px);
    k1_wachlarz(&o, 8, 8, 16, 0, 0xffffff, 60, 255);
    EXPECT((px[16 * 32 + 16] >> 24) > 50 && (px[16 * 32 + 16] >> 24) < 70); /* the faint fan in the middle */
    k1_wachlarz(&o, -40, -40, 16, 4, 0xffffff, 60, 255);                  /* off the image: no harm (ASan) */
    k1_wachlarz(&o, 30, 30, 64, 4, 0xffffff, 60, 255);
}

/* 0.11.8 step 1: a part of an image — drawing into it never touches the rest; the faded edge of a scrolled list */
static void t_wycinek(void)
{
    static uint32_t px[40 * 30];
    struct k1_obraz o = { px, 40, 30, 40 }, w;
    const uint32_t tlo = k1_kolor(0xfaf9f6, 240), tusz = k1_kolor(0x1f1e1c, 255);
    int poza = 0, w_srodku = 0;
    k1_wyczysc(&o, 0);
    w = k1_wycinek(&o, 10, 5, 20, 12);
    EXPECT(w.szer == 20 && w.wys == 12 && w.krok == 40 && w.px == px + 5 * 40 + 10);
    k1_prostokat(&w, -50, -50, 200, 200, tusz);              /* far bigger than the part */
    k1_tekst(&w, K1_CZ_TEKST, -3, 30, "Zegar", tusz, 0);       /* a row half below it */
    k1_zaokraglony(&w, 15, -8, 30, 30, 6, tusz);
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 40; x++) {
            int srodek = x >= 10 && x < 30 && y >= 5 && y < 17;
            if (!srodek && px[y * 40 + x] != 0)
                poza++;
            if (srodek && px[y * 40 + x] == tusz)
                w_srodku++;
        }
    EXPECT(poza == 0 && w_srodku == 20 * 12);
    w = k1_wycinek(&o, 30, 25, 50, 50); /* clipped to the image */
    EXPECT(w.szer == 10 && w.wys == 5);
    w = k1_wycinek(&o, 41, 0, 5, 5);
    EXPECT(w.szer == 0 && w.wys == 0);
    w = k1_wycinek(&o, 0, 0, 0, 7);
    EXPECT(w.szer == 0 && w.wys == 0);
    k1_wyczysc(&w, tusz); /* an empty part: nothing happens */
    k1_zanik(&w, tlo, 1, 1, 4);
    /* fading: the edge row becomes the background, `pas` rows in keep their pixels, between — between */
    k1_wyczysc(&o, tusz);
    k1_zanik(&o, tlo, 1, 0, 8);
    EXPECT(px[0] == tlo && px[39] == tlo);
    EXPECT(px[8 * 40] == tusz && px[29 * 40] == tusz);
    EXPECT((px[4 * 40] & 0xff) > (tusz & 0xff) && (px[4 * 40] & 0xff) < (tlo & 0xff));
    EXPECT((px[2 * 40] & 0xff) > (px[5 * 40] & 0xff)); /* closer to the edge, closer to the background */
    k1_wyczysc(&o, tusz);
    k1_zanik(&o, tlo, 0, 1, 8);
    EXPECT(px[29 * 40 + 5] == tlo && px[21 * 40] == tusz && px[0] == tusz);
    k1_wyczysc(&o, tusz);
    k1_zanik(&o, tlo, 1, 1, 0); /* no band: nothing */
    EXPECT(px[0] == tusz && px[29 * 40] == tusz);
}

/* 0.21.0 step 2 (ADR 0089): the interface scale. Every drawing function takes interface px and draws screen px; at
 * 100 % nothing changes (t_zaokraglone and the reference screenshots pin that), at 75–150 % the shapes keep their
 * edges together, lines stay visible, text keeps to its width. */
static const int SKALE[] = { 75, 100, 125, 150 };

/* The bounding box of the pixels that differ from `tlo`; 0 when none. */
static int ramka_rysunku(const struct k1_obraz *o, uint32_t tlo, uint32_t *x1, uint32_t *y1)
{
    uint32_t x, y;
    int jest = 0;
    *x1 = *y1 = 0;
    for (y = 0; y < o->wys; y++)
        for (x = 0; x < o->szer; x++)
            if (o->px[y * o->krok + x] != tlo) {
                jest = 1;
                *x1 = x + 1 > *x1 ? x + 1 : *x1;
                *y1 = y + 1 > *y1 ? y + 1 : *y1;
            }
    return jest;
}

static void t_skala_liczby(void)
{
    int32_t v;
    EXPECT(k1_skala() == 100 && k1_skala_nr() == K1_SKALA_100);
    EXPECT(k1_skala_ustaw(110) == -1 && k1_skala() == 100);
    EXPECT(k1_skala_ustaw(0) == -1 && k1_skala_ustaw(200) == -1 && k1_skala() == 100);
    EXPECT(k1_skala_nr_z(75) == K1_SKALA_75 && k1_skala_nr_z(150) == K1_SKALA_150 && k1_skala_nr_z(110) == -1);
    for (v = -1000; v <= 1000; v++)
        EXPECT(k1_na_ekran(v) == v && k1_na_interfejs(v) == v);
    EXPECT(k1_skala_ustaw(75) == 0 && k1_na_ekran(4) == 3 && k1_na_ekran(36) == 27 && k1_na_ekran(1) == 1);
    EXPECT(k1_skala_ustaw(125) == 0 && k1_na_ekran(4) == 5 && k1_na_ekran(36) == 45 && k1_na_ekran(-4) == -5);
    EXPECT(k1_skala_ustaw(150) == 0 && k1_na_ekran(4) == 6 && k1_na_ekran(36) == 54 && k1_na_ekran_f(3.0f) == 4.5f);
    /* screen → interface → screen: a pointer at a drawn edge lands on that edge (scales of 100 % and more) */
    for (v = -500; v <= 2000; v++) {
        EXPECT(k1_skala_ustaw(125) == 0 && k1_na_interfejs(k1_na_ekran(v)) == v);
        EXPECT(k1_skala_ustaw(150) == 0 && k1_na_interfejs(k1_na_ekran(v)) == v);
    }
    EXPECT(k1_skala_ustaw(100) == 0);
}

/* Screen → interface at every scale: a length covers what it was measured on, a pointer lands on the interface pixel
 * the drawing put under it, and stays inside the surface. */
static void t_skala_punkty(void)
{
    size_t s;
    int32_t v, d, p;
    for (s = 0; s < sizeof SKALE / sizeof SKALE[0]; s++) {
        EXPECT(k1_skala_ustaw(SKALE[s]) == 0);
        for (v = -300; v <= 3000; v++) {
            d = k1_na_interfejs(v);
            /* the shortest interface length that covers v screen px */
            EXPECT(k1_na_ekran(d) >= v && k1_na_ekran(d - 1) < v);
            /* pixel v is drawn by interface pixel p: na_ekran(p) <= v < na_ekran(p + 1) */
            p = k1_punkt_interfejsu(v);
            EXPECT(k1_na_ekran(p) <= v && v < k1_na_ekran(p + 1));
        }
        /* a surface of screen width W has interface width na_interfejs(W): its first and last pixel stay inside */
        for (v = 1; v <= 3000; v++) {
            EXPECT(k1_punkt_interfejsu(0) == 0);
            EXPECT(k1_punkt_interfejsu(v - 1) < k1_na_interfejs(v));
        }
    }
    EXPECT(k1_skala_ustaw(150) == 0 && k1_punkt_interfejsu(1) == 0 && k1_punkt_interfejsu(2) == 1);
    EXPECT(k1_skala_ustaw(75) == 0 && k1_na_interfejs(3) == 4 && k1_punkt_interfejsu(2) == 3);
    EXPECT(k1_skala_ustaw(100) == 0);
}

/* Rectangles side by side: every screen pixel of their row covered exactly once (half-transparent: twice is lighter). */
static void t_skala_krawedzie(void)
{
    static uint32_t px[400 * 8];
    struct k1_obraz o = { px, 400, 8, 400 };
    const uint32_t polowa = k1_kolor(0xffffff, 128);
    int32_t x = 3, w;
    uint32_t i, raz, *wiersz;
    k1_wyczysc(&o, 0xff000000u);
    for (w = 1; x + w <= 250; w = w % 7 + 1) {
        k1_prostokat(&o, x, 1, w, 2, polowa);
        x += w;
    }
    wiersz = px + (uint32_t)k1_na_ekran(1) * 400;
    raz = wiersz[k1_na_ekran(3)];
    EXPECT(raz != 0xff000000u);
    for (i = (uint32_t)k1_na_ekran(3); i < (uint32_t)k1_na_ekran(x); i++)
        EXPECT(wiersz[i] == raz);
    EXPECT(wiersz[k1_na_ekran(3) - 1] == 0xff000000u && wiersz[k1_na_ekran(x)] == 0xff000000u);
}

static void t_skala_ksztalty(void)
{
    static uint32_t px[160 * 120];
    struct k1_obraz o = { px, 160, 120, 160 };
    uint32_t x1, y1, i;
    int jest;
    /* a 1 px line and a 1 px outline stay at least 1 screen px, also at 75 % */
    k1_wyczysc(&o, 0);
    k1_prostokat(&o, 10, 10, 40, 1, 0xffffffffu);
    EXPECT(ramka_rysunku(&o, 0, &x1, &y1) && y1 > (uint32_t)k1_na_ekran(10));
    k1_wyczysc(&o, 0);
    k1_obrys(&o, 10, 10, 40, 30, 0, 1, 0xffffffffu);
    EXPECT(px[(uint32_t)k1_na_ekran(20) * 160 + (uint32_t)k1_na_ekran(10)] != 0); /* the left side */
    EXPECT(px[(uint32_t)k1_na_ekran(25) * 160 + (uint32_t)k1_na_ekran(30)] == 0); /* inside stays empty */
    k1_wyczysc(&o, 0);
    k1_kreska(&o, 10, 50, 90, 50, 1, 0xffffffffu);
    EXPECT(ramka_rysunku(&o, 0, &x1, &y1));
    /* an icon of 24 interface px fills about 24 · s screen px, never more than its box */
    k1_wyczysc(&o, 0);
    for (i = 1; i <= K1_IK_EKRAN; i++)
        k1_ikona(&o, (enum k1_ikona)i, 0, 0, 24, 0xffffffffu);
    jest = ramka_rysunku(&o, 0, &x1, &y1);
    EXPECT(jest && x1 <= (uint32_t)k1_na_ekran(24) + 1 && y1 <= (uint32_t)k1_na_ekran(24) + 1);
    EXPECT(x1 + 2 >= (uint32_t)k1_na_ekran(22) && y1 + 2 >= (uint32_t)k1_na_ekran(22));
    /* the mark K1 and a circle: centred where asked */
    k1_wyczysc(&o, 0);
    k1_kolo(&o, 40, 40, 10, 0xffffffffu);
    EXPECT(ramka_rysunku(&o, 0, &x1, &y1) && x1 <= (uint32_t)k1_na_ekran(50) + 1 && x1 + 1 >= (uint32_t)k1_na_ekran(50));
    k1_rysuj_znak(&o, 60, 60, 26);
    k1_cien(&o, 10, 10, 40, 10, 8, 4, 16, 60);
    k1_zaokraglony(&o, -10, -10, 200, 100, 12, k1_kolor(0x123456, 128));
}

static void t_skala_tekst(void)
{
    static const char *const teksty[] = { "Zażółć gęślą jaźń", "Przeglądarka", "Wyłącz komputer", "12:34", "Ą" };
    static uint32_t px[600 * 120];
    struct k1_obraz o = { px, 600, 120, 600 };
    int32_t szer100[K1_CZ_LICZBA][5], w, z;
    size_t s, t;
    int cz;
    EXPECT(k1_skala_ustaw(100) == 0);
    for (cz = 0; cz < K1_CZ_LICZBA; cz++)
        for (t = 0; t < 5; t++)
            szer100[cz][t] = k1_tekst_szer((enum k1_cz)cz, teksty[t]);
    for (s = 0; s < sizeof SKALE / sizeof SKALE[0]; s++) {
        EXPECT(k1_skala_ustaw(SKALE[s]) == 0);
        /* a text as wide in interface px at every scale as at 100 % (the advances are scaled from 100 %, 0.21.0):
         * what fits at 100 % fits at 150 % — "Przeglądarka" under a desktop icon */
        for (cz = 0; cz < K1_CZ_LICZBA; cz++)
            for (t = 0; t < 5; t++) {
                w = k1_tekst_szer((enum k1_cz)cz, teksty[t]);
                EXPECT(w >= szer100[cz][t] - 1 && w <= szer100[cz][t] + 1);
            }
        for (t = 0; t < 5; t++) {
            w = k1_tekst_szer(K1_CZ_TEKST, teksty[t]);
            /* what k1_tekst draws is what k1_tekst_szer measured */
            k1_wyczysc(&o, 0);
            z = k1_tekst(&o, K1_CZ_TEKST, 4, 4, teksty[t], 0xffffffffu, 0);
            EXPECT(z == w);
            /* never wider than allowed, at any width */
            for (z = 1; z <= w + 2; z += 3)
                EXPECT(k1_tekst(&o, K1_CZ_TEKST, 4, 40, teksty[t], 0xffffffffu, z) <= z);
        }
        EXPECT(k1_tekst_szer(K1_CZ_ZEGAR, "12:34") > 100);
        k1_tekst(&o, K1_CZ_TYTUL, 580, 100, "Za brzegiem", 0xffffffffu, 0);
    }
    EXPECT(k1_skala_ustaw(100) == 0);
}

static void t_skala(void)
{
    static uint32_t kursor[K1_KURSOR_MAKS_SZER * K1_KURSOR_MAKS_WYS];
    struct k1_kursor_wymiary k;
    size_t s;
    int w;
    t_skala_liczby();
    t_skala_punkty();
    for (s = 0; s < sizeof SKALE / sizeof SKALE[0]; s++) {
        EXPECT(k1_skala_ustaw(SKALE[s]) == 0);
        t_skala_krawedzie();
        t_skala_ksztalty();
        k = k1_kursor_wymiary();
        EXPECT(k.szer == (uint32_t)k1_na_ekran(K1_KURSOR_SZER) && k.wys == (uint32_t)k1_na_ekran(K1_KURSOR_WYS));
        EXPECT(k.szer <= K1_KURSOR_MAKS_SZER && k.wys <= K1_KURSOR_MAKS_WYS && k.hot_x == k1_na_ekran(K1_KURSOR_HOT_X));
        k1_rysuj_kursor(kursor, 0);
        k1_rysuj_kursor(kursor, 1);
        for (w = K1_KURSOR_POZIOMO; w <= K1_KURSOR_UKOS_PG; w++)
            k1_rysuj_kursor_rozmiar(kursor, w);
    }
    EXPECT(k1_skala_ustaw(150) == 0);
    k = k1_kursor_wymiary();
    EXPECT(k.szer == 36 && k.wys == 48 && k.hot_x == 3 && k.srod_x == 18 && k.srod_y == 24);
    t_skala_tekst();
    EXPECT(k1_skala_ustaw(100) == 0 && k1_skala() == 100);
}

int main(void)
{
    t_wachlarz();
    t_czas();
    t_miasta();
    t_klawiatura();
    t_utf8();
    t_rysowanie();
    t_zaokraglone();
    t_trojkat();
    t_okno();
    t_wycinek();
    t_skala();
    return K1_TEST_KONIEC("test_przybornik");
}
