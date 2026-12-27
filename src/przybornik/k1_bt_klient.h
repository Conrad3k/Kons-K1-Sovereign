/* K1 przybornik — a client of the Bluetooth service (0.31.5, ADR 0127): gui (the pill's popover) and Ustawienia → Bluetooth share
 * it — the channel from nadzorca (BT_KANAL; again after the service starts anew), the state of the radio, the list of
 * devices and what the user asks of them. The list comes whole after every change and is taken when all of it is in, so a
 * half of it never shows. A device's name is text from the air: cleaned by the service, checked whole here again, never in a
 * log. Sender UID of every message checked (k1_odbierz_komunikat). */
#ifndef K1_BT_KLIENT_H
#define K1_BT_KLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "k1_bt.h"
#include "k1_ikony.h"

struct k1_btk_urz {
    struct k1_bt_adres adr;
    int rodzaj, bity, wynik, bateria; /* K1_BT_R_*, K1_BT_U_*, K1_BT_W_*, 0..100 or -1 */
    char nazwa[K1_BT_NAZWA_MAKS + 1]; /* "": it has not said it */
};
struct k1_btk_lista {
    int stan, szuka, n, polaczone; /* BT_STAN */
    struct k1_btk_urz u[K1_BT_LISTA_MAKS];
};
struct k1_btk {
    const char *tag;            /* the log's (K1-GUI, K1-USTAWIENIA) */
    int fd;                     /* the channel to the service, -1 */
    struct k1_btk_lista l;      /* what to show */
    struct k1_btk_lista nowa;   /* the one that comes */
    int czeka;                  /* messages of it still to come; -1: none comes */
    int chce_szukac;            /* our wish to look around: said again to a new service */
    struct {
        uint32_t nr;            /* 0: no question */
        struct k1_bt_adres adr;
        int co, kod, wpisane;   /* K1_BT_P_*, the code, digits typed so far */
    } pytanie;
};
#define K1_BTK_START(t) { .tag = (t), .fd = -1, .czeka = -1 }

/* A new channel from nadzorca (the caller closes `fd`; it is duplicated). */
void k1_btk_kanal(struct k1_btk *k, int fd);
/* What the service said. Bits of the answer: what changed. */
#define K1_BTK_LISTA 1   /* the state or the list */
#define K1_BTK_PYTANIE 2 /* a question of the pairing: new, its digits, its end */
#define K1_BTK_KONIEC 4  /* the channel closed: nothing to show until a new one */
int k1_btk_odbierz(struct k1_btk *k);

void k1_btk_wlacz(struct k1_btk *k, int tak);
void k1_btk_szukaj(struct k1_btk *k, int tak);
void k1_btk_dzialaj(struct k1_btk *k, const struct k1_bt_adres *a, int co); /* K1_BT_D_* */
void k1_btk_odpowiedz(struct k1_btk *k, int tak); /* to the question that waits */

/* ---- for the eye ---- (in the user's language) */
int k1_btk_jest(const struct k1_btk *k);                        /* 1: there is an adapter */
const struct k1_btk_urz *k1_btk_znajdz(const struct k1_btk *k, const struct k1_bt_adres *a); /* NULL: not on the list */
const char *k1_btk_nazwa(const struct k1_btk_urz *u);           /* its name, or what it is ("Mysz") */
enum k1_ikona k1_btk_ikona(int rodzaj);
void k1_btk_stan(const struct k1_btk *k, char *buf, size_t n);  /* the radio: "Włączony", "Połączone urządzenia: 2" */
const char *k1_btk_wynik(int wynik);                            /* K1_BT_W_*: a sentence; "" for none */

#endif
