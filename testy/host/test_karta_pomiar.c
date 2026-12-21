/* Host test (0.10.10 step 2): the numbers of the graphics card in Zasoby — how busy it was from the time it slept (i915
 * RC6), its power draw from RAPL's energy counter (with the counter's wrap); (0.10.11 step 3) which file of the card each
 * reading comes from — a card's directory as an older i915 shows it and as Meteor Lake does (two parts, gt0 and gt1). */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "k1_karta_pomiar.h"
#include "k1_test_host.h"

static char kat[64];

static void plik(const char *nazwa, const char *tresc)
{
    char s[160];
    FILE *f;
    snprintf(s, sizeof s, "%s/%s", kat, nazwa);
    f = fopen(s, "w");
    if (f != NULL) {
        fputs(tresc, f);
        fclose(f);
    }
}

static void katalog(const char *nazwa)
{
    char s[160];
    snprintf(s, sizeof s, "%s/%s", kat, nazwa);
    mkdir(s, 0700);
}

static void t_pliki(void)
{
    uint64_t v = 0;
    int fd;
    snprintf(kat, sizeof kat, "/tmp/k1-karta-XXXXXX");
    if (mkdtemp(kat) == NULL) {
        EXPECT(0);
        return;
    }
    fd = open(kat, O_RDONLY | O_DIRECTORY);
    /* an older i915 card (a kernel without gt/): only the card's own files */
    katalog("power");
    plik("power/rc6_residency_ms", "123456\n");
    plik("gt_act_freq_mhz", "300\n");
    plik("gt_RP0_freq_mhz", "1050\n");
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_SEN, &v) == 0 && v == 123456);
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT, &v) == 0 && v == 300);
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT_NAJW, &v) == 0 && v == 1050);
    EXPECT(k1_karta_sen(fd, &v) == 0 && v == 123456); /* no RC6p (Skylake and later): RC6 alone */
    /* Ivy Bridge (X230, 0.25.6): idle, it sleeps in RC6p — RC6 barely moves; all the sleep counts */
    plik("power/rc6p_residency_ms", "800000\n");
    plik("power/rc6pp_residency_ms", "44\n");
    EXPECT(k1_karta_sen(fd, &v) == 0 && v == 123456 + 800000 + 44);
    {
        uint64_t s0, s1;
        EXPECT(k1_karta_sen(fd, &s0) == 0);
        plik("power/rc6_residency_ms", "123466\n"); /* 1 s: 10 ms in RC6, 985 ms in RC6p */
        plik("power/rc6p_residency_ms", "800985\n");
        EXPECT(k1_karta_sen(fd, &s1) == 0);
        EXPECT(k1_karta_obciazenie(s0, s1, 1.0) == 5); /* 0.5 %, not 99 % */
        plik("power/rc6p_residency_ms", "x\n");          /* a broken deeper file: RC6 still counts */
        plik("power/rc6pp_residency_ms", "");
        EXPECT(k1_karta_sen(fd, &v) == 0 && v == 123466);
        plik("power/rc6_residency_ms", "123456\n");
    }
    /* Meteor Lake: gt0 (graphics) and gt1 (media); the card's own files are the min / max of both — gt0 wins */
    katalog("gt"), katalog("gt/gt0"), katalog("gt/gt1");
    plik("gt/gt0/rc6_residency_ms", "5000\n");
    plik("gt/gt0/rps_act_freq_mhz", "1800\n");
    plik("gt/gt0/rps_RP0_freq_mhz", "2250\n");
    plik("gt/gt1/rc6_residency_ms", "900\n");
    plik("gt/gt1/rps_act_freq_mhz", "0\n");
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_SEN, &v) == 0 && v == 5000);
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT, &v) == 0 && v == 1800);
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT_NAJW, &v) == 0 && v == 2250);
    /* not a number, an empty file, no card, an unknown reading */
    plik("gt/gt0/rps_act_freq_mhz", "abc\n");
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT, &v) == -1);
    plik("gt/gt0/rps_act_freq_mhz", "12x\n");
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT, &v) == -1);
    plik("gt/gt0/rps_act_freq_mhz", "");
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_TAKT, &v) == -1);
    EXPECT(k1_karta_czytaj(-1, K1_KARTA_SEN, &v) == -1);
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_ODCZYTY, &v) == -1);
    /* without RC6 at all (a card that never sleeps — CONFIG_PM off in i915's eyes): unknown */
    {
        char s[160];
        snprintf(s, sizeof s, "%s/gt/gt0/rc6_residency_ms", kat), unlink(s);
        snprintf(s, sizeof s, "%s/power/rc6_residency_ms", kat), unlink(s);
    }
    EXPECT(k1_karta_czytaj(fd, K1_KARTA_SEN, &v) == -1);
    EXPECT(k1_karta_sen(fd, &v) == -1); /* RC6p without RC6: still unknown */
    EXPECT(k1_karta_sen(-1, &v) == -1);
    close(fd);
    {
        static const char *const kolejno[] = { "gt/gt0/rps_act_freq_mhz", "gt/gt0/rps_RP0_freq_mhz", "gt/gt1/rc6_residency_ms",
                                               "gt/gt1/rps_act_freq_mhz", "gt_act_freq_mhz", "gt_RP0_freq_mhz",
                                               "power/rc6p_residency_ms", "power/rc6pp_residency_ms" };
        static const char *const katalogi[] = { "gt/gt0", "gt/gt1", "gt", "power", "" };
        char s[160];
        for (size_t i = 0; i < sizeof kolejno / sizeof kolejno[0]; i++)
            snprintf(s, sizeof s, "%s/%s", kat, kolejno[i]), unlink(s);
        for (size_t i = 0; i < sizeof katalogi / sizeof katalogi[0]; i++) {
            snprintf(s, sizeof s, "%s/%s", kat, katalogi[i]);
            EXPECT(rmdir(s) == 0);
        }
    }
}

