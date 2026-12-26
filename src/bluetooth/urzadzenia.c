/* K1 bluetooth — the devices (usluga.h): the remembered ones and those around that K1 can use; connecting — asked by the
 * user, by the device itself, once by K1 for the headphones used last. */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "eir.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "usluga.h"

#define ROBI_S 45.0      /* pairing, connecting: the longest */
#define ZNIKA_S 40.0     /* not seen for this long: off the list (a round of looking around takes 13 s) */
#define SAMO_S 3.0       /* the radio connected, no channel yet: the device leads this long */
#define PO_STARCIE_S 2.0 /* the adapter is on: the last headphones */
#define LE_ZAWSZE 2      /* MGMT_DODAJ: connect whenever it calls */
#define KLASYCZNE_WPUSC 1

static struct urz lista[K1_BT_LISTA_MAKS];

int urz_wszystkie(struct urz **u)
{
    *u = lista;
    return K1_BT_LISTA_MAKS;
}

struct urz *urz_znajdz(const struct k1_bt_adres *a)
{
    for (int i = 0; i < K1_BT_LISTA_MAKS; i++)
        if (lista[i].jest && k1_bt_adres_rowny(&lista[i].adr, a))
            return &lista[i];
    return NULL;
}

static struct pam_wpis *wpis(const struct k1_bt_adres *a)
{
    struct pamiec *p = skarb_pamiec();
    return p != NULL ? pam_znajdz(p, a) : NULL;
}

int urz_sparowane(const struct urz *u)
{
    return wpis(&u->adr) != NULL;
}

int urz_rola(const struct urz *u)
{
    if (u->hid || u->rodzaj == K1_BT_R_KLAWIATURA || u->rodzaj == K1_BT_R_MYSZ)
        return ROLA_HID;
    return u->rodzaj == K1_BT_R_SLUCHAWKI || u->rodzaj == K1_BT_R_GLOSNIK ? ROLA_DZWIEK : ROLA_INNA;
}

void urz_zmiana(void)
{
    klienci_zmiana();
}

int urz_zajete(void)
{
    for (int i = 0; i < K1_BT_LISTA_MAKS; i++)
        if (lista[i].jest && lista[i].robi != ROBI_NIC)
            return 1;
    return 0;
}

/* A place for a new device: a free one, or the one of the device not seen for the longest (never a remembered one). */
static struct urz *nowe(const struct k1_bt_adres *a)
{
    struct urz *u = NULL;
    for (int i = 0; i < K1_BT_LISTA_MAKS && u == NULL; i++)
        if (!lista[i].jest)
            u = &lista[i];
    for (int i = 0; i < K1_BT_LISTA_MAKS && (u == NULL || u->jest); i++)
        if (!urz_sparowane(&lista[i]) && lista[i].robi == ROBI_NIC && (u == NULL || lista[i].widziane < u->widziane))
            u = &lista[i];
    if (u == NULL)
        return NULL;
    memset(u, 0, sizeof *u);
    u->jest = 1;
    u->adr = *a;
    u->bateria = -1;
    u->widziane = k1_teraz();
    return u;
}

void urz_z_pamieci(void)
{
    const struct pamiec *p = skarb_pamiec();
    for (int i = 0; p != NULL && i < p->n; i++) {
        const struct pam_wpis *w = &p->w[i];
        struct urz *u = urz_znajdz(&w->adr);
        if (u == NULL && (u = nowe(&w->adr)) == NULL)
            break;
        memcpy(u->nazwa, w->nazwa, sizeof u->nazwa);
        u->rodzaj = w->rodzaj;
        u->hid = w->n_opis > 0;
        u->obslugiwane = 1;
    }
    urz_zmiana();
}

void urz_koniec_robi(struct urz *u, int wynik)
{
    if (u->robi == ROBI_NIC)
        return;
    u->robi = ROBI_NIC;
    u->termin = 0;
    u->wynik = wynik;
    if (wynik != K1_BT_W_NIC)
        k1_log(TAG, "urządzenie: nie udało się (wynik %d)", wynik);
    urz_zmiana();
}

