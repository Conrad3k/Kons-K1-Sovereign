/* K1 bluetooth — the service: what its parts share. Who does what:
 *   main.c        the loop, nadzorca's channel; karta.c the adapter (on, off, looking around, its events)
 *   parowanie.c   one pairing at a time, its question; urzadzenia.c the list, connecting, who is what
 *   polaczenia.c  channels to devices through nadzorca; hid.c, hogp_sesja.c keyboards and mice; uhid.c their kernel's side
 *   a2dp.c        headphones and speakers; glosnik.c the sound for them from the sound service
 *   skarb.c       the remembered devices in skarbiec; klienci.c gui and Ustawienia
 * The formats, without a socket: mgmt, eir, sdp, hid_opis, hogp, avdtp, sbc, pamiec. */
#ifndef K1_BLUETOOTH_USLUGA_H
#define K1_BLUETOOTH_USLUGA_H

#include <poll.h>
#include <stddef.h>
#include <stdint.h>

#include "k1_bt.h"
#include "k1_komunikat.h"
#include "k1_uslugi.h"
#include "mgmt.h"
#include "pamiec.h"

#define TAG "K1-BLUETOOTH"
#define FD_NADZORCA 3
#define FD_SKARB 4

/* ---- karta.c ---- */
void karta_gniazdo(int fd);              /* the control socket from nadzorca */
int karta_poll(struct pollfd *p);        /* each _poll: entries added; each _obsluz: the same entries after poll */
void karta_obsluz(const struct pollfd *p);
void karta_pamiec_jest(void);            /* the remembered devices were read: the adapter may go on */
void karta_wlacz(int wlacz);             /* the user's switch */
void karta_szukaj(int szukaj);           /* someone looks at the list of devices around */
int karta_stan(void);                    /* K1_BT_* */
int karta_szuka(void);
int karta_wlaczona(void);
void karta_polecenie(uint16_t kod, const void *dane, size_t n); /* to the adapter in use (none: nothing) */
void karta_o_urzadzeniu(uint16_t kod, const struct k1_bt_adres *a, int bajt); /* … about a device; bajt: one more, -1 none */
double karta_czas(double t);             /* when something is due (0: nothing); does what is due now */

/* ---- urzadzenia.c ---- */
enum { ROBI_NIC = 0, ROBI_PARUJE, ROBI_LACZY };
enum { ROLA_INNA = 0, ROLA_HID, ROLA_DZWIEK };
struct urz {
    int jest;
    struct k1_bt_adres adr;
    char nazwa[K1_BT_NAZWA_MAKS + 1];
    uint8_t rodzaj;          /* K1_BT_R_* */
    int obslugiwane, hid;    /* K1 can use it; it says it is a keyboard, a mouse or a like */
    int lacze;               /* the radio connection stands (the kernel says so) */
    int gotowe;              /* it works: the keys come, the sound goes */
    int robi, wynik;         /* ROBI_*; K1_BT_W_* of the last thing */
    double termin;           /* of `robi` */
    double widziane;
    int bateria;             /* 0..100, -1 */
    int obcy_klucz;          /* it came with a key K1 did not agree to: nothing of it until it is gone */
    int nie_lacz;            /* the user disconnected it: not by itself again */
    double kiedy;            /* K1 connects to it by itself then, once; 0: no */
};
struct urz *urz_znajdz(const struct k1_bt_adres *a); /* NULL: not on the list */
int urz_rola(const struct urz *u);
int urz_sparowane(const struct urz *u);
int urz_wszystkie(struct urz **u);         /* the list (K1_BT_LISTA_MAKS places, some not `jest`) */
void urz_zmiana(void);                     /* the clients get the list again */
void urz_z_pamieci(void);                  /* the remembered ones onto the list */
void urz_koniec_robi(struct urz *u, int wynik);
void urz_dziala(struct urz *u, int gotowe); /* hid, a2dp: it works, it no longer does */
void urz_po_parowaniu(struct urz *u);      /* paired: now connect */
void urz_zdarzenie(const struct mgmt_zdarzenie *z); /* found, connected, disconnected … */
void urz_karta_wlaczona(int obudzona);     /* the adapter is on (or came back from sleep) */
void urz_bez_radia(void);                  /* everything disconnected */
void urz_dzialaj(const struct k1_bt_adres *a, int co); /* K1_BT_D_* of a client */
void urz_przychodzi(int psm, const struct k1_bt_adres *a, int fd); /* a device opened a channel to K1 (fd ours now) */
int urz_zajete(void);                      /* something is being paired or connected */
double urz_czas(double t);

