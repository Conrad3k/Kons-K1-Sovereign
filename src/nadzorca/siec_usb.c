/* K1 nadzorca — network cards on USB that no driver of the kernel took (0.32.3, ADR 0130). Part of nadzorca.
 *
 * 1. Ustawienia → Sieć lists such a card ("Brak sterownika", with its identifier) — before, a USB Wi-Fi card K1 could not
 *    drive looked like no card at all.
 * 2. Many Wi-Fi cards first say they are a CD with their Windows drivers and become a Wi-Fi card when that CD is ejected.
 *    K1 has no CD driver and nobody would click "eject", so nadzorca does it: only for the ids of k1_usb_plyta(), once per
 *    plugging in, two fixed commands of USB Mass Storage through the device's node; nothing the device answers is used.
 *    The Wi-Fi card that comes then waits for the owner's consent like any other (siec_zgoda.c).
 * What a card is — k1_usb_siec.c. The device's own texts never go to the log or to a window. */
#include "nadzorca.h"

#include <linux/ioctl.h>
#include <linux/usbdevice_fs.h>
#include <sys/ioctl.h>

#include "k1_usb_siec.h"

#define USB SYS "/bus/usb/devices"
#define CZEKAJ_MS 300     /* one transfer; the card answers in a few ms */
#define PRZELACZANIE_S 5.0 /* so long after the eject the "CD" is not in the list: it is about to come back as a card */
#define PROB_MAKS 8

static struct {
    int magistrala, nr; /* busnum, devnum: a new number at every plugging in */
    double t;
} proby[PROB_MAKS];
static int nastepna;

static long liczba(int kat, const char *urz, const char *plik, int podstawa)
{
    char p[128], v[32], *kon;
    long x;
    snprintf(p, sizeof p, "%s/%s", urz, plik);
    if (k1_czytaj_plik(kat, p, v, sizeof v) < 0)
        return -1;
    x = strtol(v, &kon, podstawa);
    return kon != v && x >= 0 && x <= 0xffff ? x : -1;
}

static uint32_t identyfikator(int kat, const char *urz)
{
    long v = liczba(kat, urz, "idVendor", 16), p = liczba(kat, urz, "idProduct", 16);
    return v > 0 && p >= 0 ? (uint32_t)v << 16 | (uint32_t)p : 0;
}

/* A device ("1-6", "2-1.4") — not a controller's own hub ("usb1"), not an interface ("1-6:1.0"). */
static int urzadzenie(const char *n)
{
    return n[0] >= '1' && n[0] <= '9' && strchr(n, ':') == NULL && strchr(n, '-') != NULL && strlen(n) <= 24;
}

static int jest(int kat, const char *interfejs, const char *co)
{
    char p[128];
    struct stat st;
    snprintf(p, sizeof p, "%s/%s", interfejs, co);
    return fstatat(kat, p, &st, 0) == 0;
}

static void opisz_urzadzenie(int kat, const char *urz, struct k1_usb_urzadzenie *u, char *produkt, size_t n)
{
    char p[128];
    long ust = liczba(kat, urz, "bConfigurationValue", 10), ile = liczba(kat, urz, "bNumInterfaces", 10);
    memset(u, 0, sizeof *u);
    u->klasa = (int)liczba(kat, urz, "bDeviceClass", 16);
    snprintf(p, sizeof p, "%s/product", urz);
    if (k1_czytaj_plik(kat, p, produkt, n) > 0)
        u->produkt = produkt;
    for (long i = 0; ust > 0 && i < ile && u->n < K1_USB_INTERFEJSY_MAKS; i++) {
        snprintf(p, sizeof p, "%s:%ld.%ld", urz, ust, i);
        u->i[u->n].klasa = (int)liczba(kat, p, "bInterfaceClass", 16);
        u->i[u->n].podklasa = (int)liczba(kat, p, "bInterfaceSubClass", 16);
        u->i[u->n].protokol = (int)liczba(kat, p, "bInterfaceProtocol", 16);
        u->i[u->n].sterownik = jest(kat, p, "driver");
        u->i[u->n].siec = jest(kat, p, "net");
        u->n += u->i[u->n].klasa >= 0;
    }
}

/* ---- the driver CD ---- */

/* When this plugging in was tried: its time, or -1. */
static double probowane(int magistrala, int nr)
{
    for (int i = 0; i < PROB_MAKS; i++)
        if (proby[i].magistrala == magistrala && proby[i].nr == nr)
            return proby[i].t;
    return -1;
}