void urz_dziala(struct urz *u, int gotowe)
{
    static const char *const co[K1_BT_R_MAKS + 1] = { "urządzenie", "klawiatura", "mysz", "słuchawki", "głośnik", "telefon",
                                                      "komputer" }; /* k1: napis do logu */
    struct pamiec *p = skarb_pamiec();
    if (u->gotowe == gotowe)
        return;
    u->gotowe = gotowe;
    u->kiedy = 0;
    k1_log(TAG, "%s: %s", co[u->rodzaj], gotowe ? "połączono" : "rozłączono");
    if (gotowe) {
        u->robi = ROBI_NIC;
        u->termin = 0;
        u->wynik = K1_BT_W_NIC;
        if (p != NULL && pam_na_koniec(p, &u->adr)) /* used last: the first to go for after the next start */
            skarb_zapisz();
    }
    urz_zmiana();
}

static void polacz(struct urz *u)
{
    if (u->gotowe || u->robi != ROBI_NIC || !karta_wlaczona())
        return;
    u->robi = ROBI_LACZY;
    u->wynik = K1_BT_W_NIC;
    u->nie_lacz = 0;
    u->kiedy = 0;
    u->termin = k1_teraz() + ROBI_S;
    karta_czas(k1_teraz()); /* it stops looking around: one radio */
    karta_o_urzadzeniu(MGMT_DODAJ, &u->adr, u->adr.typ == K1_BT_ADR_KLASYCZNY ? KLASYCZNE_WPUSC : LE_ZAWSZE);
    if (urz_rola(u) == ROLA_HID)
        hid_polacz(u);
    else if (urz_rola(u) == ROLA_DZWIEK)
        a2dp_polacz(u);
    else
        urz_koniec_robi(u, K1_BT_W_NIEOBSLUGIWANE);
    urz_zmiana();
}

void urz_po_parowaniu(struct urz *u)
{
    polacz(u);
}

/* What the device said about itself (found, connected): its name, its kind. */
static void opisz(struct urz *u, const struct mgmt_zdarzenie *z)
{
    struct eir_opis o;
    struct pam_wpis *w = wpis(&u->adr);
    int umie = 0, rodzaj;
    eir_czytaj(z->dane, z->dl, &o);
    rodzaj = eir_rodzaj(&o, &umie);
    if (o.nazwa[0] != '\0' && (o.cala_nazwa || u->nazwa[0] == '\0') && strcmp(u->nazwa, o.nazwa) != 0) {
        memcpy(u->nazwa, o.nazwa, sizeof u->nazwa);
        if (w != NULL) {
            memcpy(w->nazwa, u->nazwa, sizeof w->nazwa);
            skarb_zapisz();
        }
        urz_zmiana();
    }
    if (w == NULL && umie && (rodzaj != u->rodzaj || !u->obslugiwane)) {
        u->rodzaj = (uint8_t)rodzaj;
        u->obslugiwane = 1;
        urz_zmiana();
    }
    u->hid |= o.hid || o.hogp;
}

static void znalezione(const struct mgmt_zdarzenie *z)
{
    struct urz *u = urz_znajdz(&z->adres);
    if (z->flagi & MGMT_F_NAZWA_NIEZNANA)
        karta_o_urzadzeniu(MGMT_NAZWA_ZNANA, &z->adres, u != NULL && u->nazwa[0] != '\0');
    if (u == NULL) {
        struct eir_opis o;
        int umie = 0;
        eir_czytaj(z->dane, z->dl, &o);
        (void)eir_rodzaj(&o, &umie);
        if (!umie || !karta_szuka()) /* phones, televisions, the neighbours' sensors: not for K1 */
            return;
        if ((u = nowe(&z->adres)) == NULL)
            return;
    }
    u->widziane = k1_teraz();
    opisz(u, z);
}

