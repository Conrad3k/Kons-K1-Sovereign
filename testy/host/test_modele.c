/* Host test (0.24.1): the names of devices in Zasoby (src/aplikacje/zasoby/modele.c) — the network cards of the test
 * laptops by name, an unknown device of a known maker, an unknown maker, a USB adapter, nothing known; the processor's
 * brand string tidied (the marks out, spaces once, nothing but printable ASCII, a short buffer cuts and stays a string).
 * 0.24.2: graphics cards from libdrm's amdgpu.ids (device and revision — the Zephyrus G14's 1002:1681 rev. c8 is the
 * Radeon 680M, rev. c9 the 660M) and Mesa's pci_ids (Intel); a card not in them — the maker's general name; and the
 * generated amdgpu_ids.h agrees with amdgpu.ids row by row (scripts/nazwy-kart.py; the first row of a device and
 * revision wins, as in libdrm). Run from the repository's root (make testy-host). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_test_host.h"
#include "modele.h"

static int nazwa(uint16_t v, uint16_t d, int usb, const char *oczekiwana)
{
    char b[96];
    int r = model_urzadzenia(b, sizeof b, v, d, usb);
    if (strcmp(b, oczekiwana) != 0)
        fprintf(stderr, "  %04x:%04x → \"%s\", oczekiwano \"%s\"\n", v, d, b, oczekiwana);
    return r == (oczekiwana[0] != '\0') && strcmp(b, oczekiwana) == 0;
}

static void t_siec(void)
{
    char b[8];
    EXPECT(nazwa(0x8086, 0x1502, 0, "Intel 82579LM Gigabit Ethernet")); /* X230 */
    EXPECT(nazwa(0x168c, 0x0042, 0, "Qualcomm Atheros QCA9377"));       /* IdeaPad 110 */
    EXPECT(nazwa(0x10ec, 0x8136, 0, "Realtek RTL810xE Fast Ethernet"));
    EXPECT(nazwa(0x14c3, 0x0616, 0, "MediaTek MT7922"));                 /* Zephyrus G14 */
    EXPECT(nazwa(0x1234, 0x1111, 0, "QEMU Standard VGA"));
    EXPECT(nazwa(0x8086, 0x100e, 0, "Intel 82540EM Gigabit Ethernet"));
    EXPECT(nazwa(0x8086, 0xabcd, 0, "Intel, urządzenie abcd")); /* a known maker, a device not in the table */
    EXPECT(nazwa(0x10de, 0x2520, 0, "NVIDIA, urządzenie 2520"));
    EXPECT(nazwa(0x1b4b, 0x0001, 0, "Urządzenie 1b4b:0001"));  /* an unknown maker */
    EXPECT(nazwa(0x8086, 0x1502, 1, "Karta USB 8086:1502"));   /* USB ids are not PCI ids */
    EXPECT(nazwa(0, 0, 0, ""));
    EXPECT(nazwa(0, 0x0166, 0, ""));
    EXPECT(model_urzadzenia(b, sizeof b, 0x8086, 0x1502, 0) == 1 && strlen(b) == sizeof b - 1); /* cut, still a string */
}

static int karta(uint16_t v, uint16_t d, uint8_t r, const char *oczekiwana)
{
    char b[96];
    int w = model_karty(b, sizeof b, v, d, r);
    if (strcmp(b, oczekiwana) != 0)
        fprintf(stderr, "  %04x:%04x rew. %02x → \"%s\", oczekiwano \"%s\"\n", v, d, r, b, oczekiwana);
    return w == (oczekiwana[0] != '\0') && strcmp(b, oczekiwana) == 0;
}

