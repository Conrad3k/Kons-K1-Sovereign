/* K1 bluetooth — HID over GATT: the steps with a device (hogp.h). */
#include "hogp.h"

#include <string.h>

#include "bajty.h"

/* ATT opcodes (3.4.8) */
enum { BLAD = 0x01, MTU_PYT = 0x02, MTU_ODP = 0x03, OPISY_PYT = 0x04, OPISY_ODP = 0x05, TYP_PYT = 0x08, TYP_ODP = 0x09,
       CZYTAJ = 0x0A, CZYTAJ_ODP = 0x0B, CZESC = 0x0C, CZESC_ODP = 0x0D, GRUPA_PYT = 0x10, GRUPA_ODP = 0x11, PISZ = 0x12,
       PISZ_ODP = 0x13, POWIADOMIENIE = 0x1B, WSKAZANIE = 0x1D, POTWIERDZENIE = 0x1E, PISZ_BEZ = 0x52 };
#define E_NIEZNANE 0x06
#define E_NIE_MA 0x0A
/* numbers of services, characteristics and descriptors (Assigned Numbers) */
enum { U_HID = 0x1812, U_BATERIA = 0x180F, U_PRODUCENT = 0x180A, C_POZIOM = 0x2A19, C_PNP = 0x2A50, C_RAPORT = 0x2A4D,
       C_MAPA = 0x2A4B, D_USLUGA = 0x2800, D_CECHA = 0x2803, D_CCC = 0x2902, D_ODNOSNIK = 0x2908 };
enum { USL_HID = 0, USL_BATERIA = 1, USL_PRODUCENT = 2 };

void hogp_start(struct hogp *h)
{
    memset(h, 0, sizeof *h);
    h->mtu = 23;
}

void hogp_powrot(struct hogp *h)
{
    if (!h->znane) {
        hogp_start(h);
        return;
    }
    h->krok = HOGP_K_MTU;
    h->czeka = h->prosba = h->i = 0;
    h->kroki = 0;
    h->mtu = 23;
}

static void na_krok(struct hogp *h, enum hogp_krok k)
{
    h->krok = k;
    h->i = 0;
    h->dalej = 0;
}

static size_t pyt(uint8_t *b, uint8_t co, unsigned od, unsigned do_, int uuid)
{
    b[0] = co;
    do_le16(b + 1, od);
    do_le16(b + 3, do_);
    if (uuid < 0)
        return 5;
    do_le16(b + 5, (unsigned)uuid);
    return 7;
}

static size_t czytaj(uint8_t *b, unsigned uchwyt, size_t od)
{
    b[0] = od == 0 ? CZYTAJ : CZESC;
    do_le16(b + 1, uchwyt);
    do_le16(b + 3, (unsigned)od);
    return od == 0 ? 3 : 5;
}

/* The question of the step for its item i: its length, 0 — this item needs none. */
static size_t pytanie(struct hogp *h, uint8_t *b)
{
    struct hogp_raport *r = h->i < h->n_rap ? &h->rap[h->i] : NULL;
    switch (h->krok) {
    case HOGP_K_USLUGI:
        return pyt(b, GRUPA_PYT, h->dalej ? h->dalej : 1, 0xFFFF, D_USLUGA);
    case HOGP_K_CECHY:
        if (h->dalej == 0)
            h->dalej = h->uslugi[h->i].od;
        return h->dalej == 0 || h->dalej > h->uslugi[h->i].do_ ? 0 : pyt(b, TYP_PYT, h->dalej, h->uslugi[h->i].do_, D_CECHA);
    case HOGP_K_OPISY:
        if (h->dalej == 0)
            h->dalej = (uint16_t)(r->uchwyt + 1);
        return r->uchwyt == 0xFFFF || h->dalej > r->koniec ? 0 : pyt(b, OPISY_PYT, h->dalej, r->koniec, -1);
    case HOGP_K_NUMERY:
        return r->odnosnik ? czytaj(b, r->odnosnik, 0) : 0;
    case HOGP_K_PRODUCENT:
        return h->pnp ? czytaj(b, h->pnp, 0) : 0;
    case HOGP_K_MAPA:
        return h->mapa ? czytaj(b, h->mapa, h->n_opis) : 0;
    case HOGP_K_BATERIA:
        return r->bateria ? czytaj(b, r->uchwyt, 0) : 0;
    case HOGP_K_WLACZ:
        if (r->ccc == 0 || (!r->bateria && r->rodzaj != HID_WEJSCIE))
            return 0;
        b[0] = PISZ;
        do_le16(b + 1, r->ccc);
        do_le16(b + 3, 1);
        return 5;
    default:
        return 0;
    }
}

