/* Host test: power management rules (src/wspolne/k1_energia.c; #45, #123, ADR 0096) — PCI class codes from sysfs, which
 * PCI and USB devices may sleep, what a power plan sets, a graphics card's state and its reason, the plan's object in
 * skarbiec. */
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
    /* Allowed: SATA AHCI, NVMe, Ethernet, Wi-Fi, HD Audio, AMD's audio coprocessor, SDHC, xHCI/EHCI, SMBus, I2C */
    EXPECT(k1_energia_pci_auto(0x010601u) == 1);
    EXPECT(k1_energia_pci_auto(0x010802u) == 1);
    EXPECT(k1_energia_pci_auto(0x020000u) == 1);
    EXPECT(k1_energia_pci_auto(0x028000u) == 1);
    EXPECT(k1_energia_pci_auto(0x010400u) == 1); /* the same controller in RAID mode, VMD */
    EXPECT(k1_energia_pci_auto(0x040300u) == 1);
    EXPECT(k1_energia_pci_auto(0x040100u) == 1); /* HD Audio with a signal processor */
    EXPECT(k1_energia_pci_auto(0x048000u) == 1);
    EXPECT(k1_energia_pci_auto(0x080501u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c0330u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c0500u) == 1);
    EXPECT(k1_energia_pci_auto(0x0c8000u) == 1);
    /* Forbidden: graphics cards (their own rule), bridges, input devices, > 24 bits */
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

static void t_usb_auto(void)
{
    EXPECT(k1_energia_usb_auto(0xef, 0, 0) == 1); /* a camera: nobody drives it */
    EXPECT(k1_energia_usb_auto(0xe0, 0, 0) == 1); /* Bluetooth */
    EXPECT(k1_energia_usb_auto(0x00, 0, 0) == 1);
    EXPECT(k1_energia_usb_auto(0x00, 1, 0) == 0); /* a keyboard or mouse not taken yet */
    EXPECT(k1_energia_usb_auto(0x00, 0, 1) == 0); /* a driver decides itself (a pendrive, a network adapter) */
    EXPECT(k1_energia_usb_auto(0x03, 0, 0) == 0);
    EXPECT(k1_energia_usb_auto(0x09, 0, 0) == 0); /* a hub */
    EXPECT(k1_energia_usb_auto(-1, 0, 0) == 0);   /* unknown */
}

static void t_plany(void)
{
    const struct k1_plan_nastawy *n;
    EXPECT(k1_plan_skuteczny(K1_PLAN_AUTO, 1, 0) == K1_PLAN_OSZCZEDNY);
    EXPECT(k1_plan_skuteczny(K1_PLAN_AUTO, 1, 1) == K1_PLAN_ZROWNOWAZONY);
    EXPECT(k1_plan_skuteczny(K1_PLAN_AUTO, 0, 0) == K1_PLAN_ZROWNOWAZONY);
    for (int p = K1_PLAN_OSZCZEDNY; p <= K1_PLAN_MAKS; p++)
        EXPECT(k1_plan_skuteczny(p, 1, 0) == p && k1_plan_skuteczny(p, 0, 1) == p);
    EXPECT(k1_plan_skuteczny(99, 1, 0) == K1_PLAN_ZROWNOWAZONY);
    EXPECT(k1_plan_skuteczny(-1, 1, 0) == K1_PLAN_ZROWNOWAZONY);

    n = k1_plan_nastawy(K1_PLAN_AUTO, 1, 0); /* a laptop on battery */
    EXPECT(strcmp(n->epp, "power") == 0 && !n->turbo && n->klatki == 60 && strcmp(n->profil[0], "low-power") == 0);
    EXPECT(strcmp(n->governor, "powersave") != 0); /* it would pin a processor without HWP to its lowest clock */
    n = k1_plan_nastawy(K1_PLAN_AUTO, 1, 1);
    EXPECT(strcmp(n->epp, "balance_performance") == 0 && n->turbo && n->klatki == 0);
    n = k1_plan_nastawy(K1_PLAN_ZROWNOWAZONY, 1, 0); /* chosen by hand on battery: turbo and all frames stay */
    EXPECT(strcmp(n->epp, "balance_power") == 0 && n->turbo && n->klatki == 0);
    n = k1_plan_nastawy(K1_PLAN_WYDAJNOSC, 1, 0);
    EXPECT(strcmp(n->epp, "performance") == 0 && strcmp(n->governor, "performance") == 0 && n->turbo && n->klatki == 0);
    EXPECT(k1_plan_nastawy(99, 1, 1) == k1_plan_nastawy(K1_PLAN_ZROWNOWAZONY, 1, 1)); /* never NULL */
}

/* ADR 0129: the governor out of the driver's own list */
static void t_governor(void)
{
    const char *sam = "performance powersave\n", *jadro = "powersave performance schedutil\n", *g;
    /* the driver picks the clock and takes a preference: always its dynamic governor */
    EXPECT((g = k1_energia_governor(sam, "schedutil", 1)) != NULL && strcmp(g, "powersave") == 0);
    EXPECT((g = k1_energia_governor(sam, "performance", 1)) != NULL && strcmp(g, "powersave") == 0);
    EXPECT((g = k1_energia_governor(sam, "performance", 0)) != NULL && strcmp(g, "performance") == 0);
    EXPECT((g = k1_energia_governor(sam, "schedutil", 0)) != NULL && strcmp(g, "powersave") == 0);
    /* the kernel picks it: never "powersave" */
    EXPECT((g = k1_energia_governor(jadro, "schedutil", 0)) != NULL && strcmp(g, "schedutil") == 0);
    EXPECT((g = k1_energia_governor(jadro, "schedutil", 1)) != NULL && strcmp(g, "schedutil") == 0);
    EXPECT((g = k1_energia_governor(jadro, "performance", 0)) != NULL && strcmp(g, "performance") == 0);
    EXPECT(k1_energia_governor("", "schedutil", 0) == NULL && k1_energia_governor("performance\n", "schedutil", 0) == NULL);
    /* the base clock: too slow to live without turbo */
    EXPECT(k1_energia_za_wolny(1300000) && k1_energia_za_wolny(1999999) && !k1_energia_za_wolny(2000000));
    EXPECT(!k1_energia_za_wolny(0) && !k1_energia_za_wolny(-1));
}

