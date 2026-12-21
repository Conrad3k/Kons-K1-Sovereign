/* Host test (0.25.9, #45): power management rules (src/wspolne/k1_energia.c) — parsing PCI class codes from sysfs,
 * allow-list of PCI classes safe for runtime PM "auto" (excluding GPUs, bridges and unknown classes), and CPU EPP
 * selection for battery vs AC / desktop. */
#include <string.h>

#include "k1_energia.h"
#include "k1_test_host.h"

static void t_klasa(void)
{
    uint32_t k = 0;
    EXPECT(k1_energia_czytaj_klase("0x010802\n", &k) == 0 && k == 0x010802u);
    EXPECT(k1_energia_czytaj_klase("0X0c0330", &k) == 0 && k == 0x0c0330u);
    EXPECT(k1_energia_czytaj_klase("0xffffff\n", &k) == 0 && k == 0xffffffu);
    EXPECT(k1_energia_czytaj_klase("0x000000\n", &k) == -1);
    EXPECT(k1_energia_czytaj_klase("0xffffff\r\n", &k) == -1);
    EXPECT(k1_energia_czytaj_klase(NULL, &k) == -1);
    EXPECT(k1_energia_czytaj_klase("0x010802\n", NULL) == -1);
    EXPECT(k1_energia_czytaj_klase("", &k) == -1);
    EXPECT(k1_energia_czytaj_klase("010802\n", &k) == -1);
    EXPECT(k1_energia_czytaj_klase("0x\n", &k) == -1);
    EXPECT(k1_energia_czytaj_klase("0x1000000\n", &k) == -1); /* > 24 bits */
    EXPECT(k1_energia_czytaj_klase("0x01080g\n", &k) == -1);
    EXPECT(k1_energia_czytaj_klase("0x010802 extra\n", &k) == -1);
}

static void t_pci_auto(void)
{
    /* Allowed: SATA AHCI, NVMe, Ethernet, Wi-Fi, HDA audio, multimedia, SDHC, xHCI/EHCI, SMBus, I2C */
    EXPECT(k1_energia_pci_auto(0x010601u) == 1);
    EXPECT(k1_energia_pci_auto(0x010802u) == 1);
    EXPECT(k1_energia_pci_auto(0x020000u) == 1);
    EXPECT(k1_energia_pci_auto(0x028000u) == 1);
    EXPECT(k1_energia_pci_auto(0x040300u) == 1);
    EXPECT(k1_energia_pci_auto(0x048000u) == 1);
    EXPECT(k1_energia_pci_auto(0x080501u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c0330u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c0500u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c8000u) == 1);
    /* Forbidden: GPUs (0x03xxxx — managed by amdgpu/i915), bridges (0x06xxxx), input/HID, serial/other, >24-bit */
    EXPECT(k1_energia_pci_auto(0x030000u) == 0);
    EXPECT(k1_energia_pci_auto(0x030200u) == 0);
    EXPECT(k1_energia_pci_auto(0x038000u) == 0);
    EXPECT(k1_energia_pci_auto(0x060000u) == 0);
    EXPECT(k1_energia_pci_auto(0x060400u) == 0);
    EXPECT(k1_energia_pci_auto(0x060100u) == 0);
    EXPECT(k1_energia_pci_auto(0x090000u) == 0);
    EXPECT(k1_energia_pci_auto(0x000000u) == 0);
    EXPECT(k1_energia_pci_auto(0x1010802u) == 0);
}

static void t_epp(void)
{
    EXPECT(strcmp(k1_energia_epp(1, 0), "balance_power") == 0);       /* laptop on battery */
    EXPECT(strcmp(k1_energia_epp(1, 1), "balance_performance") == 0); /* laptop on AC */
    EXPECT(strcmp(k1_energia_epp(0, 0), "balance_performance") == 0); /* desktop without battery */
    EXPECT(strcmp(k1_energia_epp(0, 1), "balance_performance") == 0); /* desktop with AC */
}

int main(void)
{
    t_klasa();
    t_pci_auto();
    t_epp();
    return K1_TEST_KONIEC("test_energia");
}