/* How many items the step has. */
static int ile(const struct hogp *h)
{
    switch (h->krok) {
    case HOGP_K_CECHY:
        return 3;
    case HOGP_K_OPISY:
    case HOGP_K_NUMERY:
    case HOGP_K_BATERIA:
    case HOGP_K_WLACZ:
        return h->n_rap;
    default:
        return 1;
    }
}

size_t hogp_wyslij(struct hogp *h, uint8_t b[HOGP_MTU])
{
    size_t n = 0;
    if (h->czeka)
        return 0;
    if (h->krok == HOGP_K_GOTOWE) {
        if (h->prosba != 1)
            return 0;
        h->prosba = h->prosba_b[0] == PISZ_BEZ ? 0 : 2;
        h->czeka = h->prosba == 2;
        h->rozkaz = h->prosba_b[0];
        memcpy(b, h->prosba_b, h->prosba_n);
        return h->prosba_n;
    }
    if (++h->kroki > HOGP_KROKI_MAKS)
        return 0;
    if (h->krok == HOGP_K_MTU) {
        b[0] = MTU_PYT;
        do_le16(b + 1, HOGP_MTU);
        n = 3;
    }
    while (n == 0 && h->krok != HOGP_K_GOTOWE) {
        if (h->i >= ile(h)) {
            na_krok(h, h->krok + 1);
            continue;
        }
        n = pytanie(h, b);
        if (n == 0) {
            h->i++;
            h->dalej = 0;
        }
    }
    if (n > 0) {
        h->czeka = 1;
        h->rozkaz = b[0];
    }
    return n;
}

/* The services: entries of `dl` bytes — the first and the last handle, the number. */
static int uslugi(struct hogp *h, const uint8_t *b, size_t n)
{
    size_t dl = n > 0 ? b[0] : 0;
    if (dl != 6 && dl != 20)
        return -1;
    for (b++, n--; n >= dl; b += dl, n -= dl) {
        unsigned od = le16(b), do_ = le16(b + 2), u = dl == 6 ? le16(b + 4) : 0;
        int nr = u == U_HID ? USL_HID : u == U_BATERIA ? USL_BATERIA : u == U_PRODUCENT ? USL_PRODUCENT : -1;
        if (od == 0 || do_ < od || (h->dalej != 0 && od < h->dalej))
            return -1; /* backwards: it would never end */
        if (nr >= 0 && h->uslugi[nr].od == 0)
            h->uslugi[nr] = (struct hogp_zakres){ (uint16_t)od, (uint16_t)do_ };
        if (do_ == 0xFFFF) {
            h->i++;
            return 0;
        }
        h->dalej = (uint16_t)(do_ + 1);
    }
    return 0;
}

