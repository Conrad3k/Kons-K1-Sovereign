/* K1 nadzorca — runtime power management of PCI controllers and dynamic CPU EPP (0.25.9, #45). Part of nadzorca.
 *
 * sysfs is mounted read-only in K1 (init), so no sandboxed service can write to it. Like jasnosc.c (ADR 0092),
 * nadzorca clones the sysfs mount for the duration of one operation (open_tree + mount_setattr clearing
 * MOUNT_ATTR_RDONLY), writes only the allow-listed files and closes the clone immediately.
 *  - energia_start(): once at boot, sets power/control = "auto" for safe PCI controllers (k1_energia_pci_auto).
 *    GPUs (amdgpu/i915), PCI bridges (pcieport) and USB HID devices are never touched.
 *  - energia_zasilanie(): at boot and on AC/battery changes, for active cpufreq drivers that expose
 *    energy_performance_preference (amd-pstate-epp, Intel HWP), ensures scaling_governor is "powersave" (required so
 *    EPP writes do not fail with -EBUSY) and sets EPP to "balance_power" on battery or "balance_performance" on AC.
 *    Passive drivers without EPP (e.g. ThinkPad X230 intel_cpufreq) are left untouched on schedutil. */
#include "nadzorca.h"

#include "k1_energia.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define CPU_KATALOG SYS "/devices/system/cpu"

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

/* Temporary writable clone of sysfs, valid only until close(); -1 on failure. */
static int otworz_sysfs_zapis(void)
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

static int zapisz_sys(int drzewo, const char *sciezka, const char *tekst)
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

void energia_start(void)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    int drzewo, ustawiono = 0;
    if (d == NULL)
        return;
    drzewo = otworz_sysfs_zapis();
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
        if (zapisz_sys(drzewo, p, "auto") == 0)
            ustawiono++;
    }
    close(drzewo);
    closedir(d);
    if (ustawiono > 0)
        k1_log(TAG, "energia: usypianie urządzeń PCI w spoczynku (auto) włączone dla %d urządzeń", ustawiono);
}

void energia_zasilanie(int obecna, int zasilacz)
{
    static int ost_stan = -1;
    int stan = obecna && !zasilacz ? 1 : 0;
    const char *epp;
    DIR *d;
    struct dirent *de;
    int drzewo, ile = 0;
    if (stan == ost_stan)
        return;
    if (access(CPU_KATALOG "/cpu0/cpufreq/energy_performance_preference", R_OK) != 0) {
        ost_stan = stan; /* passive cpufreq (e.g. X230 intel_cpufreq) or VM: leave governor untouched */
        return;
    }
    d = opendir(CPU_KATALOG);
    if (d == NULL)
        return;
    drzewo = otworz_sysfs_zapis();
    if (drzewo < 0) {
        closedir(d);
        return;
    }
    epp = k1_energia_epp(obecna, zasilacz);
    while ((de = readdir(d)) != NULL) {
        char p[160], gov[32];
        ssize_t n;
        if (!jest_cpu_numer(de->d_name) || strlen(de->d_name) > 16)
            continue;
        snprintf(p, sizeof p, CPU_KATALOG "/%s/cpufreq/scaling_governor", de->d_name);
        n = k1_czytaj_plik(AT_FDCWD, p, gov, sizeof gov - 1);
        if (n > 0 && strncmp(gov, "powersave", 9) != 0) {
            snprintf(p, sizeof p, "devices/system/cpu/%s/cpufreq/scaling_governor", de->d_name);
            zapisz_sys(drzewo, p, "powersave");
        }
        snprintf(p, sizeof p, "devices/system/cpu/%s/cpufreq/energy_performance_preference", de->d_name);
        if (zapisz_sys(drzewo, p, epp) == 0)
            ile++;
    }
    close(drzewo);
    closedir(d);
    ost_stan = stan;
    if (ile > 0)
        k1_log(TAG, "energia: procesor (%d wątków) — tryb %s (%s)", ile, epp, stan ? "bateria" : "zasilacz");
}
