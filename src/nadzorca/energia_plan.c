/* K1 nadzorca — one row of the power plan on this computer (ADR 0096, 0129). Part of nadzorca (energia.c).
 *
 * Laptops differ in what they let a system set, so nothing here is assumed: every file is looked at first, and a computer
 * without it stays as it is. The processor: its preference (EPP) or, without one, its governor, both out of what the driver
 * names (k1_energia_governor). Turbo: Intel's driver says "no_turbo", the others "boost". The laptop's own profile (fans,
 * power limits — ACPI platform_profile: ASUS, ThinkPads, IdeaPads, HP, Dell, Acer…): the first of the row it knows.
 *
 * Switching turbo off is right only where the processor is quick without it. The kernel says how quick: with turbo off
 * cpuinfo_max_freq is the base clock. Too slow (k1_energia_za_wolny) — turbo comes back and scaling_max_freq stops the
 * clock half way; the next plan takes the stop away. Tested on the host against a pretended sysfs (test_energia_plan.c). */
#include "nadzorca.h"

#include "k1_energia.h"

#define CPU "devices/system/cpu"

static int ograniczony; /* scaling_max_freq is ours */

static int czytaj(const char *sys, const char *plik, char *b, size_t n)
{
    char p[256];
    snprintf(p, sizeof p, "%s/%s", sys, plik);
    return energia_czytaj_sys(p, b, n);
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

/* Calls `co` for every processor; the sum of what it returned. */
static int kazdy(const char *sys, int (*co)(const char *sys, const char *cpu, const void *d), const void *d)
{
    char p[256];
    DIR *k;
    struct dirent *de;
    int ile = 0;
    snprintf(p, sizeof p, "%s/" CPU, sys);
    k = opendir(p);
    while (k != NULL && (de = readdir(k)) != NULL)
        if (jest_cpu_numer(de->d_name))
            ile += co(sys, de->d_name, d);
    if (k != NULL)
        closedir(k);
    return ile;
}

/* One processor: the governor, then the preference (a driver takes it only under its own governor). 1 when set. */
static int watek(const char *sys, const char *cpu, const void *d)
{
    const struct k1_plan_nastawy *n = d;
    char p[160], b[256], jest[64];
    const char *g;
    int epp, ok = 0;
    snprintf(p, sizeof p, CPU "/%s/cpufreq/energy_performance_preference", cpu);
    epp = czytaj(sys, p, b, sizeof b) == 0;
    snprintf(p, sizeof p, CPU "/%s/cpufreq/scaling_available_governors", cpu);
    czytaj(sys, p, b, sizeof b);
    g = k1_energia_governor(b, n->governor, epp);
    snprintf(p, sizeof p, CPU "/%s/cpufreq/scaling_governor", cpu);
    if (g != NULL)
        ok = (czytaj(sys, p, jest, sizeof jest) == 0 && k1_energia_na_liscie(jest, g)) || energia_zapisz_sys(p, g) == 0;
    if (!epp)
        return ok;
    snprintf(p, sizeof p, CPU "/%s/cpufreq/energy_performance_preference", cpu);
    return energia_zapisz_sys(p, n->epp) == 0;
}

/* The highest clock of one processor now, into *d when it is the highest of all. */
static int najszybszy(const char *sys, const char *cpu, const void *d)
{
    long *naj = *(long *const *)d, v;
    char p[160], b[32];
    snprintf(p, sizeof p, CPU "/%s/cpufreq/cpuinfo_max_freq", cpu);
    v = czytaj(sys, p, b, sizeof b) == 0 ? strtol(b, NULL, 10) : 0;
    if (v > *naj)
        *naj = v;
    return 0;
}

/* The highest clock one processor may use: K1's stop (*d = 1) or its own highest again. */
static int gora(const char *sys, const char *cpu, const void *d)
{
    char p[160], b[32];
    long v;
    snprintf(p, sizeof p, CPU "/%s/cpufreq/cpuinfo_max_freq", cpu);
    if (czytaj(sys, p, b, sizeof b) != 0 || (v = strtol(b, NULL, 10)) <= 0)
        return 0;
    if (*(const int *)d && v > K1_ENERGIA_GORA_KHZ)
        v = K1_ENERGIA_GORA_KHZ;
    snprintf(b, sizeof b, "%ld", v);
    snprintf(p, sizeof p, CPU "/%s/cpufreq/scaling_max_freq", cpu);
    return energia_zapisz_sys(p, b) == 0;
}

static int turbo(const char *sys, int wl)
{
    char b[16];
    if (czytaj(sys, CPU "/intel_pstate/no_turbo", b, sizeof b) == 0)
        return energia_zapisz_sys(CPU "/intel_pstate/no_turbo", wl ? "0" : "1") == 0;
    return energia_zapisz_sys(CPU "/cpufreq/boost", wl ? "1" : "0") == 0;
}

/* Turbo as the plan wants it; K1_TURBO_*. */
static int zastosuj_turbo(const char *sys, int wl)
{
    static const int tak = 1, nie = 0;
    long baza = 0, *naj = &baza;
    int jest = turbo(sys, wl), wynik = !jest ? K1_TURBO_BRAK : wl ? K1_TURBO_WL : K1_TURBO_WYL;
    if (jest && !wl) {
        kazdy(sys, najszybszy, &naj);
        if (k1_energia_za_wolny(baza) && turbo(sys, 1) && kazdy(sys, gora, &tak) > 0) {
            ograniczony = 1;
            return K1_TURBO_OGRANICZONE;
        }
    }
    if (ograniczony) /* after turbo: the processor's own highest clock is the full one again */
        kazdy(sys, gora, &nie);
    ograniczony = 0;
    return wynik;
}

/* The laptop's own profile: the one set, or "" when the laptop has none. */
static const char *zastosuj_profil(const char *sys, const struct k1_plan_nastawy *n)
{
    char wybor[128];
    if (czytaj(sys, "firmware/acpi/platform_profile_choices", wybor, sizeof wybor) != 0)
        return "";
    for (size_t i = 0; i < N(n->profil) && n->profil[i] != NULL; i++)
        if (k1_energia_na_liscie(wybor, n->profil[i]))
            return energia_zapisz_sys("firmware/acpi/platform_profile", n->profil[i]) == 0 ? n->profil[i] : "";
    return "";
}

void energia_plan_ustaw(const char *sys, const struct k1_plan_nastawy *n, struct energia_wynik *w)
{
    w->watki = kazdy(sys, watek, n);
    w->turbo = zastosuj_turbo(sys, n->turbo);
    w->profil = zastosuj_profil(sys, n);
}
