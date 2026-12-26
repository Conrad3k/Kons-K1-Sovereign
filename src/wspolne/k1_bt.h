/* K1 — Bluetooth (0.31.5, ADR 0127): what the service `bluetooth`, nadzorca, gui, Ustawienia and the test program share —
 * a device's address in a message, the kinds and states, the kernel's socket addresses (net/bluetooth/{hci_sock,l2cap}.h
 * are not UAPI headers: the same layouts here, checked by their sizes).
 *
 * Who does what: nadzorca opens the kernel's sockets (the control of the adapter, L2CAP to a device) and /dev/uhid and hands
 * them over; the service reads every byte that came through the air, in its sandbox; gui and Ustawienia see only the messages
 * below — a name is cleaned and cut by the service, checked again by them. */
#ifndef K1_BT_H
#define K1_BT_H

#include <stdint.h>

/* ---- the kernel's sockets ---- */
#ifndef AF_BLUETOOTH
#define AF_BLUETOOTH 31
#endif
#define K1_BT_PROTO_L2CAP 0
#define K1_BT_PROTO_HCI 1
#define K1_BT_HCI_BEZ 0xFFFF       /* HCI_DEV_NONE */
#define K1_BT_KANAL_STEROWANIA 3   /* HCI_CHANNEL_CONTROL: the management interface (net/bluetooth/mgmt.c) */
#define K1_BT_SOL_BLUETOOTH 274
#define K1_BT_SECURITY 4           /* BT_SECURITY: struct k1_bt_ochrona */
#define K1_BT_OCHRONA_NISKA 1      /* BT_SECURITY_LOW: the list of services alone (for its channel the kernel makes it BT_SECURITY_SDP;
                                    * asked for by name that one is refused) */
#define K1_BT_OCHRONA_SREDNIA 2    /* BT_SECURITY_MEDIUM: encrypted, with the key of the pairing */

struct k1_bt_sockaddr_hci {
    uint16_t rodzina, karta, kanal;
};
struct k1_bt_sockaddr_l2 {
    uint16_t rodzina, psm;
    uint8_t adres[6];
    uint16_t cid;
    uint8_t typ, zero;
};
struct k1_bt_ochrona {
    uint8_t poziom, dlugosc_klucza;
};
_Static_assert(sizeof(struct k1_bt_sockaddr_hci) == 6, "struct sockaddr_hci");
_Static_assert(sizeof(struct k1_bt_sockaddr_l2) == 14, "struct sockaddr_l2");

/* ---- an address ---- the kernel's order (the last byte of the printed one first) and its type (BDADDR_*) */
enum { K1_BT_ADR_KLASYCZNY = 0, K1_BT_ADR_LE_PUBLICZNY = 1, K1_BT_ADR_LE_LOSOWY = 2 };
#define K1_BT_ADR_MAKS 2
struct k1_bt_adres {
    uint8_t b[6];
    uint8_t typ;
};

/* In a message: two fields — the low 4 bytes; the high 2 bytes and the type << 16. Inline: the checking of messages (in
 * every program) uses them. */
static inline void k1_bt_adres_do_pol(const struct k1_bt_adres *a, int32_t *p1, int32_t *p2)
{
    *p1 = (int32_t)((uint32_t)a->b[0] | (uint32_t)a->b[1] << 8 | (uint32_t)a->b[2] << 16 | (uint32_t)a->b[3] << 24);
    *p2 = (int32_t)((uint32_t)a->b[4] | (uint32_t)a->b[5] << 8 | (uint32_t)a->typ << 16);
}
/* 0, or -1: not an address of a device (all zeros, all ones, another type; *a unchanged) */
static inline int k1_bt_adres_z_pol(int32_t p1, int32_t p2, struct k1_bt_adres *a)
{
    uint32_t n = (uint32_t)p1, w = (uint32_t)p2;
    if (w >> 16 > K1_BT_ADR_MAKS || (n == 0 && (w & 0xFFFFu) == 0) || (n == 0xFFFFFFFFu && (w & 0xFFFFu) == 0xFFFFu))
        return -1;
    a->b[0] = (uint8_t)n, a->b[1] = (uint8_t)(n >> 8), a->b[2] = (uint8_t)(n >> 16), a->b[3] = (uint8_t)(n >> 24);
    a->b[4] = (uint8_t)w, a->b[5] = (uint8_t)(w >> 8), a->typ = (uint8_t)(w >> 16);
    return 0;
}
static inline int k1_bt_adres_rowny(const struct k1_bt_adres *a, const struct k1_bt_adres *b)
{
    int r = a->typ == b->typ;
    for (int i = 0; i < 6; i++)
        r &= a->b[i] == b->b[i];
    return r;
}

