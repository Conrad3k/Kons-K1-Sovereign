/* K1 in-system test — the pretend Bluetooth adapter and the devices around it (0.31.5, ADR 0127; scripts/test-bluetooth.sh): what
 * its parts share. t_bt_karta.c: the adapter behind /dev/vhci (the kernel talks to it as to a real one: HCI commands and
 * events), t_bt_urzadzenia.c: a keyboard and headphones of the classic radio (L2CAP, SDP, HID, AVDTP), t_bt_le.c: a mouse of
 * Low Energy (advertising, pairing "Just Works", attributes). None of it uses the code under test. */
#ifndef K1_T_BT_H
#define K1_T_BT_H

#include "k1_test.h"

enum { BT_KLAWIATURA = 0, BT_SLUCHAWKI, BT_TELEFON, BT_MYSZ, BT_URZADZENIA };
extern const uint8_t bt_adresy[BT_URZADZENIA][6];
extern const char *const bt_nazwy[BT_URZADZENIA];
extern const uint8_t bt_karta_adres[6];
#define BT_UCHWYT(d) (0x40 + (d)) /* the connection handle of device d */
double bt_teraz(void);

/* ---- t_bt_karta.c ---- */
void bt_karta(int drugi_start) __attribute__((noreturn)); /* the pretend adapter for as long as K1 runs */
void bt_do_k1(int d, unsigned cid, const uint8_t *b, size_t n); /* a packet of device d comes through the air */
void bt_zdarzenie(uint8_t kod, const void *b, size_t n);
void bt_rozlacz(int d, uint8_t powod);

/* ---- t_bt_urzadzenia.c: the classic radio ---- */
void bt_ur_polaczone(int d);
void bt_ur_szyfrowane(int d);
void bt_ur_sama(void); /* the keyboard called K1 itself: it opens its channels too */
void bt_ur_rozlaczone(int d);
void bt_ur_pakiet(int d, unsigned cid, const uint8_t *b, size_t n);
void bt_ur_czas(double t);

/* ---- t_bt_le.c: the mouse ---- */
void bt_le_polaczona(int typ_k1, const uint8_t adres_k1[6]);
void bt_le_rozlaczona(void);
int bt_le_szyfruj(const uint8_t klucz[16]); /* the adapter was given this key: 1 it is ours, the connection is encrypted */
void bt_le_pakiet(unsigned cid, const uint8_t *b, size_t n);
void bt_le_czas(double t);
size_t bt_le_ogloszenie(uint8_t b[31]);

#endif