static void t_lista(void)
{
    EXPECT(k1_energia_na_liscie("quiet balanced performance\n", "balanced"));
    EXPECT(k1_energia_na_liscie("performance", "performance"));
    EXPECT(!k1_energia_na_liscie("balanced-performance\n", "balanced"));
    EXPECT(!k1_energia_na_liscie("balanced-performance\n", "performance"));
    EXPECT(!k1_energia_na_liscie("", "auto"));
    EXPECT(!k1_energia_na_liscie("auto", ""));
}

static void t_karta(void)
{
    EXPECT(k1_karta_stan_z_sysfs("D0\n", "active\n", 0) == K1_KARTA_STAN_BEZ_STEROWNIKA);
    EXPECT(k1_karta_stan_z_sysfs("D3cold\n", "suspended\n", 1) == K1_KARTA_STAN_D3COLD);
    EXPECT(k1_karta_stan_z_sysfs("D3hot\n", "suspended\n", 1) == K1_KARTA_STAN_D3HOT);
    EXPECT(k1_karta_stan_z_sysfs("D0\n", "suspended\n", 1) == K1_KARTA_STAN_D3HOT);
    EXPECT(k1_karta_stan_z_sysfs("D0\n", "active\n", 1) == K1_KARTA_STAN_AKTYWNA);
    EXPECT(k1_karta_stan_z_sysfs("unknown\n", "active\n", 1) == K1_KARTA_STAN_AKTYWNA);
    EXPECT(k1_karta_stan_z_sysfs("", "", 1) == K1_KARTA_STAN_NIEZNANY);
    EXPECT(k1_karta_stan_z_sysfs(NULL, NULL, 1) == K1_KARTA_STAN_NIEZNANY);

    EXPECT(k1_karta_powod(K1_KARTA_STAN_AKTYWNA, 1, 1, K1_GPU_SEN_AKTYWNA, 1) == K1_KARTA_POW_EKRAN);
    EXPECT(k1_karta_powod(K1_KARTA_STAN_AKTYWNA, 0, 1, K1_GPU_SEN_AUTO, 0) == K1_KARTA_POW_SESJE);
    EXPECT(k1_karta_powod(K1_KARTA_STAN_AKTYWNA, 0, 0, K1_GPU_SEN_AKTYWNA, 1) == K1_KARTA_POW_USTAWIENIE);
    EXPECT(k1_karta_powod(K1_KARTA_STAN_AKTYWNA, 0, 0, K1_GPU_SEN_AUTO, 1) == K1_KARTA_POW_NIEZNANY);
    EXPECT(k1_karta_powod(K1_KARTA_STAN_D3COLD, 0, 0, K1_GPU_SEN_AKTYWNA, 0) == K1_KARTA_POW_OSZCZEDZANIE);
    EXPECT(k1_karta_powod(K1_KARTA_STAN_BEZ_STEROWNIKA, 0, 0, K1_GPU_SEN_AUTO, 0) == K1_KARTA_POW_BRAK_STER);
}

static void t_zapis(void)
{
    uint8_t b[K1_ENERGIA_ZAPIS_BAJTY];
    int plan = -1, gpu = -1;
    EXPECT(k1_energia_zapis_koduj(b, K1_PLAN_WYDAJNOSC, K1_GPU_SEN_AKTYWNA) == 0);
    EXPECT(k1_energia_zapis_dekoduj(b, sizeof b, &plan, &gpu) == 0 && plan == K1_PLAN_WYDAJNOSC && gpu == K1_GPU_SEN_AKTYWNA);
    EXPECT(k1_energia_zapis_koduj(b, K1_PLAN_MAKS + 1, 0) == -1);
    EXPECT(k1_energia_zapis_koduj(b, 0, K1_GPU_SEN_MAKS + 1) == -1);
    EXPECT(k1_energia_zapis_dekoduj(b, sizeof b - 1, &plan, &gpu) == -1);
    b[4] = K1_PLAN_MAKS + 1;
    EXPECT(k1_energia_zapis_dekoduj(b, sizeof b, &plan, &gpu) == -1);
    b[4] = 0, b[11] = 0x80;
    EXPECT(k1_energia_zapis_dekoduj(b, sizeof b, &plan, &gpu) == -1);
    b[11] = 0, b[0] = 'X';
    EXPECT(k1_energia_zapis_dekoduj(b, sizeof b, &plan, &gpu) == -1);
    EXPECT(plan == K1_PLAN_WYDAJNOSC && gpu == K1_GPU_SEN_AKTYWNA); /* a wrong one changes nothing */
}

int main(void)
{
    t_klasa();
    t_pci_auto();
    t_usb_auto();
    t_plany();
    t_governor();
    t_lista();
    t_karta();
    t_zapis();
    return K1_TEST_KONIEC("test_energia");
}
