/* K1 nadzorca — the state of the graphics cards: which one sleeps and why (ADR 0096, #123). Part of nadzorca.
 *
 * Only files the kernel keeps are read (power_state, power/runtime_status): a sleeping card stays asleep. A card nobody
 * uses sleeps by itself (its driver); "Nie usypiaj" in Ustawienia writes power/control = "on" for every card but the
 * screen's. On ASUS laptops the firmware can disconnect the second card altogether (Windows: "Eco"); then it is not on
 * the PCI bus and only the firmware's switch dgpu_disable (asus-armoury, read only) says that it exists. */
#include "nadzorca.h"

#include <ctype.h>

#include "k1_energia.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define ARMOURY SYS "/class/firmware-attributes/asus-armoury/attributes"

static int eco;

/* 1 when `t` starts with a PCI address ("0000:03:00.0"). */
static int adres_pci(const char *t)
{
    static const char wz[] = "xxxx:xx:xx.x";
    for (size_t i = 0; i < sizeof wz - 1; i++)
        if (wz[i] == 'x' ? !isxdigit((unsigned char)t[i]) : t[i] != wz[i])
            return 0;
    return 1;
}

/* The PCI address of drm's card N — the last one on its way in sysfs (a virtio card sits a level below its PCI device):
 * 0, or -1 when it is not on the PCI bus. */
int karta_slot(int nr, char *slot, size_t n)
{
    char s[64], cel[256], *p;
    ssize_t r;
    slot[0] = '\0';
    snprintf(s, sizeof s, SYS "/class/drm/card%d", nr);
    r = nr >= 0 ? readlink(s, cel, sizeof cel - 1) : -1;
    cel[r > 0 ? r : 0] = '\0';
    for (p = cel; (p = strchr(p, '/')) != NULL; p++)
        if (adres_pci(p + 1))
            snprintf(slot, n, "%.*s", 12, p + 1);
    return slot[0] ? 0 : -1;
}

/* 1 when the card at `slot` shows the screen. */
static int jest_ekranem(const char *slot)
{
    char e[24];
    return karta_slot(karta_ekranu_nr, e, sizeof e) == 0 && strcmp(e, slot) == 0;
}

/* The card at `slot`: K1_KARTA_STAN_*; why into *powod; `sesje`: zones draw with it. */
int karta_stan(const char *slot, int sesje, int *powod, int *control_on)
{
    char p[160], zas[24], stan_rpm[24], ctrl[16];
    int st, sterownik;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/driver", slot);
    sterownik = access(p, F_OK) == 0;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power_state", slot);
    energia_czytaj_sys(p, zas, sizeof zas);
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/runtime_status", slot);
    energia_czytaj_sys(p, stan_rpm, sizeof stan_rpm);
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/control", slot);
    energia_czytaj_sys(p, ctrl, sizeof ctrl);
    *control_on = k1_energia_na_liscie(ctrl, "on");
    st = k1_karta_stan_z_sysfs(zas, stan_rpm, sterownik);
    *powod = k1_karta_powod(st, jest_ekranem(slot), sesje, energia_gpu_sen(), *control_on);
    return st;
}

/* The choice "may an unused card sleep" → every graphics card with a driver but the screen's. */
void karta_sen_zastosuj(int drzewo, int gpu_sen)
{
    const char *cel = gpu_sen == K1_GPU_SEN_AKTYWNA ? "on" : "auto";
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    while (d != NULL && (de = readdir(d)) != NULL) {
        char p[160], b[32];
        uint32_t klasa = 0;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/class", de->d_name);
        if (energia_czytaj_sys(p, b, sizeof b) != 0 || k1_energia_czytaj_klase(b, &klasa) != 0 || klasa >> 16 != 0x03)
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/driver", de->d_name);
        if (access(p, F_OK) != 0 || jest_ekranem(de->d_name))
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/control", de->d_name);
        if (energia_czytaj_sys(p, b, sizeof b) != 0 || k1_energia_na_liscie(b, cel))
            continue;
        snprintf(p, sizeof p, "bus/pci/devices/%s/power/control", de->d_name);
        if (energia_zapisz_sys(drzewo, p, cel) == 0)
            k1_log(TAG, "energia: karta graficzna %s — %s", de->d_name,
                   gpu_sen == K1_GPU_SEN_AKTYWNA ? "nie usypia" : "usypia, gdy nikt jej nie używa");
    }
    if (d != NULL)
        closedir(d);
}

/* Asks the firmware (an ACPI call) whether the second card is disconnected. */
void karta_eco_sprawdz(void)
{
    char b[16];
    int teraz = energia_czytaj_sys(ARMOURY "/dgpu_disable/current_value", b, sizeof b) == 0 && b[0] == '1';
    if (teraz != eco)
        k1_log(TAG, "energia: druga karta graficzna %s w firmware laptopa (dgpu_disable)", teraz ? "odłączona" : "podłączona");
    eco = teraz;
}

int karta_eco(void)
{
    return eco;
}