/* ---- the channels to a device ---- BT_PROSBA b: the PSM of L2CAP; 0: the fixed channel ATT of a Low Energy device */
#define K1_BT_PSM_ATT 0
#define K1_BT_PSM_SDP 1        /* the list of its services */
#define K1_BT_PSM_HID_STER 17  /* a keyboard or a mouse: control */
#define K1_BT_PSM_HID_PRZER 19 /* … its reports */
#define K1_BT_PSM_AVDTP 25     /* headphones, a speaker */
#define K1_BT_SOL_L2CAP 6      /* getsockopt K1_BT_L2CAP_OPTIONS: struct l2cap_options, omtu first (2 bytes) */
#define K1_BT_L2CAP_OPTIONS 1
#define K1_BT_CID_ATT 4
/* 1: nadzorca opens it — `typ`: the type of the address (ATT only over Low Energy, the rest only over the classic radio) */
static inline int k1_bt_psm_dobry(int32_t psm, int typ)
{
    if (psm == K1_BT_PSM_ATT)
        return typ != K1_BT_ADR_KLASYCZNY;
    return typ == K1_BT_ADR_KLASYCZNY && (psm == K1_BT_PSM_SDP || psm == K1_BT_PSM_HID_STER || psm == K1_BT_PSM_HID_PRZER ||
                                          psm == K1_BT_PSM_AVDTP);
}
/* The channels a remembered device opens to K1 by itself (a keyboard that woke up, headphones switched on): nadzorca listens */
#define K1_BT_NASLUCHY 3
static inline int32_t k1_bt_nasluch_psm(int i)
{
    return i == 0 ? K1_BT_PSM_HID_STER : i == 1 ? K1_BT_PSM_HID_PRZER : K1_BT_PSM_AVDTP;
}

/* BT_GNIAZDO a: what descriptor comes; BT_PROSBA a: what the service asks for (POLACZENIE, HID; RADIO: only the soft
 * switches of the computer's Bluetooth off — no answer) */
enum { K1_BT_GN_STEROWANIE = 1, K1_BT_GN_NASLUCH = 2, K1_BT_GN_POLACZENIE = 3, K1_BT_GN_HID = 4, K1_BT_GN_RADIO = 5 };
#define K1_BT_GN_MAKS 4 /* that come with a descriptor */
#define K1_BT_PROSBA_MAKS 0xFFFF /* the number of a request: 1.. */
#define K1_BT_HID_MAKS 4         /* keyboards and mice at once: a node /dev/uhid each */

/* ---- the clients ---- BT_KLIENT a. X(NAME, number, its UID's row, name in the log, 1: may pair and forget) */
#define K1_BT_KLIENCI(X)                                                                                              \
    X(GUI, 1, K1_UID_GUI, "pulpit", 0)              /* the pill's popover: on/off, connect and disconnect what is paired */ \
    X(USTAWIENIA, 2, K1_UID_USTAWIENIA, "Ustawienia", 1)                                                              \
    X(TEST, 3, 0, "program testowy", 1)             /* the test image only */
