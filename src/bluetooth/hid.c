/* K1 bluetooth — keyboards and mice: a node of the kernel (uhid.c) for each and what both radios share (hid.h). The node
 * stays while the device sleeps or is away — to the rest of K1 it is the same keyboard — and nothing stays pressed on it. */
#include "hid.h"

#include <string.h>
#include <unistd.h>

#include "k1_log.h"
#include "k1_teraz.h"
#include "k1_wymaz.h"

#define PROSBA_S 3.0 /* the kernel waits 5 s for a report it asked for (drivers/hid/uhid.c) */

static struct hid h_[K1_BT_HID_MAKS];

struct hid *hid_znajdz(const struct k1_bt_adres *a)
{
    for (int i = 0; i < K1_BT_HID_MAKS; i++)
        if (h_[i].zajety && k1_bt_adres_rowny(&h_[i].adr, a))
            return &h_[i];
    return NULL;
}

static int bez_kanalow(const struct hid *h)
{
    return h->ster < 0 && h->przer < 0 && h->att < 0 && !h->w_drodze && !h->czeka_na_wezel;
}

struct hid *hid_miejsce(const struct k1_bt_adres *a)
{
    struct hid *h = hid_znajdz(a);
    if (h != NULL)
        return h;
    for (int i = 0; i < K1_BT_HID_MAKS && h == NULL; i++)
        if (!h_[i].zajety)
            h = &h_[i];
    if (h == NULL) { /* the one away for the longest gives its place */
        for (int i = 0; i < K1_BT_HID_MAKS; i++)
            if (bez_kanalow(&h_[i]) && (h == NULL || h_[i].uzyty < h->uzyty))
                h = &h_[i];
        if (h == NULL)
            return NULL;
        hid_zapomnij(&h->adr);
    }
    memset(h, 0, sizeof *h);
    h->zajety = 1;
    h->adr = *a;
    h->wezel = h->ster = h->przer = h->att = -1;
    h->uzyty = k1_teraz();
    hogp_start(&h->h);
    return h;
}

void hid_do_jadra(struct hid *h, const uint8_t *b, size_t n)
{
    size_t cale;
    if (!h->dziala || n < 1)
        return;
    cale = h->o.dl[h->o.numery ? b[0] : 0];
    if (cale == 0) /* a report its descriptor does not have */
        return;
    cale += h->o.numery != 0;
    h->uzyty = k1_teraz();
    if (uhid_raport(h->wezel, b, n < cale ? n : cale) != 0)
        k1_log(TAG, "klawiatura albo mysz: jądro nie przyjęło raportu");
}

/* Every report empty: no key and no button stays down when the device goes away in the middle of a press. */
static void pusc_wszystko(struct hid *h)
{
    uint8_t b[HID_RAPORT_MAKS + 1];
    memset(b, 0, sizeof b);
    for (int i = 0; i < 256; i++) {
        size_t n = (size_t)h->o.dl[i] + (h->o.numery != 0);
        if (h->o.dl[i] == 0 || n > HID_RAPORT_MAKS)
            continue;
        b[0] = h->o.numery ? (uint8_t)i : 0;
        (void)uhid_raport(h->wezel, b, n);
    }
}

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

void hid_odpowiedz(struct hid *h, int blad, const uint8_t *b, size_t n)
{
    if (!h->prosba)
        return;
    h->prosba = 0;
    if (h->wezel >= 0)
        uhid_odpowiedz(h->wezel, h->prosba_id, h->ustaw, blad, b, n);
}

void hid_zamknij_kanaly(struct hid *h)
{
    struct urz *u = urz_znajdz(&h->adr);
    int dzialal = h->dziala;
    if (dzialal)
        pusc_wszystko(h);
    hid_odpowiedz(h, 1, NULL, 0);
    h->dziala = h->swiatla = h->w_drodze = 0;
    h->wyj_n = h->pak_n = 0;
    h->termin = 0;
    zamknij(&h->ster);
    zamknij(&h->przer);
    zamknij(&h->att);
    if (dzialal && u != NULL)
        urz_dziala(u, 0);
}

void hid_blad(struct hid *h, int wynik)
{
    struct urz *u = urz_znajdz(&h->adr);
    klas_sdp_przerwij(&h->adr);
    pol_przerwij(&h->adr);
    h->czeka_na_wezel = 0;
    hid_zamknij_kanaly(h);
    if (u != NULL && u->robi == ROBI_LACZY)
        urz_koniec_robi(u, wynik);
}

