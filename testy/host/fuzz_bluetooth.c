/* libFuzzer harness for what a Bluetooth device says (0.31.5, ADR 0127): the first byte chooses the format, the rest are the
 * bytes from the air — one packet, or several of them (each with a byte of length) for the talks with a state. What must
 * hold: no read or write outside, lengths within their limits, every talk ends. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "avdtp.h"
#include "eir.h"
#include "hid_opis.h"
#include "hogp.h"
#include "mgmt.h"
#include "pamiec.h"
#include "sdp.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#define MUSI(w) do { if (!(w)) abort(); } while (0)

static void f_mgmt(const uint8_t *b, size_t n)
{
    struct mgmt_zdarzenie z;
    struct mgmt_karta k;
    if (mgmt_czytaj(b, n, &z) == 0 && z.dl > 0)
        MUSI(z.dane >= b && z.dane + z.dl <= b + n);
    (void)mgmt_opis_karty(b, n, &k);
    for (int i = 0; i < 3; i++)
        MUSI(mgmt_karta_z_listy(b, n, i) <= 0xFFFF);
}

static void f_eir(const uint8_t *b, size_t n)
{
    struct eir_opis o;
    int umie;
    eir_czytaj(b, n, &o);
    MUSI(strlen(o.nazwa) <= K1_BT_NAZWA_MAKS);
    MUSI(eir_rodzaj(&o, &umie) >= 0 && eir_rodzaj(&o, &umie) <= K1_BT_R_MAKS);
}

static void f_hid(const uint8_t *b, size_t n)
{
    struct hid_opis o;
    if (hid_opis_sprawdz(b, n, &o) == 0)
        for (int i = 0; i < 256; i++)
            MUSI(o.dl[i] < HID_RAPORT_MAKS);
}

static void f_pamiec(const uint8_t *b, size_t n)
{
    static struct pamiec p, q;
    static uint8_t w[PAM_MAKS];
    if (pam_czytaj(b, n, &p) == 0) { /* what was read is written the same */
        MUSI(p.n <= K1_BT_PAMIEC_MAKS && pam_buduj(&p, w) == n && pam_czytaj(w, n, &q) == 0);
    } else {
        MUSI(p.n == 0);
    }
}

/* The next packet of the input: a byte of length, its bytes in a buffer of their own (ASan sees every read past the end). */
static uint8_t *pakiet(const uint8_t **b, size_t *n, size_t *dl)
{
    uint8_t *p;
    if (*n == 0)
        return NULL;
    *dl = (*b)[0] < *n - 1 ? (*b)[0] : *n - 1;
    p = malloc(*dl > 0 ? *dl : 1);
    if (p == NULL)
        return NULL;
    memcpy(p, *b + 1, *dl);
    *b += 1 + *dl;
    *n -= 1 + *dl;
    return p;
}

static void f_sdp(const uint8_t *b, size_t n)
{
    static struct sdp_pytanie s;
    uint8_t pyt[SDP_PYTANIE_MAKS], *p;
    size_t dl;
    int r = 0;
    sdp_zacznij(&s, SDP_USLUGA_HID);
    for (unsigned nr = 1; r == 0 && (p = pakiet(&b, &n, &dl)) != NULL; nr++) {
        const uint8_t *opis;
        uint16_t v[3];
        int d;
        MUSI(sdp_zapytaj(&s, pyt) <= sizeof pyt);
        if (dl >= 5) { /* the header right: what follows matters */
            p[0] = 7;
            p[1] = (uint8_t)(nr >> 8);
            p[2] = (uint8_t)nr;
            p[3] = (uint8_t)((dl - 5) >> 8);
            p[4] = (uint8_t)(dl - 5);
        }
        r = sdp_odpowiedz(&s, p, dl);
        free(p);
        MUSI(s.n <= sizeof s.lista);
        d = sdp_opis_hid(&s, &opis);
        if (d >= 0)
            MUSI(opis >= s.lista && opis + d <= s.lista + s.n);
        (void)sdp_producent(&s, &v[0], &v[1], &v[2]);
    }
}

static void f_hogp(const uint8_t *b, size_t n)
{
    static struct hogp h;
    uint8_t w[HOGP_MTU], odp[8], *p;
    size_t dl, n_odp;
    hogp_start(&h);
    MUSI(hogp_wyslij(&h, w) == 3);
    while ((p = pakiet(&b, &n, &dl)) != NULL) {
        struct hogp_zdarzenie z;
        int od_razu;
        enum hogp_wynik r = hogp_odbierz(&h, p, dl, &z, odp, &n_odp);
        MUSI(n_odp <= sizeof odp && h.n_rap <= HOGP_RAPORTY_MAKS && h.n_opis <= sizeof h.opis && z.bateria <= 100);
        if (z.n > 0)
            MUSI(z.dane >= p && z.dane + z.n <= p + dl && z.n < HID_RAPORT_MAKS);
        free(p);
        if (r == HOGP_ZLE)
            return;
        if (r == HOGP_GOTOWE) {
            (void)hogp_czytaj(&h, HID_CECHA, 1);
            (void)hogp_ustaw(&h, HID_WYJSCIE, 0, w, 1, &od_razu);
        }
        MUSI(hogp_wyslij(&h, w) <= h.mtu);
    }
}

static void f_avdtp(const uint8_t *b, size_t n)
{
    struct avdtp a;
    uint8_t w[AVDTP_PAKIET_MAKS], odp[AVDTP_PAKIET_MAKS], *p;
    size_t dl, n_odp;
    int tura = 0;
    avdtp_start(&a);
    while ((p = pakiet(&b, &n, &dl)) != NULL) {
        int r = avdtp_odbierz(&a, p, dl, odp, &n_odp);
        free(p);
        MUSI(n_odp <= sizeof odp && a.n_ich >= 0 && a.n_ich <= (int)sizeof a.ich && a.pula <= AVDTP_PULA);
        if (r != 0)
            return;
        if (++tura == 2)
            avdtp_prowadz(&a);
        if (a.stan == AVDTP_OTWIERA)
            avdtp_kanal_jest(&a);
        avdtp_graj(&a, tura & 4);
        MUSI(avdtp_wyslij(&a, w) <= sizeof w);
        if (a.stan >= AVDTP_USTAWIONY && a.stan != AVDTP_ZLE)
            MUSI(a.pula >= 2);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static void (*const f[])(const uint8_t *, size_t) = { f_mgmt, f_eir, f_hid, f_pamiec, f_sdp, f_hogp, f_avdtp };
    uint8_t *p;
    if (size < 1)
        return 0;
    p = malloc(size); /* its own buffer: ASan sees every read past its end */
    if (p == NULL)
        return 0;
    memcpy(p, data + 1, size - 1);
    f[data[0] % (sizeof f / sizeof f[0])](p, size - 1);
    free(p);
    return 0;
}
