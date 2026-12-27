/* K1 bluetooth — a keyboard or a mouse of the classic radio (the profile HID 1.1): its list of services once, for the
 * descriptor (sdp.h), then two channels — control and reports. The device often opens them itself when a key is pressed. */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "hid.h"
#include "k1_log.h"
#include "k1_teraz.h"

#define SDP_S 10.0
#define KANALY_S 10.0 /* the second channel comes right after the first */
#define PAKIET (HID_RAPORT_MAKS + 2)
/* the first byte of a packet (HID 1.1, 3.1): what it is (high 4 bits), of what */
enum { WYNIK = 0x0, STEROWANIE = 0x1, CZYTAJ = 0x4, USTAW = 0x5, DANE = 0xA };
#define ODLACZ_KABEL 5 /* STEROWANIE: the device forgets K1 */

static struct { /* the list of services of one device at a time */
    int trwa, fd, producent;    /* producent: the second question (who made it) */
    struct k1_bt_adres adr;
    struct sdp_pytanie p, hid;
    double termin;
} s = { .fd = -1 };

static void dalej(struct hid *h);

void klas_sdp_przerwij(const struct k1_bt_adres *a)
{
    if (!s.trwa || !k1_bt_adres_rowny(&s.adr, a))
        return;
    if (s.fd >= 0)
        close(s.fd);
    s.fd = -1;
    s.trwa = 0;
}

static void sdp_blad(int wynik)
{
    struct hid *h = hid_znajdz(&s.adr);
    klas_sdp_przerwij(&s.adr);
    if (h != NULL)
        hid_blad(h, wynik);
}

static void sdp_pytaj(void)
{
    uint8_t b[SDP_PYTANIE_MAKS];
    size_t n = sdp_zapytaj(&s.p, b);
    s.termin = k1_teraz() + SDP_S;
    if (pol_wyslij(s.fd, b, n) != 1)
        sdp_blad(K1_BT_W_BLAD);
}

static void sdp_jest(const struct k1_bt_adres *a, int psm, int fd, int blad)
{
    (void)a;
    (void)psm;
    if (!s.trwa || s.fd >= 0) {
        if (fd >= 0)
            close(fd);
        return;
    }
    if (fd < 0) {
        k1_log(TAG, "spis usług urządzenia: %s", strerror(blad));
        sdp_blad(K1_BT_W_BRAK_ODPOWIEDZI);
        return;
    }
    s.fd = fd;
    sdp_pytaj();
}

static void sdp_zacznij_z(struct hid *h)
{
    if (s.trwa) {
        if (!k1_bt_adres_rowny(&s.adr, &h->adr))
            hid_blad(h, K1_BT_W_BLAD);
        return;
    }
    s.trwa = 1;
    s.producent = 0;
    s.adr = h->adr;
    s.termin = 0; /* polaczenia.c watches the way there */
    sdp_zacznij(&s.p, SDP_USLUGA_HID);
    if (pol_otworz(&h->adr, K1_BT_PSM_SDP, sdp_jest) != 0)
        sdp_blad(K1_BT_W_BLAD);
}

/* Both answers: the descriptor remembered, then the channels. */
static void sdp_koniec(void)
{
    struct hid *h = hid_znajdz(&s.adr);
    const uint8_t *opis = NULL;
    uint16_t producent = 0, produkt = 0, wersja = 0;
    int n = sdp_opis_hid(&s.hid, &opis);
    (void)sdp_producent(&s.p, &producent, &produkt, &wersja);
    klas_sdp_przerwij(&s.adr);
    if (h == NULL)
        return;
    if (n <= 0 || hid_zapamietaj_opis(h, opis, (size_t)n, producent, produkt, wersja) != 0)
        hid_blad(h, K1_BT_W_NIEOBSLUGIWANE);
    else
        dalej(h);
}

int klas_sdp_poll(struct pollfd *p)
{
    p[0] = (struct pollfd){ s.fd, POLLIN, 0 };
    return 1;
}

void klas_sdp_obsluz(const struct pollfd *p)
{
    static uint8_t b[2048];
    int n, r;
    if (s.fd < 0 || p[0].fd != s.fd || p[0].revents == 0)
        return;
    n = pol_odbierz(s.fd, b, sizeof b);
    if (n == 0)
        return;
    r = n < 0 ? -1 : sdp_odpowiedz(&s.p, b, (size_t)n);
    if (r < 0) {
        if (s.producent) { /* it does not say who made it: it works without */
            s.p.n = 0;
            sdp_koniec();
        } else {
            sdp_blad(n < 0 ? K1_BT_W_BRAK_ODPOWIEDZI : K1_BT_W_NIEOBSLUGIWANE);
        }
        return;
    }
    if (r == 1 && s.producent) {
        sdp_koniec();
        return;
    }
    if (r == 1) {
        s.hid = s.p;
        s.producent = 1;
        sdp_zacznij(&s.p, SDP_USLUGA_PNP);
    }
    sdp_pytaj();
}