static void t_karty(void)
{
    char b[8];
    EXPECT(karta(0x1002, 0x1681, 0xc8, "AMD Radeon 680M"));     /* Zephyrus G14: the processor's card */
    EXPECT(karta(0x1002, 0x73ef, 0xc2, "AMD Radeon RX 6700S")); /* and its own */
    EXPECT(karta(0x1002, 0x1681, 0xc9, "AMD Radeon 660M"));     /* the same PCI number, another revision */
    EXPECT(karta(0x1002, 0x73ef, 0xc0, "AMD Radeon RX 6800S"));
    EXPECT(karta(0x1002, 0x15bf, 0xc8, "AMD Radeon 760M Graphics"));
    EXPECT(karta(0x1002, 0x1681, 0x42, "AMD Radeon"));          /* a revision not in the table: the maker's name */
    EXPECT(karta(0x1002, 0xfffe, 0x00, "AMD Radeon"));
    EXPECT(karta(0x8086, 0x0166, 0x09, "Intel HD Graphics 4000")); /* X230 (Mesa: "Intel(R) HD Graphics 4000") */
    EXPECT(karta(0x8086, 0x1916, 0x07, "Intel HD Graphics 520"));  /* IdeaPad 110 */
    EXPECT(karta(0x8086, 0x9a49, 0x01, "Intel Iris Xe Graphics"));
    EXPECT(karta(0x8086, 0x7d55, 0x08, "Intel Arc Graphics"));     /* "(tm)" out */
    EXPECT(karta(0x8086, 0x2a42, 0x07, "Mobile Intel GM45 Express Chipset")); /* "®" out */
    EXPECT(karta(0x8086, 0xd750, 0x00, "Intel Graphics"));         /* a new card (FORCE_PROBE in Mesa) */
    EXPECT(karta(0x8086, 0x1502, 0x04, "Intel Graphics"));         /* not a graphics card: the general name */
    EXPECT(karta(0x10de, 0x2520, 0xa1, "NVIDIA"));
    EXPECT(karta(0x1234, 0x1111, 0x02, "QEMU Standard VGA"));      /* QEMU: K1_MODELE */
    EXPECT(karta(0x1af4, 0x1050, 0x01, "Virtio GPU"));
    EXPECT(karta(0x1b4b, 0x0001, 0x00, "Urządzenie 1b4b:0001"));
    EXPECT(karta(0, 0, 0, ""));
    EXPECT(model_karty(b, sizeof b, 0x1002, 0x73ef, 0xc2) == 1 && strlen(b) == sizeof b - 1); /* cut, still a string */
}

/* Every row of amdgpu.ids (libdrm, unchanged): the name Zasoby show for its device and revision — its own, tidied —
 * unless an earlier row has the same device and revision. */
static void t_amdgpu_ids(void)
{
    FILE *f = fopen("src/zewnetrzne/karty/amdgpu.ids", "r");
    static unsigned char widziane[0x10000][32]; /* a bit per device and revision */
    char linia[256], b[128], oczekiwana[128];
    int wierszy = 0, zle = 0, wersja = 0;
    EXPECT(f != NULL);
    while (f != NULL && fgets(linia, sizeof linia, f) != NULL) {
        char *p = linia, *k;
        unsigned long d, r;
        if (linia[0] == '#' || linia[0] == '\n')
            continue;
        if (!wersja) { /* "1.0.0" */
            wersja = 1;
            continue;
        }
        d = strtoul(p, &k, 16);
        p = k + 1;
        while (*p == ' ' || *p == '\t')
            p++;
        r = strtoul(p, &k, 16);
        p = k + 1;
        while (*p == ' ' || *p == '\t')
            p++;
        p[strcspn(p, "\r\n")] = '\0';
        wierszy++;
        if (d > 0xffff || r > 0xff || (widziane[d][r / 8] >> (r % 8) & 1))
            continue;
        widziane[d][r / 8] |= (unsigned char)(1 << (r % 8));
        snprintf(oczekiwana, sizeof oczekiwana, "%s", p);
        model_oczysc(oczekiwana);
        model_karty(b, sizeof b, 0x1002, (uint16_t)d, (uint8_t)r);
        if (strcmp(b, oczekiwana) != 0 && zle++ < 5)
            fprintf(stderr, "  1002:%04lx rew. %02lx → \"%s\", amdgpu.ids: \"%s\"\n", d, r, b, oczekiwana);
    }
    if (f != NULL)
        fclose(f);
    EXPECT(wierszy > 700 && zle == 0);
}

static int procesor(const char *z, const char *oczekiwana)
{
    char b[64];
    snprintf(b, sizeof b, "%s", z);
    model_oczysc(b);
    if (strcmp(b, oczekiwana) != 0)
        fprintf(stderr, "  \"%s\" → \"%s\", oczekiwano \"%s\"\n", z, b, oczekiwana);
    return strcmp(b, oczekiwana) == 0;
}

static void t_procesor(void)
{
    EXPECT(procesor("Intel(R) Core(TM) i5-3320M CPU @ 2.60GHz", "Intel Core i5-3320M CPU @ 2.60GHz"));
    EXPECT(procesor("       Intel(R) Core(TM) i3-6006U CPU @ 2.00GHz", "Intel Core i3-6006U CPU @ 2.00GHz"));
    EXPECT(procesor("AMD Ryzen 7 6800HS with Radeon Graphics         ", "AMD Ryzen 7 6800HS with Radeon Graphics"));
    EXPECT(procesor("Intel(R) Pentium(R) CPU  N3700  @ 1.60GHz", "Intel Pentium CPU N3700 @ 1.60GHz"));
    EXPECT(procesor("AMD Athlon(tm) II X2", "AMD Athlon II X2"));
    EXPECT(procesor("a\x01" "b\x7f" "c\xc3\xa9", "abc")); /* only printable ASCII */
    EXPECT(procesor("    ", ""));
    EXPECT(procesor("", ""));
}

int main(void)
{
    t_siec();
    t_karty();
    t_amdgpu_ids();
    t_procesor();
    return K1_TEST_KONIEC("test_modele");
}
