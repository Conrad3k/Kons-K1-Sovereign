/* K1 bluetooth — pairing (usluga.h): one device at a time, always one the user pointed at. A key of any other device is not
 * remembered, its connection ends. The keys and the codes never go to the log. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/random.h>

#include "k1_log.h"
#include "k1_teraz.h"
#include "k1_wymaz.h"
#include "usluga.h"

#define PIN_MAKS 16
#define LTK_RODZAJ 7   /* in struct mgmt_ltk_info: the kind (2, 3: made by both sides — the only one) … */
#define LTK_PROWADZI 8 /* … and whose it is: 1 — of the side that leads, K1 */

static struct {
    int trwa, ponowione;
    struct pam_wpis w;      /* its address (the lasting one, once it said it) and keys */
    uint32_t nr;            /* of the question, 0: none open */
    int co, kod, wpisane;
} p;
static uint32_t ostatnie;

int par_trwa(const struct k1_bt_adres *a)
{
    return p.trwa && (a == NULL || k1_bt_adres_rowny(a, &p.w.adr));
}

int par_pytanie(struct k1_komunikat *k)
{
    int32_t a1, a2;
    if (p.nr == 0)
        return 0;
    k1_bt_adres_do_pol(&p.w.adr, &a1, &a2);
    *k = k1_komunikat_nowy(K1_KOM_BT_PYTANIE, p.nr, a1, a2, p.co, p.kod, p.wpisane);
    return 1;
}

static void pytaj(int co, uint32_t kod, int wpisane)
{
    struct k1_komunikat k;
    if (p.nr == 0 || p.co != co || p.kod != (int)kod)
        p.nr = ostatnie = ostatnie >= K1_BT_PROSBA_MAKS ? 1 : ostatnie + 1;
    p.co = co;
    p.kod = (int)kod;
    p.wpisane = wpisane > 6 ? 6 : wpisane;
    if (par_pytanie(&k))
        klienci_pytanie(&k);
}

static void koniec_pytania(void)
{
    struct k1_komunikat k;
    p.co = K1_BT_P_KONIEC;
    p.kod = p.wpisane = 0;
    if (par_pytanie(&k))
        klienci_pytanie(&k);
    p.nr = 0;
}

static void paruj(void)
{
    karta_o_urzadzeniu(MGMT_PARUJ, &p.w.adr, 1); /* K1 shows a number and asks "the same?" */
}

void par_zacznij(struct urz *u)
{
    static const uint8_t tak = 1;
    if (p.trwa)
        return;
    k1_wymaz(&p, sizeof p);
    p.trwa = 1;
    p.w.adr = u->adr;
    u->robi = ROBI_PARUJE;
    u->wynik = K1_BT_W_NIC;
    karta_czas(k1_teraz()); /* it stops looking around first: one radio */
    karta_polecenie(MGMT_PAROWALNY, &tak, 1);
    paruj();
    k1_log(TAG, "parowanie (%s)", u->adr.typ == K1_BT_ADR_KLASYCZNY ? "Bluetooth klasyczny" : "LE");
    urz_zmiana();
}

static struct urz *koniec(void)
{
    static const uint8_t nie = 0;
    struct urz *u = urz_znajdz(&p.w.adr);
    koniec_pytania();
    p.trwa = 0;
    karta_polecenie(MGMT_PAROWALNY, &nie, 1);
    return u;
}

static void nieudane(int wynik)
{
    struct urz *u = koniec();
    k1_wymaz(&p.w, sizeof p.w);
    if (u != NULL)
        urz_koniec_robi(u, wynik);
}

void par_przerwij(const struct k1_bt_adres *a)
{
    if (!par_trwa(a))
        return;
    karta_o_urzadzeniu(MGMT_PARUJ_PRZERWIJ, &p.w.adr, -1);
    karta_o_urzadzeniu(MGMT_ZAPOMNIJ, &p.w.adr, 1); /* what was agreed on so far, too */
    nieudane(K1_BT_W_NIC);
}

