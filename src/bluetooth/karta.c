/* K1 bluetooth — the adapter (usluga.h): finding one, setting it up with the remembered keys, on and off, looking around.
 * One adapter: the first the kernel has. The commands of the setup go one after another, each after the answer to the one
 * before; the rest at once. */
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "bajty.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "k1_wymaz.h"
#include "usluga.h"

#define PONOW_S 3.0      /* switched off by the computer's switch: look again this often */
#define RADIO_S 0.4      /* the soft switches were just turned off */
#define SZUKAJ_S 2.0     /* between two rounds of looking around (a round: 10–13 s) */
#define KOMENDA_MAKS (MGMT_NAGLOWEK + 3 + 2 * K1_BT_PAMIEC_MAKS * MGMT_LTK_DL)
#define SZUKAJ_CO_KLASYCZNE 1 /* what to look for: bits of the types of addresses */
#define SZUKAJ_CO_LE 6
#define UMIEMY_TAK_NIE 1      /* DisplayYesNo: K1 can show a number and ask "the same?" */

static int fd = -1, karta = -1, krok = -1;  /* krok: of the setup; -1: not started or done */
static struct mgmt_karta opis;
static int zasilona, awaria, przelacznik, budzona, szuka, chce_szukac;
static double ponow, szukaj_od;

static void nastepny_krok(void);

static void wynik(uint16_t kod, uint8_t w);

static void wyslij(uint16_t kod, int ktora, const void *dane, size_t n)
{
    static uint8_t b[KOMENDA_MAKS];
    size_t dl;
    if (fd < 0 || n > sizeof b - MGMT_NAGLOWEK)
        return;
    dl = mgmt_polecenie(b, kod, (uint16_t)ktora, dane, n);
    if (send(fd, b, dl, MSG_NOSIGNAL) != (ssize_t)dl) { /* the kernel did not take it: no answer will come */
        int juz = kod == MGMT_DODAJ && errno == EEXIST; /* the kernel knows it from before this service started again */
        if (!juz)
            k1_log(TAG, "polecenie %#x: %s", kod, strerror(errno));
        k1_wymaz(b, dl);
        wynik(kod, juz ? MGMT_OK : MGMT_NIEUDANE);
        return;
    }
    k1_wymaz(b, dl); /* keys */
}

void karta_polecenie(uint16_t kod, const void *dane, size_t n)
{
    if (karta >= 0)
        wyslij(kod, karta, dane, n);
}

void karta_o_urzadzeniu(uint16_t kod, const struct k1_bt_adres *a, int bajt)
{
    uint8_t b[8];
    mgmt_adres(b, a);
    b[7] = (uint8_t)bajt;
    karta_polecenie(kod, b, bajt >= 0 ? 8 : 7);
}

static void jeden(uint16_t kod, uint8_t v)
{
    karta_polecenie(kod, &v, 1);
}

/* ---- the setup ---- */

static void nazwa(void)
{
    uint8_t b[260];
    memset(b, 0, sizeof b);
    memcpy(b, "K1", 2);
    memcpy(b + 249, "K1", 2); /* the short one */
    karta_polecenie(MGMT_NAZWA, b, sizeof b);
}

static void klasa(void)
{
    static const uint8_t laptop[2] = { 1, 0x0C };
    karta_polecenie(MGMT_KLASA, laptop, sizeof laptop);
}

/* The keys of every remembered device in one command: `naglowek` bytes that end with their number. */
static void klucze(uint16_t kod, size_t naglowek)
{
    static uint8_t b[KOMENDA_MAKS - MGMT_NAGLOWEK];
    const struct pamiec *p = skarb_pamiec();
    size_t i = naglowek;
    unsigned ile = 0;
    memset(b, 0, naglowek);
    for (int k = 0; p != NULL && k < p->n; k++) {
        const struct pam_wpis *w = &p->w[k];
        const struct {
            uint16_t kod;
            uint8_t bit;
            const uint8_t *z;
            size_t dl;
        } c[] = { { MGMT_KLUCZE, PAM_KLUCZ, w->klucz, MGMT_KLUCZ_DL }, { MGMT_KLUCZE_LE, PAM_LTK, w->ltk[0], MGMT_LTK_DL },
                  { MGMT_KLUCZE_LE, PAM_LTK2, w->ltk[1], MGMT_LTK_DL }, { MGMT_KLUCZE_TOZSAMOSCI, PAM_IRK, w->irk, MGMT_IRK_DL } };
        for (size_t j = 0; j < sizeof c / sizeof c[0]; j++) {
            if (c[j].kod != kod || !(w->klucze & c[j].bit))
                continue;
            memcpy(b + i, c[j].z, c[j].dl);
            i += c[j].dl;
            ile++;
        }
    }
    do_le16(b + naglowek - 2, ile);
    karta_polecenie(kod, b, i);
    k1_wymaz(b, i);
}

