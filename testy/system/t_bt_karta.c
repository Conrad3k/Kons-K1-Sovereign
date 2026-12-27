/* K1 in-system test — a pretend Bluetooth adapter (0.31.5, ADR 0127; t_bt.h). The kernel of the tests has the driver hci_vhci
 * (k1.efi has not): what this program writes to /dev/vhci is an adapter's side of HCI (Bluetooth Core 5.4, Vol 4 Part E), so
 * the kernel, nadzorca and the service `bluetooth` work as with a real one. The adapter does the radio's part of a pairing
 * itself, as real ones do: the numbers of a classic pairing and its key are made here. */
#include "t_bt.h"

#include <poll.h>

#define RAMKA 1100
const uint8_t bt_karta_adres[6] = { 0x01, 0x00, 0x00, 0x31, 0x4B, 0x00 };
const uint8_t bt_adresy[BT_URZADZENIA][6] = { { 0x01, 0x55, 0x44, 0x33, 0x22, 0x00 }, { 0x02, 0x55, 0x44, 0x33, 0x22, 0x00 },
                                              { 0x03, 0x55, 0x44, 0x33, 0x22, 0x00 }, { 0x04, 0x55, 0x44, 0x33, 0x22, 0xC4 } };
/* As their makers would name them: no Polish letters, or test-jezyk.sh takes them for K1's own Polish text. */
const char *const bt_nazwy[BT_URZADZENIA] = { "Orion Keys 38", "Orion Phones 70", "Zenit Phone", "Orion Mouse 51" };
static const uint8_t klasy[BT_URZADZENIA][3] = { { 0x40, 0x05, 0x00 }, { 0x04, 0x04, 0x24 }, { 0x0C, 0x02, 0x5A }, { 0 } };
#define NUMER 428317u /* what the pairing shows */
static const struct {
    uint8_t umie, prosi; /* IO capability (1 a screen and yes/no, 2 only keys), what it asks for (5: against a man in the middle) */
} parowanie[2] = { { 2, 5 }, { 1, 5 } };

static int vhci = -1, polaczone[BT_URZADZENIA], strony, skan_le;
static double koniec_szukania, reklama, cyfra, sama; /* when: the inquiry ends, the next advertisement, the next digit typed,
                                                      * the keyboard calls by itself */
static int cyfry, dzwoni; /* dzwoni: the keyboard called and has not encrypted yet */