/* amdgpu (0.14.8 step 3): pp_dpm_sclk as a Radeon (three levels) and an APU (two, the marked one in the middle) give it */
static void t_amd(void)
{
    uint64_t akt = 0, najw = 0;
    EXPECT(k1_karta_amd_takt("0: 500Mhz \n1: 1700Mhz *\n2: 2435Mhz \n", &akt, &najw) == 0 && akt == 1700 && najw == 2435);
    EXPECT(k1_karta_amd_takt("0: 200Mhz *\n1: 2400Mhz\n", &akt, &najw) == 0 && akt == 200 && najw == 2400);
    EXPECT(k1_karta_amd_takt("0: 800Mhz *", &akt, &najw) == 0 && akt == 800 && najw == 800);
    EXPECT(k1_karta_amd_takt("0: 500Mhz \n1: 1700Mhz \n", &akt, &najw) == -1); /* nothing marked */
    EXPECT(k1_karta_amd_takt("", &akt, &najw) == -1);
    EXPECT(k1_karta_amd_takt(NULL, &akt, &najw) == -1);
    EXPECT(k1_karta_amd_takt("0: 500 *\n", &akt, &najw) == -1);
    EXPECT(k1_karta_amd_takt("0:500Mhz *\n", &akt, &najw) == -1);
    EXPECT(k1_karta_amd_takt("x: 500Mhz *\n", &akt, &najw) == -1);
    EXPECT(k1_karta_amd_takt("0: 500Mhz *x\n", &akt, &najw) == -1);
    EXPECT(k1_karta_amd_takt("0: 99999999Mhz *\n", &akt, &najw) == -1);
}

/* 0.25.7: how busy an amdgpu card is from the kernel's count of work per open file (fdinfo, as amdgpu_show_fdinfo and
 * drm_show_fdinfo write it) */
static const char *FDINFO_A = "pos:\t0\nflags:\t02100002\nmnt_id:\t17\nino:\t5\ndrm-driver:\tamdgpu\n"
                              "drm-client-id:\t7\ndrm-pdev:\t0000:03:00.0\npasid:\t32770\n"
                              "drm-memory-vram:\t1024 KiB\ndrm-engine-gfx:\t400000000 ns\n"
                              "drm-engine-dec:\t100000000 ns\ndrm-engine-dec:\t50000000 ns\n";

static void t_praca(void)
{
    static struct k1_karta_praca p0, p1;
    static char b[512];
    EXPECT(k1_karta_fdinfo(FDINFO_A, "0000:03:00.0", &p0) == 1 && p0.n == 1 && p0.k[0].id == 7);
    EXPECT(k1_karta_fdinfo(FDINFO_A, "0000:03:00.0", &p0) == 0 && p0.n == 1); /* the same file twice (a dup): once */
    EXPECT(k1_karta_fdinfo(FDINFO_A, "0000:04:00.0", &p1) == 0 && p1.n == 0); /* the other card */
    EXPECT(k1_karta_fdinfo(FDINFO_A, "0000:03:00", &p1) == 0);                /* only the whole address */
    EXPECT(k1_karta_fdinfo("pos:\t0\nflags:\t02\n", "0000:03:00.0", &p1) == 0); /* not a card's file */
    EXPECT(k1_karta_fdinfo("drm-pdev:\t0000:03:00.0\n", "0000:03:00.0", &p1) == 0); /* no client id */
    /* a second later: the file worked 500 ms more on gfx and 100 ms on dec; a new file 300 ms on gfx */
    snprintf(b, sizeof b, "drm-client-id:\t7\ndrm-pdev:\t0000:03:00.0\ndrm-engine-gfx:\t900000000 ns\n"
                          "drm-engine-dec:\t250000000 ns\n");
    EXPECT(k1_karta_fdinfo(b, "0000:03:00.0", &p1) == 1);
    EXPECT(k1_karta_fdinfo("drm-client-id:\t9\ndrm-pdev:\t0000:03:00.0\ndrm-engine-gfx:\t300000000 ns\n",
                           "0000:03:00.0", &p1) == 1);
    EXPECT(k1_karta_obciazenie_pracy(&p0, &p1, 1.0) == 800); /* gfx: 500 + 300 ms of 1 s */
    EXPECT(k1_karta_obciazenie_pracy(&p0, &p1, 2.0) == 400);
    EXPECT(k1_karta_obciazenie_pracy(&p0, &p1, 0.5) == 1000); /* more than the time (two queues at once): 100 % */
    EXPECT(k1_karta_obciazenie_pracy(&p0, &p1, 0.0) == -1);
    EXPECT(k1_karta_obciazenie_pracy(&p1, &p1, 1.0) == 0);    /* nothing new */
    EXPECT(k1_karta_obciazenie_pracy(&p1, &p0, 1.0) == 0);    /* file 9 closed, file 7 counted less: never below 0 */
    memset(&p1, 0, sizeof p1);
    EXPECT(k1_karta_obciazenie_pracy(&p0, &p1, 1.0) == 0);    /* no file open: the card does nothing for K1 */
    /* the list full: no more */
    memset(&p1, 0, sizeof p1);
    for (int i = 0; i < K1_KARTA_KLIENCI + 2; i++) {
        snprintf(b, sizeof b, "drm-client-id:\t%d\ndrm-pdev:\t0000:03:00.0\n", i);
        EXPECT(k1_karta_fdinfo(b, "0000:03:00.0", &p1) == (i < K1_KARTA_KLIENCI));
    }
    EXPECT(p1.n == K1_KARTA_KLIENCI);
}

