/* K1 bluetooth — a keyboard or a mouse of Bluetooth Low Energy (HID over GATT 1.0 on ATT: Bluetooth Core, vol 3 part F, G):
 * finding its service, its reports and its descriptor, switching the reports on, then the reports themselves; the battery
 * and the maker on the way. K1 is the client; to the device's own questions it answers that it has nothing. Pure functions
 * over packets (test_bluetooth_hid, fuzz_bluetooth): every byte of the other side is hostile. */
#ifndef K1_BLUETOOTH_HOGP_H
#define K1_BLUETOOTH_HOGP_H

#include <stddef.h>
#include <stdint.h>

#include "hid_opis.h"

#define HOGP_MTU 247           /* the longest packet K1 takes */
#define HOGP_RAPORTY_MAKS 24
#define HOGP_ODPOWIEDZ_S 30.0  /* ATT: no answer in this time ends the connection */
#define HOGP_KROKI_MAKS 2000   /* questions of one device: a table without an end stops here */

/* what a report is, as in its reference (and in the class): */
enum { HID_WEJSCIE = 1, HID_WYJSCIE = 2, HID_CECHA = 3 };

enum hogp_krok {
    HOGP_K_MTU = 0, HOGP_K_USLUGI, HOGP_K_CECHY, HOGP_K_OPISY, HOGP_K_NUMERY, HOGP_K_PRODUCENT, HOGP_K_MAPA, HOGP_K_BATERIA,
    HOGP_K_WLACZ, HOGP_K_GOTOWE
};
struct hogp_zakres {
    uint16_t od, do_;          /* handles; od = 0: it has no such service */
};
struct hogp_raport {
    uint16_t uchwyt, koniec;   /* its value, the last handle that is about it */
    uint16_t ccc, odnosnik;    /* the switch of its notifications, its reference; 0: none */
    uint8_t numer, rodzaj;     /* from the reference: HID_* */
    uint8_t bez_odpowiedzi;    /* it takes writes without an answer */
    uint8_t bateria;           /* not a report: the level of the battery */
};
struct hogp {
    enum hogp_krok krok;
    int znane;                 /* the table is known: a device that came back */
    int czeka;                 /* K1 waits for an answer to `rozkaz` */
    uint8_t rozkaz;
    unsigned mtu, kroki;
    int i;                     /* which service, report … of this step */
    uint16_t dalej;            /* the next handle to ask from */
    struct hogp_zakres uslugi[3]; /* HID, the battery, the maker */
    struct hogp_raport rap[HOGP_RAPORTY_MAKS];
    int n_rap;
    uint16_t mapa, pnp;        /* handles of the descriptor and of the maker's numbers */
    uint16_t producent, produkt, wersja;
    uint8_t opis[HID_OPIS_MAKS];
    size_t n_opis;
    /* after GOTOWE: one request of the kernel at a time (a report read or set) */
    int prosba;                /* 0 none, 1 to send (in prosba_b), 2 waits for its answer */
    uint8_t prosba_b[HOGP_MTU];
    size_t prosba_n;
};
enum hogp_wynik { HOGP_NIC = 0, HOGP_GOTOWE, HOGP_RAPORT, HOGP_BATERIA, HOGP_ODPOWIEDZ, HOGP_ZLE };
struct hogp_zdarzenie {
    const uint8_t *dane;       /* RAPORT: the report without its number; ODPOWIEDZ: what was read */
    size_t n;
    uint8_t numer;             /* RAPORT: its number, 0: none */
    int blad;                  /* ODPOWIEDZ: the device refused */
    int bateria;               /* BATERIA: 0..100 */
};
void hogp_start(struct hogp *h);     /* a new device */
void hogp_powrot(struct hogp *h);    /* a new connection of the same one: its table stays */
size_t hogp_wyslij(struct hogp *h, uint8_t b[HOGP_MTU]); /* the next packet: its length, 0 nothing now */
/* A packet of theirs; an answer to a question of theirs into `odp` (*n_odp, 0: none). */
enum hogp_wynik hogp_odbierz(struct hogp *h, const uint8_t *b, size_t n, struct hogp_zdarzenie *z, uint8_t odp[8], size_t *n_odp);
/* A report to set (`dane` without its number) or to read; 0, or -1: the device has no such report, or a request waits.
 * *od_razu: no answer will come (the packet is written off as done). */
int hogp_ustaw(struct hogp *h, int rodzaj, uint8_t numer, const uint8_t *dane, size_t n, int *od_razu);
int hogp_czytaj(struct hogp *h, int rodzaj, uint8_t numer);

#endif
