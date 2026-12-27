/* K1 bluetooth — a keyboard or a mouse of Low Energy: the channel of its attributes (hogp.h does the talking). */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "hid.h"
#include "k1_log.h"
#include "k1_teraz.h"

void le_wyslij(struct hid *h)
{
    for (int i = 0; i < 8 && h->att >= 0; i++) {
        int od_razu = 0, r;
        if (h->pak_n == 0 && h->wyj_n > 0 && h->dziala && h->h.prosba == 0) { /* the lights */
            size_t nr = h->o.numery != 0;
            if (hogp_ustaw(&h->h, HID_WYJSCIE, nr ? h->wyj[0] : 0, h->wyj + nr, h->wyj_n - nr, &od_razu) == 0)
                h->swiatla = !od_razu;
            h->wyj_n = 0;
        }
        if (h->pak_n == 0)
            h->pak_n = hogp_wyslij(&h->h, h->pak);
        if (h->pak_n == 0)
            return;
        r = pol_wyslij(h->att, h->pak, h->pak_n);
        if (r < 0) {
            hid_blad(h, K1_BT_W_BRAK_ODPOWIEDZI);
            return;
        }
        if (r == 0) /* poll says when there is room */
            return;
        h->pak_n = 0;
        h->termin = h->h.czeka ? k1_teraz() + HOGP_ODPOWIEDZ_S : 0;
    }
}

static void att_jest(const struct k1_bt_adres *a, int psm, int fd, int blad)
{
    struct hid *h = hid_znajdz(a);
    (void)psm;
    if (h != NULL)
        h->w_drodze = 0;
    if (h == NULL || h->att >= 0 || fd < 0) {
        if (fd >= 0)
            close(fd);
        if (h != NULL && h->att < 0) {
            k1_log(TAG, "kanał urządzenia LE: %s", strerror(blad));
            hid_blad(h, K1_BT_W_BRAK_ODPOWIEDZI);
        }
        return;
    }
    h->att = fd;
    hogp_powrot(&h->h);
    le_wyslij(h);
}

void le_polacz(struct hid *h)
{
    if (h->att >= 0 || h->w_drodze)
        return;
    if (pol_otworz(&h->adr, K1_BT_PSM_ATT, att_jest) != 0)
        hid_blad(h, K1_BT_W_BLAD);
    else
        h->w_drodze = 1;
}

static void raport(struct hid *h, const struct hogp_zdarzenie *z)
{
    uint8_t b[HID_RAPORT_MAKS + 1];
    size_t nr = h->o.numery != 0;
    b[0] = z->numer;
    memcpy(b + nr, z->dane, z->n);
    hid_do_jadra(h, b, nr + z->n);
}

static void odpowiedz(struct hid *h, const struct hogp_zdarzenie *z)
{
    uint8_t b[HID_RAPORT_MAKS + 1];
    size_t nr = h->prosba_numer != 0;
    if (h->swiatla) {
        h->swiatla = 0;
        return;
    }
    b[0] = h->prosba_numer;
    memcpy(b + nr, z->dane, z->n);
    hid_odpowiedz(h, z->blad || nr + z->n > HID_RAPORT_MAKS, b, nr + z->n);
}

/* The table is read (or was known): its descriptor to the vault, its reports to the kernel. */
static void gotowe(struct hid *h)
{
    if (hid_zapamietaj_opis(h, h->h.opis, h->h.n_opis, h->h.producent, h->h.produkt, h->h.wersja) != 0)
        hid_blad(h, K1_BT_W_NIEOBSLUGIWANE);
    else
        hid_gotowe_kanaly(h);
}

void le_kanal(struct hid *h)
{
    uint8_t b[HOGP_MTU + 1], odp[8];
    for (int i = 0; i < 32 && h->att >= 0; i++) {
        struct hogp_zdarzenie z;
        struct urz *u = urz_znajdz(&h->adr);
        size_t n_odp = 0;
        int n = pol_odbierz(h->att, b, sizeof b);
        if (n == 0)
            break;
        if (n < 0) {
            hid_blad(h, K1_BT_W_BRAK_ODPOWIEDZI);
            return;
        }
        switch (hogp_odbierz(&h->h, b, (size_t)n, &z, odp, &n_odp)) {
        case HOGP_RAPORT:
            raport(h, &z);
            break;
        case HOGP_BATERIA:
            if (u != NULL && u->bateria != z.bateria) {
                u->bateria = z.bateria;
                urz_zmiana();
            }
            break;
        case HOGP_GOTOWE:
            gotowe(h);
            break;
        case HOGP_ODPOWIEDZ:
            odpowiedz(h, &z);
            break;
        case HOGP_ZLE:
            k1_log(TAG, "urządzenie LE nie jest klawiaturą ani myszą, której K1 umie użyć (krok %d)", (int)h->h.krok);
            hid_blad(h, K1_BT_W_NIEOBSLUGIWANE);
            return;
        default:
            break;
        }
        if (h->att >= 0 && !h->h.czeka)
            h->termin = 0;
        if (n_odp > 0 && h->att >= 0)
            (void)pol_wyslij(h->att, odp, n_odp);
    }
    le_wyslij(h);
}

int le_ustaw(struct hid *h, const struct uhid_prosba *p)
{
    size_t nr = p->numer != 0;
    int od_razu = 0;
    if (p->n < nr || hogp_ustaw(&h->h, p->rodzaj, p->numer, p->dane + nr, p->n - nr, &od_razu) != 0)
        return -1;
    le_wyslij(h);
    if (od_razu)
        hid_odpowiedz(h, 0, NULL, 0);
    return 0;
}

int le_czytaj(struct hid *h, const struct uhid_prosba *p)
{
    if (hogp_czytaj(&h->h, p->rodzaj, p->numer) != 0)
        return -1;
    le_wyslij(h);
    return 0;
}
