/* K1 bluetooth — asking a device of the classic radio for its list of services (SDP: Bluetooth Core, vol 3 part B): what a
 * keyboard sends (its HID report descriptor) and who made it. Only questions: K1 answers none. Pure functions
 * (test_bluetooth_hid, fuzz_bluetooth): every byte of an answer is hostile. */
#ifndef K1_BLUETOOTH_SDP_H
#define K1_BLUETOOTH_SDP_H

#include <stddef.h>
#include <stdint.h>

#define SDP_LISTA_MAKS 8192 /* an answer in all its parts: a HID descriptor is at most 4 KiB */
#define SDP_PYTANIE_MAKS 48
#define SDP_USLUGA_HID 0x1124
#define SDP_USLUGA_PNP 0x1200 /* who made the device */

/* One question, its answer in parts */
struct sdp_pytanie {
    uint16_t usluga, nr;
    uint8_t dalej[17]; /* the continuation state as it came: its length, its bytes */
    uint8_t lista[SDP_LISTA_MAKS];
    size_t n;
};
void sdp_zacznij(struct sdp_pytanie *p, uint16_t usluga);
size_t sdp_zapytaj(struct sdp_pytanie *p, uint8_t b[SDP_PYTANIE_MAKS]); /* the packet to send now: its length */
int sdp_odpowiedz(struct sdp_pytanie *p, const uint8_t *b, size_t n);  /* 1: the whole answer; 0: ask on; -1: not an answer */

/* From the whole answer: the HID report descriptor (its length, *opis in `lista`), or -1 */
int sdp_opis_hid(const struct sdp_pytanie *p, const uint8_t **opis);
/* From the answer about SDP_USLUGA_PNP: 0, or -1 (nothing changed) */
int sdp_producent(const struct sdp_pytanie *p, uint16_t *producent, uint16_t *produkt, uint16_t *wersja);

#endif
