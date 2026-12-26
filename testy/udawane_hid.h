/* K1 tests — a pretend keyboard and mouse (0.31.5, ADR 0127): the descriptor of its reports and, for Low Energy, its table of
 * attributes with the answers of its side (Bluetooth Core 5.4, Vol 3 Part F and G; HID over GATT 1.0). Written straight from
 * the descriptions, not with the code under test. For the host test (testy/host/test_bluetooth_hid.c: K1's side alone) and the
 * test program's pretend devices (testy/system/t_bt_le.c, t_bt_urzadzenia.c). */
#ifndef K1_UDAWANE_HID_H
#define K1_UDAWANE_HID_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* a keyboard with lights (report 1) and a mouse (report 2) — as a combined device has them */
static const uint8_t OPIS[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08,
    0x81, 0x02, 0x95, 0x01, 0x75, 0x08, 0x81, 0x01, 0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02, 0x95, 0x01,
    0x75, 0x03, 0x91, 0x01, 0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00, 0xC0,
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,
    0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x81, 0x25, 0x7F,
    0x75, 0x08, 0x95, 0x02, 0x81, 0x06, 0xC0, 0xC0,
};

/* ---- a device of Low Energy: its table of attributes, the answers of its side ---- the battery (12), who made it (22), the
 * descriptor of its reports (32), the reports: the keyboard's (34), its lights (38), the mouse's (41); a switch of notifications
 * after each */
struct atr {
    uint16_t uchwyt, typ;
    uint8_t w[8];
    size_t n; /* 0 with the type of the descriptor: OPIS */
};
#define A16(v) (uint8_t)(v), (uint8_t)((v) >> 8)
static const struct atr TABLICA[] = {
    { 1, 0x2800, { A16(0x1800) }, 2 }, { 2, 0x2803, { 2, A16(3), A16(0x2A00) }, 5 }, { 3, 0x2A00, { 'K' }, 1 },
    { 10, 0x2800, { A16(0x180F) }, 2 }, { 11, 0x2803, { 0x12, A16(12), A16(0x2A19) }, 5 }, { 12, 0x2A19, { 87 }, 1 },
    { 13, 0x2902, { 0, 0 }, 2 },
    { 20, 0x2800, { A16(0x180A) }, 2 }, { 21, 0x2803, { 2, A16(22), A16(0x2A50) }, 5 },
    { 22, 0x2A50, { 2, A16(0x46D), A16(0xB342), A16(0x102) }, 7 },
    { 30, 0x2800, { A16(0x1812) }, 2 }, { 31, 0x2803, { 2, A16(32), A16(0x2A4B) }, 5 }, { 32, 0x2A4B, { 0 }, 0 },
    { 33, 0x2803, { 0x12, A16(34), A16(0x2A4D) }, 5 }, { 34, 0x2A4D, { 0 }, 8 }, { 35, 0x2902, { 0, 0 }, 2 }, { 36, 0x2908, { 1, 1 }, 2 },
    { 37, 0x2803, { 0x0E, A16(38), A16(0x2A4D) }, 5 }, { 38, 0x2A4D, { 0 }, 1 }, { 39, 0x2908, { 1, 2 }, 2 },
    { 40, 0x2803, { 0x12, A16(41), A16(0x2A4D) }, 5 }, { 41, 0x2A4D, { 0 }, 3 }, { 42, 0x2902, { 0, 0 }, 2 }, { 43, 0x2908, { 2, 1 }, 2 },
};
#define ATRYBUTY (int)(sizeof TABLICA / sizeof TABLICA[0])
static uint8_t wlaczone[64]; /* what was written into each switch */
static int odmow_ccc;

static unsigned l16(const uint8_t *b)
{
    return (unsigned)(b[0] | b[1] << 8);
}

static size_t odmowa(uint8_t *o, uint8_t na, unsigned uchwyt, uint8_t blad)
{
    const uint8_t b[] = { 1, na, A16(uchwyt), blad };
    memcpy(o, b, 5);
    return 5;
}

static size_t koniec_grupy(int i)
{
    int j = i + 1;
    while (j < ATRYBUTY && TABLICA[j].typ != 0x2800)
        j++;
    return j < ATRYBUTY ? TABLICA[j - 1].uchwyt : 0xFFFF;
}

__attribute__((unused)) static size_t urzadzenie(const uint8_t *b, size_t n, uint8_t *o)
{
    size_t m = 2;
    unsigned od = n >= 3 ? l16(b + 1) : 0, do_ = n >= 5 ? l16(b + 3) : 0;
    if (b[0] == 2) {
        const uint8_t r[] = { 3, A16(100) };
        memcpy(o, r, 3);
        return 3;
    }
    if (b[0] == 0x10 || b[0] == 0x08) { /* groups, or by type: entries of one length */
        size_t dl = 0;
        for (int i = 0; i < ATRYBUTY; i++) {
            const struct atr *a = &TABLICA[i];
            size_t moj = (b[0] == 0x10 ? 4u : 2u) + a->n;
            if (a->typ != l16(b + 5) || a->uchwyt < od || a->uchwyt > do_ || (dl != 0 && moj != dl) || m + moj > 100)
                continue;
            dl = moj;
            o[m] = (uint8_t)a->uchwyt;
            o[m + 1] = (uint8_t)(a->uchwyt >> 8);
            if (b[0] == 0x10) {
                size_t k = koniec_grupy(i);
                o[m + 2] = (uint8_t)k;
                o[m + 3] = (uint8_t)(k >> 8);
            }
            memcpy(o + m + dl - a->n, a->w, a->n);
            m += dl;
        }
        o[0] = b[0] + 1;
        o[1] = (uint8_t)dl;
        return dl == 0 ? odmowa(o, b[0], od, 0x0A) : m;
    }
    if (b[0] == 4) {
        o[0] = 5;
        o[1] = 1;
        for (int i = 0; i < ATRYBUTY; i++)
            if (TABLICA[i].uchwyt >= od && TABLICA[i].uchwyt <= do_) {
                const uint8_t r[] = { A16(TABLICA[i].uchwyt), A16(TABLICA[i].typ) };
                memcpy(o + m, r, 4);
                m += 4;
            }
        return m == 2 ? odmowa(o, 4, od, 0x0A) : m;
    }
    for (int i = 0; i < ATRYBUTY; i++) {
        const struct atr *a = &TABLICA[i];
        const uint8_t *w = a->typ == 0x2A4B ? OPIS : a->w;
        size_t dl = a->typ == 0x2A4B ? sizeof OPIS : a->n, gdzie = b[0] == 0x0C ? l16(b + 3) : 0, ile;
        if (a->uchwyt != od)
            continue;
        if (b[0] == 0x12) {
            if (odmow_ccc)
                return odmowa(o, b[0], od, 5);
            wlaczone[od] = b[3];
            o[0] = 0x13;
            return 1;
        }
        ile = dl - gdzie > 99 ? 99 : dl - gdzie;
        o[0] = b[0] + 1;
        memcpy(o + 1, w + gdzie, ile);
        return 1 + ile;
    }
    return odmowa(o, b[0], od, 1);
}

#endif
