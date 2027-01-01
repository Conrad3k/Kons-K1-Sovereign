/* K1 — host test: network cards on USB (src/wspolne/k1_usb_siec.c; 0.32.3, ADR 0130). The devices are written as sysfs shows
 * real ones: Wi-Fi cards with and without a driver, adapters, a phone — and what looks like a card but is not (a receiver
 * of a wireless mouse, a laptop's Bluetooth that calls itself "802.11n", a pendrive); the "driver CD" ids and the two
 * commands byte by byte; the choice of the Wi-Fi card. */
#include <string.h>

#include "k1_siec.h"
#include "k1_test_host.h"
#include "k1_bez_ster.h"
#include "k1_usb_siec.h"

#define I(k, p, pr, ster, s) { .klasa = (k), .podklasa = (p), .protokol = (pr), .sterownik = (ster), .siec = (s) }
#define U(kl, txt, ile, ...) (&(const struct k1_usb_urzadzenie){ .klasa = (kl), .produkt = (txt), .n = (ile), .i = { __VA_ARGS__ } })
#define RODZAJ(...) k1_usb_siec_bez_sterownika(U(__VA_ARGS__))

static void bez_sterownika(void)
{
    /* Wi-Fi: an interface of the maker's own class nobody took */
    EXPECT(RODZAJ(0, "802.11ac NIC\n", 1, I(0xff, 0xff, 0xff, 0, 0)) == K1_SIEC_WIFI);
    EXPECT(RODZAJ(0xff, "USB WLAN\n", 1, I(0xff, 0, 0, 0, 0)) == K1_SIEC_WIFI);
    EXPECT(RODZAJ(0, "Edimax Wi-Fi N150\n", 1, I(0xff, 0xff, 0xff, 0, 0)) == K1_SIEC_WIFI);
    EXPECT(RODZAJ(0xef, "802.11ac+BT 5.0\n", 3, I(0xe0, 1, 1, 1, 0), I(0xe0, 1, 1, 1, 0), I(0xff, 0xff, 0xff, 0, 0)) == K1_SIEC_WIFI);
    /* it works, or its driver is still starting it */
    EXPECT(RODZAJ(0, "802.11ac NIC\n", 1, I(0xff, 0xff, 0xff, 1, 1)) == 0);
    EXPECT(RODZAJ(0, "802.11ac NIC\n", 1, I(0xff, 0xff, 0xff, 1, 0)) == 0);
    /* wired: by the class (CDC, RNDIS) or by the text */
    EXPECT(RODZAJ(2, NULL, 2, I(2, 6, 0, 0, 0), I(0x0a, 0, 0, 0, 0)) == K1_SIEC_PRZEWODOWA);
    EXPECT(RODZAJ(0, "Galaxy\n", 2, I(0xe0, 1, 3, 0, 0), I(0x0a, 0, 0, 0, 0)) == K1_SIEC_PRZEWODOWA);
    EXPECT(RODZAJ(0, "USB 10/100 LAN\n", 1, I(0xff, 0xff, 0, 0, 0)) == K1_SIEC_PRZEWODOWA);
    EXPECT(RODZAJ(0, "USB 10/100/1000 LAN\n", 1, I(0xff, 0xff, 0, 1, 1)) == 0);
    /* one part works, the rest of it has no driver: a dock's card */
    EXPECT(RODZAJ(0, "Gigabit Ethernet\n", 2, I(2, 6, 0, 1, 1), I(0xff, 0, 0, 0, 0)) == 0);
}

static void nie_karta(void)
{
    EXPECT(k1_usb_siec_bez_sterownika(NULL) == 0);
    EXPECT(RODZAJ(0, NULL, 0, I(0, 0, 0, 0, 0)) == 0);
    EXPECT(RODZAJ(0, NULL, 1, I(0xff, 0xff, 0xff, 0, 0)) == 0); /* a fingerprint reader: no text, its own class */
    EXPECT(RODZAJ(0, "", 1, I(0xff, 0xff, 0xff, 0, 0)) == 0);
    EXPECT(RODZAJ(0, "Wireless Receiver\n", 1, I(0xff, 0x5d, 0x81, 0, 0)) == 0);
    EXPECT(RODZAJ(0, "802.1\n", 1, I(0xff, 0xff, 0xff, 0, 0)) == 0); /* the text ends inside the word */
    EXPECT(RODZAJ(0xe0, "802.11n WLAN Adapter\n", 2, I(0xe0, 1, 1, 1, 0), I(0xe0, 1, 1, 0, 0)) == 0); /* its Bluetooth */
    EXPECT(RODZAJ(0, "WLAN stick\n", 1, I(8, 6, 0x50, 0, 0)) == 0); /* storage */
    EXPECT(RODZAJ(9, "802.11 hub\n", 1, I(0xff, 0, 0, 0, 0)) == 0);
    EXPECT(RODZAJ(2, "Modem\n", 1, I(2, 2, 1, 0, 0)) == 0);   /* a modem's AT commands: not Ethernet */
    EXPECT(RODZAJ(2, "Modem\n", 1, I(2, 2, 0xff, 0, 0)) == K1_SIEC_PRZEWODOWA); /* RNDIS of older phones */
    EXPECT(RODZAJ(-1, "802.11n\n", 1, I(-1, -1, -1, 0, 0)) == 0); /* sysfs gave nothing */
}

