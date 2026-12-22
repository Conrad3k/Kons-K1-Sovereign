/* K1 nadzorca — a network or a sound card that does not answer (#123, ADR 0098). Part of nadzorca.
 *
 * The kernel tries a card once, at its start. A Wi-Fi card can keep the state another system left it in (Windows with
 * "Szybkie uruchamianie" does not switch it off): its driver gives up — the card is on the PCI bus, but there is no network
 * interface. A sound controller whose codec did not answer in that moment stays without a card, or without the speakers,
 * until the next start. Here K1 tries again, from the mildest step:
 *   1. the driver lets the card go (a network card is reset too), then starts it from the beginning;
 *   2. the card leaves the PCI bus for a few seconds (its slot may lose power: D3cold), then the bus is searched — for
 *      MediaTek cards without the link's power saving (ASPM), which some laptops cannot do with them.
 * Each kind of card (a row of `rodzaje`) has its own time of the first look and pause after a step; a card that stays
 * silent is left alone (Ustawienia → Sieć say what helps: power off for real) until the person asks again (SIEC_SZUKAJ). A
 * laptop whose network card is gone from the bus altogether: the bus is searched once. The steps can block in the kernel
 * for a minute (the driver's own attempts), so a child process writes them (dziecko.c); nadzorca only looks. */
#include "nadzorca.h"

#include "k1_energia.h"
#include "k1_karty.h"
#include "k1_siec.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"
#define PROSBA_S 10.0   /* SIEC_SZUKAJ at most this often */
#define KROKI 2
#define KROK_SZUKANIE 0
#define PODDANE_MAKS 4
#define PCI_MEDIATEK 0x14c3u

struct krok {
    char slot[32]; /* the card in work, "" none */
    uint32_t id;
    int krok, reset;
};

struct rodzaj {
    const char *obszar;                  /* the log: "sieć", "dźwięk" */
    int (*nasza)(const char *slot);      /* this PCI device is of the kind */
    int (*dziala)(const char *slot);     /* …and does its work */
    void (*zmiana)(void);                /* whoever shows the cards looks again */
    const char *rada;                    /* the log when a card stays silent */
    double pierwszy_s;                   /* the first look, since the start of the system: every working card is there */
    double czekaj_s;                     /* the pause after a step */
    int reset;                           /* step 1 resets the card (it may keep the state of another system) */
    int szukaj;                          /* a laptop always has one: none on the bus — the bus is searched */
    /* its state */
    struct krok r;
    pid_t pid;                           /* the child writing a step, 0 none */
    int szukano, koniec, prosba;         /* the bus was searched; nothing to do until the person asks; they asked */
    double nastepny;
    char poddane[PODDANE_MAKS][32];      /* the cards that stayed silent after every step */
};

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

/* 1 when an entry of sysfs class `klasa` (its name begins with `przed`) belongs to the card at `slot`: its place in
 * sysfs goes through the card (also when it is a level deeper — virtio). */
