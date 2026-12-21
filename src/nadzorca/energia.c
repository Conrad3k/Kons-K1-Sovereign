/* K1 nadzorca — runtime power management, power plans and GPU sleep policy (0.25.10 #45; 0.25.12 #123).
 *
 * sysfs is mounted read-only in K1 (init), so no sandboxed service can write to it. Like jasnosc.c (ADR 0092),
 * nadzorca clones the sysfs mount for the duration of one operation (open_tree + mount_setattr clearing
 * MOUNT_ATTR_RDONLY), writes only the allow-listed files and closes the clone immediately. */
#include "nadzorca.h"

#include "k1_energia.h"
#include "k1_karta_pomiar.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define HDA_URZADZENIA SYS "/bus/hdaudio/devices"
#define CPU_KATALOG SYS "/devices/system/cpu"
#define PROFIL_SCIEZKA SYS "/firmware/acpi/platform_profile"
#define PROFIL_WYBOR SYS "/firmware/acpi/platform_profile_choices"

struct energia_mount_attr {
    uint64_t attr_set, attr_clr, propagation, userns_fd;
};
#define K1_OPEN_TREE_CLONE 1u
#define K1_MOUNT_ATTR_RDONLY 0x1u
#ifndef SYS_open_tree
#define SYS_open_tree 428
#endif
#ifndef SYS_mount_setattr
#define SYS_mount_setattr 442
#endif

static int plan_wybrany = K1_PLAN_AUTO;
static int gpu_sen_wybrany = K1_GPU_SEN_AUTO;
static int bat_obecna, bat_zasilacz = 1, zasilanie_znane;
static int ust_zmiana = 1;
static double ust_ostatni;

/* Temporary writable clone of sysfs, valid only until close(); -1 on failure. */
int energia_otworz_sysfs(void)
{
    struct energia_mount_attr a = { .attr_clr = K1_MOUNT_ATTR_RDONLY };
    int drzewo = (int)syscall(SYS_open_tree, AT_FDCWD, SYS, K1_OPEN_TREE_CLONE | O_CLOEXEC);
    if (drzewo < 0)
        return -1;
    if (syscall(SYS_mount_setattr, drzewo, "", AT_EMPTY_PATH, &a, sizeof a) != 0) {
        close(drzewo);
        return -1;
    }
    return drzewo;
}