double bt_teraz(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void pisz(uint8_t typ, const uint8_t *naglowek, size_t nn, const void *b, size_t n)
{
    uint8_t r[RAMKA];
    if (1 + nn + n > sizeof r)
        return;
    r[0] = typ;
    memcpy(r + 1, naglowek, nn);
    if (n > 0)
        memcpy(r + 1 + nn, b, n);
    if (write(vhci, r, 1 + nn + n) < 0)
        k1_log(TAG, "bluetooth: /dev/vhci: %s", strerror(errno));
}

void bt_zdarzenie(uint8_t kod, const void *b, size_t n)
{
    const uint8_t naglowek[2] = { kod, (uint8_t)n };
    pisz(4, naglowek, 2, b, n);
}

void bt_do_k1(int d, unsigned cid, const uint8_t *b, size_t n)
{
    const unsigned h = (unsigned)BT_UCHWYT(d) | 2u << 12; /* the first (and only) part of an L2CAP packet */
    const uint8_t naglowek[8] = { (uint8_t)h, (uint8_t)(h >> 8), (uint8_t)(n + 4), (uint8_t)((n + 4) >> 8),
                                  (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)cid, (uint8_t)(cid >> 8) };
    if (polaczone[d])
        pisz(2, naglowek, 8, b, n);
}

/* Command Complete: the status and `n` bytes more. */
static void wynik(unsigned op, uint8_t status, const void *b, size_t n)
{
    uint8_t r[255] = { 1, (uint8_t)op, (uint8_t)(op >> 8), status };
    memcpy(r + 4, b, n);
    bt_zdarzenie(0x0E, r, 4 + n);
}

static void przyjete(unsigned op)
{
    const uint8_t r[4] = { 0, 1, (uint8_t)op, (uint8_t)(op >> 8) };
    bt_zdarzenie(0x0F, r, 4);
}

static int kto(const uint8_t *adres)
{
    for (int d = 0; d < BT_URZADZENIA; d++)
        if (memcmp(adres, bt_adresy[d], 6) == 0)
            return d;
    return -1;
}

static int kto_uchwyt(const uint8_t *b)
{
    int d = (b[0] | (b[1] & 0x0F) << 8) - 0x40;
    return d >= 0 && d < BT_URZADZENIA && polaczone[d] ? d : -1;
}

/* An event that starts with a status and the address of device d. */
static void o_urzadzeniu(uint8_t kod, int status, int d, const void *b, size_t n)
{
    uint8_t r[255];
    size_t i = 0;
    if (status >= 0)
        r[i++] = (uint8_t)status;
    memcpy(r + i, bt_adresy[d], 6);
    if (n > 0)
        memcpy(r + i + 6, b, n);
    bt_zdarzenie(kod, r, i + 6 + n);
}

/* … with a status and its connection handle. */
static void o_polaczeniu(uint8_t kod, uint8_t status, int d, const void *b, size_t n)
{
    uint8_t r[64] = { status, (uint8_t)BT_UCHWYT(d), 0 };
    memcpy(r + 3, b, n);
    bt_zdarzenie(kod, r, 3 + n);
}

static void polacz_klasyczne(int d, uint8_t status)
{
    uint8_t r[11] = { status, (uint8_t)BT_UCHWYT(d), 0 };
    memcpy(r + 3, bt_adresy[d], 6);
    r[9] = 1; /* ACL */
    polaczone[d] = status == 0;
    bt_zdarzenie(0x03, r, sizeof r);
    if (status == 0) {
        k1_log(TAG, "bluetooth: połączone urządzenie próbne %d", d);
        bt_ur_polaczone(d);
    }
}

void bt_rozlacz(int d, uint8_t powod)
{
    const uint8_t p = powod;
    if (!polaczone[d])
        return;
    polaczone[d] = 0;
    if (d == BT_MYSZ)
        bt_le_rozlaczona();
    else
        bt_ur_rozlaczone(d);
    o_polaczeniu(0x05, 0, d, &p, 1);
    k1_log(TAG, "bluetooth: rozłączone urządzenie próbne %d (powód %#x)", d, powod);
}

/* The pairing of a classic device ends: its key, always the same (it "remembers" K1 after a restart), or a refusal. */
static void sparowane(int d, int tak)
{
    uint8_t k[17];
    o_urzadzeniu(0x36, tak ? 0 : 5, d, NULL, 0); /* Simple Pairing Complete */
    if (tak) {
        memset(k, 0xA0 + d, 16);
        k[16] = 5; /* against a man in the middle */
        o_urzadzeniu(0x18, -1, d, k, sizeof k); /* Link Key Notification */
    }
    o_polaczeniu(0x06, tak ? 0 : 5, d, NULL, 0); /* Authentication Complete */
    k1_log(TAG, "bluetooth: parowanie urządzenia próbnego %d: %s", d, tak ? "tak" : "nie");
}

static void parowanie_dalej(int d)
{
    uint8_t b[4] = { (uint8_t)NUMER, (uint8_t)(NUMER >> 8), (uint8_t)(NUMER >> 16), 0 };
    const uint8_t io[3] = { parowanie[d].umie, 0, parowanie[d].prosi };
    o_urzadzeniu(0x32, -1, d, io, 3); /* what it can */
    if (d == BT_KLAWIATURA) {
        o_urzadzeniu(0x3B, -1, d, b, 4); /* User Passkey Notification: type it */
        cyfry = 0;
        cyfra = bt_teraz() + 3;
        k1_log(TAG, "bluetooth: klawiatura próbna czeka na wpisanie kodu");
    } else {
        o_urzadzeniu(0x33, -1, d, b, 4); /* User Confirmation Request: the same number? */
    }
}

static void le_meta(const void *b, size_t n)
{
    bt_zdarzenie(0x3E, b, n);
}

/* Everyone the inquiry finds, each with its name, class and services. */
static void szukanie(void)
{
    for (int d = 0; d < BT_MYSZ; d++) {
        uint8_t r[255] = { 1 };
        size_t dl = strlen(bt_nazwy[d]);
        if (polaczone[d])
            continue;
        memcpy(r + 1, bt_adresy[d], 6);
        r[7] = 1;
        memcpy(r + 9, klasy[d], 3);
        r[14] = (uint8_t)-50;
        r[15] = (uint8_t)(dl + 1);
        r[16] = 0x09;
        memcpy(r + 17, bt_nazwy[d], dl);
        memcpy(r + 17 + dl, d == BT_KLAWIATURA ? "\x03\x03\x24\x11" : "\x03\x03\x0B\x11", 4);
        bt_zdarzenie(0x2F, r, sizeof r); /* Extended Inquiry Result */
    }
    koniec_szukania = bt_teraz() + 1.5;
}

/* What a command only asks about: its number, the bytes after the status. */
static const struct {
    uint16_t op;
    uint8_t n, b[24];
} odpowiedzi[] = {
    { 0x1001, 8, { 0x0A, 0, 0, 0x0A, 0xF1, 0x05, 0, 0 } },  /* version 5.1, "made by" the Linux Foundation */
    { 0x1003, 8, { 0x27, 0, 0, 0x40, 0x40, 0, 0x09, 0x80 } }, /* encryption, RSSI, Low Energy too, EIR, SSP, more features */
    { 0x1005, 7, { 0xFD, 0x03, 0, 8, 0, 0, 0 } },            /* packets of 1021 bytes, 8 at once */
    { 0x0C23, 3, { 0 } }, { 0x0C25, 2, { 0 } }, { 0x0C38, 1, { 1 } }, { 0x0C39, 4, { 1, 0x33, 0x8B, 0x9E } },
    { 0x0C58, 1, { 0 } }, { 0x0C1B, 4, { 0, 8, 0x12, 0 } }, { 0x0C46, 1, { 0 } }, { 0x0C14, 0, { 0 } },
    { 0x2002, 3, { 0xFB, 0, 8 } }, { 0x2003, 8, { 1 } }, { 0x2007, 1, { 0 } }, { 0x200F, 1, { 0 } },
    { 0x201C, 8, { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0, 0 } },
};

static void pytanie(unsigned op, const uint8_t *p)
{
    uint8_t r[249] = { 0 };
    for (size_t i = 0; i < sizeof odpowiedzi / sizeof odpowiedzi[0]; i++)
        if (odpowiedzi[i].op == op) {
            memcpy(r, odpowiedzi[i].b, odpowiedzi[i].n);
            wynik(op, 0, r, op == 0x0C14 ? 248 : odpowiedzi[i].n);
            return;
        }
    if (op == 0x1002) { /* which commands it knows: how long a key is */
        r[20] = 0x10;
        wynik(op, 0, r, 64);
    } else if (op == 0x1004) { /* the features of the host's side */
        r[0] = p[0];
        r[1] = 1;
        r[2] = 0x03;
        wynik(op, 0, r, 10);
    } else if (op == 0x1009) {
        wynik(op, 0, bt_karta_adres, 6);
    } else if (op == 0x080D || op == 0x0C37 || op == 0x1408) { /* about a connection */
        memcpy(r, p, 2);
        r[2] = 16;
        wynik(op, 0, r, op == 0x1408 ? 3 : 2);
    } else {
        wynik(op, 0, r, 0);
    }
}

/* The commands of a pairing: an address first. 1: it was one. */
static int o_parowaniu(unsigned op, const uint8_t *p)
{
    uint8_t klucz[16];
    int d = kto(p);
    if (op != 0x040B && op != 0x040C && op != 0x042B && op != 0x042C && op != 0x042D)
        return 0;
    wynik(op, 0, p, 6);
    if (d < 0 || d > BT_SLUCHAWKI)
        return 1;
    memset(klucz, 0xA0 + d, sizeof klucz);
    if (op == 0x040B) { /* the remembered key */
        int dobry = memcmp(p + 6, klucz, 16) == 0;
        if (dzwoni && dobry) {
            dzwoni = 0;
            o_polaczeniu(0x08, 0, d, "\1", 1);
            bt_ur_szyfrowane(d);
            bt_ur_sama();
        } else {
            o_polaczeniu(0x06, dobry ? 0 : 5, d, NULL, 0);
        }
        k1_log(TAG, "bluetooth: urządzenie próbne %d: klucz %s", d, dobry ? "zapamiętany" : "ZŁY");
    } else if (op == 0x040C) {
        o_urzadzeniu(0x31, -1, d, NULL, 0); /* none: a pairing — what can you do? */
    } else if (op == 0x042B) {
        parowanie_dalej(d);
    } else {
        sparowane(d, op == 0x042C);
    }
    return 1;
}

/* The commands about a connection of the classic radio or of both. */
static int o_laczeniu(unsigned op, const uint8_t *p)
{
    static const uint8_t cechy[8] = { 0x27, 0, 0, 0x40, 0x40, 0, 0x09, 0x80 };
    int d = op == 0x0405 || op == 0x0409 || op == 0x040A || op == 0x0419 ? kto(p) : kto_uchwyt(p);
    uint8_t r[256];
    switch (op) {
    case 0x0405: /* Create Connection; Accept */
    case 0x0409:
        przyjete(op);
        if (d >= 0)
            polacz_klasyczne(d, 0);
        dzwoni = op == 0x0409 && d == BT_KLAWIATURA;
        if (dzwoni) /* as real keyboards do: it proves the key and encrypts before it opens a channel */
            o_urzadzeniu(0x17, -1, d, NULL, 0);
        return 1;
    case 0x040A: /* Reject */
        przyjete(op);
        k1_log(TAG, "bluetooth: K1 odrzucił połączenie urządzenia próbnego %d", d);
        return 1;
    case 0x0406:
        przyjete(op);
        if (d >= 0)
            bt_rozlacz(d, 0x16);
        return 1;
    case 0x0411: /* Authentication Requested: is there a key? */
        przyjete(op);
        if (d >= 0)
            o_urzadzeniu(0x17, -1, d, NULL, 0);
        return 1;
    case 0x0413: /* Set Connection Encryption */
        przyjete(op);
        if (d >= 0) {
            o_polaczeniu(0x08, 0, d, "\1", 1);
            bt_ur_szyfrowane(d);
        }
        return 1;
    case 0x0419: /* Remote Name */
        przyjete(op);
        memset(r, 0, sizeof r);
        if (d >= 0) {
            memcpy(r, bt_nazwy[d], strlen(bt_nazwy[d]));
            o_urzadzeniu(0x07, 0, d, r, 248);
        }
        return 1;
    case 0x041B:
        przyjete(op);
        if (d >= 0)
            o_polaczeniu(0x0B, 0, d, cechy, 8);
        return 1;
    case 0x041C:
        przyjete(op);
        if (d >= 0)
            o_polaczeniu(0x23, 0, d, "\1\1\1\0\0\0\0\0\0\0", 10); /* it pairs with numbers (SSP) */
        return 1;
    default:
        return 0;
    }
}

static int le(unsigned op, const uint8_t *p)
{
    uint8_t r[24] = { 0 };
    switch (op) {
    case 0x200C: /* Set Scan Enable */
        skan_le = p[0];
        reklama = bt_teraz() + 0.2;
        wynik(op, 0, r, 0);
        return 1;
    case 0x200D: /* Create Connection */
        przyjete(op);
        if (memcmp(p + 6, bt_adresy[BT_MYSZ], 6) != 0)
            return 1;
        polaczone[BT_MYSZ] = 1;
        r[0] = 1;
        r[2] = (uint8_t)BT_UCHWYT(BT_MYSZ);
        r[5] = 1; /* a random address (that does not change) */
        memcpy(r + 6, bt_adresy[BT_MYSZ], 6);
        r[12] = 0x18, r[16] = 0x2A;
        le_meta(r, 19);
        k1_log(TAG, "bluetooth: połączone urządzenie próbne %d", BT_MYSZ);
        bt_le_polaczona(p[12], bt_karta_adres);
        return 1;
    case 0x2016: /* Read Remote Features */
        przyjete(op);
        r[0] = 4;
        memcpy(r + 2, p, 2);
        r[4] = 1;
        le_meta(r, 12);
        return 1;
    case 0x2013: /* Connection Update */
        przyjete(op);
        r[0] = 3;
        memcpy(r + 2, p, 2);
        memcpy(r + 4, p + 4, 6);
        le_meta(r, 10);
        return 1;
    case 0x2019: /* Enable Encryption: the key K1 has */
        przyjete(op);
        o_polaczeniu(0x08, bt_le_szyfruj(p + 12) ? 0 : 6, BT_MYSZ, "\1", 1);
        return 1;
    default:
        return 0;
    }
}

static void polecenie(const uint8_t *b, size_t n)
{
    uint8_t p[256] = { 0 };
    unsigned op;
    if (n < 3)
        return;
    op = (unsigned)(b[0] | b[1] << 8);
    memcpy(p, b + 3, n - 3 < sizeof p ? n - 3 : sizeof p);
    if (op == 0x0401) {
        przyjete(op);
        szukanie();
    } else if (op == 0x0402) {
        koniec_szukania = 0;
        wynik(op, 0, p, 0);
    } else if (op == 0x0C1A) { /* who may call K1 */
        strony = p[0] & 2;
        wynik(op, 0, p, 0);
    } else if (!o_parowaniu(op, p) && !o_laczeniu(op, p) && !le(op, p)) {
        pytanie(op, p);
    }
}

static void reklama_myszy(void)
{
    uint8_t r[48] = { 2, 1, 0, 1 };
    size_t n = bt_le_ogloszenie(r + 11);
    memcpy(r + 4, bt_adresy[BT_MYSZ], 6);
    r[10] = (uint8_t)n;
    r[11 + n] = (uint8_t)-55;
    le_meta(r, 12 + n);
}

static void czas(double t)
{
    if (koniec_szukania > 0 && t >= koniec_szukania) {
        koniec_szukania = 0;
        bt_zdarzenie(0x01, "\0", 1);
    }
    if (skan_le && !polaczone[BT_MYSZ] && t >= reklama) {
        reklama = t + 0.5;
        reklama_myszy();
    }
    if (cyfra > 0 && t >= cyfra) { /* someone types the number on the keyboard, one digit a second */
        cyfra = t + 1;
        if (!polaczone[BT_KLAWIATURA]) {
            cyfra = 0;
        } else if (cyfry < 6) {
            cyfry++;
            o_urzadzeniu(0x3C, -1, BT_KLAWIATURA, cyfry == 1 ? "\0" : "\1", 1); /* Keypress: started, a digit */
        } else {
            cyfra = 0;
            sparowane(BT_KLAWIATURA, 1);
        }
    }
    if (sama > 0 && t >= sama && strony) { /* a key was pressed: the keyboard calls K1 */
        uint8_t r[4] = { 0, 0, 0, 1 };
        sama = 0;
        memcpy(r, klasy[BT_KLAWIATURA], 3);
        k1_log(TAG, "bluetooth: klawiatura próbna łączy się sama");
        o_urzadzeniu(0x04, -1, BT_KLAWIATURA, r, 4);
    }
    bt_ur_czas(t);
    bt_le_czas(t);
}

void bt_karta(int drugi_start)
{
    static uint8_t b[RAMKA];
    vhci = open("/rdzen/jadro/dev/vhci", O_RDWR | O_CLOEXEC);
    if (vhci < 0 || write(vhci, "\xFF\0", 2) != 2) {
        k1_log(TAG, "bluetooth: brak udawanej karty: %s", strerror(errno));
        _exit(1);
    }
    k1_log(TAG, "bluetooth: udawana karta gotowa%s", drugi_start ? " (drugi start)" : "");
    sama = drugi_start ? bt_teraz() + 5 : 0;
    for (;;) {
        struct pollfd p = { vhci, POLLIN, 0 };
        ssize_t n;
        if (poll(&p, 1, 50) > 0 && (n = read(vhci, b, sizeof b)) > 1) {
            if (b[0] == 1) {
                polecenie(b + 1, (size_t)n - 1);
            } else if (b[0] == 2 && n >= 9) {
                int d = kto_uchwyt(b + 1);
                const uint8_t ile[5] = { 1, b[1], (uint8_t)(b[2] & 0x0F), 1, 0 };
                size_t dl = (size_t)(b[5] | b[6] << 8);
                bt_zdarzenie(0x13, ile, 5); /* room for another packet */
                if (d == BT_MYSZ && dl <= (size_t)n - 9)
                    bt_le_pakiet((unsigned)(b[7] | b[8] << 8), b + 9, dl);
                else if (d >= 0 && dl <= (size_t)n - 9)
                    bt_ur_pakiet(d, (unsigned)(b[7] | b[8] << 8), b + 9, dl);
            }
        }
        czas(bt_teraz());
    }
}
