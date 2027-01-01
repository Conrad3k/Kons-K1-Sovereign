/* K1 nadzorca — the devices without a driver for Ustawienia → Informacje (0.33.6, ADR 0138). Part of nadzorca.
 *
 * A camera or a sound card K1 has no driver for looked like a broken one: nothing said that it is K1 that cannot use it. When the
 * window opens and after every round of loading drivers (ladowacz.c) sysfs is read: how many such devices there are and of what
 * kinds (k1_bez_ster.h) — numbers and names stay in the report (raport_sprzet.c). */
#include "nadzorca.h"

#include "k1_bez_ster.h"

#define PCI SYS "/bus/pci/devices"
#define USB SYS "/bus/usb/devices"

static int wyslane_a = -1, wyslane_b;

static long szesnastkowo(int kat, const char *urz, const char *plik)
{
    char p[300], v[32], *kon;
    long x;
    snprintf(p, sizeof p, "%s/%s", urz, plik);
    if (k1_czytaj_plik(kat, p, v, sizeof v) <= 0)
        return -1;
    x = strtol(v, &kon, 16);
    return kon != v ? x : -1;
}

static int pci(int kat, const char *urz)
{
    char p[300];
    struct stat st;
    long klasa = szesnastkowo(kat, urz, "class"), producent = szesnastkowo(kat, urz, "vendor");
    snprintf(p, sizeof p, "%s/driver", urz);
    if (klasa < 0 || producent < 0 || fstatat(kat, p, &st, 0) == 0)
        return 0;
    return k1_brak_pci((uint32_t)klasa, (unsigned)producent, szesnastkowo(kat, urz, "boot_vga") == 1);
}

static int usb(int kat, const char *urz)
{
    struct k1_usb_urzadzenie u;
    char produkt[128];
    if (!usb_urzadzenie(urz))
        return 0;
    usb_opis(kat, urz, &u, produkt, sizeof produkt);
    return k1_brak_usb(&u);
}

static void policz(const char *gdzie, int (*co)(int kat, const char *urz), int *bity, int *ile)
{
    int kat = open(gdzie, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    DIR *d = kat >= 0 ? opendir(gdzie) : NULL;
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        int b = e->d_name[0] == '.' ? 0 : co(kat, e->d_name);
        *bity |= b;
        *ile += b != 0 && *ile < K1_BRAK_MAKS;
    }
    if (d != NULL)
        closedir(d);
    if (kat >= 0)
        close(kat);
}

/* To Ustawienia, when it changed (`nowy`: a new window — always). */
void sprzet_brak_wyslij(int nowy)
{
    struct k1_komunikat k;
    int bity = 0, ile = 0;
    if (ustaw_kanal < 0)
        return;
    policz(PCI, pci, &bity, &ile);
    policz(USB, usb, &bity, &ile);
    if (!nowy && bity == wyslane_a && ile == wyslane_b)
        return;
    k = k1_komunikat_nowy(K1_KOM_SPRZET_BRAK, 0, bity, ile, 0, 0, 0);
    wyslane_a = k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) == 0 ? bity : -1;
    wyslane_b = ile;
}
