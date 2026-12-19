/* K1 Zasoby — the names of devices (modele.c; 0.24.1). Pure: also in the host test test_modele. */
#ifndef K1_ZASOBY_MODELE_H
#define K1_ZASOBY_MODELE_H

#include <stddef.h>
#include <stdint.h>

/* The name of PCI device producent:urzadzenie (or of a USB adapter, usb = 1) into buf; 0 and "" when producent is 0
 * (unknown). */
int model_urzadzenia(char *buf, size_t n, uint16_t producent, uint16_t urzadzenie, int usb);

/* The name of graphics card producent:urzadzenie, revision `rewizja` (0.24.2): from libdrm's amdgpu.ids (AMD: device and
 * revision) or Mesa's pci_ids (Intel: device); a card not in them — its maker's general name ("AMD Radeon", "Intel
 * Graphics", "NVIDIA"); another maker — as model_urzadzenia. 0 and "" when producent is 0. */
int model_karty(char *buf, size_t n, uint16_t producent, uint16_t urzadzenie, uint8_t rewizja);

/* A name tidied in place — the processor's brand string (CPUID 0x80000002..4) or a graphics card's from the tables: without
 * "(R)", "(TM)", bytes outside ASCII ("®"), control bytes, leading, trailing and doubled spaces. */
void model_oczysc(char *s);

#endif
