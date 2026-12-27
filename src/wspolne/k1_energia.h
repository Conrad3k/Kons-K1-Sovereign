/* K1 — power management rules (0.25.10, #45; power plans: ADR 0096, #123): pure decisions shared by nadzorca
 * (energia.c, karta_stan.c), Ustawienia, Zasoby and the host tests (test_energia.c).
 *  - which PCI and USB devices may sleep while idle (power/control = auto);
 *  - a power plan → one row of settings (K1_PLAN_NASTAWY): processor, turbo, the laptop's own profile, the zones' frames;
 *  - the state of a graphics card and why it is (not) asleep, from files the kernel keeps (reading never wakes a card);
 *  - the plan's object in skarbiec. */
#ifndef K1_ENERGIA_H
#define K1_ENERGIA_H

#include <stddef.h>
#include <stdint.h>

/* The plans on the list in Ustawienia. The numbers are kept in skarbiec: they never change. */
enum k1_plan_zasilania {
    K1_PLAN_AUTO = 0, /* on battery: OSZCZEDNY; on mains or without a battery: ZROWNOWAZONY */
    K1_PLAN_OSZCZEDNY = 1,
    K1_PLAN_ZROWNOWAZONY = 2,
    K1_PLAN_WYDAJNOSC = 3,
};
#define K1_PLAN_MAKS 3

/* May a graphics card nobody uses sleep (the second card of a laptop). In skarbiec too. */
enum k1_gpu_sen {
    K1_GPU_SEN_AUTO = 0,    /* it sleeps and wakes up by itself */
    K1_GPU_SEN_AKTYWNA = 1, /* always ready */
};
#define K1_GPU_SEN_MAKS 1

/* ENERGIA_USTAW a: what changes */
enum k1_energia_co {
    K1_ENERGIA_CO_PLAN = 1,
    K1_ENERGIA_CO_GPU = 2,
};

enum k1_karta_stan {
    K1_KARTA_STAN_NIEZNANY = 0,
    K1_KARTA_STAN_AKTYWNA = 1,       /* D0 */
    K1_KARTA_STAN_D3HOT = 2,         /* asleep, still on power */
    K1_KARTA_STAN_D3COLD = 3,        /* asleep, no power at all */
    K1_KARTA_STAN_BEZ_STEROWNIKA = 4,
};
#define K1_KARTA_STAN_MAKS 4

enum k1_karta_powod {
    K1_KARTA_POW_NIEZNANY = 0,    /* awake and K1 does not use it */
    K1_KARTA_POW_EKRAN = 1,       /* it shows the screen */
    K1_KARTA_POW_SESJE = 2,       /* zones draw with it */
    K1_KARTA_POW_OSZCZEDZANIE = 3, /* asleep: nobody uses it */
    K1_KARTA_POW_USTAWIENIE = 4,  /* K1_GPU_SEN_AKTYWNA keeps it awake */
    K1_KARTA_POW_BRAK_STER = 5,
};
#define K1_KARTA_POW_MAKS 5

/* ENERGIA_STAN e: what this computer lets a plan change, and the second card switched off by the firmware */
#define K1_ENERGIA_FL_CPU 1    /* the processor's preference (EPP or the governor) */
#define K1_ENERGIA_FL_PROFIL 2 /* the laptop's profile (ACPI platform_profile: fans and power limits) */
#define K1_ENERGIA_FL_TURBO 4  /* turbo can be switched off */
#define K1_ENERGIA_FL_ECO 8    /* the firmware keeps the second card disconnected (ASUS "Eco": set in Windows) */
#define K1_ENERGIA_FL_MAKS 15

/* What one plan sets. Words are the kernel's: the first of `profil` this laptop knows is taken. */
struct k1_plan_nastawy {
    const char *epp;       /* energy_performance_preference (Intel HWP, AMD CPPC) */
    const char *governor;  /* a processor without it: scaling_governor (e.g. ThinkPad X230) */
    const char *profil[3]; /* ACPI platform_profile; NULL: no more words */
    int turbo;             /* clocks above the base one */
    int klatki;            /* frames per second a zone's window gets at most; 0: as many as the screen shows */
};

/* The settings of `plan` on this power source; an unknown plan: ZROWNOWAZONY. Never NULL. */
const struct k1_plan_nastawy *k1_plan_nastawy(int plan, int bateria_obecna, int zasilacz);

/* K1_PLAN_AUTO (and an unknown one) → the plan in force, 1..K1_PLAN_MAKS. */
int k1_plan_skuteczny(int plan, int bateria_obecna, int zasilacz);

/* The governor to set, out of the driver's list (scaling_available_governors), for a plan that wants `chciany`; NULL: leave
 * it. `epp`: the processor takes a preference too. A driver that picks the clock itself (Intel HWP, amd-pstate-epp) knows
 * only "performance" and "powersave" — there the second one is the normal, dynamic one, and the only one that takes a
 * preference. Where the kernel picks the clock (a list with schedutil) "powersave" would pin it to the lowest. */
const char *k1_energia_governor(const char *lista, const char *chciany, int epp);

/* A processor for thin laptops (Intel U and Y, Atom) has a base clock of 0.8–1.8 GHz: without turbo it would crawl. When
 * the highest clock without turbo, `baza_khz`, is below K1_ENERGIA_BAZA_KHZ, the plan that wants no turbo leaves it on and
 * stops every processor at K1_ENERGIA_GORA_KHZ instead. 1: do that; an unknown clock (<= 0): 0. */
#define K1_ENERGIA_BAZA_KHZ 2000000
#define K1_ENERGIA_GORA_KHZ 2400000
int k1_energia_za_wolny(long baza_khz);

/* 1 when `slowo` is one of the words of a sysfs list ("quiet balanced performance\n"). */
int k1_energia_na_liscie(const char *lista, const char *slowo);

/* A sysfs PCI "class" file ("0x010802\n") → the 24-bit class (base << 16 | sub << 8 | interface). 0 or -1. */
int k1_energia_czytaj_klase(const char *tekst, uint32_t *klasa);

/* 1 when a PCI device of class `klasa` may sleep while idle (power/control = auto). Not graphics cards (0x03: their own
 * rule, K1_GPU_SEN_*), bridges (0x06: the kernel's pcieport) or anything not named in the list. */
int k1_energia_pci_auto(uint32_t klasa);

/* 1 when a USB device nobody drives may sleep (a camera, Bluetooth, a fingerprint reader: K1 has no driver for them, yet
 * the kernel keeps such a device awake): `klasa` of the device (bDeviceClass), `hid` when one of its interfaces is a
 * keyboard or mouse, `sterownikow` drivers bound to its interfaces. */
int k1_energia_usb_auto(int klasa, int hid, int sterownikow);

/* A PCI card's state from its power_state, power/runtime_status and whether a driver is bound. */
int k1_karta_stan_z_sysfs(const char *power_state, const char *runtime_status, int ma_sterownik);

/* Why it is in that state. */
int k1_karta_powod(int stan, int ekran, int sesje, int gpu_sen, int control_on);

/* The object in skarbiec: "K1E1", plan, gpu_sen (u32 LE each). 0 or -1. */
#define K1_ENERGIA_ZAPIS_BAJTY 12
int k1_energia_zapis_koduj(uint8_t out[K1_ENERGIA_ZAPIS_BAJTY], int plan, int gpu_sen);
int k1_energia_zapis_dekoduj(const uint8_t *b, size_t n, int *plan, int *gpu_sen);

#endif
