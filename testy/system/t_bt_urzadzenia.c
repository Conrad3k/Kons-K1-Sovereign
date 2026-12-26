/* K1 in-system test — pretend devices of the classic Bluetooth radio (0.31.5, ADR 0127; t_bt.h): a keyboard (its list of
 * services, two channels, the Windows key pressed) and headphones (they answer the talk about sound and count what comes).
 * Under them the least of L2CAP a device needs (Bluetooth Core 5.4, Vol 3 Part A). The keyboard's and the headphones' own
 * channels open only on an encrypted connection — so K1 has to ask for it. */
#include "t_bt.h"

#include "../udawane_hid.h"

enum { PSM_SDP = 1, PSM_STER = 17, PSM_RAPORTY = 19, PSM_DZWIEK = 25 };
#define KANALY 4

struct kanal {
    int psm;             /* 0: free */
    unsigned nasz, ich;  /* the numbers of its two ends */
    int my, oni;         /* our settings taken, theirs known: both — open */
};
static struct kanal kanaly[2][KANALY];
static int szyfrowane[2];
static double klawisz;   /* when the next key goes, 0: none */
static double otworz_od; /* the keyboard called K1 itself: when it opens its channels, 0: not */
static int klawisz_nr;
static struct {
    unsigned pakiety, ramki, glosne, zgubione, zle, nr;
    double od;
    int gra;
} muz;

static void sygnal(int d, uint8_t kod, uint8_t id, const uint8_t *b, size_t n)
{
    uint8_t r[64] = { kod, id, (uint8_t)n, 0 };
    memcpy(r + 4, b, n);
    bt_do_k1(d, 1, r, 4 + n);
}

static struct kanal *nowy(int d, int psm)
{
    static unsigned numer = 0x40;
    for (int i = 0; i < KANALY; i++)
        if (kanaly[d][i].psm == 0) {
            numer = numer >= 0xFF ? 0x40 : numer + 1;
            kanaly[d][i] = (struct kanal){ .psm = psm, .nasz = numer };
            return &kanaly[d][i];
        }
    return NULL;
}

static struct kanal *znajdz(int d, unsigned nasz)
{
    for (int i = 0; i < KANALY; i++)
        if (kanaly[d][i].psm != 0 && kanaly[d][i].nasz == nasz)
            return &kanaly[d][i];
    return NULL;
}

static int otwarty(const struct kanal *k)
{
    return k->psm != 0 && k->my && k->oni;
}

static struct kanal *kanal_psm(int d, int psm)
{
    for (int i = 0; i < KANALY; i++)
        if (kanaly[d][i].psm == psm && otwarty(&kanaly[d][i]))
            return &kanaly[d][i];
    return NULL;
}

/* We (the device) open a channel to K1. */
static void otworz(int d, int psm)
{
    struct kanal *k = nowy(d, psm);
    if (k != NULL) {
        const uint8_t r[4] = { (uint8_t)psm, 0, (uint8_t)k->nasz, 0 };
        sygnal(d, 0x02, (uint8_t)psm, r, 4);
    }
}

static void ustawienia(int d, const struct kanal *k)
{
    const uint8_t r[4] = { (uint8_t)k->ich, (uint8_t)(k->ich >> 8), 0, 0 };
    sygnal(d, 0x04, (uint8_t)k->nasz, r, 4); /* everything as it is by itself */
}

/* A channel just opened. */
static void jest(int d, const struct kanal *k)
{
    if (d == BT_KLAWIATURA && k->psm == PSM_STER && kanal_psm(d, PSM_RAPORTY) == NULL && klawisz_nr == 1) {
        klawisz_nr = 2; /* it leads: the second one */
        otworz(d, PSM_RAPORTY);
    }
    if (d == BT_KLAWIATURA && k->psm == PSM_RAPORTY) {
        klawisz = bt_teraz() + 2;
        klawisz_nr = 10;
        k1_log(TAG, "bluetooth: klawiatura próbna gotowa do pisania");
    }
}

