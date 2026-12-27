/* K1 — power management rules (k1_energia.h). Pure: tested on the host in test_energia.c. */
#include "k1_energia.h"

#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"

/* One row per plan (ADR 0096). OSZCZEDNY keeps schedutil: the governor "powersave" pins a processor without HWP to its
 * lowest clock, so the same work takes longer with the screen and memory on. */
static const struct k1_plan_nastawy nastawy[] = {
    [K1_PLAN_OSZCZEDNY] = { "power", "schedutil", { "low-power", "quiet", "cool" }, 0, 60 },
    [K1_PLAN_ZROWNOWAZONY] = { "balance_performance", "schedutil", { "balanced" }, 1, 0 },
    [K1_PLAN_WYDAJNOSC] = { "performance", "performance", { "performance", "balanced-performance" }, 1, 0 },
};
/* ZROWNOWAZONY chosen by hand on battery: turbo and all frames stay, the processor is a little calmer. */
static const struct k1_plan_nastawy zrownowazony_bateria = { "balance_power", "schedutil", { "balanced" }, 1, 0 };

int k1_plan_skuteczny(int plan, int bateria_obecna, int zasilacz)
{
    if (plan >= K1_PLAN_OSZCZEDNY && plan <= K1_PLAN_MAKS)
        return plan;
    return plan == K1_PLAN_AUTO && bateria_obecna && !zasilacz ? K1_PLAN_OSZCZEDNY : K1_PLAN_ZROWNOWAZONY;
}

const struct k1_plan_nastawy *k1_plan_nastawy(int plan, int bateria_obecna, int zasilacz)
{
    int p = k1_plan_skuteczny(plan, bateria_obecna, zasilacz);
    return p == K1_PLAN_ZROWNOWAZONY && bateria_obecna && !zasilacz ? &zrownowazony_bateria : &nastawy[p];
}

static int odstep(char c)
{
    return c == ' ' || c == '\t' || c == '\n';
}

int k1_energia_na_liscie(const char *lista, const char *slowo)
{
    size_t dl = strlen(slowo);
    const char *p = lista;
    while (dl > 0 && *p != '\0') {
        while (odstep(*p))
            p++;
        if (strncmp(p, slowo, dl) == 0 && (p[dl] == '\0' || odstep(p[dl])))
            return 1;
        while (*p != '\0' && !odstep(*p))
            p++;
    }
    return 0;
}

const char *k1_energia_governor(const char *lista, const char *chciany, int epp)
{
    int sam = !k1_energia_na_liscie(lista, "schedutil") && k1_energia_na_liscie(lista, "powersave"); /* the driver picks */
    if (sam && (epp || !k1_energia_na_liscie(lista, chciany)))
        return "powersave";
    return k1_energia_na_liscie(lista, chciany) ? chciany : NULL;
}

int k1_energia_za_wolny(long baza_khz)
{
    return baza_khz > 0 && baza_khz < K1_ENERGIA_BAZA_KHZ;
}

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

int k1_energia_pci_auto(uint32_t klasa)
{
    if (klasa == 0 || klasa > 0xffffffu)
        return 0;
    switch (klasa >> 8) {
    case 0x0104u: /* the same controller in RAID mode, Intel VMD */
    case 0x0106u: /* SATA AHCI */
    case 0x0108u: /* NVMe */
    case 0x0200u: /* Ethernet */
    case 0x0280u: /* Wi-Fi: its driver forbids sleep where it must (mt7921e); without a driver — no power, a fresh start */
    case 0x0401u: /* HD Audio with a signal processor (Intel laptops with a digital microphone) */
    case 0x0403u: /* HD Audio: its driver knows the boards that must not sleep */
    case 0x0480u: /* AMD's audio coprocessor */
    case 0x0805u: /* SD host controller */
    case 0x0c03u: /* USB host controller (not the devices on it) */
    case 0x0c05u: /* SMBus */
    case 0x0c80u: /* serial bus (LPSS, I2C) */
        return 1;
    default:
        return 0;
    }
}

int k1_energia_usb_auto(int klasa, int hid, int sterownikow)
{
    return klasa >= 0 && klasa != 0x09 /* hub */ && klasa != 0x03 /* HID */ && !hid && sterownikow == 0;
}

static int linia(const char *tekst, const char *wz)
{
    size_t n = strlen(wz);
    return tekst != NULL && strncmp(tekst, wz, n) == 0 && (tekst[n] == '\0' || tekst[n] == '\n');
}

int k1_karta_stan_z_sysfs(const char *power_state, const char *runtime_status, int ma_sterownik)
{
    if (!ma_sterownik)
        return K1_KARTA_STAN_BEZ_STEROWNIKA;
    if (linia(power_state, "D3cold"))
        return K1_KARTA_STAN_D3COLD;
    if (linia(power_state, "D3hot") || linia(runtime_status, "suspended"))
        return K1_KARTA_STAN_D3HOT;
    if (linia(power_state, "D0") || linia(runtime_status, "active"))
        return K1_KARTA_STAN_AKTYWNA;
    return K1_KARTA_STAN_NIEZNANY;
}

int k1_karta_powod(int stan, int ekran, int sesje, int gpu_sen, int control_on)
{
    if (stan == K1_KARTA_STAN_BEZ_STEROWNIKA)
        return K1_KARTA_POW_BRAK_STER;
    if (stan == K1_KARTA_STAN_D3HOT || stan == K1_KARTA_STAN_D3COLD)
        return K1_KARTA_POW_OSZCZEDZANIE;
    if (ekran)
        return K1_KARTA_POW_EKRAN;
    if (sesje)
        return K1_KARTA_POW_SESJE;
    if (gpu_sen == K1_GPU_SEN_AKTYWNA && control_on)
        return K1_KARTA_POW_USTAWIENIE;
    return K1_KARTA_POW_NIEZNANY;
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
