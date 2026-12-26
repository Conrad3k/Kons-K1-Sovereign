/* K1 in-system test — a pretend mouse of Bluetooth Low Energy (0.31.5, ADR 0127; t_bt.h): it advertises itself, pairs "Just Works"
 * (the older way, without elliptic curves: Bluetooth Core 5.4, Vol 3 Part H, 2.3.5.5), gives its keys, answers questions about
 * its attributes — the reports only on an encrypted connection — and moves. */
#include "t_bt.h"

#include "../udawane_hid.h"
#include "k1_aes.h"

static const uint8_t ltk[16] = { 0x4B, 0x31, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 },
                     irk[16] = { 0x31, 0x4B, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15 }, sol[16] = { 9, 8, 7, 6, 5, 4, 3, 2, 1 };
static struct {
    int typ_k1, szyfr, paruje, daje_klucze, krok;
    uint8_t adres_k1[6], preq[7], pres[7], oni[16], ich_los[16], stk[16];
    double ruch;
} m;

size_t bt_le_ogloszenie(uint8_t b[31])
{
    /* it can be found, a mouse, keyboards and mice over GATT, its name */
    static const uint8_t pola[] = { 2, 1, 6, 3, 0x19, 0xC2, 3, 3, 3, 0x12, 0x18 };
    const char *n = bt_nazwy[BT_MYSZ];
    size_t dl = strlen(n);
    memcpy(b, pola, sizeof pola);
    b[sizeof pola] = (uint8_t)(dl + 1);
    b[sizeof pola + 1] = 9;
    memcpy(b + sizeof pola + 2, n, dl);
    return sizeof pola + 2 + dl;
}

void bt_le_polaczona(int typ_k1, const uint8_t adres_k1[6])
{
    memset(&m, 0, sizeof m);
    memset(wlaczone, 0, sizeof wlaczone);
    m.typ_k1 = typ_k1 & 1;
    memcpy(m.adres_k1, adres_k1, 6);
}

void bt_le_rozlaczona(void)
{
    memset(&m, 0, sizeof m);
}

/* AES-128 with the bytes in the order of the air: the least significant first. */
static void e(const uint8_t k[16], uint8_t b[16])
{
    struct k1_aes a;
    uint8_t kk[16], x[16], y[16];
    for (int i = 0; i < 16; i++) {
        kk[i] = k[15 - i];
        x[i] = b[15 - i];
    }
    k1_aes_klucz(&a, kk);
    k1_aes_szyfruj(&a, x, y);
    for (int i = 0; i < 16; i++)
        b[i] = y[15 - i];
}

/* The function c1 with a key of zeros. */
static void c1(const uint8_t los[16], uint8_t w[16])
{
    static const uint8_t zero[16];
    uint8_t p1[16] = { (uint8_t)m.typ_k1, 1 }, p2[16] = { 0 };
    memcpy(p1 + 2, m.preq, 7);
    memcpy(p1 + 9, m.pres, 7);
    memcpy(p2, bt_adresy[BT_MYSZ], 6);
    memcpy(p2 + 6, m.adres_k1, 6);
    for (int i = 0; i < 16; i++)
        w[i] = los[i] ^ p1[i];
    e(zero, w);
    for (int i = 0; i < 16; i++)
        w[i] ^= p2[i];
    e(zero, w);
}

static void smp(uint8_t kod, const uint8_t *b, size_t n)
{
    uint8_t r[17] = { kod };
    memcpy(r + 1, b, n);
    bt_do_k1(BT_MYSZ, 6, r, 1 + n);
}