static int ma_wpis(const char *klasa, const char *przed, const char *slot)
{
    char szukane[40], kat[64];
    DIR *d;
    struct dirent *de;
    int jest = 0;
    snprintf(kat, sizeof kat, SYS "/class/%s", klasa);
    snprintf(szukane, sizeof szukane, "/%s/", slot);
    d = opendir(kat);
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        char cel[256];
        int ten = de->d_name[0] != '.' && strncmp(de->d_name, przed, strlen(przed)) == 0;
        ssize_t n = ten ? readlinkat(dirfd(d), de->d_name, cel, sizeof cel - 1) : -1;
        if (n > 0) {
            cel[n] = '\0';
            jest = strstr(cel, szukane) != NULL;
        }
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

static int sieciowa(const char *slot)
{
    return liczba16(slot, "class") >> 16 == 0x02;
}

static int ma_interfejs(const char *slot)
{
    return ma_wpis("net", "", slot);
}

/* The computer's own HD Audio controller — not the one of a graphics card (the sound of its monitor). */
static int dzwiekowa(const char *slot)
{
    long v = liczba16(slot, "vendor");
    return liczba16(slot, "class") >> 8 == 0x0403 && v >= 0 && !k1_dzwiek_karty_graficznej((unsigned)v);
}

/* K1 has an analog output, or — not a laptop, which always has speakers — this controller plays at all (HDMI). */
static int gra(const char *slot)
{
    return dzwiek_karta_analogowa() || (!energia_bateria() && ma_wpis("sound", "pcmC", slot));
}

static void bez_zmiany(void)
{
}

/* A sound codec answers within about a second of the driver's start; the driver of AMD's controllers tries for a while
 * itself, but only the codec's set-up, never the first question to it. */
static struct rodzaj rodzaje[] = {
    { .obszar = "sieć", .nasza = sieciowa, .dziala = ma_interfejs, .zmiana = siec_zmiana,
      .rada = " (Ustawienia → Sieć mówią, co pomaga)", .pierwszy_s = 30.0, .czekaj_s = 20.0, .reset = 1, .szukaj = 1 },
    { .obszar = "dźwięk", .nasza = dzwiekowa, .dziala = gra, .zmiana = bez_zmiany, .rada = "", .pierwszy_s = 10.0,
      .czekaj_s = 6.0 },
};
static struct rodzaj *const siec = &rodzaje[0], *const dzwiek = &rodzaje[1];

static int poddana(const struct rodzaj *s, const char *slot)
{
    for (int i = 0; i < PODDANE_MAKS; i++)
        if (strcmp(s->poddane[i], slot) == 0)
            return 1;
    return 0;
}

/* The cards of the kind on the PCI bus: how many; the first one that does not work (not given up yet) into *slot. */
static int karty_pci(const struct rodzaj *s, char *slot, size_t n)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    int ile = 0;
    slot[0] = '\0';
    while (d != NULL && (de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.' || strlen(de->d_name) >= n || !s->nasza(de->d_name))
            continue;
        ile++;
        if (slot[0] == '\0' && !poddana(s, de->d_name) && !s->dziala(de->d_name))
            snprintf(slot, n, "%s", de->d_name);
    }
    if (d != NULL)
        closedir(d);
    return ile;
}

/* In the child: the writes of one step. */
static void zapisz_krok(const void *co, int fd)
{
    static const struct timespec po_resecie = { 0, 500 * 1000 * 1000 }, bez_pradu = { 5, 0 };
    const struct krok *r = co;
    int drzewo = energia_otworz_sysfs();
    char p[128];
    (void)fd;
    if (drzewo < 0)
        _exit(DZIECKO_BLAD);
    if (r->krok == 1) {
        snprintf(p, sizeof p, "bus/pci/devices/%s/driver/unbind", r->slot);
        energia_zapisz_sys(drzewo, p, r->slot); /* waits for the driver's own attempts to end */
        snprintf(p, sizeof p, "bus/pci/devices/%s/reset", r->slot);
        if (r->reset)
            energia_zapisz_sys(drzewo, p, "1");
        nanosleep(&po_resecie, NULL);
        energia_zapisz_sys(drzewo, "bus/pci/drivers_probe", r->slot);
        return;
    }
    if (r->krok == 2) {
        if (r->id >> 16 == PCI_MEDIATEK) {
            energia_zapisz_sys(drzewo, "module/mt7921e/parameters/disable_aspm", "Y");
            energia_zapisz_sys(drzewo, "module/mt7925e/parameters/disable_aspm", "Y");
        }
        snprintf(p, sizeof p, "bus/pci/devices/%s/remove", r->slot);
        energia_zapisz_sys(drzewo, p, "1");
        nanosleep(&bez_pradu, NULL);
    }
    energia_zapisz_sys(drzewo, "bus/pci/rescan", "1");
}

static void uruchom_krok(struct rodzaj *s, int krok)
{
    static const char *const opis[] = { "szukam na magistrali PCI", "sterownik uruchamia kartę od nowa",
                                        "karta schodzi z magistrali na 5 s i wraca" };
    struct krok teraz = s->r;
    pid_t pid;
    teraz.krok = krok;
    teraz.reset = s->reset;
    pid = dziecko(zapisz_krok, &teraz, -1);
    s->pid = pid > 0 ? pid : 0;
    k1_log(TAG, "%s: ratunek karty %s%04x:%04x — %s%s", s->obszar, s->r.slot[0] ? "" : "(brak karty) ",
           (unsigned)(s->r.id >> 16), (unsigned)(s->r.id & 0xffff), opis[krok], pid < 0 ? ": nie udało się (fork)" : "");
}

/* The child ended (sygnaly in main.c): 1 when `pid` was ours. */
int karta_ratunek_koniec(pid_t pid)
{
    for (size_t i = 0; i < N(rodzaje); i++)
        if (rodzaje[i].pid != 0 && pid == rodzaje[i].pid) {
            rodzaje[i].pid = 0;
            rodzaje[i].nastepny = k1_teraz() + rodzaje[i].czekaj_s;
            rodzaje[i].zmiana();
            return 1;
        }
    return 0;
}

/* K1_SIEC_KF_* of the network card at `slot`: it stayed silent; no network interface yet — it starts, or K1 is starting
 * it. */
int karta_ratunek_flagi(const char *slot)
{
    return poddana(siec, slot) ? K1_SIEC_KF_MILCZY : ma_interfejs(slot) ? 0 : K1_SIEC_KF_RATUNEK;
}

static void zakoncz_karte(struct rodzaj *s)
{
    memset(&s->r, 0, sizeof s->r);
    s->zmiana();
}

static void poddaj_karte(struct rodzaj *s)
{
    for (int i = 0; i < PODDANE_MAKS; i++)
        if (s->poddane[i][0] == '\0') {
            snprintf(s->poddane[i], sizeof s->poddane[i], "%s", s->r.slot);
            break;
        }
    k1_log(TAG, "%s: karta %04x:%04x nadal nie odpowiada%s", s->obszar, (unsigned)(s->r.id >> 16),
           (unsigned)(s->r.id & 0xffff), s->rada);
    zakoncz_karte(s);
}

/* One look at one kind of cards, or one step, when its time comes. */
static void okresowe(struct rodzaj *s, double t)
{
    char slot[32];
    int ile;
    if (s->koniec || s->pid != 0 || t < s->nastepny || (!s->prosba && od_startu_systemu() < s->pierwszy_s))
        return;
    ile = karty_pci(s, slot, sizeof slot);
    if (s->r.krok > 0 && strcmp(slot, s->r.slot) != 0) {
        k1_log(TAG, "%s: karta %04x:%04x działa po %s kroku ratunku", s->obszar, (unsigned)(s->r.id >> 16),
               (unsigned)(s->r.id & 0xffff), s->r.krok == 1 ? "pierwszym" : "drugim");
        zakoncz_karte(s);
    }
    if (slot[0] == '\0') {
        /* a laptop always has a card; a desktop or a virtual machine may have none, and then only on request */
        if (ile == 0 && s->szukaj && !s->szukano && (s->prosba || energia_bateria())) {
            s->szukano = 1;
            uruchom_krok(s, KROK_SZUKANIE);
            return;
        }
        s->koniec = 1;
        return;
    }
    if (s->r.krok == 0) {
        long v = liczba16(slot, "vendor"), d = liczba16(slot, "device");
        snprintf(s->r.slot, sizeof s->r.slot, "%s", slot);
        s->r.id = v >= 0 && d >= 0 ? (uint32_t)v << 16 | (uint32_t)d : 0;
    }
    if (s->r.krok == KROKI) {
        poddaj_karte(s);
        return;
    }
    uruchom_krok(s, ++s->r.krok);
    s->zmiana();
}

/* Every pass of the main loop. */
void karta_ratunek_okresowe(double t)
{
    for (size_t i = 0; i < N(rodzaje); i++)
        okresowe(&rodzaje[i], t);
}

/* 1 while a sound card of the computer may still come: one does not work yet and K1 did not give up on it. */
int karta_ratunek_dzwieku(void)
{
    char slot[32];
    if (dzwiek->koniec)
        return 0;
    if (dzwiek->pid != 0 || dzwiek->r.krok > 0)
        return 1;
    karty_pci(dzwiek, slot, sizeof slot);
    return slot[0] != '\0';
}

/* The sound service's card is gone (dzwiek_karta.c): one that does not come back by itself is started again. */
void karta_ratunek_dzwiek_zniknal(void)
{
    if (dzwiek->pid != 0 || dzwiek->r.krok > 0)
        return;
    dzwiek->koniec = 0;
    dzwiek->nastepny = k1_teraz() + dzwiek->czekaj_s;
}

/* SIEC_SZUKAJ: the person clicked "Uruchom kartę ponownie" in Ustawienia → Sieć. */
void karta_ratunek_prosba(void)
{
    static double ostatnia;
    double t = k1_teraz();
    if (siec->pid != 0 || (siec->r.krok > 0 && !siec->koniec) || (ostatnia > 0 && t - ostatnia < PROSBA_S))
        return;
    ostatnia = t;
    memset(siec->poddane, 0, sizeof siec->poddane);
    memset(&siec->r, 0, sizeof siec->r);
    siec->szukano = siec->koniec = 0;
    siec->nastepny = 0;
    siec->prosba = 1;
    k1_log(TAG, "sieć: ponowne uruchomienie kart sieciowych na prośbę");
    siec_zmiana();
}
