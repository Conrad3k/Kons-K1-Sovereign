/* K1 bluetooth — a look at the HID report descriptor a device sent (USB HID 1.11, 6.2.2), before the kernel's parser gets it
 * (drivers/hid/hid-core.c): the kernel reads hostile descriptors since USB, but a device through the air is one more way to
 * it, so what a keyboard or a mouse never needs stops here. Pure functions (test_bluetooth_hid, fuzz_bluetooth). */
#ifndef K1_BLUETOOTH_HID_OPIS_H
#define K1_BLUETOOTH_HID_OPIS_H

#include <stddef.h>
#include <stdint.h>

#define HID_OPIS_MAKS 4096     /* HID_MAX_DESCRIPTOR_SIZE */
#define HID_RAPORT_MAKS 256    /* bytes of one report K1 passes on, with its number */

struct hid_opis {
    uint16_t dl[256];   /* bytes of the input report of each number (without the number), 0: there is none */
    int numery;         /* the reports have numbers: the first byte of each */
    int klawiatura, mysz, dotyk; /* its application collections: a keyboard or a keypad, a pointer, a touchpad */
};
/* 0, or -1: not a descriptor K1 passes on (cut off, too long a report, no input at all, deeper than 8 collections) */
int hid_opis_sprawdz(const uint8_t *b, size_t n, struct hid_opis *o);

#endif