static void polaczone(const struct mgmt_zdarzenie *z)
{
    struct urz *u = urz_znajdz(&z->adres);
    if (u == NULL)
        return;
    u->lacze = 1;
    opisz(u, z);
    if (!urz_sparowane(u) || u->nie_lacz || u->robi != ROBI_NIC || u->gotowe)
        return;
    if (u->adr.typ != K1_BT_ADR_KLASYCZNY)
        polacz(u); /* it called: its channel is ours to open */
    else if (urz_rola(u) == ROLA_DZWIEK)
        u->kiedy = k1_teraz() + SAMO_S; /* most open the channel themselves */
}

static void rozlaczone(struct urz *u)
{
    u->lacze = u->obcy_klucz = 0;
    hid_rozlacz(&u->adr);
    a2dp_rozlacz(&u->adr);
    urz_zmiana();
}

void urz_zdarzenie(const struct mgmt_zdarzenie *z)
{
    struct urz *u = urz_znajdz(&z->adres);
    switch (z->kod) {
    case MGMT_Z_ZNALEZIONE:
        znalezione(z);
        break;
    case MGMT_Z_POLACZONE:
        polaczone(z);
        break;
    case MGMT_Z_ROZLACZONE:
        if (u != NULL)
            rozlaczone(u);
        break;
    case MGMT_Z_BEZ_POLACZENIA:
        if (u != NULL && u->robi == ROBI_LACZY && u->adr.typ == K1_BT_ADR_KLASYCZNY)
            urz_koniec_robi(u, K1_BT_W_BRAK_ODPOWIEDZI);
        break;
    case MGMT_Z_ODMOWA: /* the keys do not match: one of the two forgot */
        if (u != NULL && u->robi == ROBI_LACZY)
            urz_koniec_robi(u, K1_BT_W_ODMOWA);
        break;
    default:
        break;
    }
}

void urz_karta_wlaczona(int obudzona)
{
    const struct pamiec *p = skarb_pamiec();
    int sluchawki = 0;
    for (int i = p != NULL ? p->n - 1 : -1; i >= 0; i--) { /* from the one used last */
        struct urz *u = urz_znajdz(&p->w[i].adr);
        if (u == NULL || (u->nie_lacz && obudzona))
            continue;
        karta_o_urzadzeniu(MGMT_DODAJ, &u->adr, u->adr.typ == K1_BT_ADR_KLASYCZNY ? KLASYCZNE_WPUSC : LE_ZAWSZE);
        if (urz_rola(u) == ROLA_DZWIEK && !sluchawki && !u->gotowe) {
            sluchawki = 1;
            u->kiedy = k1_teraz() + PO_STARCIE_S;
        }
    }
}

void urz_bez_radia(void)
{
    par_przerwij(NULL);
    for (int i = 0; i < K1_BT_LISTA_MAKS; i++) {
        struct urz *u = &lista[i];
        if (!u->jest)
            continue;
        rozlaczone(u);
        urz_koniec_robi(u, K1_BT_W_NIC);
        u->kiedy = 0;
        u->bateria = -1;
        u->jest = urz_sparowane(u);
    }
}

static void rozlacz(struct urz *u)
{
    u->nie_lacz = 1;
    u->kiedy = 0;
    hid_rozlacz(&u->adr);
    a2dp_rozlacz(&u->adr);
    urz_koniec_robi(u, K1_BT_W_NIC);
    karta_o_urzadzeniu(MGMT_USUN, &u->adr, -1); /* a key pressed on it does not bring it back: the user said so */
    karta_o_urzadzeniu(MGMT_ROZLACZ, &u->adr, -1);
    urz_zmiana();
}

