/* K1 bluetooth — the kernel's management interface (net/bluetooth/mgmt.c, include/net/bluetooth/mgmt.h): packing commands,
 * unpacking events. Pure functions (host test: test_bluetooth_formaty; fuzzing: fuzz_bluetooth). The kernel is trusted, but much
 * of an event is what a device said through the air (names, addresses, codes): every length is checked. */
#ifndef K1_BLUETOOTH_MGMT_H
#define K1_BLUETOOTH_MGMT_H

#include <stddef.h>
#include <stdint.h>

#include "k1_bt.h"

#define MGMT_NAGLOWEK 6
#define MGMT_KARTA_BEZ 0xFFFF /* MGMT_INDEX_NONE */
#define MGMT_ZDARZENIE_MAKS 2048
#define MGMT_KLUCZ_DL 25      /* struct mgmt_link_key_info */
#define MGMT_LTK_DL 36        /* struct mgmt_ltk_info */
#define MGMT_IRK_DL 23        /* struct mgmt_irk_info */

enum mgmt_polecenie {
    MGMT_LISTA_KART = 0x0003, MGMT_OPIS_KARTY = 0x0004, MGMT_ZASIL = 0x0005, MGMT_PAROWALNY = 0x0009, MGMT_SSP = 0x000B,
    MGMT_LE = 0x000D, MGMT_KLASA = 0x000E, MGMT_NAZWA = 0x000F, MGMT_KLUCZE = 0x0012, MGMT_KLUCZE_LE = 0x0013,
    MGMT_ROZLACZ = 0x0014, MGMT_PIN = 0x0016, MGMT_PIN_NIE = 0x0017, MGMT_CO_UMIEMY = 0x0018, MGMT_PARUJ = 0x0019,
    MGMT_PARUJ_PRZERWIJ = 0x001A, MGMT_ZAPOMNIJ = 0x001B, MGMT_KOD_TAK = 0x001C, MGMT_KOD_NIE = 0x001D,
    MGMT_HASLO_NIE = 0x001F, MGMT_SZUKAJ = 0x0023, MGMT_NIE_SZUKAJ = 0x0024, MGMT_NAZWA_ZNANA = 0x0025,
    MGMT_SC = 0x002D, MGMT_KLUCZE_TOZSAMOSCI = 0x0030, MGMT_DODAJ = 0x0033, MGMT_USUN = 0x0034
};
enum mgmt_zdarzenie_kod {
    MGMT_Z_WYNIK = 0x0001, MGMT_Z_STAN = 0x0002, MGMT_Z_KARTA_JEST = 0x0004, MGMT_Z_KARTY_NIE_MA = 0x0005,
    MGMT_Z_USTAWIENIA = 0x0006, MGMT_Z_KLUCZ = 0x0009, MGMT_Z_KLUCZ_LE = 0x000A, MGMT_Z_POLACZONE = 0x000B,
    MGMT_Z_ROZLACZONE = 0x000C, MGMT_Z_BEZ_POLACZENIA = 0x000D, MGMT_Z_PIN = 0x000E, MGMT_Z_KOD = 0x000F,
    MGMT_Z_HASLO = 0x0010, MGMT_Z_ODMOWA = 0x0011, MGMT_Z_ZNALEZIONE = 0x0012, MGMT_Z_SZUKANIE = 0x0013,
    MGMT_Z_WPISZ = 0x0017, MGMT_Z_TOZSAMOSC = 0x0018, MGMT_Z_OBUDZONA = 0x002E
};
enum mgmt_wynik {
    MGMT_OK = 0x00, MGMT_NIEPOLACZONE = 0x02, MGMT_NIEUDANE = 0x03, MGMT_BEZ_ODPOWIEDZI = 0x04, MGMT_ZLY_KOD = 0x05,
    MGMT_CZAS = 0x08, MGMT_ODRZUCONE = 0x0B, MGMT_NIE_UMIE = 0x0C, MGMT_ROZLACZONE_W = 0x0E,
    MGMT_PRZERWANE = 0x10, MGMT_PRZELACZNIK = 0x12, MGMT_JUZ_SPAROWANE = 0x13
};
/* the settings: bits of supported and current */
#define MGMT_U_ZASILONA (1u << 0)
#define MGMT_U_SSP (1u << 6)
#define MGMT_U_KLASYCZNY (1u << 7)
#define MGMT_U_LE (1u << 9)
#define MGMT_U_SC (1u << 11)

/* One event: its fields as they apply to its code (the rest 0). `dane` points into the packet. */
struct mgmt_zdarzenie {
    uint16_t kod, karta;
    uint16_t polecenie;        /* WYNIK, STAN: of which command … */
    uint8_t wynik;             /* … enum mgmt_wynik; ODMOWA, BEZ_POLACZENIA too */
    int ma_adres;
    struct k1_bt_adres adres;  /* of the device the event is about */
    int8_t rssi;               /* ZNALEZIONE, dBm */
    uint32_t flagi;            /* ZNALEZIONE (MGMT_F_*), USTAWIENIA: the current settings */
    uint32_t kod_parowania;    /* KOD, WPISZ: the six digits */
    uint8_t podpowiedz;        /* KOD: 1 — only "yes or no", no number; WPISZ: digits typed; PIN: 1 — sixteen digits;
                                * SZUKANIE: 1 — looks now; KLUCZ…: 1 — worth remembering */
    uint8_t losowy[6];         /* TOZSAMOSC: the changing address it used until now */
    const uint8_t *dane;       /* WYNIK: what follows; ZNALEZIONE, POLACZONE: its description (eir.h); KLUCZ, KLUCZ_LE,
                                * TOZSAMOSC: the key as LOAD_* takes it back */
    size_t dl;
};
#define MGMT_F_NAZWA_NIEZNANA 1u  /* the kernel asks whether to ask it for its name (NAZWA_ZNANA) */
#define MGMT_F_NIE_LACZY 4u       /* it takes no connections */

/* A packet → *z: 0, or -1 (cut off, or a field out of its range). An event this service does not use: 0 with its code. */
int mgmt_czytaj(const uint8_t *b, size_t n, struct mgmt_zdarzenie *z);

/* WYNIK of OPIS_KARTY */
struct mgmt_karta {
    uint32_t umie, ustawione; /* MGMT_U_* */
    uint8_t wersja;           /* of Bluetooth: 6 = 4.0, 9 = 5.0, … */
    uint16_t producent;
};
int mgmt_opis_karty(const uint8_t *b, size_t n, struct mgmt_karta *k);
/* WYNIK of LISTA_KART: the i-th adapter, -1: no more */
int mgmt_karta_z_listy(const uint8_t *b, size_t n, int i);

/* A command into `b` (at least MGMT_NAGLOWEK + n bytes): its length. */
size_t mgmt_polecenie(uint8_t *b, uint16_t kod, uint16_t karta, const void *dane, size_t n);
/* The 7 bytes of an address, as in every command about a device. */
void mgmt_adres(uint8_t b[7], const struct k1_bt_adres *a);
/* A key as in the packet: whose it is; 0, or -1 */
int mgmt_adres_klucza(const uint8_t *b, struct k1_bt_adres *a);

#endif