/* The bulk endpoints of the first interface: their addresses, 0 none. */
static void konce(int kat, const char *urz, unsigned *do_, unsigned *od)
{
    char p[128], v[16];
    long ust = liczba(kat, urz, "bConfigurationValue", 10);
    *do_ = *od = 0;
    for (unsigned a = 1; ust > 0 && a < 16; a++)
        for (unsigned kier = 0; kier <= 0x80; kier += 0x80) {
            snprintf(p, sizeof p, "%s:%ld.0/ep_%02x/type", urz, ust, a | kier);
            if (k1_czytaj_plik(kat, p, v, sizeof v) > 0 && strcmp(v, "Bulk\n") == 0 && *(kier ? od : do_) == 0)
                *(kier ? od : do_) = a | kier;
        }
}

static int przeslij(int fd, unsigned koniec, uint8_t *b, unsigned n)
{
    struct usbdevfs_bulktransfer t = { .ep = koniec, .len = n, .timeout = CZEKAJ_MS, .data = b };
    return ioctl(fd, (int)USBDEVFS_BULK, &t);
}

static void wysun(int kat, const char *urz, int magistrala, int nr)
{
    struct usbdevfs_disconnect_claim z = { .interface = 0 };
    uint8_t b[K1_USB_POLECENIE], odp[K1_USB_ODPOWIEDZ];
    unsigned do_, od;
    char p[64];
    int fd, r = -1;
    konce(kat, urz, &do_, &od);
    snprintf(p, sizeof p, DEV "/bus/usb/%03d/%03d", magistrala, nr);
    fd = do_ != 0 ? open(p, O_RDWR | O_CLOEXEC) : -1;
    if (fd >= 0 && ioctl(fd, (int)USBDEVFS_DISCONNECT_CLAIM, &z) == 0)
        for (int krok = 0; krok < K1_USB_PLYTA_KROKI; krok++) {
            k1_usb_plyta_polecenie(krok, b);
            r = przeslij(fd, do_, b, sizeof b);
            if (r >= 0 && od != 0 && krok + 1 < K1_USB_PLYTA_KROKI)
                przeslij(fd, od, odp, sizeof odp); /* the answer has to be taken; what it says does not matter */
        }
    if (fd >= 0)
        close(fd);
    k1_log(TAG, "sieć: karta Wi-Fi USB udaje płytę ze sterownikami — %s",
           r >= 0 ? "przełączona, zaraz zgłosi się jako karta" : "nie udało się jej przełączyć");
}

/* 1: such a card, not in the list now (it is changing, or is about to). */
static int plyta(int kat, const char *urz, uint32_t id)
{
    double t = k1_teraz(), kiedy;
    int magistrala, nr;
    if (!k1_usb_plyta(id))
        return 0;
    magistrala = (int)liczba(kat, urz, "busnum", 10);
    nr = (int)liczba(kat, urz, "devnum", 10);
    if (magistrala <= 0 || nr <= 0)
        return 1;
    if ((kiedy = probowane(magistrala, nr)) >= 0)
        return t - kiedy < PRZELACZANIE_S;
    proby[nastepna].magistrala = magistrala;
    proby[nastepna].nr = nr;
    proby[nastepna].t = t;
    nastepna = (nastepna + 1) % PROB_MAKS;
    wysun(kat, urz, magistrala, nr);
    return 1;
}

/* ---- the list ---- */

int siec_usb_karty(struct siec_karta *t, int maks)
{
    int kat = open(USB, O_RDONLY | O_DIRECTORY | O_CLOEXEC), n = 0;
    DIR *d = kat >= 0 ? opendir(USB) : NULL;
    struct dirent *e;
    while (d != NULL && n < maks && (e = readdir(d)) != NULL) {
        struct k1_usb_urzadzenie u;
        char produkt[128];
        uint32_t id;
        int rodzaj;
        if (!urzadzenie(e->d_name) || (id = identyfikator(kat, e->d_name)) == 0 || plyta(kat, e->d_name, id))
            continue;
        opisz_urzadzenie(kat, e->d_name, &u, produkt, sizeof produkt);
        rodzaj = k1_usb_plyta(id) ? K1_SIEC_WIFI : k1_usb_siec_bez_sterownika(&u);
        if (rodzaj == 0)
            continue;
        memset(&t[n], 0, sizeof t[n]);
        t[n].id = id;
        t[n].rodzaj = rodzaj;
        t[n++].flagi = K1_SIEC_KF_USB;
    }
    if (d != NULL)
        closedir(d);
    if (kat >= 0)
        close(kat);
    return n;
}