static void zapomnij(struct urz *u)
{
    struct pamiec *p = skarb_pamiec();
    hid_zapomnij(&u->adr);
    a2dp_rozlacz(&u->adr);
    karta_o_urzadzeniu(MGMT_USUN, &u->adr, -1);
    karta_o_urzadzeniu(MGMT_ZAPOMNIJ, &u->adr, 1);
    if (p != NULL) {
        pam_usun(p, &u->adr);
        skarb_zapisz();
        k1_log(TAG, "urządzenie zapomniane (zostało %d)", p->n);
    }
    memset(u, 0, sizeof *u);
    urz_zmiana();
}

void urz_dzialaj(const struct k1_bt_adres *a, int co)
{
    struct urz *u = urz_znajdz(a);
    if (u == NULL || !karta_wlaczona()) {
        if (u != NULL && co == K1_BT_D_ZAPOMNIJ)
            zapomnij(u);
        return;
    }
    if (co == K1_BT_D_PAROWANIE && !urz_sparowane(u) && u->obslugiwane && !urz_zajete()) {
        u->termin = k1_teraz() + ROBI_S;
        par_zacznij(u);
    } else if (co == K1_BT_D_POLACZ && urz_sparowane(u)) {
        polacz(u);
    } else if (co == K1_BT_D_ROZLACZ) {
        rozlacz(u);
    } else if (co == K1_BT_D_ZAPOMNIJ) {
        zapomnij(u);
    } else if (co == K1_BT_D_PRZERWIJ && u->robi == ROBI_PARUJE) {
        par_przerwij(a);
    } else if (co == K1_BT_D_PRZERWIJ && u->robi == ROBI_LACZY) {
        rozlacz(u);
    }
}

void urz_przychodzi(int psm, const struct k1_bt_adres *a, int fd)
{
    struct urz *u = urz_znajdz(a);
    if (u != NULL && !urz_sparowane(u))
        (void)par_klucze_sa(a); /* it hurries: its key is here, the kernel has not said "paired" yet */
    if (u == NULL || !urz_sparowane(u) || u->obcy_klucz || u->nie_lacz || !karta_wlaczona()) {
        k1_log(TAG, "kanał %d od urządzenia, którego K1 nie zna — zamknięty", psm);
        close(fd);
        return;
    }
    if (psm == K1_BT_PSM_AVDTP && urz_rola(u) == ROLA_DZWIEK)
        a2dp_przychodzi(u, fd);
    else if (psm != K1_BT_PSM_AVDTP && urz_rola(u) == ROLA_HID)
        hid_przychodzi(u, psm, fd);
    else
        close(fd);
}

double urz_czas(double t)
{
    double n = 0;
    for (int i = 0; i < K1_BT_LISTA_MAKS; i++) {
        struct urz *u = &lista[i];
        if (!u->jest)
            continue;
        if (u->termin > 0 && u->robi != ROBI_NIC && t >= u->termin) {
            if (u->robi == ROBI_PARUJE) {
                par_przerwij(&u->adr);
            } else {
                hid_rozlacz(&u->adr);
                a2dp_rozlacz(&u->adr);
                urz_koniec_robi(u, K1_BT_W_BRAK_ODPOWIEDZI);
            }
            u->wynik = K1_BT_W_BRAK_ODPOWIEDZI;
        }
        if (u->kiedy > 0 && t >= u->kiedy) {
            u->kiedy = 0;
            if (!urz_zajete())
                polacz(u);
        }
        if (!urz_sparowane(u) && u->robi == ROBI_NIC && t - u->widziane >= ZNIKA_S) {
            u->jest = 0;
            urz_zmiana();
            continue;
        }
        if (u->robi != ROBI_NIC && u->termin > 0 && (n <= 0 || u->termin < n))
            n = u->termin;
        if (u->kiedy > 0 && (n <= 0 || u->kiedy < n))
            n = u->kiedy;
        if (!urz_sparowane(u) && u->robi == ROBI_NIC && (n <= 0 || u->widziane + ZNIKA_S < n))
            n = u->widziane + ZNIKA_S;
    }
    return n;
}
