/* K1 nadzorca — where the watts go: the part "Energia" of the report (ADR 0096). Part of nadzorca (raport.c).
 *
 * The laptop's power draw alone does not say what draws it. Every 15 s (with the battery's read, energia_probka) nadzorca
 * keeps one sample of the last five minutes: the whole laptop (the battery, only when it feeds it), the processor and its
 * parts (RAPL's energy counters: powercap) and which graphics card slept. The report adds what the plan set, as the kernel
 * says it now, how long the processor slept in each state since the start, and the links that never save power. Numbers
 * and the kernel's own words only (niezmiennik 8); a sleeping card stays asleep (karta_stan.c). */
#include "nadzorca.h"

#include "k1_energia.h"
#include "k1_karta_pomiar.h"

#define CPU SYS "/devices/system/cpu"
#define RAPL SYS "/class/powercap"
#define PCI SYS "/bus/pci/devices"
#define PROBKI 20
#define PROBKA_CO_S 14.0 /* just under BATERIA_CO: every battery read, but not each of the quick ones */
#define DZIEDZINY 6
#define STANY_CPU 10

static struct dziedzina {
    char kat[24], nazwa[16]; /* "intel-rapl:0", the kernel's name ("package-0", "core", "psys"…) */
    uint64_t zakres, e;      /* where the counter wraps; the counter at the last sample, µJ */
    int jest;
} dziedziny[DZIEDZINY];
static int n_dziedzin = -1; /* -1: not looked for yet */

static struct {
    double t;
    int32_t laptop_mw, moc_mw[DZIEDZINY]; /* -1: unknown */
    int8_t zasilacz, stan[K1_ZASOBY_KARTY_MAKS]; /* K1_KARTA_STAN_* */
} probki[PROBKI];
static int n_probek; /* all taken: the last one is probki[(n_probek - 1) % PROBKI] */

/* One line of a sysfs file, without its end ("?" when unreadable). */
static const char *slowo(const char *sciezka, char *b, size_t n)
{
    if (energia_czytaj_sys(sciezka, b, n) != 0)
        snprintf(b, n, "?");
    b[strcspn(b, "\n")] = '\0';
    for (char *p = b; *p != '\0'; p++)
        if ((unsigned char)*p < 0x20 || (unsigned char)*p >= 0x7f)
            *p = '?';
    return b;
}

static int liczba(const char *sciezka, uint64_t *v)
{
    char b[32], *k;
    if (energia_czytaj_sys(sciezka, b, sizeof b) != 0)
        return -1;
    *v = strtoull(b, &k, 10);
    return k != b ? 0 : -1;
}

static void dodaj_dziedzine(const char *kat)
{
    struct dziedzina *d = &dziedziny[n_dziedzin];
    char s[96];
    snprintf(s, sizeof s, RAPL "/%s/name", kat);
    if (n_dziedzin == DZIEDZINY || access(s, F_OK) != 0)
        return;
    snprintf(d->kat, sizeof d->kat, "%s", kat);
    slowo(s, d->nazwa, sizeof d->nazwa);
    snprintf(s, sizeof s, RAPL "/%s/max_energy_range_uj", kat);
    if (liczba(s, &d->zakres) != 0)
        d->zakres = 0;
    n_dziedzin++;
}

static void znajdz_dziedziny(void)
{
    char kat[24];
    n_dziedzin = 0;
    for (int i = 0; i < 2; i++) { /* the processor; "psys" (the whole computer) where the firmware counts it */
        snprintf(kat, sizeof kat, "intel-rapl:%d", i);
        dodaj_dziedzine(kat);
        for (int j = 0; j < 4; j++) {
            snprintf(kat, sizeof kat, "intel-rapl:%d:%d", i, j);
            dodaj_dziedzine(kat);
        }
    }
}