static void polecenie(int d, uint8_t kod, uint8_t id, const uint8_t *b, size_t n)
{
    uint8_t r[8] = { 0 };
    unsigned a = n >= 2 ? l16(b) : 0, c = n >= 4 ? l16(b + 2) : 0;
    struct kanal *k;
    switch (kod) {
    case 0x02: { /* Connection Request: a PSM, K1's end */
        int zna = d == BT_KLAWIATURA ? a == PSM_SDP || a == PSM_STER || a == PSM_RAPORTY : a == PSM_DZWIEK;
        int wynik = !zna ? 2 : a != PSM_SDP && !szyfrowane[d] ? 3 : 0;
        k = wynik == 0 ? nowy(d, (int)a) : NULL;
        if (k != NULL) {
            k->ich = c;
            r[0] = (uint8_t)k->nasz;
        }
        r[2] = (uint8_t)c, r[3] = (uint8_t)(c >> 8), r[4] = (uint8_t)(k != NULL ? 0 : wynik ? wynik : 4);
        sygnal(d, 0x03, id, r, 8);
        if (wynik != 0)
            k1_log(TAG, "bluetooth: urządzenie próbne %d odmówiło kanału %u (%d)", d, a, wynik);
        if (k != NULL)
            ustawienia(d, k);
        break;
    }
    case 0x03: /* Connection Response: K1's end, ours, the result (1: it thinks) */
        k = znajdz(d, c);
        if (k != NULL && n >= 6 && l16(b + 4) == 0) {
            k->ich = a;
            ustawienia(d, k);
        } else if (k != NULL && n >= 6 && l16(b + 4) != 1) {
            k1_log(TAG, "bluetooth: K1 odmówił kanału %d urządzenia próbnego %d (%u)", k->psm, d, l16(b + 4));
            k->psm = 0;
        }
        break;
    case 0x04: /* Configuration Request, Response */
    case 0x05:
        k = znajdz(d, a);
        if (k == NULL)
            break;
        if (kod == 0x04) {
            r[0] = (uint8_t)k->ich, r[1] = (uint8_t)(k->ich >> 8);
            sygnal(d, 0x05, id, r, 6);
            k->oni = 1;
        } else {
            k->my = 1;
        }
        if (otwarty(k))
            jest(d, k);
        break;
    case 0x06: /* Disconnection Request */
        k = znajdz(d, a);
        sygnal(d, 0x07, id, b, n < 4 ? n : 4);
        if (k != NULL)
            k->psm = 0;
        break;
    case 0x0A: /* Information Request: nothing special */
        r[0] = (uint8_t)a;
        r[2] = a == 2 ? 0 : 1;
        sygnal(d, 0x0B, id, r, a == 2 ? 8 : 4);
        break;
    default:
        break;
    }
}

/* ---- the keyboard ---- */

/* Its list of services: the descriptor of its reports; who made it. */
static void spis_uslug(const struct kanal *k, const uint8_t *b, size_t n)
{
    static const uint8_t pnp[] = { 0x35, 20, 0x35, 18, 0x09, 2, 1, 0x09, 0x04, 0x6D, 0x09, 2, 2, 0x09, 0xB3, 0x42, 0x09, 2, 3, 0x09, 1, 2 };
    static const uint8_t przed[] = { 0x35, (uint8_t)(sizeof OPIS + 13), 0x35, (uint8_t)(sizeof OPIS + 11), 0x09, 0x02, 0x06,
                                     0x35, (uint8_t)(sizeof OPIS + 6), 0x35, (uint8_t)(sizeof OPIS + 4), 0x08, 0x22, 0x25,
                                     (uint8_t)sizeof OPIS };
    uint8_t r[8 + sizeof przed + sizeof OPIS];
    size_t dl = 0;
    if (n < 10 || b[0] != 0x06)
        return;
    if (b[8] == 0x11 && b[9] == 0x24) {
        memcpy(r + 7, przed, sizeof przed);
        memcpy(r + 7 + sizeof przed, OPIS, sizeof OPIS);
        dl = sizeof przed + sizeof OPIS;
    } else {
        memcpy(r + 7, pnp, sizeof pnp);
        dl = sizeof pnp;
    }
    r[0] = 0x07, r[1] = b[1], r[2] = b[2];
    r[3] = 0, r[4] = (uint8_t)(dl + 3), r[5] = 0, r[6] = (uint8_t)dl;
    r[7 + dl] = 0;
    bt_do_k1(BT_KLAWIATURA, k->ich, r, 8 + dl);
}

static void klawiatura(const struct kanal *k, const uint8_t *b, size_t n)
{
    static const uint8_t raport[10] = { 0xA1, 1 };
    if (k->psm == PSM_SDP)
        spis_uslug(k, b, n);
    else if (k->psm == PSM_STER && b[0] >> 4 == 4)
        bt_do_k1(BT_KLAWIATURA, k->ich, raport, sizeof raport);
    else if (k->psm == PSM_STER)
        bt_do_k1(BT_KLAWIATURA, k->ich, (const uint8_t *)"\0", 1);
    else if (n >= 3 && b[0] == 0xA2)
        k1_log(TAG, "bluetooth: klawiatura próbna: światełka %#x", b[2]);
}

/* The Windows key: the Start menu opens, four seconds later closes. */
static void pisz(double t)
{
    const struct kanal *k = kanal_psm(BT_KLAWIATURA, PSM_RAPORTY);
    uint8_t r[10] = { 0xA1, 1 };
    if (klawisz == 0 || t < klawisz)
        return;
    klawisz = 0;
    if (k == NULL)
        return;
    r[2] = klawisz_nr % 2 == 0 ? 0x08 : 0;
    bt_do_k1(BT_KLAWIATURA, k->ich, r, sizeof r);
    if (klawisz_nr % 2 == 0)
        k1_log(TAG, "bluetooth: klawiatura próbna: klawisz Windows");
    if (++klawisz_nr < 14)
        klawisz = t + (klawisz_nr % 2 == 0 ? 4 : 0.15);
}

/* ---- the headphones ---- */

