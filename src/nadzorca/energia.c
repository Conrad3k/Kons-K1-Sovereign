/* K1 nadzorca — power management: what sleeps while idle and the power plan (0.25.10, #45; ADR 0096, #123).
 *
 * sysfs is mounted read-only in K1 (init), so no sandboxed service can write to it. Like jasnosc.c (ADR 0092),
 * nadzorca clones the sysfs mount for the duration of one operation (open_tree + mount_setattr clearing
 * MOUNT_ATTR_RDONLY), writes only the files named here and closes the clone immediately.
 *  - energia_start(): at boot, power/control = "auto" for the PCI devices that may sleep while idle (k1_energia_pci_auto).
 *  - The plan (chosen in Ustawienia, kept in skarbiec — energia_ust.c) is one row of k1_plan_nastawy(): the processor's
 *    preference, turbo, the laptop's profile and how many frames per second the zones' windows get (ekran). It is set
 *    again when the plan changes and when the charger comes or goes.
 *  - The second graphics card: may it sleep (karta_stan.c).
 * Part of nadzorca. */
#include "nadzorca.h"

#include "k1_energia.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define CPU_KATALOG SYS "/devices/system/cpu"
#define CPU_ZAPIS "devices/system/cpu" /* the same place under the writable clone */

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

static int plan = K1_PLAN_AUTO, gpu_sen = K1_GPU_SEN_AUTO; /* chosen in Ustawienia */
static int bat_obecna, bat_zasilacz = 1, zasilanie_znane;
static int klatki_wyslane = -1;       /* what ekran got (KLATKI_STREF) */
static struct k1_komunikat ust_ma;    /* the ENERGIA_STAN Ustawienia got */
static int ust_wie;
static double ust_nastepny;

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

/* The text of a sysfs file, NUL-terminated ("" when it cannot be read). */
int energia_czytaj_sys(const char *sciezka, char *b, size_t n)
{
    ssize_t r = k1_czytaj_plik(AT_FDCWD, sciezka, b, n - 1);
    b[r > 0 ? r : 0] = '\0';
    return r > 0 ? 0 : -1;
}

static int jest_cpu_numer(const char *nazwa)
{
    if (strncmp(nazwa, "cpu", 3) != 0 || nazwa[3] < '0' || nazwa[3] > '9' || strlen(nazwa) > 16)
        return 0;
    for (const char *p = nazwa + 3; *p != '\0'; p++)
        if (*p < '0' || *p > '9')
            return 0;
    return 1;
}

/* One processor: its EPP (the driver takes it only under the governor "powersave", which there is not the slow one), or
 * the governor when the processor has no EPP. 1 when set. */
static int zastosuj_watek(int drzewo, const char *cpu, const struct k1_plan_nastawy *n)
{
    char p[160], b[128];
    snprintf(p, sizeof p, CPU_KATALOG "/%s/cpufreq/energy_performance_preference", cpu);
    if (energia_czytaj_sys(p, b, sizeof b) == 0) {
        snprintf(p, sizeof p, CPU_KATALOG "/%s/cpufreq/scaling_governor", cpu);
        if (energia_czytaj_sys(p, b, sizeof b) == 0 && !k1_energia_na_liscie(b, "powersave")) {
            snprintf(p, sizeof p, CPU_ZAPIS "/%s/cpufreq/scaling_governor", cpu);
            energia_zapisz_sys(drzewo, p, "powersave");
        }
        snprintf(p, sizeof p, CPU_ZAPIS "/%s/cpufreq/energy_performance_preference", cpu);
        return energia_zapisz_sys(drzewo, p, n->epp) == 0;
    }
    snprintf(p, sizeof p, CPU_KATALOG "/%s/cpufreq/scaling_available_governors", cpu);
    if (energia_czytaj_sys(p, b, sizeof b) != 0 || !k1_energia_na_liscie(b, n->governor))
        return 0;
    snprintf(p, sizeof p, CPU_ZAPIS "/%s/cpufreq/scaling_governor", cpu);
    return energia_zapisz_sys(drzewo, p, n->governor) == 0;
}

static int zastosuj_procesor(int drzewo, const struct k1_plan_nastawy *n)
{
    DIR *d = opendir(CPU_KATALOG);
    struct dirent *de;
    int ile = 0;
    while (d != NULL && (de = readdir(d)) != NULL)
        if (jest_cpu_numer(de->d_name))
            ile += zastosuj_watek(drzewo, de->d_name, n);
    if (d != NULL)
        closedir(d);
    return ile;
}