int par_klucze_sa(const struct k1_bt_adres *a)
{
    struct pamiec *pam = skarb_pamiec();
    struct urz *u;
    if (!par_trwa(a) || pam == NULL || !(p.w.klucze & (PAM_KLUCZ | PAM_LTK)))
        return 0;
    u = koniec();
    if (u != NULL) {
        memcpy(p.w.nazwa, u->nazwa, sizeof p.w.nazwa);
        p.w.rodzaj = u->rodzaj;
    }
    (void)pam_dodaj(pam, &p.w);
    k1_wymaz(&p.w, sizeof p.w);
    skarb_zapisz();
    k1_log(TAG, "sparowane (razem %d)", pam->n);
    if (u != NULL) {
        u->robi = ROBI_NIC;
        urz_po_parowaniu(u);
    }
    return 1;
}

void par_wynik(const struct mgmt_zdarzenie *z)
{
    static const struct {
        uint8_t mgmt, wynik;
    } mapa[] = { { MGMT_BEZ_ODPOWIEDZI, K1_BT_W_BRAK_ODPOWIEDZI }, { MGMT_CZAS, K1_BT_W_BRAK_ODPOWIEDZI },
                 { MGMT_ROZLACZONE_W, K1_BT_W_BRAK_ODPOWIEDZI },   { MGMT_ZLY_KOD, K1_BT_W_ZLY_KOD },
                 { MGMT_ODRZUCONE, K1_BT_W_ODMOWA },               { MGMT_PRZERWANE, K1_BT_W_NIC } };
    if (!p.trwa)
        return;
    if (z->wynik == MGMT_JUZ_SPAROWANE && !p.ponowione) { /* the kernel has a key K1 does not: anew */
        p.ponowione = 1;
        karta_o_urzadzeniu(MGMT_ZAPOMNIJ, &p.w.adr, 1);
        paruj();
        return;
    }
    if (z->wynik == MGMT_OK) {
        if (!par_klucze_sa(&p.w.adr)) {
            k1_log(TAG, "parowanie bez klucza");
            nieudane(K1_BT_W_BLAD);
        }
        return;
    }
    k1_log(TAG, "parowanie nieudane (wynik %#x)", z->wynik);
    for (size_t i = 0; i < sizeof mapa / sizeof mapa[0]; i++)
        if (mapa[i].mgmt == z->wynik) {
            nieudane(mapa[i].wynik);
            return;
        }
    nieudane(K1_BT_W_BLAD);
}

/* An old device without numbers to compare: a keyboard gets digits to type, the rest have "0000" inside. */
static void pin(const struct mgmt_zdarzenie *z)
{
    const struct urz *u = urz_znajdz(&z->adres);
    uint8_t b[8 + PIN_MAKS];
    uint32_t los = 0;
    char cyfry[8] = "0000";
    if (z->podpowiedz || u == NULL || (urz_rola(u) == ROLA_HID && getrandom(&los, sizeof los, 0) != (ssize_t)sizeof los)) {
        karta_o_urzadzeniu(MGMT_PIN_NIE, &z->adres, -1);
        return;
    }
    if (u->rodzaj == K1_BT_R_KLAWIATURA) {
        los = 100000 + los % 900000;
        snprintf(cyfry, sizeof cyfry, "%06u", (unsigned)los);
        pytaj(K1_BT_P_WPISZ, los, 0);
    }
    memset(b, 0, sizeof b);
    mgmt_adres(b, &z->adres);
    b[7] = (uint8_t)strlen(cyfry);
    memcpy(b + 8, cyfry, strlen(cyfry));
    karta_polecenie(MGMT_PIN, b, sizeof b);
    k1_wymaz(b, sizeof b);
}

