/* K1 nadzorca — recovery of stuck/unbound PCI network cards (0.25.12, #123). Part of nadzorca.
 *
 * MediaTek MT7922 (mt7921e) and similar Wi-Fi cards can stay wedged in D3cold after Windows Fast Startup or a GPU mode
 * switch. Since K1 has built-in drivers without loadable modules, a failed early probe is never retried by the kernel.
 *  - Ensures Wi-Fi controllers (PCI class 0x0280) keep power/control = "on".
 *  - For any PCI network device (class 0x02xxxx) without a bound driver, forces power/control = "on", triggers a
 *    device reset if available, waits briefly and asks the kernel to re-probe it (bus/pci/drivers_probe).
 *  - Never touches a card that already has a working bound driver.
 *  - If no PCI network card is visible at all, tries a bounded bus/pci/rescan once. */
#include "nadzorca.h"

#include "k1_energia.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define PROSBA_ODSTEP_S 10.0

static int czytaj_klase_pci(const char *slot, uint32_t *klasa)
{
    char p[160], buf[32];
    ssize_t n;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/class", slot);
    n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
    if (n <= 0)
        return -1;
    buf[n] = '\0';
    return k1_energia_czytaj_klase(buf, klasa);
}

static int ma_sterownik(const char *slot)
{
    char p[160];
    struct stat st;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/driver", slot);
    return lstat(p, &st) == 0;
}

static void id_urzadzenia(const char *slot, char *out, size_t n)
{
    char p[160], v[16] = "?", d[16] = "?";
    ssize_t r;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/vendor", slot);
    if ((r = k1_czytaj_plik(AT_FDCWD, p, v, sizeof v - 1)) > 0) {
        v[r] = '\0';
        if (r > 0 && v[r - 1] == '\n')
            v[r - 1] = '\0';
    }
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/device", slot);
    if ((r = k1_czytaj_plik(AT_FDCWD, p, d, sizeof d - 1)) > 0) {
        d[r] = '\0';
        if (r > 0 && d[r - 1] == '\n')
            d[r - 1] = '\0';
    }
    snprintf(out, n, "%s:%s", v + 2 * (strncmp(v, "0x", 2) == 0), d + 2 * (strncmp(d, "0x", 2) == 0));
}

static void wymus_on(int drzewo, const char *slot)
{
    char p[160], buf[16];
    ssize_t n;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/control", slot);
    n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
    if (n > 0 && strncmp(buf, "on", 2) == 0)
        return;
    snprintf(p, sizeof p, "bus/pci/devices/%s/power/control", slot);
    energia_zapisz_sys(drzewo, p, "on");
}

static void ratuj_karte(int drzewo, const char *slot, uint32_t klasa)
{
    char p[160], id[32];
    struct timespec pauza = { 0, 150 * 1000 * 1000 };
    int reset_ok = 0, probe_ok = 0;
    id_urzadzenia(slot, id, sizeof id);
    wymus_on(drzewo, slot);
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/reset", slot);
    if (access(p, F_OK) == 0) {
        snprintf(p, sizeof p, "bus/pci/devices/%s/reset", slot);
        reset_ok = energia_zapisz_sys(drzewo, p, "1") == 0;
        nanosleep(&pauza, NULL);
    }
    probe_ok = energia_zapisz_sys(drzewo, "bus/pci/drivers_probe", slot) == 0;
    k1_log(TAG, "sieć: ratunek karty %s (%s, klasa %06x) — reset %s, probe %s", slot, id, (unsigned)klasa,
           reset_ok ? "ok" : "brak/błąd", probe_ok ? "ok" : "błąd");
}

/* Scans PCI network devices once; returns count found (bound + unbound). */
static int przejdz_karty(int drzewo)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    int znalezione = 0;
    if (d == NULL)
        return 0;
    while ((de = readdir(d)) != NULL) {
        uint32_t klasa = 0;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        if (czytaj_klase_pci(de->d_name, &klasa) != 0 || (klasa >> 16) != 0x02u)
            continue;
        znalezione++;
        if ((klasa >> 8) == 0x0280u) /* Wi-Fi stays on to prevent D3cold -> D0 wedges */
            wymus_on(drzewo, de->d_name);
        if (!ma_sterownik(de->d_name))
            ratuj_karte(drzewo, de->d_name, klasa);
    }
    closedir(d);
    return znalezione;
}

static int jest_bateria_sysfs(void)
{
    DIR *d = opendir(SYS "/class/power_supply");
    struct dirent *de;
    int jest = 0;
    if (d == NULL)
        return 0;
    while ((de = readdir(d)) != NULL) {
        char p[160], typ[24];
        ssize_t n;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        snprintf(p, sizeof p, SYS "/class/power_supply/%s/type", de->d_name);
        n = k1_czytaj_plik(AT_FDCWD, p, typ, sizeof typ - 1);
        if (n > 0 && strncmp(typ, "Battery", 7) == 0) {
            jest = 1;
            break;
        }
    }
    closedir(d);
    return jest;
}

static void uruchom_ratunek(int rescan_bez_baterii)
{
    int drzewo = energia_otworz_sysfs();
    int n;
    if (drzewo < 0)
        return;
    n = przejdz_karty(drzewo);
    if (n == 0 && (rescan_bez_baterii || jest_bateria_sysfs())) {
        struct timespec pauza = { 0, 150 * 1000 * 1000 };
        k1_log(TAG, "sieć: brak kart sieciowych PCI — ponowne skanowanie magistrali PCI");
        energia_zapisz_sys(drzewo, "bus/pci/rescan", "1");
        nanosleep(&pauza, NULL);
        n = przejdz_karty(drzewo);
        k1_log(TAG, "sieć: po skanowaniu magistrali PCI znaleziono kart sieciowych: %d", n);
    }
    close(drzewo);
}

void siec_ratunek_start(void)
{
    uruchom_ratunek(0);
}

void siec_ratunek_prosba(void)
{
    static double ostatnia;
    double t = k1_teraz();
    if (ostatnia > 0 && t - ostatnia < PROSBA_ODSTEP_S)
        return;
    ostatnia = t;
    uruchom_ratunek(1);
    siec_zmiana();
    wifi_przejrzyj();
}