int energia_zapisz_sys(int drzewo, const char *sciezka, const char *tekst)
{
    int fd = openat(drzewo, sciezka, O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    size_t dl = strlen(tekst);
    ssize_t n;
    if (fd < 0)
        return -1;
    n = write(fd, tekst, dl);
    close(fd);
    return n == (ssize_t)dl ? 0 : -1;
}

static int jest_cpu_numer(const char *nazwa)
{
    if (strncmp(nazwa, "cpu", 3) != 0 || nazwa[3] < '0' || nazwa[3] > '9')
        return 0;
    for (const char *p = nazwa + 3; *p != '\0'; p++)
        if (*p < '0' || *p > '9')
            return 0;
    return 1;
}

static int slowo_na_liscie(const char *lista, const char *szukane)
{
    size_t dl = strlen(szukane);
    const char *p = lista;
    while (*p != '\0') {
        while (*p == ' ' || *p == '\t' || *p == '\n')
            p++;
        if (strncmp(p, szukane, dl) == 0 && (p[dl] == ' ' || p[dl] == '\t' || p[dl] == '\n' || p[dl] == '\0'))
            return 1;
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\n')
            p++;
    }
    return 0;
}

static int zastosuj_cpu(int drzewo)
{
    int ma_epp = access(CPU_KATALOG "/cpu0/cpufreq/energy_performance_preference", R_OK) == 0;
    int ma_gov = access(CPU_KATALOG "/cpu0/cpufreq/scaling_governor", R_OK) == 0;
    const char *cel = ma_epp ? k1_energia_epp_plan(plan_wybrany, bat_obecna, bat_zasilacz)
                             : k1_energia_governor_pasywny(plan_wybrany, bat_obecna, bat_zasilacz);
    DIR *d;
    struct dirent *de;
    int ile = 0;
    if (!ma_epp && !ma_gov)
        return 0;
    d = opendir(CPU_KATALOG);
    if (d == NULL)
        return 0;
    while ((de = readdir(d)) != NULL) {
        char p[160], buf[128];
        ssize_t n;
        if (!jest_cpu_numer(de->d_name) || strlen(de->d_name) > 16)
            continue;
        if (ma_epp) {
            snprintf(p, sizeof p, CPU_KATALOG "/%s/cpufreq/scaling_governor", de->d_name);
            n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
            if (n > 0 && strncmp(buf, "powersave", 9) != 0) {
                snprintf(p, sizeof p, "devices/system/cpu/%s/cpufreq/scaling_governor", de->d_name);
                energia_zapisz_sys(drzewo, p, "powersave");
            }
            snprintf(p, sizeof p, "devices/system/cpu/%s/cpufreq/energy_performance_preference", de->d_name);
            if (energia_zapisz_sys(drzewo, p, cel) == 0)
                ile++;
        } else {
            snprintf(p, sizeof p, CPU_KATALOG "/%s/cpufreq/scaling_available_governors", de->d_name);
            n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
            if (n <= 0)
                continue;
            buf[n] = '\0';
            if (!slowo_na_liscie(buf, cel))
                continue;
            snprintf(p, sizeof p, "devices/system/cpu/%s/cpufreq/scaling_governor", de->d_name);
            if (energia_zapisz_sys(drzewo, p, cel) == 0)
                ile++;
        }
    }
    closedir(d);
    return ile;
}

static void zastosuj_profil(int drzewo)
{
    char wybor[128];
    const char *cel = k1_energia_platform_profile(plan_wybrany, bat_obecna, bat_zasilacz);
    ssize_t n = k1_czytaj_plik(AT_FDCWD, PROFIL_WYBOR, wybor, sizeof wybor - 1);
    if (n <= 0)
        return;
    wybor[n] = '\0';
    if (!slowo_na_liscie(wybor, cel)) {
        if (strcmp(cel, "low-power") == 0 && slowo_na_liscie(wybor, "quiet"))
            cel = "quiet";
        else
            return;
    }
    energia_zapisz_sys(drzewo, "firmware/acpi/platform_profile", cel);
}

/* Sets power_dpm_force_performance_level only for active amdgpu cards (never wakes a sleeping dGPU). */
static void zastosuj_amd_dpm(int drzewo)
{
    const char *dpm = k1_energia_amd_dpm(plan_wybrany, bat_obecna, bat_zasilacz);
    for (int nr = 0; nr < 16; nr++) {
        char sc[96], cel[128];
        int fd;
        ssize_t n;
        snprintf(sc, sizeof sc, SYS "/class/drm/card%d/device/driver", nr);
        n = readlink(sc, cel, sizeof cel - 1);
        if (n <= 0)
            continue;
        cel[n] = '\0';
        if (strstr(cel, "/amdgpu") == NULL && strcmp(cel, "amdgpu") != 0)
            continue;
        snprintf(sc, sizeof sc, SYS "/class/drm/card%d", nr);
        fd = open(sc, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd < 0)
            continue;
        if (!k1_karta_uspiona(fd)) {
            snprintf(sc, sizeof sc, "class/drm/card%d/device/power_dpm_force_performance_level", nr);
            energia_zapisz_sys(drzewo, sc, dpm);
        }
        close(fd);
    }
}

static void zastosuj_gpu_sen(int drzewo)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    const char *cel = gpu_sen_wybrany == K1_GPU_SEN_AKTYWNA ? "on" : "auto";
    if (d == NULL)
        return;
    while ((de = readdir(d)) != NULL) {
        char p[160], buf[32];
        struct stat st;
        uint32_t klasa = 0;
        ssize_t n;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/class", de->d_name);
        n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
        if (n <= 0)
            continue;
        buf[n] = '\0';
        if (k1_energia_czytaj_klase(buf, &klasa) != 0 || (klasa >> 16) != 0x03u)
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/driver", de->d_name);
        if (lstat(p, &st) != 0 || karta_pomiar_jest_ekranem_slot(de->d_name))
            continue;
        snprintf(p, sizeof p, "bus/pci/devices/%s/power/control", de->d_name);
        energia_zapisz_sys(drzewo, p, cel);
    }
    closedir(d);
}