double klas_sdp_czas(double t)
{
    if (!s.trwa || s.fd < 0)
        return 0;
    if (t < s.termin)
        return s.termin;
    sdp_blad(K1_BT_W_BRAK_ODPOWIEDZI);
    return 0;
}

static void kanal_jest(const struct k1_bt_adres *a, int psm, int fd, int blad)
{
    struct hid *h = hid_znajdz(a);
    int *cel = h == NULL ? NULL : psm == K1_BT_PSM_HID_STER ? &h->ster : &h->przer;
    if (h != NULL)
        h->w_drodze = 0;
    if (cel == NULL || *cel >= 0 || fd < 0) {
        if (fd >= 0)
            close(fd);
        if (h != NULL && *cel < 0) {
            k1_log(TAG, "kanał %d urządzenia: %s", psm, strerror(blad));
            hid_blad(h, K1_BT_W_BRAK_ODPOWIEDZI);
        }
        return;
    }
    *cel = fd;
    dalej(h);
}

/* What is missing yet: the descriptor, a channel — or nothing. */
static void dalej(struct hid *h)
{
    struct pamiec *p = skarb_pamiec();
    const struct pam_wpis *w = p != NULL ? pam_znajdz(p, &h->adr) : NULL;
    int psm = h->ster < 0 ? K1_BT_PSM_HID_STER : h->przer < 0 ? K1_BT_PSM_HID_PRZER : 0;
    if (w == NULL) {
        hid_blad(h, K1_BT_W_ODMOWA);
        return;
    }
    if (w->n_opis == 0) {
        sdp_zacznij_z(h);
        return;
    }
    if (psm == 0) {
        h->termin = 0;
        hid_gotowe_kanaly(h);
    } else if (h->sami && !h->w_drodze) {
        if (pol_otworz(&h->adr, psm, kanal_jest) != 0)
            hid_blad(h, K1_BT_W_BLAD);
        else
            h->w_drodze = psm;
    }
}

void klas_polacz(struct hid *h)
{
    if (h->dziala || (h->ster >= 0 && h->przer >= 0))
        return;
    h->sami = 1;
    dalej(h);
}

void klas_przychodzi(struct hid *h, int psm, int fd)
{
    int *cel = psm == K1_BT_PSM_HID_STER ? &h->ster : &h->przer;
    if (*cel >= 0) /* a new connection: the old one is gone, the kernel has just not said so yet */
        hid_zamknij_kanaly(h);
    *cel = fd;
    if (h->ster < 0 || h->przer < 0)
        h->termin = k1_teraz() + KANALY_S;
    dalej(h);
}

static void ster(struct hid *h, const uint8_t *b, size_t n)
{
    if (b[0] >> 4 == WYNIK)
        hid_odpowiedz(h, (b[0] & 15) != 0 || !h->ustaw, NULL, 0);
    else if (b[0] >> 4 == DANE)
        hid_odpowiedz(h, h->ustaw || n < 2, b + 1, n - 1);
    else if (b[0] == (STEROWANIE << 4 | ODLACZ_KABEL))
        hid_zamknij_kanaly(h);
}

void klas_kanal(struct hid *h, int fd, int wejscie)
{
    uint8_t b[PAKIET + 512];
    for (int i = 0; i < 32; i++) {
        int n = pol_odbierz(fd, b, sizeof b);
        if (n == 0)
            return;
        if (n < 0) {
            hid_blad(h, K1_BT_W_BRAK_ODPOWIEDZI);
            return;
        }
        if (!wejscie)
            ster(h, b, (size_t)n);
        else if (b[0] == (DANE << 4 | HID_WEJSCIE))
            hid_do_jadra(h, b + 1, (size_t)n - 1);
        if (h->ster < 0) /* it said goodbye */
            return;
    }
}

int klas_ustaw(struct hid *h, const struct uhid_prosba *p)
{
    uint8_t b[PAKIET];
    b[0] = (uint8_t)(USTAW << 4 | p->rodzaj);
    memcpy(b + 1, p->dane, p->n);
    return p->n > 0 && pol_wyslij(h->ster, b, 1 + p->n) == 1 ? 0 : -1;
}

int klas_czytaj(struct hid *h, const struct uhid_prosba *p)
{
    uint8_t b[2] = { (uint8_t)(CZYTAJ << 4 | p->rodzaj), p->numer };
    return pol_wyslij(h->ster, b, p->numer ? 2 : 1) == 1 ? 0 : -1;
}

void klas_wyjscie(struct hid *h)
{
    uint8_t b[PAKIET];
    b[0] = DANE << 4 | HID_WYJSCIE;
    memcpy(b + 1, h->wyj, h->wyj_n);
    (void)pol_wyslij(h->przer, b, 1 + h->wyj_n); /* no room: the lights catch up with the next key */
    h->wyj_n = 0;
}