void hid_rozlacz(const struct k1_bt_adres *a)
{
    struct hid *h = hid_znajdz(a);
    if (h == NULL)
        return;
    klas_sdp_przerwij(a);
    pol_przerwij(a);
    h->czeka_na_wezel = 0;
    hid_zamknij_kanaly(h);
}

void hid_zapomnij(const struct k1_bt_adres *a)
{
    struct hid *h = hid_znajdz(a);
    if (h == NULL)
        return;
    hid_rozlacz(a);
    zamknij(&h->wezel); /* the kernel takes the input device away */
    k1_wymaz(h, sizeof *h);
}

int hid_zapamietaj_opis(struct hid *h, const uint8_t *opis, size_t n, uint16_t producent, uint16_t produkt, uint16_t wersja)
{
    struct pamiec *p = skarb_pamiec();
    struct pam_wpis *w = p != NULL ? pam_znajdz(p, &h->adr) : NULL;
    struct urz *u = urz_znajdz(&h->adr);
    struct hid_opis o;
    if (w == NULL || u == NULL || hid_opis_sprawdz(opis, n, &o) != 0 || !(o.klawiatura || o.mysz || o.dotyk)) {
        k1_log(TAG, "opis klawiatury albo myszy (%zu bajtów) odrzucony", n);
        return -1;
    }
    if (u->rodzaj != K1_BT_R_KLAWIATURA && u->rodzaj != K1_BT_R_MYSZ) {
        u->rodzaj = o.klawiatura ? K1_BT_R_KLAWIATURA : K1_BT_R_MYSZ;
        urz_zmiana();
    }
    if (w->n_opis == n && memcmp(w->opis, opis, n) == 0 && w->producent == producent && w->produkt == produkt &&
        w->rodzaj == u->rodzaj)
        return 0;
    if (h->wezel >= 0) { /* it changed (new software in the device): a new input device */
        h->dziala = 0;
        zamknij(&h->wezel);
    }
    memset(w->opis, 0, sizeof w->opis);
    memcpy(w->opis, opis, n);
    w->n_opis = (uint16_t)n;
    w->producent = producent;
    w->produkt = produkt;
    w->wersja = wersja;
    w->rodzaj = u->rodzaj;
    skarb_zapisz();
    return 0;
}

static void wezel_jest(const struct k1_bt_adres *a, int psm, int fd, int blad)
{
    struct hid *h = hid_znajdz(a);
    struct pamiec *p = skarb_pamiec();
    const struct pam_wpis *w = p != NULL ? pam_znajdz(p, a) : NULL;
    (void)psm;
    (void)blad;
    if (h != NULL)
        h->czeka_na_wezel = 0;
    if (h == NULL || h->wezel >= 0 || w == NULL || fd < 0) {
        if (fd >= 0)
            close(fd);
        if (h != NULL && h->wezel < 0)
            hid_blad(h, K1_BT_W_BLAD);
        return;
    }
    if (hid_opis_sprawdz(w->opis, w->n_opis, &h->o) != 0 || uhid_utworz(fd, w) != 0) {
        k1_log(TAG, "jądro nie przyjęło klawiatury albo myszy");
        close(fd);
        hid_blad(h, K1_BT_W_NIEOBSLUGIWANE);
        return;
    }
    h->wezel = fd;
    hid_gotowe_kanaly(h);
}

void hid_gotowe_kanaly(struct hid *h)
{
    struct urz *u = urz_znajdz(&h->adr);
    int stoja = h->att >= 0 ? h->h.krok == HOGP_K_GOTOWE : h->ster >= 0 && h->przer >= 0;
    if (!stoja || h->dziala || u == NULL)
        return;
    if (h->wezel < 0) {
        if (!h->czeka_na_wezel && pol_uhid(&h->adr, wezel_jest) == 0)
            h->czeka_na_wezel = 1;
        return;
    }
    h->dziala = 1;
    h->uzyty = k1_teraz();
    urz_dziala(u, 1);
}

void hid_polacz(struct urz *u)
{
    struct hid *h = hid_miejsce(&u->adr);
    if (h == NULL)
        urz_koniec_robi(u, K1_BT_W_BLAD);
    else if (u->adr.typ == K1_BT_ADR_KLASYCZNY)
        klas_polacz(h);
    else
        le_polacz(h);
}