static void zastosuj_wszystko(const char *powod)
{
    int drzewo = energia_otworz_sysfs(), ile;
    if (drzewo < 0)
        return;
    ile = zastosuj_cpu(drzewo);
    zastosuj_profil(drzewo);
    zastosuj_amd_dpm(drzewo);
    zastosuj_gpu_sen(drzewo);
    close(drzewo);
    ust_zmiana = 1;
    k1_log(TAG, "energia: plan %d (aktywny %d), usypianie GPU %d, procesor %d wątków (%s)", plan_wybrany,
           k1_energia_plan_skuteczny(plan_wybrany, bat_obecna, bat_zasilacz), gpu_sen_wybrany, ile, powod);
}

static int pci_rodzic_hda(const char *dev, char *slot, size_t n)
{
    char sc[160], cel[256], *k, *p;
    ssize_t r;
    size_t dl;
    snprintf(sc, sizeof sc, HDA_URZADZENIA "/%s", dev);
    r = readlink(sc, cel, sizeof cel - 1);
    if (r <= 0)
        return -1;
    cel[r] = '\0';
    k = strrchr(cel, '/');
    if (k == NULL)
        return -1;
    *k = '\0';
    p = strrchr(cel, '/');
    p = p != NULL ? p + 1 : cel;
    dl = strlen(p);
    if (dl < 7 || dl > 31 || strchr(p, ':') == NULL || strchr(p, '/') != NULL || strstr(p, "..") != NULL || dl + 1 > n)
        return -1;
    memcpy(slot, p, dl + 1);
    return 0;
}

static int wymus_on_sysfs(int drzewo, const char *pelna_sc, const char *rel_sc)
{
    char buf[32];
    ssize_t n = k1_czytaj_plik(AT_FDCWD, pelna_sc, buf, sizeof buf - 1);
    if (n > 0 && strncmp(buf, "on", 2) == 0 && (buf[2] == '\n' || buf[2] == '\0' || n == 2))
        return 0;
    return energia_zapisz_sys(drzewo, rel_sc, "on") == 0 ? 1 : 0;
}

/* Keep Conexant HDA codecs (0x14f1xxxx) and their parent HDA PCI controller awake (power/control = on) to prevent
 * phantom jack detection after D3/link-reset resume (IdeaPad 110-15ISK CX20751/2, #127). */
void energia_dzwiek_kodeki(void)
{
    DIR *d = opendir(HDA_URZADZENIA);
    struct dirent *de;
    int drzewo = -1;
    if (d == NULL)
        return;
    while ((de = readdir(d)) != NULL) {
        char pelna[160], rel[160], vid[32], slot[32];
        int zmieniono = 0;
        ssize_t n;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        snprintf(pelna, sizeof pelna, HDA_URZADZENIA "/%s/vendor_id", de->d_name);
        n = k1_czytaj_plik(AT_FDCWD, pelna, vid, sizeof vid - 1);
        if (n <= 0)
            continue;
        vid[n] = '\0';
        if (!k1_energia_hda_bez_snu(vid))
            continue;
        if (drzewo < 0) {
            drzewo = energia_otworz_sysfs();
            if (drzewo < 0) {
                k1_log(TAG, "energia: sysfs do zapisu (kodeki HDA): %s", strerror(errno));
                break;
            }
        }
        snprintf(pelna, sizeof pelna, HDA_URZADZENIA "/%s/power/control", de->d_name);
        snprintf(rel, sizeof rel, "bus/hdaudio/devices/%s/power/control", de->d_name);
        zmieniono |= wymus_on_sysfs(drzewo, pelna, rel);
        if (pci_rodzic_hda(de->d_name, slot, sizeof slot) == 0) {
            snprintf(pelna, sizeof pelna, PCI_URZADZENIA "/%s/power/control", slot);
            snprintf(rel, sizeof rel, "bus/pci/devices/%s/power/control", slot);
            zmieniono |= wymus_on_sysfs(drzewo, pelna, rel);
        }
        if (zmieniono) {
            if (n > 0 && vid[n - 1] == '\n')
                vid[n - 1] = '\0';
            k1_log(TAG, "energia: kodek %s (%s) bez usypiania w spoczynku (on)", de->d_name, vid);
        }
    }
    if (drzewo >= 0)
        close(drzewo);
    closedir(d);
}