#define K1_X_BT_KLIENT(n, nr, ...) K1_BT_KLIENT_##n = nr,
enum { K1_BT_KLIENCI(K1_X_BT_KLIENT) };
#undef K1_X_BT_KLIENT
#define K1_BT_KLIENT_MAKS 3

/* ---- what the clients see ---- BT_STAN a: the radio */
enum {
    K1_BT_SZUKA = 0,       /* no adapter so far (the kernel finds it a moment after the start) — nothing on the bar */
    K1_BT_WYLACZONY = 1,
    K1_BT_WLACZANIE = 2,
    K1_BT_WLACZONY = 3,
    K1_BT_PRZELACZNIK = 4, /* the switch of the computer (or a key) holds the radio off */
    K1_BT_AWARIA = 5       /* the adapter does not answer as it should */
};
#define K1_BT_STAN_MAKS 5
#define K1_BT_LISTA_MAKS 24 /* devices on the list: the remembered ones and those around that
                             * K1 can use (keyboards, mice, headphones, speakers) */
#define K1_BT_PAMIEC_MAKS 12 /* remembered (paired) */

/* BT_URZADZENIE c: what it is (from its class, its appearance or its services) */
enum {
    K1_BT_R_INNE = 0,
    K1_BT_R_KLAWIATURA = 1,
    K1_BT_R_MYSZ = 2,
    K1_BT_R_SLUCHAWKI = 3,
    K1_BT_R_GLOSNIK = 4,
    K1_BT_R_TELEFON = 5,
    K1_BT_R_KOMPUTER = 6
};
#define K1_BT_R_MAKS 6
/* BT_URZADZENIE d: bits; from bit 8 — the result of the last thing asked of it (K1_BT_W_*) */
#define K1_BT_U_SPAROWANE 1
#define K1_BT_U_POLACZONE 2
#define K1_BT_U_PRACUJE 4     /* pairing or connecting now */
#define K1_BT_U_BITY 7
enum { K1_BT_W_NIC = 0, K1_BT_W_BRAK_ODPOWIEDZI = 1, K1_BT_W_ZLY_KOD = 2, K1_BT_W_ODMOWA = 3, K1_BT_W_NIEOBSLUGIWANE = 4,
       K1_BT_W_BLAD = 5 };
#define K1_BT_W_MAKS 5

/* BT_NAZWA: 32 bytes of the name in two parts, as a Wi-Fi network's (k1_wifi_nazwa_do_pol, k1_wifi_nazwa_dobra) */
#define K1_BT_NAZWA_MAKS 32

/* BT_PYTANIE c: what the user has to do to pair */
enum {
    K1_BT_P_KONIEC = 0,      /* the question is over: the window closes */
    K1_BT_P_POROWNAJ = 1,    /* the same number on both? (BT_ODPOWIEDZ) */
    K1_BT_P_WPISZ = 2        /* type this number on the keyboard and press Enter; e: how many digits are in */
};
#define K1_BT_P_MAKS 2
#define K1_BT_KOD_MAKS 999999

/* BT_USTAW a: what a client sets */
enum { K1_BT_CO_WLACZ = 1 /* b=0 / 1 */, K1_BT_CO_SZUKAJ = 2 /* b=0 / 1: look for devices around while the list is open */ };
/* BT_DZIALAJ c: what to do with a device */
enum { K1_BT_D_PAROWANIE = 1, K1_BT_D_POLACZ = 2, K1_BT_D_ROZLACZ = 3, K1_BT_D_ZAPOMNIJ = 4, K1_BT_D_PRZERWIJ = 5 };
#define K1_BT_D_MAKS 5

const char *k1_bt_klient_nazwa(int nr);  /* NULL outside the table */
int k1_bt_klient_uid(int nr);            /* -1 outside */
int k1_bt_klient_paruje(int nr);         /* 1: may pair and forget devices */
const char *k1_bt_stan_nazwa(int stan);  /* for the log */

#endif
