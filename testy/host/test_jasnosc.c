/* Host test of the screen's brightness rules (src/wspolne/k1_jasnosc.c, 0.23.0, ADR 0092): which backlight, the level
 * of a percent and back, the steps of the brightness keys. Checks behaviour, never the formulas. */
#include <stdint.h>

#include "k1_jasnosc.h"
#include "k1_komunikat.h"
#include "k1_test_host.h"

static void rodzaje(void)
{
    EXPECT(k1_podsw_rodzaj("firmware\n") == K1_PODSW_FIRMWARE);
    EXPECT(k1_podsw_rodzaj("platform") == K1_PODSW_PLATFORM);
    EXPECT(k1_podsw_rodzaj("raw\n") == K1_PODSW_RAW);
    EXPECT(k1_podsw_rodzaj("") == K1_PODSW_NIEZNANY);
    EXPECT(k1_podsw_rodzaj("rawx") == K1_PODSW_NIEZNANY);
    EXPECT(k1_podsw_rodzaj("ra") == K1_PODSW_NIEZNANY);
    EXPECT(k1_podsw_rodzaj("Firmware") == K1_PODSW_NIEZNANY);
}

static void wybor(void)
{
    /* the first known one is taken; an unknown one never */
    EXPECT(k1_podsw_lepszy(K1_PODSW_RAW, "intel_backlight", K1_PODSW_NIEZNANY, ""));
    EXPECT(!k1_podsw_lepszy(K1_PODSW_NIEZNANY, "x", K1_PODSW_NIEZNANY, ""));
    EXPECT(!k1_podsw_lepszy(K1_PODSW_NIEZNANY, "a", K1_PODSW_RAW, "b"));
    /* ThinkPad X230: acpi_video0 (firmware) before intel_backlight (raw), whichever comes first */
    EXPECT(k1_podsw_lepszy(K1_PODSW_FIRMWARE, "acpi_video0", K1_PODSW_RAW, "intel_backlight"));
    EXPECT(!k1_podsw_lepszy(K1_PODSW_RAW, "intel_backlight", K1_PODSW_FIRMWARE, "acpi_video0"));
    /* a laptop's own driver (platform) before the card's (raw), after the firmware's */
    EXPECT(k1_podsw_lepszy(K1_PODSW_PLATFORM, "ideapad", K1_PODSW_RAW, "amdgpu_bl1"));
    EXPECT(!k1_podsw_lepszy(K1_PODSW_PLATFORM, "ideapad", K1_PODSW_FIRMWARE, "acpi_video0"));
    /* the same kind: the smaller name, so every start picks the same one (Zephyrus G14: amdgpu_bl1 and amdgpu_bl2) */
    EXPECT(k1_podsw_lepszy(K1_PODSW_RAW, "amdgpu_bl1", K1_PODSW_RAW, "amdgpu_bl2"));
    EXPECT(!k1_podsw_lepszy(K1_PODSW_RAW, "amdgpu_bl2", K1_PODSW_RAW, "amdgpu_bl1"));
    EXPECT(!k1_podsw_lepszy(K1_PODSW_RAW, "amdgpu_bl1", K1_PODSW_RAW, "amdgpu_bl1"));
}

static void poziomy(void)
{
    static const int32_t MAKSY[] = { 1, 7, 15, 100, 255, 937, 4882, 65535, 96000, K1_PODSW_MAKS };
    unsigned i;
    int32_t p;
    for (i = 0; i < sizeof MAKSY / sizeof MAKSY[0]; i++) {
        int32_t m = MAKSY[i], poprz = 0;
        EXPECT(k1_jasnosc_poziom(100, m) == m);         /* 100 %: the highest level */
        EXPECT(k1_jasnosc_poziom(K1_JASNOSC_MIN, m) >= 1); /* never a dark screen */
        for (p = K1_JASNOSC_MIN; p <= 100; p++) {
            int32_t poz = k1_jasnosc_poziom(p, m);
            EXPECT(poz >= 1 && poz <= m && poz >= poprz); /* in range, never down as the percent goes up */
            poprz = poz;
            if (m >= 100) /* enough levels: the percent comes back as it was */
                EXPECT(k1_jasnosc_procent(poz, m) == p);
        }
        EXPECT(k1_jasnosc_procent(0, m) == K1_JASNOSC_MIN); /* the firmware left it dark: shown as the lowest */
        EXPECT(k1_jasnosc_procent(m, m) == 100);
    }
    /* out of range comes back in range */
    EXPECT(k1_jasnosc_poziom(0, 255) == k1_jasnosc_poziom(K1_JASNOSC_MIN, 255));
    EXPECT(k1_jasnosc_poziom(250, 255) == 255);
    EXPECT(k1_jasnosc_procent(9999, 255) == 100);
    EXPECT(k1_jasnosc_procent(-5, 255) == K1_JASNOSC_MIN);
    EXPECT(k1_jasnosc_poziom(50, 0) == 1);
    EXPECT(k1_jasnosc_poziom(50, 255) == 128);
}

static void kroki(void)
{
    int32_t p;
    EXPECT(k1_jasnosc_krok(50, 1) == 60);
    EXPECT(k1_jasnosc_krok(50, 0) == 40);
    EXPECT(k1_jasnosc_krok(55, 1) == 60); /* from between the steps: to the next one, not by 10 */
    EXPECT(k1_jasnosc_krok(55, 0) == 50);
    EXPECT(k1_jasnosc_krok(100, 1) == 100);
    EXPECT(k1_jasnosc_krok(10, 0) == K1_JASNOSC_MIN);
    EXPECT(k1_jasnosc_krok(K1_JASNOSC_MIN, 0) == K1_JASNOSC_MIN);
    EXPECT(k1_jasnosc_krok(K1_JASNOSC_MIN, 1) == 10);
    for (p = K1_JASNOSC_MIN; p <= 100; p++) { /* every key press moves, unless at the end; at most 10 */
        int32_t g = k1_jasnosc_krok(p, 1), d = k1_jasnosc_krok(p, 0);
        EXPECT(p == 100 ? g == 100 : g > p && g - p <= 10);
        EXPECT(p == K1_JASNOSC_MIN ? d == p : d < p && p - d <= 10);
        EXPECT(g % 10 == 0 && (d % 10 == 0 || d == K1_JASNOSC_MIN));
    }
}

int main(void)
{
    rodzaje();
    wybor();
    poziomy();
    kroki();
    return K1_TEST_KONIEC("test_jasnosc");
}
