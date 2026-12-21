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
    /* Allowed: SATA AHCI, NVMe, Ethernet, multimedia/AMD ACP, SDHC, xHCI/EHCI, SMBus, I2C */
    EXPECT(k1_energia_pci_auto(0x010601u) == 1);
    EXPECT(k1_energia_pci_auto(0x010802u) == 1);
    EXPECT(k1_energia_pci_auto(0x020000u) == 1);
    EXPECT(k1_energia_pci_auto(0x048000u) == 1);
    EXPECT(k1_energia_pci_auto(0x080501u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c0330u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c0500u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c8000u) == 1);
    /* Forbidden: Wi-Fi (0x0280xx — MT7922/mt7921e D3cold wedge), HD Audio (0x0403xx — snd_hda_intel manages PM),
     * GPUs (0x03xxxx), bridges (0x06xxxx), input/HID, >24-bit */
    EXPECT(k1_energia_pci_auto(0x028000u) == 0);
    EXPECT(k1_energia_pci_auto(0x040300u) == 0);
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

static void t_plany(void)
{
    EXPECT(k1_energia_plan_skuteczny(K1_PLAN_AUTO, 1, 0) == K1_PLAN_OSZCZEDNY);
    EXPECT(k1_energia_plan_skuteczny(K1_PLAN_AUTO, 1, 1) == K1_PLAN_ZROWNOWAZONY);
    EXPECT(k1_energia_plan_skuteczny(K1_PLAN_AUTO, 0, 0) == K1_PLAN_ZROWNOWAZONY);
    EXPECT(k1_energia_plan_skuteczny(K1_PLAN_WYDAJNOSC, 1, 0) == K1_PLAN_WYDAJNOSC);
    EXPECT(k1_energia_plan_skuteczny(99, 1, 0) == K1_PLAN_ZROWNOWAZONY);
    EXPECT(k1_energia_plan_skuteczny(-1, 1, 0) == K1_PLAN_ZROWNOWAZONY);

    EXPECT(strcmp(k1_energia_epp_plan(K1_PLAN_AUTO, 1, 0), "power") == 0);
    EXPECT(strcmp(k1_energia_epp_plan(K1_PLAN_AUTO, 1, 1), "balance_performance") == 0);
    EXPECT(strcmp(k1_energia_epp_plan(K1_PLAN_ZROWNOWAZONY, 1, 0), "balance_power") == 0);
    EXPECT(strcmp(k1_energia_epp_plan(K1_PLAN_WYDAJNOSC, 1, 0), "performance") == 0);

    EXPECT(strcmp(k1_energia_governor_pasywny(K1_PLAN_OSZCZEDNY, 1, 1), "powersave") == 0);
    EXPECT(strcmp(k1_energia_governor_pasywny(K1_PLAN_ZROWNOWAZONY, 1, 0), "schedutil") == 0);
    EXPECT(strcmp(k1_energia_governor_pasywny(K1_PLAN_WYDAJNOSC, 1, 0), "performance") == 0);

    EXPECT(strcmp(k1_energia_amd_dpm(K1_PLAN_OSZCZEDNY, 1, 1), "low") == 0);
    EXPECT(strcmp(k1_energia_amd_dpm(K1_PLAN_ZROWNOWAZONY, 1, 0), "auto") == 0);
    EXPECT(strcmp(k1_energia_amd_dpm(K1_PLAN_WYDAJNOSC, 1, 0), "high") == 0);

    EXPECT(strcmp(k1_energia_platform_profile(K1_PLAN_OSZCZEDNY, 1, 1), "low-power") == 0);
    EXPECT(strcmp(k1_energia_platform_profile(K1_PLAN_ZROWNOWAZONY, 1, 0), "balanced") == 0);
    EXPECT(strcmp(k1_energia_platform_profile(K1_PLAN_WYDAJNOSC, 1, 0), "performance") == 0);
}

static void t_stan_i_zapis(void)
{
    uint8_t buf[K1_ENERGIA_ZAPIS_BAJTY];
    int plan = -1, gpu = -1;
    EXPECT(k1_energia_karta_stan_z_sysfs("D0\n", "active\n", 0) == K1_KARTA_STAN_BEZ_STEROWNIKA);
    EXPECT(k1_energia_karta_stan_z_sysfs("D3cold\n", "suspended\n", 1) == K1_KARTA_STAN_D3COLD);
    EXPECT(k1_energia_karta_stan_z_sysfs("D3hot\n", "suspended\n", 1) == K1_KARTA_STAN_D3HOT);
    EXPECT(k1_energia_karta_stan_z_sysfs("D0\n", "suspended\n", 1) == K1_KARTA_STAN_D3HOT);
    EXPECT(k1_energia_karta_stan_z_sysfs("D0\n", "active\n", 1) == K1_KARTA_STAN_AKTYWNA);
    EXPECT(k1_energia_karta_stan_z_sysfs(NULL, NULL, 1) == K1_KARTA_STAN_NIEZNANY);

    EXPECT(k1_energia_zapis_koduj(buf, K1_PLAN_WYDAJNOSC, K1_GPU_SEN_AKTYWNA) == 0);
    EXPECT(k1_energia_zapis_dekoduj(buf, sizeof buf, &plan, &gpu) == 0 &&
           plan == K1_PLAN_WYDAJNOSC && gpu == K1_GPU_SEN_AKTYWNA);
    EXPECT(k1_energia_zapis_koduj(buf, K1_PLAN_MAKS + 1, 0) == -1);
    EXPECT(k1_energia_zapis_koduj(buf, 0, K1_GPU_SEN_MAKS + 1) == -1);
    EXPECT(k1_energia_zapis_dekoduj(buf, sizeof buf - 1, &plan, &gpu) == -1);
    buf[0] = 'X';
    EXPECT(k1_energia_zapis_dekoduj(buf, sizeof buf, &plan, &gpu) == -1);
    EXPECT(k1_energia_zapis_koduj(buf, K1_PLAN_OSZCZEDNY, K1_GPU_SEN_AUTO) == 0);
    buf[4] = 9;
    EXPECT(k1_energia_zapis_dekoduj(buf, sizeof buf, &plan, &gpu) == -1);
}

static void t_hda_bez_snu(void)
{
    EXPECT(k1_energia_hda_bez_snu("0x14f1510f\n") == 1); /* IdeaPad Conexant CX20751/2 */
    EXPECT(k1_energia_hda_bez_snu("0X14f11f87") == 1);   /* Senary SN6140 */
    EXPECT(k1_energia_hda_bez_snu("0x10ec0289\n") == 0); /* Zephyrus Realtek ALC289 */
    EXPECT(k1_energia_hda_bez_snu("0x10ec0269\n") == 0); /* X230 Realtek ALC269 */
    EXPECT(k1_energia_hda_bez_snu("0x1002aa01\n") == 0); /* AMD Radeon HDMI */
    EXPECT(k1_energia_hda_bez_snu("0x80862809\n") == 0); /* Intel HDMI */
    EXPECT(k1_energia_hda_bez_snu(NULL) == 0);
    EXPECT(k1_energia_hda_bez_snu("") == 0);
    EXPECT(k1_energia_hda_bez_snu("14f1510f") == 0);
    EXPECT(k1_energia_hda_bez_snu("0x14f1510f extra") == 0);
    EXPECT(k1_energia_hda_bez_snu("0x114f1510f\n") == 0);
}

int main(void)
{
    t_klasa();
    t_pci_auto();
    t_hda_bez_snu();
    t_epp();
    t_plany();
    t_stan_i_zapis();
    return K1_TEST_KONIEC("test_energia");
}
