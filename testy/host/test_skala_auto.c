/* Host test of the automatic interface scale (src/wspolne/k1_skala_auto.c, ADR 0089): real screens with their
 * EDID sizes, the fallback without a credible size, the step down to 1280 × 720 interface px, the density. */
#include <stddef.h>
#include <stdint.h>

#include "k1_skala_auto.h"
#include "k1_test_host.h"

struct ekran {
    uint32_t szer, wys, mm_szer, mm_wys;
    int procent;
    uint32_t ppi; /* 0: no credible size */
};

static const struct ekran EKRANY[] = {
    /* laptops the owner tests on */
    { 1366, 768, 344, 194, 100, 101 },  /* IdeaPad 110-15ISK, 15.6″ — the measure of 100 % */
    { 1366, 768, 277, 156, 100, 125 },  /* ThinkPad X230, 12.5″ */
    { 2560, 1600, 302, 189, 150, 215 }, /* Zephyrus G14 2022, 14″ 16:10 */
    { 1920, 1200, 302, 189, 125, 161 }, /* the same panel at a lower mode */
    /* other common screens */
    { 1920, 1080, 344, 194, 125, 142 }, /* 15.6″ Full HD */
    { 1920, 1080, 309, 174, 125, 158 }, /* 14″ Full HD */
    { 3840, 2160, 344, 194, 150, 284 }, /* 15.6″ 4K */
    { 1920, 1080, 527, 296, 100, 93 },  /* 24″ Full HD */
    { 2560, 1440, 597, 336, 100, 109 }, /* 27″ 1440p */
    { 3840, 2160, 597, 336, 125, 163 }, /* 27″ 4K */
    { 3840, 2160, 1439, 809, 100, 68 }, /* 65″ television */
    { 1280, 800, 325, 203, 100, 100 },  /* QEMU (its EDID: 100 dpi) */
    { 1280, 720, 155, 87, 100, 210 },   /* small dense screen: 150 % would leave less than 1280 × 720 */
    { 1600, 900, 155, 87, 125, 262 },   /* 150 % would leave less; 125 % leaves exactly 1280 × 720 */
    /* without a credible size: the height stands in (√(wys / 768)) */
    { 1920, 1080, 0, 0, 125, 0 },       /* projector without a size */
    { 3840, 2160, 0, 0, 150, 0 },       /* 4K without a size */
    { 1366, 768, 0, 0, 100, 0 },        /* laptop without a size */
    { 1920, 1080, 16, 9, 125, 0 },      /* EDID aspect-only code */
    { 1920, 1080, 2500, 1406, 125, 0 }, /* more than 2 m */
    { 1920, 1080, 340, 270, 125, 0 },   /* proportions that disagree with the pixels */
    { 1920, 1080, 99, 56, 125, 0 },     /* less than 10 cm across */
};

static void t_ekrany(void)
{
    size_t i;
    for (i = 0; i < sizeof EKRANY / sizeof EKRANY[0]; i++) {
        const struct ekran *e = &EKRANY[i];
        uint32_t ppi = 12345;
        int p = k1_skala_auto(e->szer, e->wys, e->mm_szer, e->mm_wys, &ppi);
        if (p != e->procent || ppi != e->ppi)
            fprintf(stderr, "ekran %zu: %u×%u %u×%u mm → %d %% (%u ppi), oczekiwane %d %% (%u ppi)\n", i, e->szer,
                    e->wys, e->mm_szer, e->mm_wys, p, ppi, e->procent, e->ppi);
        EXPECT(p == e->procent);
        EXPECT(ppi == e->ppi);
    }
}

static void t_granice(void)
{
    uint32_t ppi = 7;
    int p;
    /* no screen at all */
    EXPECT(k1_skala_auto(0, 0, 0, 0, &ppi) == 100 && ppi == 0);
    EXPECT(k1_skala_auto(1920, 0, 344, 194, NULL) == 100);
    /* the density is optional */
    EXPECT(k1_skala_auto(2560, 1600, 302, 189, NULL) == 150);
    /* never 75 % and never more than 150 %, whatever the density */
    for (p = 1; p <= 4000; p += 7) {
        int s = k1_skala_auto(7680, 4320, (uint32_t)p, (uint32_t)p * 9 / 16, NULL);
        EXPECT(s == 100 || s == 125 || s == 150);
    }
    /* thresholds of √r at 1.125 and 1.375: r = 81/64 and 121/64 of 100 ppi (126.56 and 189.06 ppi) */
    EXPECT(k1_skala_auto(2530, 1424, 508, 286, NULL) == 100); /* 126.5 ppi: just below */
    EXPECT(k1_skala_auto(2540, 1428, 508, 286, NULL) == 125); /* 127.0 ppi */
    EXPECT(k1_skala_auto(3780, 2126, 508, 286, NULL) == 125); /* 189.0 ppi */
    EXPECT(k1_skala_auto(3800, 2138, 508, 286, NULL) == 150); /* 190.0 ppi */
    /* without a size: the same thresholds on the height (972 and 1452 px) */
    EXPECT(k1_skala_auto(2000, 971, 0, 0, NULL) == 100);
    EXPECT(k1_skala_auto(2000, 972, 0, 0, NULL) == 125);
    EXPECT(k1_skala_auto(3000, 1451, 0, 0, NULL) == 125);
    EXPECT(k1_skala_auto(3000, 1452, 0, 0, NULL) == 150);
    /* the step down keeps at least 1280 × 720 interface px */
    EXPECT(k1_skala_auto(1919, 1080, 0, 0, NULL) == 125);  /* 1535 × 864 */
    EXPECT(k1_skala_auto(1599, 1080, 0, 0, NULL) == 100);  /* 1279 × 864 at 125 % — too narrow */
    EXPECT(k1_skala_auto(2560, 1079, 302, 127, NULL) == 125); /* 150 % would give 719 px of height */
    /* huge numbers do not overflow */
    EXPECT(k1_skala_auto(UINT32_MAX, UINT32_MAX, 2000, 2000, &ppi) == 150);
    EXPECT(k1_skala_auto(UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, &ppi) == 150 && ppi == 0);
}

int main(void)
{
    t_ekrany();
    t_granice();
    return K1_TEST_KONIEC("test_skala_auto");
}
