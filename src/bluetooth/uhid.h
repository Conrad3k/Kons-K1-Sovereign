/* K1 bluetooth — the kernel's side of a keyboard or a mouse: a node of /dev/uhid (linux/uhid.h) that nadzorca opened. The
 * kernel parses the descriptor and the reports as of any keyboard and makes an input device; `wejscie` gets it from nadzorca. */
#ifndef K1_BLUETOOTH_UHID_H
#define K1_BLUETOOTH_UHID_H

#include <stddef.h>
#include <stdint.h>

#include "hid_opis.h"
#include "pamiec.h"

enum { UHID_NIC = 0, UHID_WYJSCIE_R, UHID_CZYTAJ_R, UHID_USTAW_R, UHID_KONIEC_R = -1 };
struct uhid_prosba {
    uint32_t id;                    /* CZYTAJ, USTAW: to answer with */
    uint8_t numer;
    int rodzaj;                     /* HID_WEJSCIE, HID_WYJSCIE, HID_CECHA (hogp.h) */
    uint8_t dane[HID_RAPORT_MAKS];  /* WYJSCIE, USTAW: the report as the device takes it (its number first, if it has one) */
    size_t n;
};
int uhid_utworz(int fd, const struct pam_wpis *w); /* 0, or -1: the kernel refused the descriptor */
int uhid_raport(int fd, const uint8_t *b, size_t n);
int uhid_czytaj(int fd, struct uhid_prosba *p);    /* one event: UHID_*_R */
void uhid_odpowiedz(int fd, uint32_t id, int ustaw, int blad, const uint8_t *b, size_t n);

#endif
