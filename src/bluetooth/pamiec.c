/* K1 bluetooth — the remembered devices: the format, finding, adding, forgetting (pamiec.h). */
#include "pamiec.h"

#include <string.h>

#include "bajty.h"
#include "k1_wifi.h"
#include "k1_wymaz.h"

void pam_pusta(struct pamiec *p)
{
    k1_wymaz(p, sizeof *p);
    p->wlaczony = 1;
}

/* The keys of an entry in the order of their bits. */
static uint8_t *klucz(struct pam_wpis *w, int i, size_t *dl)
{
    static const size_t dlugosci[4] = { MGMT_KLUCZ_DL, MGMT_LTK_DL, MGMT_LTK_DL, MGMT_IRK_DL };
    *dl = dlugosci[i];
    return i == 0 ? w->klucz : i == 3 ? w->irk : w->ltk[i - 1];
}

/* A name as it may be shown, zeros after it; or none. */
static int nazwa_dobra(const uint8_t *b)
{
    int dl = 0;
    while (dl < K1_BT_NAZWA_MAKS && b[dl] != 0)
        dl++;
    for (int i = dl; i < K1_BT_NAZWA_MAKS; i++)
        if (b[i] != 0)
            return 0;
    return dl == 0 || k1_wifi_nazwa_dobra(b, dl);
}

/* One entry at b: its length, 0: a bad one. */
static size_t wpis(const uint8_t *b, size_t n, struct pam_wpis *w)
{
    size_t i = PAM_WPIS_STALY;
    if (n < PAM_WPIS_STALY || mgmt_adres_klucza(b, &w->adr) != 0 || b[7] > K1_BT_R_MAKS || !nazwa_dobra(b + 8) ||
        (b[40] & ~PAM_BITY) != 0 || b[41] != 0)
        return 0;
    w->rodzaj = b[7];
    memcpy(w->nazwa, b + 8, K1_BT_NAZWA_MAKS);
    w->klucze = b[40];
    w->producent = le16(b + 42);
    w->produkt = le16(b + 44);
    w->wersja = le16(b + 46);
    w->n_opis = le16(b + 48);
    for (int k = 0; k < 4; k++) {
        size_t dl;
        uint8_t *cel = klucz(w, k, &dl);
        struct k1_bt_adres a;
        if (!(w->klucze & 1 << k))
            continue;
        if (n - i < dl || mgmt_adres_klucza(b + i, &a) != 0 || !k1_bt_adres_rowny(&a, &w->adr))
            return 0; /* a key of somebody else */
        memcpy(cel, b + i, dl);
        i += dl;
    }
    if (w->n_opis > HID_OPIS_MAKS || n - i < w->n_opis)
        return 0;
    memcpy(w->opis, b + i, w->n_opis);
    return i + w->n_opis;
}

int pam_czytaj(const uint8_t *b, size_t n, struct pamiec *p)
{
    size_t i = 8;
    pam_pusta(p);
    if (n < 8 || memcmp(b, "K1BT", 4) != 0 || b[4] != 1 || b[5] > 1 || b[6] > K1_BT_PAMIEC_MAKS || b[7] != 0)
        return -1;
    for (int k = 0; k < b[6]; k++) {
        size_t dl = wpis(b + i, n - i, &p->w[k]);
        if (dl == 0 || pam_znajdz(p, &p->w[k].adr) != NULL) { /* p->n is still k: the ones before */
            pam_pusta(p);
            return -1;
        }
        p->n = k + 1;
        i += dl;
    }
    if (i != n) {
        pam_pusta(p);
        return -1;
    }
    p->wlaczony = b[5];
    return 0;
}

size_t pam_buduj(const struct pamiec *p, uint8_t b[PAM_MAKS])
{
    size_t i = 8;
    memcpy(b, "K1BT", 4);
    b[4] = 1;
    b[5] = (uint8_t)(p->wlaczony != 0);
    b[6] = (uint8_t)p->n;
    b[7] = 0;
    for (int k = 0; k < p->n; k++) {
        const struct pam_wpis *w = &p->w[k];
        uint8_t *e = b + i;
        memset(e, 0, PAM_WPIS_STALY);
        mgmt_adres(e, &w->adr);
        e[7] = w->rodzaj;
        memcpy(e + 8, w->nazwa, strlen(w->nazwa));
        e[40] = w->klucze;
        do_le16(e + 42, w->producent);
        do_le16(e + 44, w->produkt);
        do_le16(e + 46, w->wersja);
        do_le16(e + 48, w->n_opis);
        i += PAM_WPIS_STALY;
        for (int j = 0; j < 4; j++) {
            size_t dl;
            const uint8_t *z = klucz((struct pam_wpis *)(uintptr_t)w, j, &dl);
            if (!(w->klucze & 1 << j))
                continue;
            memcpy(b + i, z, dl);
            i += dl;
        }
        memcpy(b + i, w->opis, w->n_opis);
        i += w->n_opis;
    }
    return i;
}

struct pam_wpis *pam_znajdz(struct pamiec *p, const struct k1_bt_adres *a)
{
    for (int i = 0; i < p->n; i++)
        if (k1_bt_adres_rowny(&p->w[i].adr, a))
            return &p->w[i];
    return NULL;
}

void pam_usun(struct pamiec *p, const struct k1_bt_adres *a)
{
    struct pam_wpis *w = pam_znajdz(p, a);
    if (w == NULL)
        return;
    memmove(w, w + 1, sizeof *w * (size_t)(&p->w[p->n] - (w + 1)));
    k1_wymaz(&p->w[--p->n], sizeof *w);
}

struct pam_wpis *pam_dodaj(struct pamiec *p, const struct pam_wpis *w)
{
    pam_usun(p, &w->adr);
    if (p->n == K1_BT_PAMIEC_MAKS) {
        struct k1_bt_adres najstarszy = p->w[0].adr;
        pam_usun(p, &najstarszy);
    }
    p->w[p->n] = *w;
    return &p->w[p->n++];
}

int pam_na_koniec(struct pamiec *p, const struct k1_bt_adres *a)
{
    static struct pam_wpis kopia;
    struct pam_wpis *w = pam_znajdz(p, a);
    if (w == NULL || w == &p->w[p->n - 1])
        return 0;
    kopia = *w;
    pam_usun(p, a);
    p->w[p->n++] = kopia;
    k1_wymaz(&kopia, sizeof kopia);
    return 1;
}