void energia_probka(double t, const struct k1_bateria *b)
{
    double dt = n_probek ? t - probki[(n_probek - 1) % PROBKI].t : 0;
    int i = n_probek % PROBKI;
    if (n_probek && dt < PROBKA_CO_S)
        return;
    if (n_dziedzin < 0)
        znajdz_dziedziny();
    probki[i].t = t;
    probki[i].zasilacz = (int8_t)b->zasilacz;
    probki[i].laptop_mw = b->obecna && b->stan == K1_BAT_ROZLADOWANIE && b->moc_mw >= 0 && b->moc_mw <= K1_MOC_MAKS_MW
                              ? (int32_t)b->moc_mw : -1;
    for (int j = 0; j < DZIEDZINY; j++) {
        struct dziedzina *d = &dziedziny[j];
        char s[96];
        uint64_t e = 0;
        int ma;
        snprintf(s, sizeof s, RAPL "/%s/energy_uj", d->kat);
        ma = j < n_dziedzin && liczba(s, &e) == 0;
        probki[i].moc_mw[j] = ma && d->jest ? k1_karta_moc_mw(d->e, e, d->zakres, dt) : -1;
        d->e = e, d->jest = ma;
    }
    for (int j = 0; j < K1_ZASOBY_KARTY_MAKS; j++)
        probki[i].stan[j] = (int8_t)karta_pomiar_stan(j);
    n_probek++;
}

static size_t waty(char *b, size_t n, size_t p, const char *co, int32_t mw)
{
    return mw < 0 ? p : raport_dopisz(b, n, p, ", %s %d.%d W", co, (int)(mw / 1000), (int)(mw % 1000 / 100));
}

static size_t raport_probek(char *b, size_t n, size_t p)
{
    static const char *const stany[] = { "stan nieznany", "pracuje", "śpi (D3hot)", "śpi (D3cold)", "bez sterownika" };
    int od = n_probek > PROBKI ? n_probek - PROBKI : 0;
    p = raport_dopisz(b, n, p, "Pobór mocy (średnio między próbkami; laptop — z baterii, reszta — liczniki procesora):\r\n");
    for (int i = od; i < n_probek; i++) {
        int k = i % PROBKI;
        p = raport_dopisz(b, n, p, "  %4d s temu, %s", (int)(k1_teraz() - probki[k].t),
                          probki[k].zasilacz ? "zasilacz" : "bateria");
        p = waty(b, n, p, "laptop", probki[k].laptop_mw);
        for (int j = 0; j < n_dziedzin; j++)
            p = waty(b, n, p, dziedziny[j].nazwa, probki[k].moc_mw[j]);
        for (int j = 0; j < karta_pomiar_ile() && j < K1_ZASOBY_KARTY_MAKS; j++)
            p = raport_dopisz(b, n, p, ", karta %d %s", j + 1, stany[probki[k].stan[j]]);
        p = raport_dopisz(b, n, p, "\r\n");
    }
    return n_probek ? p : raport_dopisz(b, n, p, "  brak próbek\r\n");
}

/* How long the processors slept in each state since the start, % of the time: a laptop that draws much while nothing
 * happens is one whose processor never reaches the last (deepest) one. */
static size_t raport_snu(char *b, size_t n, size_t p)
{
    double ile = od_startu_systemu() * 1e6;
    p = raport_dopisz(b, n, p, "Sen procesora od startu:");
    for (int s = 0; s < STANY_CPU; s++) {
        char sc[128], nazwa[24];
        uint64_t suma = 0, v;
        int cpu = 0;
        for (;; cpu++) {
            snprintf(sc, sizeof sc, CPU "/cpu%d/cpuidle/state%d/time", cpu, s);
            if (liczba(sc, &v) != 0)
                break;
            suma += v;
        }
        if (cpu == 0)
            return raport_dopisz(b, n, p, "%s\r\n", s ? "" : " nieznany");
        snprintf(sc, sizeof sc, CPU "/cpu0/cpuidle/state%d/name", s);
        p = raport_dopisz(b, n, p, " %s %d%%", slowo(sc, nazwa, sizeof nazwa), (int)((double)suma * 100 / (ile * cpu)));
    }
    return raport_dopisz(b, n, p, "\r\n");
}

