/* K1 — power management rules (0.25.9, #45; 0.25.12, #123): pure decisions shared by nadzorca (energia.c),
 * Ustawienia/Zasoby and host tests (test_energia.c).
 *  - PCI runtime PM (power/control = auto): allow-list of PCI class codes (storage, Ethernet, AMD ACP audio coprocessor,
 *    PCI USB host controllers, SMBus, I2C, SDHC). Never Wi-Fi (0x0280xx — MT7922/mt7921e can wedge on D3cold -> D0;
 *    radio PS handles Wi-Fi power saving), never HD Audio (0x0403xx — snd_hda_intel manages PCI runtime PM itself and
 *    respects NOPM quirks such as ThinkPad X230), never GPUs (0x03xxxx — managed by amdgpu/i915 and K1's GPU sleep
 *    policy), never bridges (0x06xxxx — managed by pcieport), never individual USB HID devices.
 *  - Conexant HDA codecs (0x14f1xxxx) are kept awake (power/control = on) to prevent phantom jack detection after D3/link
 *    reset resume (IdeaPad 110-15ISK CX20751/2, #127).
 *  - Power plans: Automatyczny, Oszczędzanie energii, Zrównoważony, Wysoka wydajność — mapped to CPU EPP / passive
 *    governor, amdgpu DPM, and ACPI platform_profile.
 *  - GPU sleep policy and PCI power state/reason classification without waking D3cold cards. */
#ifndef K1_ENERGIA_H
#define K1_ENERGIA_H

#include <stddef.h>
#include <stdint.h>

enum k1_plan_zasilania {
    K1_PLAN_AUTO = 0,
    K1_PLAN_OSZCZEDNY = 1,
    K1_PLAN_ZROWNOWAZONY = 2,
    K1_PLAN_WYDAJNOSC = 3,
};
#define K1_PLAN_MAKS 3

enum k1_gpu_sen {
    K1_GPU_SEN_AUTO = 0,
    K1_GPU_SEN_AKTYWNA = 1,
};
#define K1_GPU_SEN_MAKS 1

enum k1_energia_co {
    K1_ENERGIA_CO_PLAN = 1,
    K1_ENERGIA_CO_GPU = 2,
};

enum k1_karta_stan {
    K1_KARTA_STAN_NIEZNANY = 0,
    K1_KARTA_STAN_AKTYWNA = 1,
    K1_KARTA_STAN_D3HOT = 2,
    K1_KARTA_STAN_D3COLD = 3,
    K1_KARTA_STAN_BEZ_STEROWNIKA = 4,
};
#define K1_KARTA_STAN_MAKS 4

enum k1_karta_powod {
    K1_KARTA_POW_NIEZNANY = 0,
    K1_KARTA_POW_EKRAN = 1,
    K1_KARTA_POW_SESJE = 2,
    K1_KARTA_POW_OSZCZEDZANIE = 3,
    K1_KARTA_POW_PLAN = 4,
    K1_KARTA_POW_BRAK_STER = 5,
};
#define K1_KARTA_POW_MAKS 5

#define K1_ENERGIA_FL_CPU 1
#define K1_ENERGIA_FL_PROFIL 2
#define K1_ENERGIA_FL_MAKS 3

#define K1_ENERGIA_ZAPIS_BAJTY 12

/* Parses a sysfs PCI "class" file ("0x010802\n") into a 24-bit class code (base<<16 | sub<<8 | prog). 0 or -1. */
int k1_energia_czytaj_klase(const char *tekst, uint32_t *klasa);

/* 1 when a PCI device of 24-bit class `klasa` is safe to put in runtime PM "auto"; 0 otherwise. */
int k1_energia_pci_auto(uint32_t klasa);

/* 1 when a sysfs HDA codec "vendor_id" ("0x14f1510f\n") needs power/control = "on" (Conexant 0x14f1xxxx). */
int k1_energia_hda_bez_snu(const char *vendor_id_tekst);

/* Resolves K1_PLAN_AUTO and invalid values to an effective plan (1..K1_PLAN_MAKS). */
int k1_energia_plan_skuteczny(int plan, int bateria_obecna, int zasilacz);

/* CPU Energy Performance Preference for the current power source (balanced plan). */
const char *k1_energia_epp(int bateria_obecna, int zasilacz);

/* CPU EPP, passive scaling_governor, amdgpu DPM level, and ACPI platform_profile for a plan and power source. */
const char *k1_energia_epp_plan(int plan, int bateria_obecna, int zasilacz);
const char *k1_energia_governor_pasywny(int plan, int bateria_obecna, int zasilacz);
const char *k1_energia_amd_dpm(int plan, int bateria_obecna, int zasilacz);
const char *k1_energia_platform_profile(int plan, int bateria_obecna, int zasilacz);

/* Classifies a PCI GPU's power state from cached sysfs attributes (never wakes a suspended card). */
int k1_energia_karta_stan_z_sysfs(const char *power_state, const char *runtime_status, int ma_sterownik);

/* Encodes/decodes the 12-byte skarbiec object "K1E1" + u32 plan + u32 gpu_sen (little-endian). 0 or -1. */
int k1_energia_zapis_koduj(uint8_t out[K1_ENERGIA_ZAPIS_BAJTY], int plan, int gpu_sen);
int k1_energia_zapis_dekoduj(const uint8_t *b, size_t n, int *plan, int *gpu_sen);

#endif
