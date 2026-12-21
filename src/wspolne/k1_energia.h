/* K1 — power management rules (0.25.9, #45): pure decisions shared by nadzorca (energia.c) and host tests
 * (test_energia.c).
 *  - PCI runtime PM (power/control = auto): allow-list of PCI class codes (storage, network, audio, PCI USB host
 *    controllers, SMBus, I2C, SDHC). Never GPUs (0x03xxxx — managed by amdgpu/i915), never bridges (0x06xxxx —
 *    managed by pcieport), never individual USB HID devices.
 *  - Dynamic CPU Energy Performance Preference (EPP) for active HWP / amd-pstate-epp drivers: "balance_power" on
 *    battery, "balance_performance" on AC or desktop. */
#ifndef K1_ENERGIA_H
#define K1_ENERGIA_H

#include <stdint.h>

/* Parses a sysfs PCI "class" file ("0x010802\n") into a 24-bit class code (base<<16 | sub<<8 | prog). 0 or -1. */
int k1_energia_czytaj_klase(const char *tekst, uint32_t *klasa);

/* 1 when a PCI device of 24-bit class `klasa` is safe to put in runtime PM "auto"; 0 otherwise. */
int k1_energia_pci_auto(uint32_t klasa);

/* CPU Energy Performance Preference for the current power source (presence of a battery and AC adapter). */
const char *k1_energia_epp(int bateria_obecna, int zasilacz);

#endif
