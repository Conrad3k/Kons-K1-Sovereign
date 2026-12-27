/* Host test: one row of the power plan on different computers (src/nadzorca/energia_plan.c; ADR 0096, 0129). A pretended
 * sysfs in a temporary directory; the two functions of energia.c that touch it are here, and the writing one answers as
 * the kernel's drivers do: it refuses a word that is not on the list, refuses a preference under "performance", and
 * changes cpuinfo_max_freq with turbo. */
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "k1_energia.h"
#include "k1_test_host.h"
#include "nadzorca.h"

static char baza[200];
static long zegar_bazowy, zegar_turbo; /* kHz */

static void plik(const char *p, const char *t)
{
    char s[400];
    FILE *f;
    snprintf(s, sizeof s, "%s/%s", baza, p);
    for (char *c = s + strlen(baza) + 1; (c = strchr(c, '/')) != NULL; c++) {
        *c = '\0';
        mkdir(s, 0700);
        *c = '/';
    }
    f = fopen(s, "w");
    EXPECT(f != NULL);
    if (f != NULL) {
        fputs(t, f);
        fclose(f);
    }
}

static const char *co(const char *p)
{
    static char b[4][128];
    static int i;
    char s[400];
    FILE *f;
    i = (i + 1) % 4;
    snprintf(s, sizeof s, "%s/%s", baza, p);
    b[i][0] = '\0';
    f = fopen(s, "r");
    if (f != NULL) {
        if (fgets(b[i], sizeof b[i], f) == NULL)
            b[i][0] = '\0';
        fclose(f);
    }
    b[i][strcspn(b[i], "\n")] = '\0';
    return b[i];
}

static int jest(const char *p, const char *t)
{
    return strcmp(co(p), t) == 0;
}

int energia_czytaj_sys(const char *sciezka, char *b, size_t n)
{
    FILE *f = fopen(sciezka, "r");
    size_t r = f != NULL ? fread(b, 1, n - 1, f) : 0;
    b[r] = '\0';
    if (f != NULL)
        fclose(f);
    return r > 0 ? 0 : -1;
}

/* The same word in the directory of the file: "cpu0/cpufreq/scaling_governor" → "…/<inny>" */
static const char *obok(const char *sciezka, const char *inny)
{
    static char p[300];
    snprintf(p, sizeof p, "%.*s/%s", (int)(strrchr(sciezka, '/') - sciezka), sciezka, inny);
    return p;
}

int energia_zapisz_sys(const char *sciezka, const char *tekst)
{
    const char *n = strrchr(sciezka, '/') + 1;
    char s[400], b[32];
    int turbo = strcmp(n, "no_turbo") == 0 ? 0 : strcmp(n, "boost") == 0 ? 1 : -1;
    snprintf(s, sizeof s, "%s/%s", baza, sciezka);
    if (access(s, F_OK) != 0)
        return -1;
    if (strcmp(n, "scaling_governor") == 0 && !k1_energia_na_liscie(co(obok(sciezka, "scaling_available_governors")), tekst))
        return -1;
    if (strcmp(n, "energy_performance_preference") == 0 && jest(obok(sciezka, "scaling_governor"), "performance"))
        return -1;
    if (strcmp(n, "platform_profile") == 0 && !k1_energia_na_liscie(co(obok(sciezka, "platform_profile_choices")), tekst))
        return -1;
    plik(sciezka, tekst);
    if (turbo >= 0) { /* two processors; the second one of a slower kind */
        long k = (tekst[0] == '1') == turbo ? zegar_turbo : zegar_bazowy;
        snprintf(b, sizeof b, "%ld\n", k);
        plik("devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", b);
        snprintf(b, sizeof b, "%ld\n", k * 3 / 4);
        plik("devices/system/cpu/cpu1/cpufreq/cpuinfo_max_freq", b);
    }
    return 0;
}

#define CPU0 "devices/system/cpu/cpu0/cpufreq/"
#define CPU1 "devices/system/cpu/cpu1/cpufreq/"

/* A computer: its governors (the first is set), a preference or not, the file of turbo ("" none), profiles ("" none). */
static void komputer(const char *nazwa, const char *governory, int epp, const char *turbo, long baza_khz, long turbo_khz,
                     const char *choices)
{
    static char katalog[160];
    char b[160];
    if (katalog[0] == '\0')
        snprintf(katalog, sizeof katalog, "%.159s", baza);
    snprintf(baza, sizeof baza, "%s/%.30s", katalog, nazwa);
    mkdir(baza, 0700);
    zegar_bazowy = baza_khz;
    zegar_turbo = turbo_khz;
    for (int i = 0; i < 2; i++) {
        char p[96];
        snprintf(p, sizeof p, "devices/system/cpu/cpu%d/cpufreq/", i);
#define W(co_, t_) (snprintf(b, sizeof b, "%s%s", p, co_), plik(b, t_))
        W("scaling_available_governors", governory);
        snprintf(b, sizeof b, "%.*s\n", (int)strcspn(governory, " "), governory);
        plik(i ? CPU1 "scaling_governor" : CPU0 "scaling_governor", b);
        if (epp)
            W("energy_performance_preference", "balance_performance\n");
        snprintf(b, sizeof b, "%ld\n", i ? turbo_khz * 3 / 4 : turbo_khz);
        plik(i ? CPU1 "cpuinfo_max_freq" : CPU0 "cpuinfo_max_freq", b);
        plik(i ? CPU1 "scaling_max_freq" : CPU0 "scaling_max_freq", b);
    }
    plik("devices/system/cpu/cpufreq/policy0/x", "0\n"); /* directories that are no processors */
    plik("devices/system/cpu/cpuidle/x", "0\n");
    if (turbo[0])
        plik(turbo, strstr(turbo, "no_turbo") ? "0\n" : "1\n");
    if (choices[0]) {
        plik("firmware/acpi/platform_profile_choices", choices);
        plik("firmware/acpi/platform_profile", "balanced\n");
    }
}