static void cecha(struct hogp *h, unsigned wlasc, unsigned uchwyt, unsigned u)
{
    if (h->i == USL_HID && u == C_MAPA)
        h->mapa = (uint16_t)uchwyt;
    if (h->i == USL_PRODUCENT && u == C_PNP)
        h->pnp = (uint16_t)uchwyt;
    if (((h->i == USL_HID && u == C_RAPORT) || (h->i == USL_BATERIA && u == C_POZIOM)) && h->n_rap < HOGP_RAPORTY_MAKS)
        h->rap[h->n_rap++] = (struct hogp_raport){ .uchwyt = (uint16_t)uchwyt, .koniec = h->uslugi[h->i].do_,
                                                   .bez_odpowiedzi = (wlasc & 4) != 0, .bateria = u == C_POZIOM };
}

/* The characteristics of a service: entries of `dl` bytes — the handle, the properties, the handle of the value, the number. */
static int cechy(struct hogp *h, const uint8_t *b, size_t n)
{
    size_t dl = n > 0 ? b[0] : 0;
    if (dl != 7 && dl != 21)
        return -1;
    for (b++, n--; n >= dl; b += dl, n -= dl) {
        unsigned tu = le16(b), wartosc = le16(b + 3);
        if (tu < h->dalej || tu > h->uslugi[h->i].do_ || wartosc <= tu || wartosc > h->uslugi[h->i].do_)
            return -1;
        /* what the one before it is about ends here */
        if (h->n_rap > 0 && h->rap[h->n_rap - 1].koniec >= tu && h->rap[h->n_rap - 1].uchwyt < tu)
            h->rap[h->n_rap - 1].koniec = (uint16_t)(tu - 1);
        cecha(h, b[2], wartosc, dl == 7 ? le16(b + 5) : 0);
        if (tu == 0xFFFF)
            return -1;
        h->dalej = (uint16_t)(tu + 1);
    }
    return 0;
}

/* The descriptors of a report: a format (1: short numbers), entries of a handle and the number. */
static int opisy(struct hogp *h, const uint8_t *b, size_t n)
{
    struct hogp_raport *r = &h->rap[h->i];
    size_t dl = n > 0 && b[0] == 1 ? 4 : 18;
    if (n < 1 + dl || (b[0] != 1 && b[0] != 2))
        return -1;
    for (b++, n--; n >= dl; b += dl, n -= dl) {
        unsigned tu = le16(b), u = dl == 4 ? le16(b + 2) : 0;
        if (tu < h->dalej || tu > r->koniec)
            return -1;
        if (u == D_CCC)
            r->ccc = (uint16_t)tu;
        if (u == D_ODNOSNIK)
            r->odnosnik = (uint16_t)tu;
        if (tu == 0xFFFF) {
            h->i++;
            h->dalej = 0;
            return 0;
        }
        h->dalej = (uint16_t)(tu + 1);
    }
    return 0;
}

/* What was read of item i of the step. */
static int przeczytane(struct hogp *h, const uint8_t *b, size_t n, struct hogp_zdarzenie *z)
{
    if (h->krok == HOGP_K_MAPA) {
        if (n > sizeof h->opis - h->n_opis)
            return -1;
        memcpy(h->opis + h->n_opis, b, n);
        h->n_opis += n;
        if (n < h->mtu - 1) /* the last piece */
            h->i++;
        return 0;
    }
    if (h->krok == HOGP_K_NUMERY && n >= 2) {
        h->rap[h->i].numer = b[0];
        h->rap[h->i].rodzaj = b[1];
    } else if (h->krok == HOGP_K_PRODUCENT && n >= 7) {
        h->producent = le16(b + 1);
        h->produkt = le16(b + 3);
        h->wersja = le16(b + 5);
    } else if (h->krok == HOGP_K_BATERIA && n >= 1 && b[0] <= 100) {
        z->bateria = b[0];
    }
    h->i++;
    return 0;
}

/* The device refused the question of a step: often "nothing more" — the next item; a switch refused while the table came
 * from the last connection: all anew. */