/* Turbo on or off: Intel's driver says "no_turbo", the others "boost". 1 when this computer has either and it is set. */
static int zastosuj_turbo(int drzewo, int turbo)
{
    if (access(CPU_KATALOG "/intel_pstate/no_turbo", F_OK) == 0)
        return energia_zapisz_sys(drzewo, CPU_ZAPIS "/intel_pstate/no_turbo", turbo ? "0" : "1") == 0;
    return energia_zapisz_sys(drzewo, CPU_ZAPIS "/cpufreq/boost", turbo ? "1" : "0") == 0;
}

/* The laptop's own profile (fans, power limits — ACPI platform_profile: ASUS, ThinkPads since 2018 …); the one set or
 * "" when the laptop has none. */
static const char *zastosuj_profil(int drzewo, const struct k1_plan_nastawy *n)
{
    char wybor[128];
    if (energia_czytaj_sys(SYS "/firmware/acpi/platform_profile_choices", wybor, sizeof wybor) != 0)
        return "";
    for (size_t i = 0; i < N(n->profil); i++)
        if (k1_energia_na_liscie(wybor, n->profil[i]))
            return energia_zapisz_sys(drzewo, "firmware/acpi/platform_profile", n->profil[i]) == 0 ? n->profil[i] : "";
    return "";
}

/* How many frames per second the zones' windows get, to ekran — when the plan changes it and when ekran starts. */
void energia_dla_ekranu(int od_nowa)
{
    int klatki = k1_plan_nastawy(plan, bat_obecna, bat_zasilacz)->klatki;
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_KLATKI_STREF, 0, klatki, 0, 0, 0, 0);
    if (od_nowa)
        klatki_wyslane = -1;
    if (do_ekranu_fd() < 0 || klatki == (klatki_wyslane < 0 ? 0 : klatki_wyslane))
        return; /* ekran starts without a limit */
    if (k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, -1) == 0)
        klatki_wyslane = klatki;
}

static const char *nazwa_planu(int p)
{
    static const char *const nazwy[] = { "automatyczny", "oszczędzanie energii", "zrównoważony", "wysoka wydajność" };
    return nazwy[p >= 0 && p <= K1_PLAN_MAKS ? p : 0];
}

/* The plan for the report: chosen, in force, and the second card's choice. */
const char *energia_opis(void)
{
    static char b[192];
    snprintf(b, sizeof b, "Plan zasilania: %s, w mocy: %s; druga karta graficzna: %s%s", nazwa_planu(plan),
             nazwa_planu(k1_plan_skuteczny(plan, bat_obecna, bat_zasilacz)),
             gpu_sen == K1_GPU_SEN_AKTYWNA ? "zawsze gotowa" : "śpi, gdy nie jest potrzebna",
             karta_eco() ? "; odłączona w firmware (dgpu_disable)" : "");
    return b;
}

static void zastosuj(const char *powod)
{
    const struct k1_plan_nastawy *n = k1_plan_nastawy(plan, bat_obecna, bat_zasilacz);
    int drzewo, ile, turbo;
    const char *profil;
    energia_dla_ekranu(0);
    if ((drzewo = energia_otworz_sysfs()) < 0) {
        k1_log(TAG, "energia: sysfs do zapisu: %s", strerror(errno));
        return;
    }
    ile = zastosuj_procesor(drzewo, n);
    turbo = zastosuj_turbo(drzewo, n->turbo);
    profil = zastosuj_profil(drzewo, n);
    karta_sen_zastosuj(drzewo, gpu_sen);
    close(drzewo);
    ust_nastepny = 0;
    k1_log(TAG, "energia: plan %s → %s (%s): procesor %d wątków, turbo %s, profil laptopa %s, strefy %s", nazwa_planu(plan),
           nazwa_planu(k1_plan_skuteczny(plan, bat_obecna, bat_zasilacz)), powod, ile,
           !turbo ? "bez wpływu" : n->turbo ? "włączone" : "wyłączone", profil[0] ? profil : "brak",
           n->klatki ? "najwyżej 60 klatek/s" : "bez limitu klatek");
}

