/* K1 — the devices of the computer no driver took, in the owner's words (0.33.6, ADR 0138): what a PCI or USB device without a
 * driver is — a camera, a sound card — when it is a thing the owner could miss. Bridges, sensors and what nobody would look for
 * are 0: the report lists them all with their numbers. Pure; nadzorca reads sysfs (sprzet_brak.c), Ustawienia → Informacje
 * shows it, test_usb_siec checks this. */
#ifndef K1_BEZ_STER_H
#define K1_BEZ_STER_H

#include <stdint.h>

#include "k1_usb_siec.h"

enum k1_brak_rodzaj { /* bits: SPRZET_BRAK a */
    K1_BRAK_KAMERA = 1,
    K1_BRAK_GRAFIKA = 2, /* the card of the screen: the picture comes from the firmware */
    K1_BRAK_DZWIEK = 4,
    K1_BRAK_SIEC = 8,
    K1_BRAK_BLUETOOTH = 16,
    K1_BRAK_DYSK = 32,
    K1_BRAK_KARTY_PAMIECI = 64,
    K1_BRAK_WSZYSTKO = 127,
};
#define K1_BRAK_MAKS 999 /* SPRZET_BRAK b: so many devices, more is this */

/* A PCI device without a driver: one K1_BRAK_*, or 0. `klasa`: the 24 bits of sysfs `class`; `pierwsza`: the card the computer
 * started its screen on (a second one without a driver is K1's choice, k1_moduly_dopasuj). */
int k1_brak_pci(uint32_t klasa, unsigned producent, int pierwsza);

/* A USB device: 0 also when any of its interfaces has a driver. */
int k1_brak_usb(const struct k1_usb_urzadzenie *u);

#endif
