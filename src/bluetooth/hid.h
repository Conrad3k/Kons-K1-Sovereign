/* K1 bluetooth — a keyboard or a mouse at work: what its two radios share (hid.c the node of the kernel; hid_klasyczny.c the
 * classic radio: two channels, the list of services; hid_le.c Low Energy: HID over GATT). */
#ifndef K1_BLUETOOTH_HID_H
#define K1_BLUETOOTH_HID_H

#include "hid_opis.h"
#include "hogp.h"
#include "sdp.h"
#include "uhid.h"
#include "usluga.h"

struct hid {
    int zajety;
    struct k1_bt_adres adr;
    double uzyty;               /* when it last worked: the place of the oldest goes to a new one */
    int wezel, czeka_na_wezel;  /* the kernel's node, -1: none yet */
    struct hid_opis o;          /* of the node */
    int dziala;                 /* its channels stand and the node is there: the keys come */
    int prosba, ustaw;          /* a request of the kernel waits for the device: 1, SET (or GET) … */
    uint32_t prosba_id;
    uint8_t prosba_numer;       /* … of this report */
    double prosba_termin;
    uint8_t wyj[HID_RAPORT_MAKS]; /* the last output report (the lights) that waits for its turn */
    size_t wyj_n;
    int ster, przer;            /* the classic radio: control, reports; -1 */
    int sami;                   /* K1 opens the channels (or waits: the device opens them itself) */
    int w_drodze;               /* the channel (its PSM) asked for, 0: none */
    int att;                    /* Low Energy, -1 */
    struct hogp h;
    double termin;              /* att: an answer due, 0: none */
    uint8_t pak[HOGP_MTU];      /* att: a packet there was no room for */
    size_t pak_n;
    int swiatla;                /* att: the answer that comes is about the lights, not a request of the kernel */
};
/* hid.c */
struct hid *hid_miejsce(const struct k1_bt_adres *a);   /* its place, a new one if it has none; NULL: all taken */
struct hid *hid_znajdz(const struct k1_bt_adres *a);
void hid_zamknij_kanaly(struct hid *h);   /* no key stays pressed; the node stays */
void hid_gotowe_kanaly(struct hid *h);    /* its channels stand, its descriptor is remembered: the node, then the keys */
void hid_do_jadra(struct hid *h, const uint8_t *b, size_t n); /* a report (its number first, if it has one) */
void hid_odpowiedz(struct hid *h, int blad, const uint8_t *b, size_t n); /* to the kernel's request that waits */
void hid_blad(struct hid *h, int wynik);  /* it did not work: everything of it closed, the user hears why */
/* The descriptor read from the device: checked and remembered; 0, or -1 (K1 does not pass it on). */
int hid_zapamietaj_opis(struct hid *h, const uint8_t *opis, size_t n, uint16_t producent, uint16_t produkt, uint16_t wersja);
/* hid_klasyczny.c */
void klas_polacz(struct hid *h);
void klas_przychodzi(struct hid *h, int psm, int fd);
void klas_kanal(struct hid *h, int fd, int wejscie); /* something came on the control or the report channel */
int klas_ustaw(struct hid *h, const struct uhid_prosba *p);  /* 0, or -1 */
int klas_czytaj(struct hid *h, const struct uhid_prosba *p);
void klas_wyjscie(struct hid *h);
void klas_sdp_przerwij(const struct k1_bt_adres *a);
int klas_sdp_poll(struct pollfd *p);
void klas_sdp_obsluz(const struct pollfd *p);
double klas_sdp_czas(double t);
/* hid_le.c */
void le_polacz(struct hid *h);
void le_kanal(struct hid *h);
int le_ustaw(struct hid *h, const struct uhid_prosba *p);
int le_czytaj(struct hid *h, const struct uhid_prosba *p);
void le_wyslij(struct hid *h);            /* whatever waits to go */

#endif
