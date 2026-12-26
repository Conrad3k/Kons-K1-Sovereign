/* K1 bluetooth — the remembered (paired) devices: one object of the service in skarbiec (profile 33 = the owner; the whole
 * vault is encrypted — ADR 0015). Of each: its address, kind and name, the keys the kernel made at pairing (as LOAD_* takes
 * them back), a keyboard's or a mouse's descriptor and maker. Also the radio switch. Pure functions (test_bluetooth_formaty,
 * fuzz_bluetooth). Format 1: "K1BT", version 1, on (0/1), count, 0; per device: address (7), kind, name (32, zeros after
 * it), which keys (bits PAM_*), 0, producer, product, version, length of the descriptor (2 bytes each, little endian), then
 * the keys that are there in the order of their bits and the descriptor. */
#ifndef K1_BLUETOOTH_PAMIEC_H
#define K1_BLUETOOTH_PAMIEC_H

#include <stddef.h>
#include <stdint.h>

#include "hid_opis.h"
#include "k1_bt.h"
#include "mgmt.h"

#define K1_OB_BLUETOOTH 1 /* the object of bluetooth in skarbiec */
#define PAM_KLUCZ 1       /* the classic radio's link key */
#define PAM_LTK 2         /* Low Energy: the key of the connection (K1 leads) … */
#define PAM_LTK2 4        /* … and the one of the other side (older devices) */
#define PAM_IRK 8         /* … and the key to its changing addresses */
#define PAM_BITY 15
#define PAM_WPIS_STALY 50
#define PAM_KLUCZE_DL (MGMT_KLUCZ_DL + 2 * MGMT_LTK_DL + MGMT_IRK_DL)
#define PAM_MAKS (8 + K1_BT_PAMIEC_MAKS * (PAM_WPIS_STALY + PAM_KLUCZE_DL + HID_OPIS_MAKS))

struct pam_wpis {
    struct k1_bt_adres adr;
    uint8_t rodzaj;                 /* K1_BT_R_* */
    char nazwa[K1_BT_NAZWA_MAKS + 1];
    uint8_t klucze;                 /* PAM_* */
    uint8_t klucz[MGMT_KLUCZ_DL], ltk[2][MGMT_LTK_DL], irk[MGMT_IRK_DL];
    uint16_t producent, produkt, wersja;
    uint16_t n_opis;
    uint8_t opis[HID_OPIS_MAKS];
};
struct pamiec {
    int wlaczony, n;
    struct pam_wpis w[K1_BT_PAMIEC_MAKS]; /* the one used last at the end */
};
void pam_pusta(struct pamiec *p);                               /* nothing remembered, the radio on */
int pam_czytaj(const uint8_t *b, size_t n, struct pamiec *p);  /* 0, or -1 (not this format: *p is empty) */
size_t pam_buduj(const struct pamiec *p, uint8_t b[PAM_MAKS]);
struct pam_wpis *pam_znajdz(struct pamiec *p, const struct k1_bt_adres *a); /* NULL: not remembered */
struct pam_wpis *pam_dodaj(struct pamiec *p, const struct pam_wpis *w);     /* the same address: replaced; full: the oldest goes */
void pam_usun(struct pamiec *p, const struct k1_bt_adres *a);               /* its keys wiped */
int pam_na_koniec(struct pamiec *p, const struct k1_bt_adres *a);           /* used now: 1 when the order changed */

#endif
