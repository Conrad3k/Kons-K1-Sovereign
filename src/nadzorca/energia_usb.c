/* K1 nadzorca — USB devices nobody drives may sleep (ADR 0096, #45). Part of nadzorca.
 *
 * The camera, Bluetooth and the fingerprint reader of a laptop sit on USB inside it. K1 has no driver for them, and the
 * kernel never lets a new USB device sleep by itself (power/control "on") — so they keep themselves and the whole USB
 * controller awake. Some time after the start (the drivers had their chance) and after a new device, those without a
 * driver on any interface get "auto" (k1_energia_usb_auto): they sleep after 2 s, and the controller with them. Never a
 * keyboard, a mouse (also one that waits for "Pozwól" — wejscia.c), a hub or anything K1 uses. */
#include "nadzorca.h"

#include "k1_energia.h"

#define USB SYS "/bus/usb/devices"
#define PO_STARCIE_S 30.0
#define PO_NOWYM_S 10.0

static double kiedy = PO_STARCIE_S; /* 0: nothing new */

static int hex(const char *kat, const char *plik)
{
    char p[128], b[16], *kon;
    long v;
    snprintf(p, sizeof p, USB "/%s/%s", kat, plik);
    if (energia_czytaj_sys(p, b, sizeof b) != 0)
        return -1;
    v = strtol(b, &kon, 16);
    return kon != b && v >= 0 && v <= 0xff ? (int)v : -1;
}

/* The interfaces of device `usb` ("1-6" → "1-6:1.0" …): drivers bound to them; *hid when one is a keyboard or mouse. */
static int sterowniki(const char *usb, int *hid)
{
    DIR *d = opendir(USB);
    struct dirent *e;
    size_t dl = strlen(usb);
    int ile = 0;
    *hid = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[128];
        if (strncmp(e->d_name, usb, dl) != 0 || e->d_name[dl] != ':' || strlen(e->d_name) > 48)
            continue;
        *hid |= hex(e->d_name, "bInterfaceClass") == 0x03;
        snprintf(p, sizeof p, USB "/%s/driver", e->d_name);
        ile += access(p, F_OK) == 0;
    }
    if (d != NULL)
        closedir(d);
    return ile;
}

/* A new USB device (uevent.c): look when its driver had time to take it. */
void energia_usb_nowe(void)
{
    double t = k1_teraz() + PO_NOWYM_S;
    if (t > PO_STARCIE_S)
        kiedy = t;
}

void energia_usb_okresowe(double t)
{
    DIR *d;
    struct dirent *e;
    int drzewo, ile = 0;
    if (kiedy == 0 || t < kiedy)
        return;
    kiedy = 0;
    if ((d = opendir(USB)) == NULL)
        return;
    drzewo = energia_otworz_sysfs();
    while (drzewo >= 0 && (e = readdir(d)) != NULL) {
        char p[128], b[16];
        int hid, n;
        if (e->d_name[0] < '1' || e->d_name[0] > '9' || strchr(e->d_name, ':') != NULL || strlen(e->d_name) > 32)
            continue; /* "1-6" only: not "usb1" (a controller's own hub), not an interface */
        n = sterowniki(e->d_name, &hid);
        snprintf(p, sizeof p, USB "/%s/power/control", e->d_name);
        if (!k1_energia_usb_auto(hex(e->d_name, "bDeviceClass"), hid, n) || energia_czytaj_sys(p, b, sizeof b) != 0 ||
            k1_energia_na_liscie(b, "auto"))
            continue;
        snprintf(p, sizeof p, "bus/usb/devices/%s/power/control", e->d_name);
        ile += energia_zapisz_sys(drzewo, p, "auto") == 0;
    }
    closedir(d);
    if (drzewo >= 0)
        close(drzewo);
    if (ile > 0)
        k1_log(TAG, "energia: usypianie urządzeń USB bez sterownika (kamera, Bluetooth…) włączone dla %d", ile);
}