void hid_przychodzi(struct urz *u, int psm, int fd)
{
    struct hid *h = hid_miejsce(&u->adr);
    if (h == NULL)
        close(fd);
    else
        klas_przychodzi(h, psm, fd);
}

/* A request of the kernel: one at a time; what the device cannot do now is refused at once. */
static void od_jadra(struct hid *h)
{
    static struct uhid_prosba p;
    int le = h->adr.typ != K1_BT_ADR_KLASYCZNY;
    for (int i = 0; i < 8 && h->wezel >= 0; i++) {
        int co = uhid_czytaj(h->wezel, &p), r;
        if (co == UHID_NIC)
            return;
        if (co == UHID_KONIEC_R) {
            hid_zamknij_kanaly(h);
            zamknij(&h->wezel);
            return;
        }
        if (co == UHID_WYJSCIE_R) {
            if (!h->dziala || p.n == 0)
                continue;
            memcpy(h->wyj, p.dane, p.n);
            h->wyj_n = p.n;
            if (le)
                le_wyslij(h);
            else
                klas_wyjscie(h);
            continue;
        }
        if (co == UHID_USTAW_R && p.numer == 0 && p.n > 0) { /* without a number: the kernel leaves its place empty */
            p.n--;
            memmove(p.dane, p.dane + 1, p.n);
        }
        if (h->prosba || !h->dziala) {
            uhid_odpowiedz(h->wezel, p.id, co == UHID_USTAW_R, 1, NULL, 0);
            continue;
        }
        h->prosba = 1;
        h->ustaw = co == UHID_USTAW_R;
        h->prosba_id = p.id;
        h->prosba_numer = p.numer;
        h->prosba_termin = k1_teraz() + PROSBA_S;
        r = h->ustaw ? (le ? le_ustaw(h, &p) : klas_ustaw(h, &p)) : (le ? le_czytaj(h, &p) : klas_czytaj(h, &p));
        if (r != 0)
            hid_odpowiedz(h, 1, NULL, 0);
    }
}

int hid_poll(struct pollfd *p)
{
    for (int i = 0; i < K1_BT_HID_MAKS; i++) {
        const struct hid *h = &h_[i];
        p[3 * i] = (struct pollfd){ h->zajety ? h->wezel : -1, POLLIN, 0 };
        p[3 * i + 1] = (struct pollfd){ !h->zajety ? -1 : h->att >= 0 ? h->att : h->ster,
                                        (short)(h->pak_n > 0 ? POLLIN | POLLOUT : POLLIN), 0 };
        p[3 * i + 2] = (struct pollfd){ h->zajety ? h->przer : -1, POLLIN, 0 };
    }
    return 3 * K1_BT_HID_MAKS + klas_sdp_poll(p + 3 * K1_BT_HID_MAKS);
}

void hid_obsluz(const struct pollfd *p)
{
    for (int i = 0; i < K1_BT_HID_MAKS; i++) {
        struct hid *h = &h_[i];
        if (h->zajety && p[3 * i].revents && p[3 * i].fd == h->wezel)
            od_jadra(h);
        if (h->zajety && p[3 * i + 1].revents && p[3 * i + 1].fd == h->att)
            le_kanal(h);
        else if (h->zajety && p[3 * i + 1].revents && p[3 * i + 1].fd == h->ster)
            klas_kanal(h, h->ster, 0);
        if (h->zajety && p[3 * i + 2].revents && p[3 * i + 2].fd == h->przer)
            klas_kanal(h, h->przer, 1);
    }
    klas_sdp_obsluz(p + 3 * K1_BT_HID_MAKS);
}

double hid_czas(double t)
{
    double n = klas_sdp_czas(t);
    for (int i = 0; i < K1_BT_HID_MAKS; i++) {
        struct hid *h = &h_[i];
        if (!h->zajety)
            continue;
        if (h->prosba && t >= h->prosba_termin)
            hid_odpowiedz(h, 1, NULL, 0);
        if (h->termin > 0 && t >= h->termin)
            hid_blad(h, K1_BT_W_BRAK_ODPOWIEDZI);
        if (h->prosba && (n <= 0 || h->prosba_termin < n))
            n = h->prosba_termin;
        if (h->termin > 0 && (n <= 0 || h->termin < n))
            n = h->termin;
    }
    return n;
}