static void plyty(void)
{
    static const uint8_t DWA[2][K1_USB_POLECENIE] = {
        { 0x55, 0x53, 0x42, 0x43, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0x1e },
        { 0x55, 0x53, 0x42, 0x43, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 0x1b, 0, 0, 0, 2 },
    };
    uint8_t b[K1_USB_POLECENIE];
    EXPECT(k1_usb_plyta(0x0bda1a2b) && k1_usb_plyta(0x0bdaa192) && k1_usb_plyta(0x0e8d2870) && k1_usb_plyta(0x148f2878));
    EXPECT(!k1_usb_plyta(0) && !k1_usb_plyta(0x0bdac811) && !k1_usb_plyta(0x1a2b0bda) && !k1_usb_plyta(0x07815581));
    for (int krok = 0; krok < K1_USB_PLYTA_KROKI; krok++) {
        memset(b, 0xaa, sizeof b);
        k1_usb_plyta_polecenie(krok, b);
        EXPECT(memcmp(b, DWA[krok], sizeof b) == 0);
    }
}

static void wybor(void)
{
    const struct k1_wifi_kandydat k[] = { { 5, 0, 1 }, { 3, 0, 1 }, { 9, 1, 0 }, { 8, 1, 1 }, { 7, 1, 1 } };
    EXPECT(k1_wifi_wybor(NULL, 3) == -1 && k1_wifi_wybor(k, 0) == -1);
    EXPECT(k1_wifi_wybor(k, 1) == 0 && k1_wifi_wybor(k, 2) == 1); /* built-in ones: the lowest number */
    EXPECT(k1_wifi_wybor(k, 3) == 1);                             /* a card on USB without consent: as if it were not there */
    EXPECT(k1_wifi_wybor(k, 4) == 3 && k1_wifi_wybor(k, 5) == 4); /* allowed ones before the built-in, the lowest of them */
    EXPECT(k1_wifi_wybor(&k[2], 1) == -1);
    EXPECT(k1_wifi_wybor(&(const struct k1_wifi_kandydat){ 0, 1, 1 }, 1) == -1); /* no number: not a card */
}

/* What the owner could miss among the devices without a driver (k1_bez_ster.c). */
static void co_bez_sterownika(void)
{
    struct k1_usb_urzadzenie u = { 0xef, NULL, 2, { { 0x0e, 1, 0, 0, 0 }, { 0x0e, 2, 0, 0, 0 } } };
    EXPECT(k1_brak_usb(&u) == K1_BRAK_KAMERA);
    u.i[1].sterownik = 1; /* one interface works: the device does */
    EXPECT(k1_brak_usb(&u) == 0);
    u = (struct k1_usb_urzadzenie){ 0, NULL, 2, { { 0x01, 1, 0, 0, 0 }, { 0x03, 0, 0, 0, 0 } } };
    EXPECT(k1_brak_usb(&u) == K1_BRAK_DZWIEK);
    u = (struct k1_usb_urzadzenie){ 0xe0, NULL, 1, { { 0xe0, 1, 1, 0, 0 } } };
    EXPECT(k1_brak_usb(&u) == K1_BRAK_BLUETOOTH);
    u = (struct k1_usb_urzadzenie){ 0, "802.11ac WLAN Adapter", 1, { { 0xff, 0xff, 0xff, 0, 0 } } };
    EXPECT(k1_brak_usb(&u) == K1_BRAK_SIEC);
    u = (struct k1_usb_urzadzenie){ 0, "Fingerprint", 1, { { 0xff, 0, 0, 0, 0 } } }; /* nobody knows what it is: the report only */
    EXPECT(k1_brak_usb(&u) == 0 && k1_brak_usb(NULL) == 0);
    EXPECT(k1_brak_pci(0x030000, 0x10de, 1) == K1_BRAK_GRAFIKA && k1_brak_pci(0x030200, 0x10de, 0) == 0);
    EXPECT(k1_brak_pci(0x040300, 0x8086, 0) == K1_BRAK_DZWIEK && k1_brak_pci(0x028000, 0x14c3, 0) == K1_BRAK_SIEC);
    EXPECT(k1_brak_pci(0x048000, 0x8086, 0) == K1_BRAK_KAMERA && k1_brak_pci(0x048000, 0x1022, 0) == 0);
    EXPECT(k1_brak_pci(0x010400, 0x8086, 0) == K1_BRAK_DYSK && k1_brak_pci(0xff0000, 0x10ec, 0) == K1_BRAK_KARTY_PAMIECI);
    EXPECT(k1_brak_pci(0x060400, 0x8086, 0) == 0 && k1_brak_pci(0x0c0500, 0x8086, 0) == 0);
    for (uint32_t k = 0; k <= 0xffff; k++)
        EXPECT((k1_brak_pci(k << 8, 0x8086, 1) & ~K1_BRAK_WSZYSTKO) == 0);
}

int main(void)
{
    co_bez_sterownika();
    bez_sterownika();
    nie_karta();
    plyty();
    wybor();
    return K1_TEST_KONIEC("test_usb_siec");
}