static int odmowa(struct hogp *h)
{
    if (h->krok == HOGP_K_MTU) {
        na_krok(h, h->znane ? HOGP_K_WLACZ : HOGP_K_USLUGI);
        return 0;
    }
    if (h->krok == HOGP_K_WLACZ && !h->rap[h->i].bateria) {
        if (!h->znane)
            return -1;
        hogp_start(h);
        return 0;
    }
    if (h->krok == HOGP_K_MAPA && h->n_opis == 0)
        return -1;
    h->i++;
    h->dalej = 0;
    return 0;
}

static int krok(struct hogp *h, const uint8_t *b, size_t n, struct hogp_zdarzenie *z)
{
    static const struct {
        uint8_t odpowiedz;
        int (*czytaj)(struct hogp *h, const uint8_t *b, size_t n);
    } listy[] = { [HOGP_K_USLUGI] = { GRUPA_ODP, uslugi }, [HOGP_K_CECHY] = { TYP_ODP, cechy }, [HOGP_K_OPISY] = { OPISY_ODP, opisy } };
    if (b[0] == BLAD)
        return n >= 5 && b[1] == h->rozkaz ? odmowa(h) : -1;
    if (h->krok == HOGP_K_MTU) {
        unsigned ich = n >= 3 && b[0] == MTU_ODP ? le16(b + 1) : 0;
        if (ich < 23)
            return -1;
        h->mtu = ich < HOGP_MTU ? ich : HOGP_MTU;
        na_krok(h, h->znane ? HOGP_K_WLACZ : HOGP_K_USLUGI);
        return 0;
    }
    if (h->krok >= HOGP_K_USLUGI && h->krok <= HOGP_K_OPISY)
        return b[0] == listy[h->krok].odpowiedz ? listy[h->krok].czytaj(h, b + 1, n - 1) : -1;
    if (h->krok == HOGP_K_WLACZ) {
        h->i++;
        return b[0] == PISZ_ODP ? 0 : -1;
    }
    return b[0] == (h->rozkaz == CZESC ? CZESC_ODP : CZYTAJ_ODP) ? przeczytane(h, b + 1, n - 1, z) : -1;
}

/* After the last step: it can be used when it has a descriptor and a report of input that K1 switched on. */
static int do_uzytku(const struct hogp *h)
{
    int wejscia = 0;
    for (int i = 0; i < h->n_rap; i++)
        wejscia += !h->rap[i].bateria && h->rap[i].rodzaj == HID_WEJSCIE && h->rap[i].ccc != 0;
    return wejscia > 0 && h->n_opis > 0;
}

static enum hogp_wynik powiadomienie(const struct hogp *h, const uint8_t *b, size_t n, struct hogp_zdarzenie *z)
{
    if (n < 3)
        return HOGP_NIC;
    for (int i = 0; i < h->n_rap; i++) {
        const struct hogp_raport *r = &h->rap[i];
        if (r->uchwyt != le16(b + 1))
            continue;
        if (r->bateria && n >= 4 && b[3] <= 100) {
            z->bateria = b[3];
            return HOGP_BATERIA;
        }
        if (r->bateria || r->rodzaj != HID_WEJSCIE || h->krok != HOGP_K_GOTOWE || n - 3 >= HID_RAPORT_MAKS)
            return HOGP_NIC;
        z->numer = r->numer;
        z->dane = b + 3;
        z->n = n - 3;
        return HOGP_RAPORT;
    }
    return HOGP_NIC;
}

/* A question of the device to K1, which has no attributes. */
static void odpowiedz_im(const uint8_t *b, size_t n, uint8_t odp[8], size_t *n_odp)
{
    if (b[0] == MTU_PYT) {
        odp[0] = MTU_ODP;
        do_le16(odp + 1, HOGP_MTU);
        *n_odp = 3;
        return;
    }
    odp[0] = BLAD;
    odp[1] = b[0];
    do_le16(odp + 2, n >= 3 ? le16(b + 1) : 0);
    odp[4] = b[0] <= PISZ ? E_NIE_MA : E_NIEZNANE;
    *n_odp = 5;
}