/* ---- parowanie.c ---- */
void par_zacznij(struct urz *u);
void par_przerwij(const struct k1_bt_adres *a); /* the user gave up, the window closed (NULL: whoever it is) */
int par_trwa(const struct k1_bt_adres *a); /* this device is being paired (NULL: any) */
void par_zdarzenie(const struct mgmt_zdarzenie *z); /* keys, codes, refusals */
void par_wynik(const struct mgmt_zdarzenie *z);     /* of MGMT_PARUJ */
void par_odpowiedz(uint32_t nr, int tak);  /* the user's answer */
int par_pytanie(struct k1_komunikat *k);   /* the question open now: 1, *k BT_PYTANIE */
int par_klucze_sa(const struct k1_bt_adres *a); /* this device is being paired and its key is there: paired (1) */

/* ---- polaczenia.c ---- */
typedef void (*pol_gotowe)(const struct k1_bt_adres *a, int psm, int fd, int blad); /* fd -1: it did not work */
int pol_otworz(const struct k1_bt_adres *a, int psm, pol_gotowe gotowe); /* 0, or -1: too many at once */
int pol_uhid(const struct k1_bt_adres *a, pol_gotowe gotowe);            /* a node of /dev/uhid for it (psm -1) */
void pol_przerwij(const struct k1_bt_adres *a); /* nothing more of what was asked for it */
void pol_od_nadzorcy(const struct k1_komunikat *k, int fd); /* BT_GNIAZDO, BT_ODMOWA */
void pol_radio(void);                      /* the soft switches off */
int pol_poll(struct pollfd *p);
void pol_obsluz(const struct pollfd *p);
double pol_czas(double t);
int pol_wyslij(int fd, const void *b, size_t n);          /* a packet: 1 sent, 0 no room now, -1 the channel ended */
int pol_odbierz(int fd, uint8_t *b, size_t n);            /* a packet: its length, 0 nothing now, -1 the channel ended */
#define POL_MAKS 8

/* ---- hid.c ---- keyboards and mice: a node of the kernel for each, the classic radio's two channels */
void hid_polacz(struct urz *u);
void hid_przychodzi(struct urz *u, int psm, int fd);
void hid_rozlacz(const struct k1_bt_adres *a);  /* the channels closed, the node stays */
void hid_zapomnij(const struct k1_bt_adres *a); /* … the node too */
int hid_poll(struct pollfd *p);
void hid_obsluz(const struct pollfd *p);
double hid_czas(double t);
#define HID_POLL (3 * K1_BT_HID_MAKS + 1)

/* ---- a2dp.c ---- */
void a2dp_polacz(struct urz *u);
void a2dp_przychodzi(struct urz *u, int fd);
void a2dp_rozlacz(const struct k1_bt_adres *a);
int a2dp_poll(struct pollfd *p);
void a2dp_obsluz(const struct pollfd *p);
double a2dp_czas(double t);
void a2dp_dzwiek(int gra);                  /* glosnik.c: there is something to play, there no longer is */
int a2dp_miejsce(void);                     /* frames of SBC in a packet, 0: nothing plays now */
void a2dp_pakiet(const uint8_t *ramki, size_t n, int ile); /* `ile` SBC frames */
int a2dp_pula(void);

/* ---- glosnik.c ---- the sound of K1 for the headphones */
void glosnik_kanal(int fd);                 /* the channel to the sound service from nadzorca */
void glosnik_wlacz(int wlacz);              /* headphones are ready: K1's sound comes here */
int glosnik_poll(struct pollfd *p);
void glosnik_obsluz(const struct pollfd *p);
double glosnik_czas(double t);

/* ---- skarb.c ---- */
struct pamiec *skarb_pamiec(void);          /* NULL: not read yet */
void skarb_zapisz(void);
int skarb_poll(struct pollfd *p);
void skarb_obsluz(const struct pollfd *p);
double skarb_czas(double t);

/* ---- klienci.c ---- */
void klienci_start(void);
void klienci_nowy(const struct k1_komunikat *k, int fd);
void klienci_zmiana(void);                  /* the state or the list: to everyone soon */
void klienci_pytanie(const struct k1_komunikat *k);
int klienci_poll(struct pollfd *p);
void klienci_obsluz(const struct pollfd *p);
double klienci_czas(double t);
#define KLIENCI_MAKS 4

#endif
