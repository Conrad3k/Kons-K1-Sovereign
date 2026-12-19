/* Host test (0.24.1): the names of devices in Zasoby (src/aplikacje/zasoby/modele.c) — the cards of the test laptops
 * by name, an unknown device of a known maker, an unknown maker, a USB adapter, nothing known; the processor's brand
 * string tidied (the marks out, spaces once, nothing but printable ASCII, a short buffer cuts and stays a string). */
#include <stdio.h>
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

static void t_karty(void)
{
    char b[8];
    EXPECT(nazwa(0x8086, 0x0166, 0, "Intel HD Graphics 4000"));  /* X230 */
    EXPECT(nazwa(0x8086, 0x1502, 0, "Intel 82579LM Gigabit Ethernet"));
    EXPECT(nazwa(0x8086, 0x1916, 0, "Intel HD Graphics 520"));   /* IdeaPad 110 */
    EXPECT(nazwa(0x168c, 0x0042, 0, "Qualcomm Atheros QCA9377"));
    EXPECT(nazwa(0x10ec, 0x8136, 0, "Realtek RTL810xE Fast Ethernet"));
    EXPECT(nazwa(0x1002, 0x1681, 0, "AMD Radeon 660M / 680M")); /* Zephyrus G14 */
    EXPECT(nazwa(0x1002, 0x73ef, 0, "AMD Radeon RX 6650 XT / 6700S / 6800S"));
    EXPECT(nazwa(0x14c3, 0x0616, 0, "MediaTek MT7922"));
    EXPECT(nazwa(0x1234, 0x1111, 0, "QEMU Standard VGA"));
    EXPECT(nazwa(0x8086, 0x100e, 0, "Intel 82540EM Gigabit Ethernet"));
    EXPECT(nazwa(0x8086, 0xabcd, 0, "Intel, urządzenie abcd")); /* a known maker, a device not in the table */
    EXPECT(nazwa(0x10de, 0x2520, 0, "NVIDIA, urządzenie 2520"));
    EXPECT(nazwa(0x1b4b, 0x0001, 0, "Urządzenie 1b4b:0001"));  /* an unknown maker */
    EXPECT(nazwa(0x8086, 0x0166, 1, "Karta USB 8086:0166"));   /* USB ids are not PCI ids */
    EXPECT(nazwa(0, 0, 0, ""));
    EXPECT(nazwa(0, 0x0166, 0, ""));
    EXPECT(model_urzadzenia(b, sizeof b, 0x8086, 0x0166, 0) == 1 && strlen(b) == sizeof b - 1); /* cut, still a string */
}

static int procesor(const char *z, const char *oczekiwana)
{
    char b[64];
    snprintf(b, sizeof b, "%s", z);
    model_procesora_oczysc(b);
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
    t_karty();
    t_procesor();
    return K1_TEST_KONIEC("test_modele");
}
