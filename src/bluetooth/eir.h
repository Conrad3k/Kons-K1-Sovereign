/* K1 bluetooth — what a device says about itself before anyone connects: the Extended Inquiry Response of the classic radio,
 * the advertising data of Low Energy (Bluetooth Core, vol 3 part C, 8 and 11: fields of 1 byte length, 1 byte type, data)
 * — its name, its class, what it offers. Pure functions (test_bluetooth_formaty, fuzz_bluetooth): the bytes are hostile. */
#ifndef K1_BLUETOOTH_EIR_H
#define K1_BLUETOOTH_EIR_H

#include <stddef.h>
#include <stdint.h>

#include "k1_bt.h"

struct eir_opis {
    char nazwa[K1_BT_NAZWA_MAKS + 1]; /* cleaned: valid UTF-8 without control characters, cut at a character; "" none */
    int cala_nazwa;                   /* not the shortened one */
    uint32_t klasa;                   /* class of device (24 bits), 0: none */
    int wyglad;                       /* appearance (Low Energy), -1: none */
    int hid, hogp, glosnik;           /* it offers: HID (0x1124), HID over GATT (0x1812), an audio sink (0x110B) */
};
void eir_czytaj(const uint8_t *b, size_t n, struct eir_opis *o); /* a field that runs past the end: the rest is not read */

/* Bytes from the air → a name for the screen (`cel`: K1_BT_NAZWA_MAKS + 1): what k1_wifi_nazwa_dobra accepts, or "". */
void eir_nazwa(const uint8_t *b, size_t n, char *cel);

/* What the device is (K1_BT_R_*) from its class (bits 8–12 the major, 2–7 the minor: the Assigned Numbers), its appearance and
 * what it offers; *obslugiwane: K1 can use it (a keyboard, a mouse, headphones, a speaker). */
int eir_rodzaj(const struct eir_opis *o, int *obslugiwane);

#endif