/* The computer's own sleep (0.29.0, ADR 0109): how many worked, what refused the last time, how much of it the hardware
 * spent in its deepest state (the kernel knows it only for S0ix). */
static size_t raport_uspienia(char *b, size_t n, size_t p)
{
    char tryb[48], ile[16], zle[16], krok[32], urz[64], gleboko[24], suma[24];
    slowo(SYS "/power/mem_sleep", tryb, sizeof tryb);
    slowo(SYS "/power/suspend_stats/success", ile, sizeof ile);
    slowo(SYS "/power/suspend_stats/fail", zle, sizeof zle);
    slowo(SYS "/power/suspend_stats/last_failed_step", krok, sizeof krok);
    slowo(SYS "/power/suspend_stats/last_failed_dev", urz, sizeof urz);
    slowo(SYS "/power/suspend_stats/last_hw_sleep", gleboko, sizeof gleboko);
    slowo(SYS "/power/suspend_stats/total_hw_sleep", suma, sizeof suma);
    p = raport_dopisz(b, n, p, "Uśpienie: %s; udane %s, nieudane %s", tryb, ile, zle);
    if (strcmp(zle, "0") != 0)
        p = raport_dopisz(b, n, p, " (ostatnio: krok %s, urządzenie %s)", krok, urz[0] ? urz : "-");
    return raport_dopisz(b, n, p, "; najgłębszy stan: ostatnio %s us, razem %s us\r\n", gleboko, suma);
}

/* The PCI devices whose link may not rest while idle (ASPM L1 off): one such link keeps the whole processor awake. */
static size_t raport_laczy(char *b, size_t n, size_t p)
{
    DIR *d = opendir(PCI);
    struct dirent *e;
    char s[160], w[64];
    int ile = 0;
    p = raport_dopisz(b, n, p, "Łącza PCI: zasada %s; bez oszczędzania (L1):",
                      slowo(SYS "/module/pcie_aspm/parameters/policy", w, sizeof w));
    while (d != NULL && (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.' || strlen(e->d_name) > 16)
            continue;
        snprintf(s, sizeof s, PCI "/%s/link/l1_aspm", e->d_name);
        if (energia_czytaj_sys(s, w, sizeof w) == 0 && w[0] == '0')
            p = raport_dopisz(b, n, p, " %s", e->d_name), ile++;
    }
    if (d != NULL)
        closedir(d);
    return raport_dopisz(b, n, p, "%s\r\n", ile ? "" : " żadne");
}

size_t raport_energia(char *b, size_t n, size_t p)
{
    char ster[32], gov[32], epp[32], turbo[8], profil[32];
    int intel = access(CPU "/intel_pstate/no_turbo", F_OK) == 0;
    p = raport_dopisz(b, n, p, "\r\nEnergia\r\n-------\r\n%s\r\n", energia_opis());
    slowo(CPU "/cpu0/cpufreq/scaling_driver", ster, sizeof ster);
    slowo(CPU "/cpu0/cpufreq/scaling_governor", gov, sizeof gov);
    slowo(CPU "/cpu0/cpufreq/energy_performance_preference", epp, sizeof epp);
    slowo(intel ? CPU "/intel_pstate/no_turbo" : CPU "/cpufreq/boost", turbo, sizeof turbo);
    slowo(SYS "/firmware/acpi/platform_profile", profil, sizeof profil);
    p = raport_dopisz(b, n, p, "Procesor: %s, %s, preferencja %s, turbo %s; profil laptopa: %s\r\n", ster, gov, epp,
                      turbo[0] == '?' ? "?" : (turbo[0] == '1') != intel ? "tak" : "nie", profil);
    p = raport_snu(b, n, p);
    p = raport_uspienia(b, n, p);
    p = raport_laczy(b, n, p);
    return raport_probek(b, n, p);
}
