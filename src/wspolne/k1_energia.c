/* K1 — power management rules (k1_energia.h). Pure: tested on the host in test_energia.c. */
#include "k1_energia.h"

#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"

int k1_energia_czytaj_klase(const char *tekst, uint32_t *klasa)
{
    char *kon;
    unsigned long v;
    if (tekst == NULL || klasa == NULL || tekst[0] != '0' || (tekst[1] != 'x' && tekst[1] != 'X'))
        return -1;
    v = strtoul(tekst + 2, &kon, 16);
    if (kon == tekst + 2 || (*kon != '\n' && *kon != '\0') || v == 0 || v > 0xfffffful)
        return -1;
    *klasa = (uint32_t)v;
    return 0;
}

/* Safe PCI device classes (base<<8 | sub) for power/control = auto.
 * Wi-Fi (0x0280) is intentionally excluded: MT7922/mt7921e can wedge on D3cold -> D0 transitions, and wireless power
 * saving is already handled by cfg80211 radio PS.
 * HD Audio (0x0403) is intentionally excluded: snd_hda_intel manages PCI runtime PM itself and intentionally forbids it
 * on NOPM PCHs such as ThinkPad X230 (Panther Point). */
int k1_energia_pci_auto(uint32_t klasa)
{
    uint32_t baza_pod;
    if (klasa == 0 || klasa > 0xffffffu)
        return 0;
    baza_pod = klasa >> 8;
    switch (baza_pod) {
    case 0x0106u: /* SATA AHCI */
    case 0x0108u: /* NVMe */
    case 0x0200u: /* Ethernet */
    case 0x0480u: /* Multimedia / AMD ACP audio coprocessor */
    case 0x0805u: /* SD Host Controller */
    case 0x0c03u: /* PCI USB host controller (xHCI/EHCI/OHCI/UHCI — not USB HID devices) */
    case 0x0c05u: /* SMBus */
    case 0x0c80u: /* Serial bus (LPSS / I2C) */
        return 1;
    default:
        return 0;
    }
}

int k1_energia_hda_bez_snu(const char *vendor_id_tekst)
{
    char *kon;
    unsigned long v;
    if (vendor_id_tekst == NULL || vendor_id_tekst[0] != '0' ||
        (vendor_id_tekst[1] != 'x' && vendor_id_tekst[1] != 'X'))
        return 0;
    v = strtoul(vendor_id_tekst + 2, &kon, 16);
    if (kon == vendor_id_tekst + 2 || (*kon != '\n' && *kon != '\0') || v > 0xfffffffful)
        return 0;
    return ((uint32_t)v >> 16) == 0x14f1u ? 1 : 0;
}

int k1_energia_plan_skuteczny(int plan, int bateria_obecna, int zasilacz)
{
    if (plan == K1_PLAN_AUTO)
        return bateria_obecna && !zasilacz ? K1_PLAN_OSZCZEDNY : K1_PLAN_ZROWNOWAZONY;
    if (plan >= K1_PLAN_OSZCZEDNY && plan <= K1_PLAN_MAKS)
        return plan;
    return K1_PLAN_ZROWNOWAZONY;
}

const char *k1_energia_epp_plan(int plan, int bateria_obecna, int zasilacz)
{
    int p = k1_energia_plan_skuteczny(plan, bateria_obecna, zasilacz);
    if (p == K1_PLAN_OSZCZEDNY)
        return "power";
    if (p == K1_PLAN_WYDAJNOSC)
        return "performance";
    return bateria_obecna && !zasilacz ? "balance_power" : "balance_performance";
}

const char *k1_energia_epp(int bateria_obecna, int zasilacz)
{
    return k1_energia_epp_plan(K1_PLAN_ZROWNOWAZONY, bateria_obecna, zasilacz);
}

const char *k1_energia_governor_pasywny(int plan, int bateria_obecna, int zasilacz)
{
    int p = k1_energia_plan_skuteczny(plan, bateria_obecna, zasilacz);
    if (p == K1_PLAN_OSZCZEDNY)
        return "powersave";
    if (p == K1_PLAN_WYDAJNOSC)
        return "performance";
    return "schedutil";
}

const char *k1_energia_amd_dpm(int plan, int bateria_obecna, int zasilacz)
{
    int p = k1_energia_plan_skuteczny(plan, bateria_obecna, zasilacz);
    if (p == K1_PLAN_OSZCZEDNY)
        return "low";
    if (p == K1_PLAN_WYDAJNOSC)
        return "high";
    return "auto";
}

const char *k1_energia_platform_profile(int plan, int bateria_obecna, int zasilacz)
{
    int p = k1_energia_plan_skuteczny(plan, bateria_obecna, zasilacz);
    if (p == K1_PLAN_OSZCZEDNY)
        return "low-power";
    if (p == K1_PLAN_WYDAJNOSC)
        return "performance";
    return "balanced";
}

static int jest_linia(const char *tekst, const char *wz)
{
    size_t n;
    if (tekst == NULL)
        return 0;
    n = strlen(wz);
    return strncmp(tekst, wz, n) == 0 && (tekst[n] == '\0' || tekst[n] == '\n');
}

int k1_energia_karta_stan_z_sysfs(const char *power_state, const char *runtime_status, int ma_sterownik)
{
    if (!ma_sterownik)
        return K1_KARTA_STAN_BEZ_STEROWNIKA;
    if (jest_linia(power_state, "D3cold"))
        return K1_KARTA_STAN_D3COLD;
    if (jest_linia(power_state, "D3hot"))
        return K1_KARTA_STAN_D3HOT;
    if (jest_linia(runtime_status, "suspended"))
        return K1_KARTA_STAN_D3HOT;
    if (jest_linia(power_state, "D0") || jest_linia(runtime_status, "active"))
        return K1_KARTA_STAN_AKTYWNA;
    return K1_KARTA_STAN_NIEZNANY;
}

int k1_energia_zapis_koduj(uint8_t out[K1_ENERGIA_ZAPIS_BAJTY], int plan, int gpu_sen)
{
    if (out == NULL || plan < 0 || plan > K1_PLAN_MAKS || gpu_sen < 0 || gpu_sen > K1_GPU_SEN_MAKS)
        return -1;
    memcpy(out, "K1E1", 4);
    k1_z32(out + 4, (uint32_t)plan);
    k1_z32(out + 8, (uint32_t)gpu_sen);
    return 0;
}

int k1_energia_zapis_dekoduj(const uint8_t *b, size_t n, int *plan, int *gpu_sen)
{
    uint32_t p, g;
    if (b == NULL || plan == NULL || gpu_sen == NULL || n != K1_ENERGIA_ZAPIS_BAJTY || memcmp(b, "K1E1", 4) != 0)
        return -1;
    p = k1_c32(b + 4);
    g = k1_c32(b + 8);
    if (p > K1_PLAN_MAKS || g > K1_GPU_SEN_MAKS)
        return -1;
    *plan = (int)p;
    *gpu_sen = (int)g;
    return 0;
}
