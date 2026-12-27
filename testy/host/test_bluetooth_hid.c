/* K1 — host tests: a Bluetooth keyboard and mouse (0.31.5, ADR 0127) — the list of services of the classic radio (sdp.h), the
 * check of a report descriptor (hid_opis.h), a whole talk with a Low Energy device made here (hogp.h). */
#include <string.h>

#include "hid_opis.h"
#include "hogp.h"
#include "k1_test_host.h"
#include "sdp.h"

#include "../udawane_hid.h"

static void t_opis(void)
{
    struct hid_opis o;
    uint8_t b[sizeof OPIS + 8];
    const uint8_t za_duzy[] = { 0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x75, 0x20, 0x95, 0x41, 0x81, 0x02, 0xC0 }; /* 65 × 32 bits */
    const uint8_t bez_wejscia[] = { 0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02, 0xC0 };
    const uint8_t mieszane[] = { 0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02, 0x85, 0x01, 0x81, 0x02, 0xC0 };
    EXPECT(hid_opis_sprawdz(OPIS, sizeof OPIS, &o) == 0 && o.numery && o.klawiatura && o.mysz && !o.dotyk);
    EXPECT(o.dl[1] == 8 && o.dl[2] == 3 && o.dl[0] == 0 && o.dl[3] == 0);
    EXPECT(hid_opis_sprawdz(OPIS, sizeof OPIS - 1, &o) == -1); /* a collection without its end */
    EXPECT(hid_opis_sprawdz(OPIS, sizeof OPIS - 3, &o) == -1);
    EXPECT(hid_opis_sprawdz(za_duzy, sizeof za_duzy, &o) == -1 && hid_opis_sprawdz(bez_wejscia, sizeof bez_wejscia, &o) == -1);
    EXPECT(hid_opis_sprawdz(mieszane, sizeof mieszane, &o) == -1 && hid_opis_sprawdz(b, 0, &o) == -1);
    memset(b, 0xA1, sizeof b); /* collections in collections */
    EXPECT(hid_opis_sprawdz(b, 20, &o) == -1);
    memset(b, 0xA4, sizeof b); /* pushes without an end */
    EXPECT(hid_opis_sprawdz(b, 20, &o) == -1);
}

/* An answer to question `nr`: a part of the whole list, the continuation after it. */
static size_t czesc(uint8_t *b, unsigned nr, const uint8_t *l, size_t n, const char *dalej, size_t n_dalej)
{
    size_t dl = 2 + n + 1 + n_dalej;
    b[0] = 7;
    b[1] = (uint8_t)(nr >> 8);
    b[2] = (uint8_t)nr;
    b[3] = (uint8_t)(dl >> 8);
    b[4] = (uint8_t)dl;
    b[5] = (uint8_t)(n >> 8);
    b[6] = (uint8_t)n;
    memcpy(b + 7, l, n);
    b[7 + n] = (uint8_t)n_dalej;
    memcpy(b + 8 + n, dalej, n_dalej);
    return 5 + dl;
}

static void t_sdp(void)
{
    static struct sdp_pytanie p;
    uint8_t lista[256], b[300], pyt[SDP_PYTANIE_MAKS];
    const uint8_t pnp[] = { 0x35, 20, 0x35, 18, 0x09, 2, 1, 0x09, 0x04, 0x6D, 0x09, 2, 2, 0x09, 0xB3, 0x42, 0x09, 2, 3, 0x09, 1, 2 };
    const uint8_t *opis = NULL;
    uint16_t v[3];
    size_t n = 0;
    const uint8_t przed[] = { 0x09, 0x02, 0x05, 0x28, 0x01, 0x09, 0x02, 0x06, 0x35, (uint8_t)(sizeof OPIS + 6), 0x35, (uint8_t)(sizeof OPIS + 4),
                              0x08, 0x22, 0x25, (uint8_t)sizeof OPIS }; /* 0x0205 a boolean; 0x0206 the descriptors */
    lista[n++] = 0x35; /* the records … */
    lista[n++] = (uint8_t)(2 + sizeof przed + sizeof OPIS);
    lista[n++] = 0x35; /* … one */
    lista[n++] = (uint8_t)(sizeof przed + sizeof OPIS);
    memcpy(lista + n, przed, sizeof przed);
    memcpy(lista + n + sizeof przed, OPIS, sizeof OPIS);
    n += sizeof przed + sizeof OPIS;
    sdp_zacznij(&p, SDP_USLUGA_HID);
    EXPECT(sdp_zapytaj(&p, pyt) == 5 + 5 + 2 + 7 + 1 && pyt[0] == 6 && pyt[2] == 1 && pyt[8] == 0x11 && pyt[9] == 0x24);
    EXPECT(sdp_odpowiedz(&p, b, czesc(b, 1, lista, 70, "abc", 3)) == 0); /* in two parts */
    EXPECT(sdp_zapytaj(&p, pyt) == 5 + 5 + 2 + 7 + 4 && memcmp(pyt + 19, "\3abc", 4) == 0 && pyt[2] == 2);
    EXPECT(sdp_odpowiedz(&p, b, czesc(b, 1, lista + 70, n - 70, "", 0)) == -1); /* an answer to another question */
    EXPECT(sdp_odpowiedz(&p, b, czesc(b, 2, lista + 70, n - 70, "", 0)) == 1);
    EXPECT(sdp_opis_hid(&p, &opis) == (int)sizeof OPIS && memcmp(opis, OPIS, sizeof OPIS) == 0);
    EXPECT(sdp_producent(&p, &v[0], &v[1], &v[2]) == -1);
    p.n -= 5; /* cut off */
    EXPECT(sdp_opis_hid(&p, &opis) == -1);
    sdp_zacznij(&p, SDP_USLUGA_PNP);
    (void)sdp_zapytaj(&p, pyt);
    EXPECT(sdp_odpowiedz(&p, b, czesc(b, 1, pnp, sizeof pnp, "", 0)) == 1 && sdp_producent(&p, &v[0], &v[1], &v[2]) == 0 && v[0] == 0x46D &&
           v[1] == 0xB342 && v[2] == 0x102);
    sdp_zacznij(&p, SDP_USLUGA_HID);
    (void)sdp_zapytaj(&p, pyt);
    EXPECT(sdp_odpowiedz(&p, b, czesc(b, 1, pnp, 0, "", 0)) == -1 && sdp_odpowiedz(&p, (const uint8_t *)"\1\0\1\0\2\0\3", 7) == -1);
}

