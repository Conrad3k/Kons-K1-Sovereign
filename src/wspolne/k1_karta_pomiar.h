/* K1 — the numbers of the graphics card in Zasoby (0.10.10 step 2): pure arithmetic on what nadzorca reads in sysfs —
 * the time the card spent idle (i915: rc6_residency_ms, RC6 = the card asleep) and the energy counter of RAPL's
 * "uncore" domain (powercap: energy_uj, wraps at max_energy_range_uj) — and (0.10.11 step 3) which file of the card each
 * reading comes from; (0.14.8 step 3) the clocks of an amdgpu card. Host test: test_karta_pomiar. */
#ifndef K1_KARTA_POMIAR_H
#define K1_KARTA_POMIAR_H

#include <stdint.h>

#include "k1_komunikat.h" /* K1_KARTA_MHZ_MAKS, K1_MOC_MAKS_MW */

/* How busy the card was between two readings, ‰ (0..1000): the share of the time it was not asleep. -1: unknown
 * (no time between them, the counter went back). */
int32_t k1_karta_obciazenie(uint64_t rc6_ms0, uint64_t rc6_ms1, double dt_s);

/* The card's power draw between two readings of the energy counter, mW (0..K1_MOC_MAKS_MW); the counter wraps at
 * `zakres_uj` (0: unknown — a counter that went back is then -1). -1: unknown. */
int32_t k1_karta_moc_mw(uint64_t e0_uj, uint64_t e1_uj, uint64_t zakres_uj, double dt_s);

/* The readings of an i915 card (0.10.11 step 3, P17) — one table K1_KARTA_PLIKI in k1_karta_pomiar.c: each from the
 * first file of its row that exists under the card's directory (drm/cardN). First gt/gt0/ — the graphics part: Meteor /
 * Arrow Lake have a second part (gt1, media), and the card's own files then give the smaller (RC6) or the larger (clocks)
 * of both (i915: gt/intel_gt_sysfs_pm.c). Then the card's own files (every i915 has them). */
enum k1_karta_odczyt {
    K1_KARTA_SEN,       /* the time the card slept since it started, ms */
    K1_KARTA_SEN_P,     /* the same in the deeper RC6p (Sandy and Ivy Bridge only: no file elsewhere), ms */
    K1_KARTA_SEN_PP,    /* the same in the deepest RC6pp, ms */
    K1_KARTA_TAKT,      /* its clock now, MHz */
    K1_KARTA_TAKT_NAJW, /* its highest clock, MHz */
    K1_KARTA_ODCZYTY
};

/* The reading `co` of the card whose directory is open as `katalog`: 0 and *v, -1 (no such file, not a number). */
int k1_karta_czytaj(int katalog, enum k1_karta_odczyt co, uint64_t *v);

/* All the time the card slept, ms (0.25.6): RC6 plus RC6p and RC6pp where the card has them. An idle Ivy Bridge
 * (X230) sleeps in RC6p, which its rc6_residency_ms does not count — with RC6 alone the card read 100 % busy even on an
 * empty desktop. 0 and *v, -1 (no RC6 file). */
int k1_karta_sen(int katalog, uint64_t *v);

/* An amdgpu card (0.14.8 step 3, ADR 0077): its clocks from the text of device/pp_dpm_sclk — one level a line,
 * "<n>: <MHz>Mhz", the current one marked " *" (amdgpu_pm.c). *akt the marked level, *najw the highest. 0, or -1 (no
 * marked level, a line not in this form, a clock above K1_KARTA_MHZ_MAKS). How busy it is the driver says itself:
 * device/gpu_busy_percent (0..100). */
int k1_karta_amd_takt(const char *tekst, uint64_t *akt, uint64_t *najw);

/* 1 when the card's PCI device is currently runtime-suspended (device/power/runtime_status == "suspended"), else 0.
 * Checked before reading amdgpu hwmon/DPM sysfs files so Zasoby never wakes a sleeping secondary dGPU (BOCO). */
int k1_karta_uspiona(int katalog);

/* 0.25.7 (the owner 2026-12-20: on AMD Zasoby jumped between 100 % and 0 %): how busy an amdgpu card is from the time
 * it worked on K1's requests — the kernel's count per open file of the card (fdinfo, drm-usage-stats: "drm-engine-<part>:
 * <n> ns", summed over all the time the file is open). gpu_busy_percent is one look of the card's firmware at an instant:
 * read once a second it is a coin toss. The open files are the brokers' (posrednik: each context of a zone its own file);
 * a file is known by "drm-client-id", the card by "drm-pdev" (its PCI address). */
#define K1_KARTA_KLIENCI 64 /* open files of the card counted, at most */
enum { K1_KARTA_SILNIKI = 8 }; /* the parts of the card amdgpu names (amdgpu_fdinfo.c): gfx, compute, dma, dec … */
struct k1_karta_praca {
    int n;
    struct {
        uint64_t id;                     /* drm-client-id */
        uint64_t ns[K1_KARTA_SILNIKI];   /* the time each part worked for this file, ns */
    } k[K1_KARTA_KLIENCI];
};

/* The fdinfo text of one open file (NUL-terminated) into *p when it is a file of the card `pdev` ("0000:03:00.0"):
 * 1 added, 0 not that card's (another file, another card, a file already counted, the list full). */
int k1_karta_fdinfo(const char *tekst, const char *pdev, struct k1_karta_praca *p);

/* How busy the card was between two countings, ‰ (0..1000): the busiest part's work over the time between them. A file
 * opened in between counts from 0, one closed in between is gone (its last moments lost). -1: no time between them. */
int32_t k1_karta_obciazenie_pracy(const struct k1_karta_praca *p0, const struct k1_karta_praca *p1, double dt_s);

#endif