/* The device said its lasting address (it uses changing ones): from now it is known by it. */
static void tozsamosc(const struct mgmt_zdarzenie *z)
{
    struct urz *u = urz_znajdz(&p.w.adr), *ten = urz_znajdz(&z->adres);
    if (ten != NULL && ten != u)
        ten->jest = 0;
    if (u != NULL)
        u->adr = z->adres;
    p.w.adr = z->adres;
    memcpy(p.w.irk, z->dane, MGMT_IRK_DL);
    p.w.klucze |= PAM_IRK;
}

static void klucz(const struct mgmt_zdarzenie *z)
{
    if (z->kod == MGMT_Z_KLUCZ) {
        memcpy(p.w.klucz, z->dane, MGMT_KLUCZ_DL);
        p.w.klucze |= PAM_KLUCZ;
    } else {
        int druga = z->dane[LTK_RODZAJ] < 2 && z->dane[LTK_PROWADZI] != 1;
        memcpy(p.w.ltk[druga], z->dane, MGMT_LTK_DL);
        p.w.klucze |= druga ? PAM_LTK2 : PAM_LTK;
    }
}

/* A device that nobody pointed at wants to pair, or did. */
static void obcy(const struct mgmt_zdarzenie *z)
{
    struct urz *u = urz_znajdz(&z->adres);
    static const struct {
        uint16_t zdarzenie, odpowiedz;
    } nie[] = { { MGMT_Z_KOD, MGMT_KOD_NIE }, { MGMT_Z_PIN, MGMT_PIN_NIE }, { MGMT_Z_HASLO, MGMT_HASLO_NIE } };
    for (size_t i = 0; i < sizeof nie / sizeof nie[0]; i++)
        if (nie[i].zdarzenie == z->kod) {
            karta_o_urzadzeniu(nie[i].odpowiedz, &z->adres, -1);
            return;
        }
    if (z->kod == MGMT_Z_WPISZ)
        return;
    k1_log(TAG, "klucz urządzenia, którego nikt nie parował — rozłączam");
    if (u != NULL)
        u->obcy_klucz = 1;
    karta_o_urzadzeniu(MGMT_ZAPOMNIJ, &z->adres, 1);
}

void par_zdarzenie(const struct mgmt_zdarzenie *z)
{
    if (z->kod == MGMT_Z_TOZSAMOSC && p.trwa && p.w.adr.typ != K1_BT_ADR_KLASYCZNY &&
        (memcmp(z->losowy, p.w.adr.b, 6) == 0 || par_trwa(&z->adres))) {
        tozsamosc(z);
        return;
    }
    if (!par_trwa(&z->adres)) {
        obcy(z);
        return;
    }
    switch (z->kod) {
    case MGMT_Z_KOD:
        if (z->podpowiedz) /* nothing to compare: the user already pointed at the device */
            karta_o_urzadzeniu(MGMT_KOD_TAK, &z->adres, -1);
        else
            pytaj(K1_BT_P_POROWNAJ, z->kod_parowania, 0);
        break;
    case MGMT_Z_WPISZ:
        pytaj(K1_BT_P_WPISZ, z->kod_parowania, z->podpowiedz);
        break;
    case MGMT_Z_PIN:
        pin(z);
        break;
    case MGMT_Z_HASLO: /* typed in K1: no device K1 uses shows a number */
        karta_o_urzadzeniu(MGMT_HASLO_NIE, &z->adres, -1);
        break;
    case MGMT_Z_KLUCZ:
    case MGMT_Z_KLUCZ_LE:
        klucz(z);
        break;
    default:
        break;
    }
}

void par_odpowiedz(uint32_t nr, int tak)
{
    if (!p.trwa || p.nr == 0 || nr != p.nr)
        return;
    if (!tak) {
        if (p.co == K1_BT_P_POROWNAJ)
            karta_o_urzadzeniu(MGMT_KOD_NIE, &p.w.adr, -1);
        par_przerwij(NULL);
    } else if (p.co == K1_BT_P_POROWNAJ) {
        karta_o_urzadzeniu(MGMT_KOD_TAK, &p.w.adr, -1);
        koniec_pytania();
    }
}