/* The talk until K1 has nothing to ask: how it ended. */
static enum hogp_wynik rozmowa(struct hogp *h, int *bateria)
{
    uint8_t b[HOGP_MTU], o[512], odp[8];
    size_t n, n_odp;
    enum hogp_wynik r = HOGP_NIC;
    while ((n = hogp_wyslij(h, b)) > 0 && r != HOGP_ZLE && r != HOGP_GOTOWE) {
        struct hogp_zdarzenie z;
        r = hogp_odbierz(h, o, urzadzenie(b, n, o), &z, odp, &n_odp);
        if (r == HOGP_BATERIA)
            *bateria = z.bateria;
    }
    return r;
}

static void t_hogp(void)
{
    static struct hogp h;
    struct hogp_zdarzenie z;
    uint8_t b[HOGP_MTU], odp[8];
    size_t n_odp;
    int bateria = -1, od_razu = 0;
    hogp_start(&h);
    EXPECT(rozmowa(&h, &bateria) == HOGP_GOTOWE && bateria == 87 && h.mtu == 100);
    EXPECT(h.n_opis == sizeof OPIS && memcmp(h.opis, OPIS, sizeof OPIS) == 0);
    EXPECT(h.producent == 0x46D && h.produkt == 0xB342 && h.wersja == 0x102 && h.n_rap == 4);
    EXPECT(wlaczone[13] == 1 && wlaczone[35] == 1 && wlaczone[42] == 1);
    /* the reports: their number from the reference */
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x1B\x29\0\1\2\3", 6, &z, odp, &n_odp) == HOGP_RAPORT && z.numer == 2 && z.n == 3 &&
           z.dane[2] == 3 && n_odp == 0);
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x1D\x22\0\0\0\4", 6, &z, odp, &n_odp) == HOGP_RAPORT && z.numer == 1 && n_odp == 1 &&
           odp[0] == 0x1E); /* an indication: confirmed */
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x1B\x0C\0\x32", 4, &z, odp, &n_odp) == HOGP_BATERIA && z.bateria == 50);
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x1B\x26\0\1", 4, &z, odp, &n_odp) == HOGP_NIC); /* an output report "comes in" */
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x1B\x63\0\1", 4, &z, odp, &n_odp) == HOGP_NIC);
    /* the device asks K1: it has nothing */
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x10\1\0\xFF\xFF\0\x28", 7, &z, odp, &n_odp) == HOGP_NIC && n_odp == 5 &&
           memcmp(odp, "\1\x10\1\0\x0A", 5) == 0);
    /* the lights: written without an answer; a report read */
    EXPECT(hogp_ustaw(&h, HID_WYJSCIE, 1, (const uint8_t *)"\2", 1, &od_razu) == 0 && od_razu && hogp_wyslij(&h, b) == 4 &&
           memcmp(b, "\x52\x26\0\2", 4) == 0 && hogp_wyslij(&h, b) == 0);
    EXPECT(hogp_ustaw(&h, HID_WYJSCIE, 9, (const uint8_t *)"\2", 1, &od_razu) == -1);
    EXPECT(hogp_czytaj(&h, HID_WEJSCIE, 2) == 0 && hogp_czytaj(&h, HID_WEJSCIE, 2) == -1 && hogp_wyslij(&h, b) == 3 && b[0] == 0x0A);
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x0B\7\7\7", 4, &z, odp, &n_odp) == HOGP_ODPOWIEDZ && z.n == 3 && !z.blad);
    /* it comes back: its table is known, only the switches again */
    memset(wlaczone, 0, sizeof wlaczone);
    hogp_powrot(&h);
    EXPECT(h.znane && rozmowa(&h, &bateria) == HOGP_GOTOWE && wlaczone[35] == 1 && h.kroki < 6);
    odmow_ccc = 1; /* it changed inside: the table anew — and refused again: no use */
    hogp_powrot(&h);
    EXPECT(rozmowa(&h, &bateria) == HOGP_ZLE);
    odmow_ccc = 0;
    /* a table that goes backwards would never end */
    hogp_start(&h);
    (void)hogp_wyslij(&h, b);
    (void)hogp_odbierz(&h, (const uint8_t *)"\3\x64\0", 3, &z, odp, &n_odp);
    (void)hogp_wyslij(&h, b);
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x11\6\5\0\6\0\x12\x18", 8, &z, odp, &n_odp) == HOGP_NIC && hogp_wyslij(&h, b) == 7 && b[1] == 7);
    EXPECT(hogp_odbierz(&h, (const uint8_t *)"\x11\6\5\0\6\0\x12\x18", 8, &z, odp, &n_odp) == HOGP_ZLE);
}

int main(void)
{
    t_opis();
    t_sdp();
    t_hogp();
    return K1_TEST_KONIEC("test_bluetooth_hid");
}