static const struct {
    uint16_t kod;
    uint32_t umie; /* only when the adapter can */
} kroki[] = {
    { MGMT_ZASIL, 0 }, /* off: a service that ended may have left connections nobody holds */
    { MGMT_PAROWALNY, 0 }, { MGMT_CO_UMIEMY, 0 }, { MGMT_LE, MGMT_U_LE }, { MGMT_SSP, MGMT_U_SSP }, { MGMT_SC, MGMT_U_SC },
    { MGMT_NAZWA, 0 }, { MGMT_KLASA, MGMT_U_KLASYCZNY }, { MGMT_KLUCZE, MGMT_U_KLASYCZNY }, { MGMT_KLUCZE_LE, MGMT_U_LE },
    { MGMT_KLUCZE_TOZSAMOSCI, MGMT_U_LE },
};
#define KROKI ((int)(sizeof kroki / sizeof kroki[0]))

static void zrob_krok(uint16_t kod)
{
    switch (kod) {
    case MGMT_ZASIL:
    case MGMT_PAROWALNY:
        jeden(kod, 0);
        break;
    case MGMT_CO_UMIEMY:
        jeden(kod, UMIEMY_TAK_NIE);
        break;
    case MGMT_NAZWA:
        nazwa();
        break;
    case MGMT_KLASA:
        klasa();
        break;
    case MGMT_KLUCZE: /* first a byte: no debug keys */
        klucze(kod, 3);
        break;
    case MGMT_KLUCZE_LE:
    case MGMT_KLUCZE_TOZSAMOSCI:
        klucze(kod, 2);
        break;
    default:
        jeden(kod, 1);
        break;
    }
}

static int chce_wlaczona(void)
{
    const struct pamiec *p = skarb_pamiec();
    return p != NULL && p->wlaczony;
}

static void zasil(int tak)
{
    budzona = tak;
    jeden(MGMT_ZASIL, (uint8_t)tak);
}

/* The setup is done: on, when the user left it on. */
static void ustawiona(void)
{
    krok = -1;
    k1_log(TAG, "karta gotowa (Bluetooth %s%s%s)", opis.umie & MGMT_U_KLASYCZNY ? "klasyczny" : "",
           (opis.umie & MGMT_U_KLASYCZNY) && (opis.umie & MGMT_U_LE) ? " i " : "", opis.umie & MGMT_U_LE ? "LE" : "");
    if (chce_wlaczona() && !zasilona)
        zasil(1);
    urz_z_pamieci();
}

static void nastepny_krok(void)
{
    while (++krok < KROKI)
        if (kroki[krok].umie == 0 || (opis.umie & kroki[krok].umie)) {
            zrob_krok(kroki[krok].kod);
            return;
        }
    ustawiona();
}

/* An adapter and the remembered devices: both there — the setup starts. */
static void zacznij_ustawiac(void)
{
    if (karta < 0 || opis.umie == 0 || skarb_pamiec() == NULL || krok >= 0)
        return;
    nastepny_krok();
}

void karta_pamiec_jest(void)
{
    zacznij_ustawiac();
    klienci_zmiana();
}

static void zapomnij_karte(void)
{
    int byla = karta >= 0;
    karta = krok = -1;
    memset(&opis, 0, sizeof opis);
    zasilona = awaria = przelacznik = budzona = szuka = 0;
    ponow = 0;
    if (byla) {
        k1_log(TAG, "karta zniknęła");
        urz_bez_radia();
    }
}

static void wez_karte(int ktora)
{
    if (karta >= 0 || ktora < 0)
        return;
    karta = ktora;
    karta_polecenie(MGMT_OPIS_KARTY, NULL, 0);
}

void karta_gniazdo(int nowe)
{
    if (fd >= 0)
        close(fd);
    zapomnij_karte();
    fd = nowe;
    wyslij(MGMT_LISTA_KART, MGMT_KARTA_BEZ, NULL, 0);
}

/* ---- on and off ---- */

