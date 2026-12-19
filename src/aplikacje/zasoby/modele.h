/* K1 Zasoby — the names of devices (modele.c; 0.24.1). Pure: also in the host test test_modele. */
#ifndef K1_ZASOBY_MODELE_H
#define K1_ZASOBY_MODELE_H

#include <stddef.h>
#include <stdint.h>

/* The name of PCI device producent:urzadzenie (or of a USB adapter, usb = 1) into buf; 0 and "" when producent is 0
 * (unknown). */
int model_urzadzenia(char *buf, size_t n, uint16_t producent, uint16_t urzadzenie, int usb);

/* The processor's brand string (CPUID 0x80000002..4) tidied in place: without "(R)", "(TM)", control bytes, leading,
 * trailing and doubled spaces. */
void model_procesora_oczysc(char *s);

#endif