static void parowanie(const uint8_t *b, size_t n)
{
    static const uint8_t zero[16];
    uint8_t w[16];
    if (b[0] == 1 && n == 7) { /* Pairing Request: no screen and no keys here, keep the keys, the LTK and the IRK from us */
        const uint8_t odp[6] = { 3, 0, 1, 16, 0, (uint8_t)(b[6] & 3) };
        memcpy(m.preq, b, 7);
        m.pres[0] = 2;
        memcpy(m.pres + 1, odp, 6);
        smp(2, odp, 6);
        m.paruje = 1;
    } else if (b[0] == 3 && n == 17 && m.paruje) { /* Confirm */
        memcpy(m.oni, b + 1, 16);
        c1(sol, w);
        smp(3, w, 16);
    } else if (b[0] == 4 && n == 17 && m.paruje) { /* Random: does it fit what K1 confirmed? */
        memcpy(m.ich_los, b + 1, 16);
        c1(m.ich_los, w);
        if (memcmp(w, m.oni, 16) != 0) {
            k1_log(TAG, "bluetooth: mysz próbna: K1 potwierdził co innego");
            smp(5, (const uint8_t *)"\4", 1);
            return;
        }
        smp(4, sol, 16);
        memcpy(m.stk, m.ich_los, 8);
        memcpy(m.stk + 8, sol, 8);
        e(zero, m.stk);
    } else if (b[0] == 5) {
        k1_log(TAG, "bluetooth: mysz próbna: K1 przerwał parowanie (%d)", n > 1 ? b[1] : 0);
    }
}

int bt_le_szyfruj(const uint8_t klucz[16])
{
    if (m.paruje && memcmp(klucz, m.stk, 16) == 0) {
        m.szyfr = m.daje_klucze = 1;
        k1_log(TAG, "bluetooth: mysz próbna: sparowana");
        return 1;
    }
    m.szyfr = memcmp(klucz, ltk, 16) == 0;
    k1_log(TAG, "bluetooth: mysz próbna: klucz %s", m.szyfr ? "zapamiętany" : "ZŁY");
    return m.szyfr;
}

static void daj_klucze(void)
{
    static const uint8_t ediv[10] = { 0x34, 0x12, 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t a[7] = { 1 };
    memcpy(a + 1, bt_adresy[BT_MYSZ], 6);
    m.daje_klucze = m.paruje = 0;
    if (m.pres[6] & 1) {
        smp(6, ltk, 16);
        smp(7, ediv, 10);
    }
    if (m.pres[6] & 2) {
        smp(8, irk, 16);
        smp(9, a, 7);
    }
}

void bt_le_pakiet(unsigned cid, const uint8_t *b, size_t n)
{
    uint8_t w[8 + 512] = { 0 }, o[512];
    size_t dl;
    if (n == 0 || n > 512)
        return;
    if (cid == 6) {
        parowanie(b, n);
        return;
    }
    if (cid != 4)
        return;
    memcpy(w, b, n);
    if (b[0] == 0x52 || b[0] == 0x1E || b[0] == 0x01) /* no answer goes to these */
        return;
    if (!m.szyfr && (b[0] == 0x0A || b[0] == 0x0C || b[0] == 0x12)) {
        k1_log(TAG, "bluetooth: mysz próbna: pytanie bez szyfrowania odrzucone");
        dl = odmowa(o, b[0], l16(w + 1), 5);
    } else {
        dl = urzadzenie(w, n, o);
    }
    bt_do_k1(BT_MYSZ, 4, o, dl);
    if (wlaczone[42] == 1 && m.ruch == 0 && m.krok == 0) {
        m.ruch = bt_teraz() + 2;
        k1_log(TAG, "bluetooth: mysz próbna gotowa do ruchu");
    }
}

/* Ten steps to the right and down, a while there, back; the battery went down meanwhile. */
void bt_le_czas(double t)
{
    uint8_t r[6] = { 0x1B, 41, 0, 0, 6, 4 };
    if (m.daje_klucze)
        daj_klucze();
    if (m.ruch == 0 || t < m.ruch)
        return;
    if (m.krok >= 10) {
        r[4] = (uint8_t)-6;
        r[5] = (uint8_t)-4;
    }
    bt_do_k1(BT_MYSZ, 4, r, sizeof r);
    if (m.krok == 0)
        k1_log(TAG, "bluetooth: mysz próbna: ruch");
    m.krok++;
    m.ruch = m.krok == 10 ? t + 3 : m.krok < 20 ? t + 0.05 : 0;
    if (m.krok == 20) {
        bt_do_k1(BT_MYSZ, 4, (const uint8_t *)"\x1B\x0C\0\x40", 4); /* 64 % */
        k1_log(TAG, "bluetooth: mysz próbna: koniec ruchu");
    }
}