void energia_start(void)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    int drzewo, ustawiono = 0;
    if (d == NULL)
        return;
    drzewo = energia_otworz_sysfs();
    if (drzewo < 0) {
        k1_log(TAG, "energia: sysfs do zapisu: %s", strerror(errno));
        closedir(d);
        return;
    }
    while ((de = readdir(d)) != NULL) {
        char p[160], buf[32];
        uint32_t klasa = 0;
        ssize_t n;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/class", de->d_name);
        n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
        if (n <= 0)
            continue;
        buf[n] = '\0';
        if (k1_energia_czytaj_klase(buf, &klasa) != 0 || !k1_energia_pci_auto(klasa))
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/control", de->d_name);
        n = k1_czytaj_plik(AT_FDCWD, p, buf, sizeof buf - 1);
        if (n > 0 && strncmp(buf, "auto", 4) == 0)
            continue;
        snprintf(p, sizeof p, "bus/pci/devices/%s/power/control", de->d_name);
        if (energia_zapisz_sys(drzewo, p, "auto") == 0)
            ustawiono++;
    }
    close(drzewo);
    closedir(d);
    if (ustawiono > 0)
        k1_log(TAG, "energia: usypianie urządzeń PCI w spoczynku (auto) włączone dla %d urządzeń", ustawiono);
    energia_dzwiek_kodeki();
}

void energia_zasilanie(int obecna, int zasilacz)
{
    if (zasilanie_znane && obecna == bat_obecna && zasilacz == bat_zasilacz)
        return;
    bat_obecna = obecna;
    bat_zasilacz = zasilacz;
    zasilanie_znane = 1;
    zastosuj_wszystko(obecna && !zasilacz ? "bateria" : "zasilacz");
}

void energia_wczytano(int plan, int gpu_sen)
{
    plan_wybrany = plan >= 0 && plan <= K1_PLAN_MAKS ? plan : K1_PLAN_AUTO;
    gpu_sen_wybrany = gpu_sen >= 0 && gpu_sen <= K1_GPU_SEN_MAKS ? gpu_sen : K1_GPU_SEN_AUTO;
    zastosuj_wszystko("ze skarbca");
}

void energia_ustaw_prosba(int co, int wartosc)
{
    if (co == K1_ENERGIA_CO_PLAN && wartosc >= 0 && wartosc <= K1_PLAN_MAKS)
        plan_wybrany = wartosc;
    else if (co == K1_ENERGIA_CO_GPU && wartosc >= 0 && wartosc <= K1_GPU_SEN_MAKS)
        gpu_sen_wybrany = wartosc;
    else
        return;
    zastosuj_wszystko("zmiana w Ustawieniach");
    energia_ust_zapisz(plan_wybrany, gpu_sen_wybrany);
}

void energia_odswiez_karty(void)
{
    int drzewo = energia_otworz_sysfs();
    if (drzewo < 0)
        return;
    zastosuj_amd_dpm(drzewo);
    zastosuj_gpu_sen(drzewo);
    close(drzewo);
    ust_zmiana = 1;
}

void energia_nowy_kanal_ustawien(void)
{
    ust_zmiana = 1;
    ust_ostatni = 0;
}

int energia_gpu_sen(void)
{
    return gpu_sen_wybrany;
}

void energia_wyslij_ustawieniom(double t)
{
    struct k1_komunikat k;
    int flagi = 0, aktywny;
    if (ustaw_kanal < 0)
        return;
    if (!ust_zmiana && ust_ostatni > 0 && t - ust_ostatni < 2.0)
        return;
    if (access(CPU_KATALOG "/cpu0/cpufreq/energy_performance_preference", R_OK) == 0 ||
        access(CPU_KATALOG "/cpu0/cpufreq/scaling_governor", R_OK) == 0)
        flagi |= K1_ENERGIA_FL_CPU;
    if (access(PROFIL_SCIEZKA, R_OK) == 0)
        flagi |= K1_ENERGIA_FL_PROFIL;
    aktywny = k1_energia_plan_skuteczny(plan_wybrany, bat_obecna, bat_zasilacz);
    k = k1_komunikat_nowy(K1_KOM_ENERGIA_STAN, 0, plan_wybrany, aktywny, gpu_sen_wybrany, karta_pomiar_ile(), flagi);
    if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) != 0)
        return;
    karta_pomiar_dla_ustawien(ustaw_kanal);
    ust_zmiana = 0;
    ust_ostatni = t;
}