static void stan_zasilania(int tak)
{
    if (tak == zasilona)
        return;
    zasilona = tak;
    szuka = 0;
    k1_log(TAG, "Bluetooth %s", tak ? "włączony" : "wyłączony");
    if (tak) {
        budzona = przelacznik = awaria = 0;
        ponow = 0;
        szukaj_od = k1_teraz() + SZUKAJ_S;
        urz_karta_wlaczona(0);
    } else {
        urz_bez_radia();
        if (krok < 0 && chce_wlaczona()) { /* not by us: the switch of the computer */
            przelacznik = 1;
            ponow = k1_teraz() + PONOW_S;
        }
    }
    klienci_zmiana();
}

void karta_wlacz(int wlacz)
{
    struct pamiec *p = skarb_pamiec();
    if (p == NULL || karta < 0)
        return;
    if (p->wlaczony != wlacz) {
        p->wlaczony = wlacz;
        skarb_zapisz();
    }
    awaria = 0;
    if (wlacz && !zasilona && !budzona) {
        if (przelacznik) { /* a soft switch may be all that holds it */
            pol_radio();
            ponow = k1_teraz() + RADIO_S;
        } else {
            zasil(1);
        }
    } else if (!wlacz) {
        ponow = 0;
        przelacznik = 0;
        if (zasilona || budzona)
            zasil(0);
    }
    klienci_zmiana();
}

static void wynik_zasilania(uint8_t w)
{
    static int radio_probowane;
    int bylo = budzona;
    budzona = 0;
    if (w == MGMT_OK || !bylo)
        return;
    if (w == MGMT_PRZELACZNIK) {
        if (!przelacznik)
            k1_log(TAG, "radio Bluetooth wyłączone przełącznikiem komputera");
        przelacznik = 1;
        ponow = k1_teraz() + PONOW_S;
        if (!radio_probowane) { /* the user left Bluetooth on in K1: once, the soft switch another system left */
            radio_probowane = 1;
            pol_radio();
            ponow = k1_teraz() + RADIO_S;
        }
    } else {
        k1_log(TAG, "karta nie włączyła się (wynik %#x)", w);
        awaria = 1;
    }
    klienci_zmiana();
}

int karta_stan(void)
{
    if (karta < 0 || opis.umie == 0)
        return K1_BT_SZUKA;
    if (zasilona && krok < 0)
        return K1_BT_WLACZONY;
    if (awaria)
        return K1_BT_AWARIA;
    if (skarb_pamiec() != NULL && !chce_wlaczona())
        return K1_BT_WYLACZONY;
    return przelacznik ? K1_BT_PRZELACZNIK : K1_BT_WLACZANIE;
}

int karta_wlaczona(void)
{
    return zasilona && krok < 0;
}

int karta_szuka(void)
{
    return karta_wlaczona() && chce_szukac && !urz_zajete();
}

void karta_szukaj(int szukaj)
{
    if (chce_szukac == szukaj)
        return;
    chce_szukac = szukaj;
    szukaj_od = 0;
    klienci_zmiana();
}

static void szukanie(double t)
{
    uint8_t co = (uint8_t)((opis.umie & MGMT_U_KLASYCZNY ? SZUKAJ_CO_KLASYCZNE : 0) | (opis.umie & MGMT_U_LE ? SZUKAJ_CO_LE : 0));
    if (!karta_wlaczona())
        return;
    if (szuka && !karta_szuka()) {
        szuka = 0; /* at once: what follows (a pairing) must not wait for the event */
        jeden(MGMT_NIE_SZUKAJ, co);
    } else if (!szuka && karta_szuka() && t >= szukaj_od) {
        szukaj_od = t + SZUKAJ_S;
        szuka = 1;
        jeden(MGMT_SZUKAJ, co);
    }
}

/* ---- what the kernel says ---- */

static void opis_jest(const struct mgmt_zdarzenie *z)
{
    if (z->wynik != MGMT_OK || mgmt_opis_karty(z->dane, z->dl, &opis) != 0 || opis.umie == 0) {
        k1_log(TAG, "karta nie podała swojego opisu (wynik %#x)", z->wynik);
        karta = -1;
        return;
    }
    zasilona = (opis.ustawione & MGMT_U_ZASILONA) != 0;
    k1_log(TAG, "karta: wersja %d, producent %d", opis.wersja, opis.producent);
    zacznij_ustawiac();
    klienci_zmiana();
}