static struct energia_wynik ustaw(int plan, int zasilacz)
{
    struct energia_wynik w;
    energia_plan_ustaw(baza, k1_plan_nastawy(plan, 1, zasilacz), &w);
    return w;
}

#define NO_TURBO "devices/system/cpu/intel_pstate/no_turbo"
#define BOOST "devices/system/cpu/cpufreq/boost"

int main(void)
{
    struct energia_wynik w;
    snprintf(baza, sizeof baza, "%s/k1-plan-XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(baza) == NULL)
        return 1;

    /* a quick processor with a preference (Intel HWP), a ThinkPad's profiles */
    komputer("hwp", "performance powersave\n", 1, NO_TURBO, 2600000, 4400000, "low-power balanced performance\n");
    w = ustaw(K1_PLAN_AUTO, 0);
    EXPECT(w.watki == 2 && w.turbo == K1_TURBO_WYL && strcmp(w.profil, "low-power") == 0);
    EXPECT(jest(CPU0 "scaling_governor", "powersave") && jest(CPU1 "energy_performance_preference", "power"));
    EXPECT(jest(NO_TURBO, "1") && jest(CPU0 "scaling_max_freq", "4400000")); /* no stop of K1's */
    w = ustaw(K1_PLAN_WYDAJNOSC, 0);
    EXPECT(w.watki == 2 && w.turbo == K1_TURBO_WL && jest(CPU0 "energy_performance_preference", "performance") &&
           jest(CPU0 "scaling_governor", "powersave") && jest(NO_TURBO, "0") && jest("firmware/acpi/platform_profile", "performance"));

    /* a thin laptop: 1.3 GHz without turbo — turbo stays, both kinds of processors stop at 2.4 GHz; then the full clock */
    komputer("cienki", "performance powersave\n", 1, NO_TURBO, 1300000, 4600000, "quiet balanced performance\n");
    w = ustaw(K1_PLAN_AUTO, 0);
    EXPECT(w.turbo == K1_TURBO_OGRANICZONE && jest(NO_TURBO, "0") && strcmp(w.profil, "quiet") == 0);
    EXPECT(jest(CPU0 "scaling_max_freq", "2400000") && jest(CPU1 "scaling_max_freq", "2400000"));
    w = ustaw(K1_PLAN_OSZCZEDNY, 0); /* once more: the same */
    EXPECT(w.turbo == K1_TURBO_OGRANICZONE && jest(CPU0 "scaling_max_freq", "2400000"));
    w = ustaw(K1_PLAN_AUTO, 1); /* the charger */
    EXPECT(w.turbo == K1_TURBO_WL && jest(CPU0 "scaling_max_freq", "4600000") && jest(CPU1 "scaling_max_freq", "3450000"));

    /* no preference, the kernel picks the clock (ThinkPad X230: intel_cpufreq; an old Ryzen: acpi-cpufreq, "boost") */
    komputer("bez-epp", "powersave performance schedutil\n", 0, BOOST, 2300000, 3700000, "");
    w = ustaw(K1_PLAN_AUTO, 0);
    EXPECT(w.watki == 2 && w.turbo == K1_TURBO_WYL && w.profil[0] == '\0' && jest(CPU0 "scaling_governor", "schedutil") &&
           jest(BOOST, "0"));
    w = ustaw(K1_PLAN_WYDAJNOSC, 1);
    EXPECT(w.watki == 2 && w.turbo == K1_TURBO_WL && jest(CPU1 "scaling_governor", "performance") && jest(BOOST, "1"));

    /* the driver picks the clock but takes no preference: back from "performance" to its dynamic governor */
    komputer("bez-preferencji", "performance powersave\n", 0, "", 2000000, 3000000, "cool balanced performance\n");
    ustaw(K1_PLAN_WYDAJNOSC, 1);
    EXPECT(jest(CPU0 "scaling_governor", "performance"));
    w = ustaw(K1_PLAN_AUTO, 0);
    EXPECT(w.watki == 2 && w.turbo == K1_TURBO_BRAK && jest(CPU0 "scaling_governor", "powersave") && strcmp(w.profil, "cool") == 0);

    /* a virtual machine: nothing to set, nothing written */
    komputer("nic", "\n", 0, "", 0, 0, "");
    w = ustaw(K1_PLAN_OSZCZEDNY, 0);
    EXPECT(w.watki == 0 && w.turbo == K1_TURBO_BRAK && w.profil[0] == '\0');
    /* profiles K1 does not know */
    komputer("obce", "schedutil\n", 0, "", 0, 0, "custom max-power\n");
    EXPECT(ustaw(K1_PLAN_WYDAJNOSC, 1).profil[0] == '\0' && jest("firmware/acpi/platform_profile", "balanced"));
    return K1_TEST_KONIEC("test_energia_plan");
}
