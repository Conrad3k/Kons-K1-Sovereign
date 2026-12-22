/* K1 nadzorca — a network card that does not answer (#123). Part of nadzorca.
 *
 * A Wi-Fi card can keep the state another system left it in (Windows with "Szybkie uruchamianie" does not switch it off):
 * its driver then gives up — the card is on the PCI bus, but there is no network interface. The kernel tries a card once;
 * here K1 tries again, from the mildest step:
 *   1. the driver lets the card go, the card is reset, the driver starts it from the beginning;
 *   2. the card leaves the PCI bus for a few seconds (its slot may lose power: D3cold), then the bus is searched — for
 *      MediaTek cards without the link's power saving (ASPM), which some laptops cannot do with them.
 * First look 30 s after the start, then CZEKAJ_S after a step; a card that stays silent is left alone (Ustawienia → Sieć
 * say what helps: power off for real) until the person asks again (SIEC_SZUKAJ). A computer whose network card is gone
 * from the bus altogether: the bus is searched once. The steps can block in the kernel for a minute (the driver's own
 * attempts), so a child process writes them; nadzorca only looks. */
#include "nadzorca.h"

#include "k1_energia.h"
#include "k1_siec.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define PIERWSZY_S 30.0 /* since the start of the system: every working card has its interface long before */
#define CZEKAJ_S 20.0
#define PROSBA_S 10.0   /* SIEC_SZUKAJ at most this often */
#define KROKI 2
#define KROK_SZUKANIE 0
#define PODDANE_MAKS 4
#define PCI_MEDIATEK 0x14c3u

static struct {
    char slot[32]; /* the card in work, "" none */
    uint32_t id;
    int krok;      /* steps done on it */
    pid_t pid;     /* the child writing a step, 0 none */
    int szukano;   /* the bus was searched for a missing card */
    int koniec;    /* nothing to do until the person asks */
    int prosba;    /* the person asked */
    double nastepny;
} r;
static char poddane[PODDANE_MAKS][32]; /* the cards that stayed silent after every step */

static int poddana(const char *slot)
{
    for (int i = 0; i < PODDANE_MAKS; i++)
        if (strcmp(poddane[i], slot) == 0)
            return 1;
    return 0;
}

static long liczba16(const char *slot, const char *plik)
{
    char p[128], b[24], *kon;
    long v;
    snprintf(p, sizeof p, PCI_URZADZENIA "/%s/%s", slot, plik);
    if (energia_czytaj_sys(p, b, sizeof b) != 0)
        return -1;
    v = strtol(b, &kon, 16);
    return kon != b && v >= 0 ? v : -1;
}

/* 1 when a network interface belongs to the card at `slot`: its place in sysfs goes through the card (also when the
 * interface is a level deeper — virtio). */