static void podsumuj(const char *czemu)
{
    if (muz.pakiety > 0)
        k1_log(TAG, "bluetooth: słuchawki próbne: %s: pakietów %u, ramek %u, głośnych %u, zgubionych %u, złych %u, w %d ms", czemu,
               muz.pakiety, muz.ramki, muz.glosne, muz.zgubione, muz.zle, (int)((bt_teraz() - muz.od) * 1000));
    memset(&muz, 0, sizeof muz);
}

static void rozmowa(const struct kanal *k, const uint8_t *b, size_t n)
{
    static const uint8_t umieja[] = { 1, 0, 7, 6, 0, 0, 0x3F, 0xFF, 2, 53 }; /* sound; SBC: everything, to 53 bits */
    uint8_t r[32] = { (uint8_t)((b[0] & 0xF0) | 2), b[1] };
    size_t dl = 2;
    if (n < 2 || (b[0] & 3) != 0)
        return;
    if (b[1] == 1) { /* Discover: one end taken, one for sound */
        memcpy(r + 2, "\x06\x08\x08\x08", 4);
        dl = 6;
    } else if (b[1] == 2 || b[1] == 12) {
        memcpy(r + 2, umieja, sizeof umieja);
        dl = 2 + sizeof umieja;
    } else if (b[1] > 13) { /* unknown */
        r[0] = (uint8_t)((b[0] & 0xF0) | 1);
    }
    bt_do_k1(BT_SLUCHAWKI, k->ich, r, dl);
    if (b[1] == 7) {
        k1_log(TAG, "bluetooth: słuchawki próbne: start");
        muz.gra = 1;
    } else if (b[1] == 9 || b[1] == 8) {
        podsumuj(b[1] == 9 ? "cisza" : "koniec");
    }
}

/* A packet of sound: the header of RTP, the number of frames, frames of SBC (48 kHz, joint stereo, 16 × 8). */
static void dzwiek(const uint8_t *b, size_t n)
{
    unsigned nr = n >= 13 ? (unsigned)(b[2] << 8 | b[3]) : 0, ile = n >= 13 ? b[12] & 15u : 0;
    size_t i = 13;
    int bylo = muz.glosne > 0;
    if (muz.pakiety++ == 0)
        muz.od = bt_teraz();
    else
        muz.zgubione += (uint16_t)(nr - muz.nr - 1);
    muz.nr = nr;
    for (unsigned r = 0; r < ile; r++, muz.ramki++) {
        size_t dl = i + 13 <= n ? 13 + 2 * (size_t)b[i + 2] : 0;
        int glosna = 0;
        if (dl == 0 || i + dl > n || b[i] != 0x9C || b[i + 1] != 0xFD) {
            muz.zle++;
            return;
        }
        for (int j = 5; j < 13; j++)
            glosna |= b[i + (size_t)j] != 0;
        muz.glosne += (unsigned)glosna;
        i += dl;
    }
    if (ile == 0 || i != n || !muz.gra)
        muz.zle++;
    if (!bylo && muz.glosne > 0)
        k1_log(TAG, "bluetooth: słuchawki próbne: słychać K1");
}

/* ---- */

void bt_ur_pakiet(int d, unsigned cid, const uint8_t *b, size_t n)
{
    const struct kanal *k;
    if (d > BT_SLUCHAWKI)
        return;
    if (cid == 1) {
        while (n >= 4 && (size_t)l16(b + 2) + 4 <= n) {
            size_t dl = l16(b + 2);
            polecenie(d, b[0], b[1], b + 4, dl);
            b += 4 + dl;
            n -= 4 + dl;
        }
        return;
    }
    k = znajdz(d, cid);
    if (k == NULL || !otwarty(k) || n == 0)
        return;
    if (d == BT_KLAWIATURA)
        klawiatura(k, b, n);
    else if (k == kanal_psm(d, PSM_DZWIEK)) /* the first channel: the talk, the second: the sound */
        rozmowa(k, b, n);
    else
        dzwiek(b, n);
}

void bt_ur_polaczone(int d)
{
    if (d <= BT_SLUCHAWKI) {
        memset(kanaly[d], 0, sizeof kanaly[d]);
        szyfrowane[d] = 0;
    }
    if (d == BT_KLAWIATURA)
        klawisz_nr = 0;
}

void bt_ur_szyfrowane(int d)
{
    if (d <= BT_SLUCHAWKI)
        szyfrowane[d] = 1;
}

void bt_ur_sama(void)
{
    klawisz_nr = 1;
    otworz_od = bt_teraz() + 0.3; /* K1 checks the encryption first */
}

void bt_ur_rozlaczone(int d)
{
    if (d == BT_SLUCHAWKI)
        podsumuj("rozłączone");
    if (d == BT_KLAWIATURA)
        klawisz = 0;
    if (d <= BT_SLUCHAWKI)
        memset(kanaly[d], 0, sizeof kanaly[d]);
}

void bt_ur_czas(double t)
{
    if (otworz_od > 0 && t >= otworz_od) {
        otworz_od = 0;
        otworz(BT_KLAWIATURA, PSM_STER);
    }
    pisz(t);
}