static enum hogp_wynik na_prosbe(struct hogp *h, const uint8_t *b, size_t n, struct hogp_zdarzenie *z)
{
    h->prosba = 0;
    z->blad = b[0] != (h->rozkaz == PISZ ? PISZ_ODP : CZYTAJ_ODP);
    z->dane = b + 1;
    z->n = z->blad || n - 1 >= HID_RAPORT_MAKS ? 0 : n - 1;
    return HOGP_ODPOWIEDZ;
}

/* Is anything left to ask? (a try on a copy: a step may have no questions at all) */
static int jest_pytanie(const struct hogp *h)
{
    static struct hogp kopia;
    uint8_t b[HOGP_MTU];
    memcpy(&kopia, h, sizeof kopia);
    return hogp_wyslij(&kopia, b) > 0;
}

enum hogp_wynik hogp_odbierz(struct hogp *h, const uint8_t *b, size_t n, struct hogp_zdarzenie *z, uint8_t odp[8], size_t *n_odp)
{
    memset(z, 0, sizeof *z);
    z->bateria = -1;
    *n_odp = 0;
    if (n < 1 || n > HOGP_MTU)
        return HOGP_NIC;
    if (b[0] == POWIADOMIENIE || b[0] == WSKAZANIE) {
        if (b[0] == WSKAZANIE) {
            odp[0] = POTWIERDZENIE;
            *n_odp = 1;
        }
        return powiadomienie(h, b, n, z);
    }
    if (b[0] & 0x40 || b[0] == POTWIERDZENIE) /* a command: no answer is due */
        return HOGP_NIC;
    if ((b[0] & 1) == 0) {
        odpowiedz_im(b, n, odp, n_odp);
        return HOGP_NIC;
    }
    if (!h->czeka) /* an answer nobody asked for */
        return HOGP_NIC;
    h->czeka = 0;
    if (h->krok == HOGP_K_GOTOWE)
        return na_prosbe(h, b, n, z);
    if (krok(h, b, n, z) != 0)
        return HOGP_ZLE;
    if (jest_pytanie(h))
        return z->bateria >= 0 ? HOGP_BATERIA : HOGP_NIC;
    if (h->kroki >= HOGP_KROKI_MAKS || !do_uzytku(h))
        return HOGP_ZLE;
    na_krok(h, HOGP_K_GOTOWE);
    h->znane = 1;
    return HOGP_GOTOWE;
}

static const struct hogp_raport *raport(const struct hogp *h, int rodzaj, uint8_t numer)
{
    for (int i = 0; i < h->n_rap; i++)
        if (!h->rap[i].bateria && h->rap[i].rodzaj == rodzaj && h->rap[i].numer == numer)
            return &h->rap[i];
    return NULL;
}

int hogp_ustaw(struct hogp *h, int rodzaj, uint8_t numer, const uint8_t *dane, size_t n, int *od_razu)
{
    const struct hogp_raport *r = raport(h, rodzaj, numer);
    if (r == NULL || h->krok != HOGP_K_GOTOWE || h->prosba != 0 || n > h->mtu - 3)
        return -1;
    *od_razu = r->bez_odpowiedzi;
    h->prosba_b[0] = r->bez_odpowiedzi ? PISZ_BEZ : PISZ;
    do_le16(h->prosba_b + 1, r->uchwyt);
    memcpy(h->prosba_b + 3, dane, n);
    h->prosba_n = 3 + n;
    h->prosba = 1;
    return 0;
}

int hogp_czytaj(struct hogp *h, int rodzaj, uint8_t numer)
{
    const struct hogp_raport *r = raport(h, rodzaj, numer);
    if (r == NULL || h->krok != HOGP_K_GOTOWE || h->prosba != 0)
        return -1;
    h->prosba_n = czytaj(h->prosba_b, r->uchwyt, 0);
    h->prosba = 1;
    return 0;
}