/* The answer to command `kod` (or its failure to go out). */
static void wynik(uint16_t kod, uint8_t w)
{
    if (kod == MGMT_ZASIL && krok < 0) {
        wynik_zasilania(w);
        return;
    }
    if (kod == MGMT_SZUKAJ && w != MGMT_OK) {
        szuka = 0;
        szukaj_od = k1_teraz() + SZUKAJ_S;
    }
    if (krok >= 0 && krok < KROKI && kroki[krok].kod == kod) {
        if (w != MGMT_OK)
            k1_log(TAG, "ustawienie karty %#x: wynik %#x", kod, w);
        nastepny_krok();
    }
}

/* On or off by our own command: the kernel tells everyone of the new settings but the one who asked — to it they come here. */
static void wynik_ustawien(const struct mgmt_zdarzenie *z)
{
    stan_zasilania((le32(z->dane) & MGMT_U_ZASILONA) != 0);
    wynik(z->polecenie, z->wynik);
}

static void zdarzenie(const struct mgmt_zdarzenie *z)
{
    if (z->kod == MGMT_Z_KARTA_JEST) {
        wez_karte(z->karta);
        return;
    }
    if (z->kod == MGMT_Z_WYNIK && z->polecenie == MGMT_LISTA_KART) {
        int k = z->wynik == MGMT_OK ? mgmt_karta_z_listy(z->dane, z->dl, 0) : -1;
        if (k < 0 && karta < 0)
            k1_log(TAG, "komputer nie ma (jeszcze) karty Bluetooth");
        wez_karte(k);
        return;
    }
    if (karta < 0 || z->karta != karta)
        return;
    switch (z->kod) {
    case MGMT_Z_KARTY_NIE_MA:
        zapomnij_karte();
        klienci_zmiana();
        wyslij(MGMT_LISTA_KART, MGMT_KARTA_BEZ, NULL, 0); /* another one? */
        break;
    case MGMT_Z_WYNIK:
    case MGMT_Z_STAN:
        if (z->polecenie == MGMT_OPIS_KARTY)
            opis_jest(z);
        else if (z->polecenie == MGMT_PARUJ)
            par_wynik(z);
        else if (z->polecenie == MGMT_ZASIL && z->wynik == MGMT_OK && z->dl >= 4)
            wynik_ustawien(z);
        else
            wynik(z->polecenie, z->wynik);
        break;
    case MGMT_Z_USTAWIENIA:
        stan_zasilania((z->flagi & MGMT_U_ZASILONA) != 0);
        break;
    case MGMT_Z_SZUKANIE:
        if (!z->podpowiedz && szuka) {
            szuka = 0;
            szukaj_od = k1_teraz() + SZUKAJ_S;
        }
        break;
    case MGMT_Z_OBUDZONA:
        if (karta_wlaczona())
            urz_karta_wlaczona(1);
        break;
    case MGMT_Z_KLUCZ:
    case MGMT_Z_KLUCZ_LE:
    case MGMT_Z_TOZSAMOSC:
    case MGMT_Z_KOD:
    case MGMT_Z_WPISZ:
    case MGMT_Z_PIN:
    case MGMT_Z_HASLO:
        par_zdarzenie(z);
        break;
    default:
        if (z->ma_adres)
            urz_zdarzenie(z);
        break;
    }
}

int karta_poll(struct pollfd *p)
{
    p[0] = (struct pollfd){ fd, POLLIN, 0 };
    return 1;
}

void karta_obsluz(const struct pollfd *p)
{
    static uint8_t b[MGMT_ZDARZENIE_MAKS];
    static unsigned zle;
    for (int i = 0; i < 64 && fd >= 0 && p[0].fd == fd && p[0].revents; i++) {
        struct mgmt_zdarzenie z;
        int n = pol_odbierz(fd, b, sizeof b);
        if (n == 0)
            return;
        if (n < 0)
            k1_koniec(TAG, "gniazdo sterowania kartą: %s", strerror(errno));
        if (mgmt_czytaj(b, (size_t)n, &z) == 0)
            zdarzenie(&z);
        else if (zle++ % 100 == 0)
            k1_log(TAG, "zdarzenie od jądra w złym formacie (%u)", zle);
        k1_wymaz(b, (size_t)n); /* some carry keys */
    }
}

double karta_czas(double t)
{
    if (ponow > 0 && t >= ponow) {
        ponow = 0;
        if (karta >= 0 && krok < 0 && !zasilona && !budzona && chce_wlaczona())
            zasil(1);
    }
    szukanie(t);
    if (ponow <= 0 && karta_szuka() && !szuka)
        return szukaj_od;
    return ponow;
}