/* 0.25.10 (#45): runtime PM status of a GPU — Zasoby skips reading sysfs clocks/sensors of a sleeping dGPU so it
 * does not wake it every second. */
static void t_uspiona(void)
{
    int fd;
    char s[160];
    snprintf(kat, sizeof kat, "/tmp/k1-karta-pm-XXXXXX");
    if (mkdtemp(kat) == NULL) {
        EXPECT(0);
        return;
    }
    fd = open(kat, O_RDONLY | O_DIRECTORY);
    EXPECT(k1_karta_uspiona(-1) == 0);
    EXPECT(k1_karta_uspiona(fd) == 0); /* missing device/power/runtime_status */
    katalog("device"), katalog("device/power");
    plik("device/power/runtime_status", "active\n");
    EXPECT(k1_karta_uspiona(fd) == 0);
    plik("device/power/runtime_status", "suspending\n");
    EXPECT(k1_karta_uspiona(fd) == 0);
    plik("device/power/runtime_status", "suspended\n");
    EXPECT(k1_karta_uspiona(fd) == 1);
    plik("device/power/runtime_status", "suspended");
    EXPECT(k1_karta_uspiona(fd) == 1);
    close(fd);
    snprintf(s, sizeof s, "%s/device/power/runtime_status", kat);
    unlink(s);
    snprintf(s, sizeof s, "%s/device/power", kat);
    EXPECT(rmdir(s) == 0);
    snprintf(s, sizeof s, "%s/device", kat);
    EXPECT(rmdir(s) == 0);
    EXPECT(rmdir(kat) == 0);
}

int main(void)
{
    t_pliki();
    t_uspiona();
    t_amd();
    t_praca();
    /* busy: 1 s, asleep 250 ms → 75 %; asleep the whole time → 0; never asleep → 100 % */
    EXPECT(k1_karta_obciazenie(1000, 1250, 1.0) == 750);
    EXPECT(k1_karta_obciazenie(1000, 2000, 1.0) == 0);
    EXPECT(k1_karta_obciazenie(5, 5, 1.0) == 1000);
    EXPECT(k1_karta_obciazenie(0, 1100, 1.0) == 0);      /* the counter a step ahead of our clock: not below 0 % */
    EXPECT(k1_karta_obciazenie(1000, 999, 1.0) == -1);   /* went back (the driver started again) */
    EXPECT(k1_karta_obciazenie(0, 0, 0.0) == -1);        /* no time between the readings */
    EXPECT(k1_karta_obciazenie(0, 500, 2.0) == 750);
    /* power: 5 J in 1 s → 5 W; 2 J in 0.5 s → 4 W */
    EXPECT(k1_karta_moc_mw(1000000, 6000000, 0, 1.0) == 5000);
    EXPECT(k1_karta_moc_mw(0, 2000000, 0, 0.5) == 4000);
    EXPECT(k1_karta_moc_mw(7, 7, 0, 1.0) == 0);
    /* the counter wrapped at its range: 262143328850 µJ (a usual max_energy_range_uj) */
    EXPECT(k1_karta_moc_mw(262143328850ull - 1000000, 2000000, 262143328850ull, 1.0) == 3000);
    EXPECT(k1_karta_moc_mw(10, 5, 0, 1.0) == -1);        /* went back, no range known */
    EXPECT(k1_karta_moc_mw(10, 5, 8, 1.0) == -1);        /* an earlier reading beyond the range */
    EXPECT(k1_karta_moc_mw(0, 2000000000000ull, 0, 1.0) == -1); /* 2 MW: a firmware's error */
    EXPECT(k1_karta_moc_mw(0, 1000, 0, 0.0) == -1);
    return K1_TEST_KONIEC("test_karta_pomiar");
}