void energia_start(void)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    int drzewo = energia_otworz_sysfs(), ustawiono = 0;
    if (drzewo < 0)
        k1_log(TAG, "energia: sysfs do zapisu: %s", strerror(errno));
    while (d != NULL && drzewo >= 0 && (de = readdir(d)) != NULL) {
        char p[160], buf[32];
        uint32_t klasa = 0;
        if (de->d_name[0] == '.' || strlen(de->d_name) > 48)
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/class", de->d_name);
        if (energia_czytaj_sys(p, buf, sizeof buf) != 0 || k1_energia_czytaj_klase(buf, &klasa) != 0 ||
            !k1_energia_pci_auto(klasa))
            continue;
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/control", de->d_name);
        if (energia_czytaj_sys(p, buf, sizeof buf) != 0 || k1_energia_na_liscie(buf, "auto"))
            continue;
        snprintf(p, sizeof p, "bus/pci/devices/%s/power/control", de->d_name);
        ustawiono += energia_zapisz_sys(drzewo, p, "auto") == 0;
    }
    if (d != NULL)
        closedir(d);
    if (drzewo >= 0)
        close(drzewo);
    if (ustawiono > 0)
        k1_log(TAG, "energia: usypianie urządzeń PCI w spoczynku (auto) włączone dla %d urządzeń", ustawiono);
}

void energia_zasilanie(int obecna, int zasilacz)
{
    if (zasilanie_znane && obecna == bat_obecna && zasilacz == bat_zasilacz)
        return;
    bat_obecna = obecna;
    bat_zasilacz = zasilacz;
    zasilanie_znane = 1;
    zastosuj(obecna && !zasilacz ? "bateria" : obecna ? "zasilacz" : "bez baterii");
}

int energia_bateria(void)
{
    return bat_obecna;
}

/* The choice kept in skarbiec (energia_ust.c, once after the vault opens). */
void energia_wczytano(int nowy_plan, int nowy_gpu)
{
    if (nowy_plan == plan && nowy_gpu == gpu_sen)
        return;
    plan = nowy_plan;
    gpu_sen = nowy_gpu;
    zastosuj("zapisany wybór");
}

/* ENERGIA_USTAW from Ustawienia (its fields checked: k1_kom_nadzorca.c). */
void energia_ustaw_prosba(int co, int wartosc)
{
    if (co == K1_ENERGIA_CO_PLAN)
        plan = wartosc;
    else
        gpu_sen = wartosc;
    zastosuj("wybór w Ustawieniach");
    energia_ust_zapisz(plan, gpu_sen);
}

/* A graphics card appeared (its driver came later, or the card itself): the choice about sleep applies to it too. */
void energia_nowe_karty(void)
{
    int drzewo = energia_otworz_sysfs();
    if (drzewo < 0)
        return;
    karta_sen_zastosuj(drzewo, gpu_sen);
    close(drzewo);
    ust_nastepny = 0;
}

int energia_gpu_sen(void)
{
    return gpu_sen;
}

void energia_nowy_kanal_ustawien(void)
{
    ust_wie = 0;
    ust_nastepny = 0;
    karta_eco_sprawdz(); /* a question to the firmware: only when somebody looks */
}

/* ENERGIA_STAN and the cards' states to Ustawienia: at once after a change, otherwise every 2 s — only what changed. */
void energia_wyslij_ustawieniom(double t)
{
    struct k1_komunikat k;
    int flagi = 0;
    if (ustaw_kanal < 0 || t < ust_nastepny)
        return;
    ust_nastepny = t + 2.0;
    if (access(CPU_KATALOG "/cpu0/cpufreq/scaling_governor", F_OK) == 0)
        flagi |= K1_ENERGIA_FL_CPU;
    if (access(CPU_KATALOG "/intel_pstate/no_turbo", F_OK) == 0 || access(CPU_KATALOG "/cpufreq/boost", F_OK) == 0)
        flagi |= K1_ENERGIA_FL_TURBO;
    if (access(SYS "/firmware/acpi/platform_profile", F_OK) == 0)
        flagi |= K1_ENERGIA_FL_PROFIL;
    if (karta_eco())
        flagi |= K1_ENERGIA_FL_ECO;
    k = k1_komunikat_nowy(K1_KOM_ENERGIA_STAN, 0, plan, k1_plan_skuteczny(plan, bat_obecna, bat_zasilacz), gpu_sen,
                          karta_pomiar_ile(), flagi);
    if (karta_pomiar_dla_ustawien(ustaw_kanal, !ust_wie) != 0) {
        ust_wie = 0; /* the channel is full: everything again on the next pass */
        return;
    }
    if (ust_wie && memcmp(&k, &ust_ma, sizeof k) == 0)
        return;
    ust_wie = k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) == 0;
    ust_ma = k;
}