static int ma_interfejs(const char *slot)
{
    DIR *d = opendir(SYS "/class/net");
    struct dirent *de;
    char szukane[40];
    int jest = 0;
    snprintf(szukane, sizeof szukane, "/%s/", slot);
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        char cel[256];
        ssize_t n = de->d_name[0] != '.' ? readlinkat(dirfd(d), de->d_name, cel, sizeof cel - 1) : -1;
        if (n > 0) {
            cel[n] = '\0';
            jest = strstr(cel, szukane) != NULL;
        }
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

/* The network cards on the PCI bus: how many; the first one without a network interface (not given up yet) into *slot. */
static int karty_pci(char *slot, size_t n)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    int ile = 0;
    slot[0] = '\0';
    while (d != NULL && (de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.' || strlen(de->d_name) >= n || liczba16(de->d_name, "class") >> 16 != 0x02)
            continue;
        ile++;
        if (slot[0] == '\0' && !ma_interfejs(de->d_name) && !poddana(de->d_name))
            snprintf(slot, n, "%s", de->d_name);
    }
    if (d != NULL)
        closedir(d);
    return ile;
}

/* In the child: the writes of one step, then the end. */
static void zapisz_krok(int krok)
{
    static const struct timespec po_resecie = { 0, 500 * 1000 * 1000 }, bez_pradu = { 5, 0 };
    int drzewo = energia_otworz_sysfs();
    char p[128];
    if (drzewo < 0)
        _exit(1);
    if (krok == 1) {
        snprintf(p, sizeof p, "bus/pci/devices/%s/driver/unbind", r.slot);
        energia_zapisz_sys(drzewo, p, r.slot); /* waits for the driver's own attempts to end */
        snprintf(p, sizeof p, "bus/pci/devices/%s/reset", r.slot);
        energia_zapisz_sys(drzewo, p, "1");
        nanosleep(&po_resecie, NULL);
        energia_zapisz_sys(drzewo, "bus/pci/drivers_probe", r.slot);
    } else {
        if (krok == 2 && r.id >> 16 == PCI_MEDIATEK) {
            energia_zapisz_sys(drzewo, "module/mt7921e/parameters/disable_aspm", "Y");
            energia_zapisz_sys(drzewo, "module/mt7925e/parameters/disable_aspm", "Y");
        }
        if (krok == 2) {
            snprintf(p, sizeof p, "bus/pci/devices/%s/remove", r.slot);
            energia_zapisz_sys(drzewo, p, "1");
            nanosleep(&bez_pradu, NULL);
        }
        energia_zapisz_sys(drzewo, "bus/pci/rescan", "1");
    }
    _exit(0);
}

static void uruchom_krok(int krok)
{
    static const char *const opis[] = { "szukam na magistrali PCI", "sterownik uruchamia kartę od nowa",
                                        "karta schodzi z magistrali na 5 s i wraca" };
    pid_t pid = fork();
    if (pid == 0)
        zapisz_krok(krok);
    r.pid = pid > 0 ? pid : 0;
    k1_log(TAG, "sieć: ratunek karty %s%04x:%04x — %s%s", r.slot[0] ? "" : "(brak karty) ", (unsigned)(r.id >> 16),
           (unsigned)(r.id & 0xffff), opis[krok], pid < 0 ? ": nie udało się (fork)" : "");
}

/* The child ended (sygnaly in main.c): 1 when `pid` was ours. */
int siec_ratunek_koniec(pid_t pid)
{
    if (r.pid == 0 || pid != r.pid)
        return 0;
    r.pid = 0;
    r.nastepny = k1_teraz() + CZEKAJ_S;
    siec_zmiana();
    return 1;
}

/* K1_SIEC_KF_* of the card at `slot`: it stayed silent; no network interface yet — it starts, or K1 is starting it. */
int siec_ratunek_flagi(const char *slot)
{
    return poddana(slot) ? K1_SIEC_KF_MILCZY : ma_interfejs(slot) ? 0 : K1_SIEC_KF_RATUNEK;
}

static void zakoncz_karte(void)
{
    r.slot[0] = '\0';
    r.id = 0;
    r.krok = 0;
    siec_zmiana();
}

static void poddaj_karte(void)
{
    for (int i = 0; i < PODDANE_MAKS; i++)
        if (poddane[i][0] == '\0') {
            snprintf(poddane[i], sizeof poddane[i], "%s", r.slot);
            break;
        }
    k1_log(TAG, "sieć: karta %04x:%04x nadal nie odpowiada (Ustawienia → Sieć mówią, co pomaga)", (unsigned)(r.id >> 16),
           (unsigned)(r.id & 0xffff));
    zakoncz_karte();
}

/* Every pass of the main loop: one look or one step when its time comes. */
void siec_ratunek_okresowe(double t)
{
    char slot[32];
    int ile;
    if (r.koniec || r.pid != 0 || t < r.nastepny || (!r.prosba && od_startu_systemu() < PIERWSZY_S))
        return;
    ile = karty_pci(slot, sizeof slot);
    if (r.krok > 0 && strcmp(slot, r.slot) != 0) {
        k1_log(TAG, "sieć: karta %04x:%04x działa po %s kroku ratunku", (unsigned)(r.id >> 16), (unsigned)(r.id & 0xffff),
               r.krok == 1 ? "pierwszym" : "drugim");
        zakoncz_karte();
    }
    if (slot[0] == '\0') {
        /* a laptop always has a card; a desktop or a virtual machine may have none, and then only on request */
        if (ile == 0 && !r.szukano && (r.prosba || energia_bateria())) {
            r.szukano = 1;
            uruchom_krok(KROK_SZUKANIE);
            return;
        }
        r.koniec = 1;
        return;
    }
    if (r.krok == 0) {
        long v = liczba16(slot, "vendor"), d = liczba16(slot, "device");
        snprintf(r.slot, sizeof r.slot, "%s", slot);
        r.id = v >= 0 && d >= 0 ? (uint32_t)v << 16 | (uint32_t)d : 0;
    }
    if (r.krok == KROKI) {
        poddaj_karte();
        return;
    }
    uruchom_krok(++r.krok);
    siec_zmiana();
}

/* SIEC_SZUKAJ: the person clicked "Uruchom kartę ponownie" in Ustawienia → Sieć. */
void siec_ratunek_prosba(void)
{
    static double ostatnia;
    double t = k1_teraz();
    if (r.pid != 0 || (r.krok > 0 && !r.koniec) || (ostatnia > 0 && t - ostatnia < PROSBA_S))
        return;
    ostatnia = t;
    memset(poddane, 0, sizeof poddane);
    memset(&r, 0, sizeof r);
    r.prosba = 1;
    k1_log(TAG, "sieć: ponowne uruchomienie kart sieciowych na prośbę");
    siec_zmiana();
}
