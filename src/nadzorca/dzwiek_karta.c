/* K1 nadzorca — the sound card for the sound service (ADR 0054, 0098): which one, when it is ready, its nodes.
 *  - Ready: the card's controls (controlC<k>) are there. The kernel starts every codec muted, and the controls are the
 *    last node of a card: its playback node a moment earlier already opens, but nobody could switch the outputs on
 *    (k1_dzwiek_gotowe). The service gets the controls and the playback node together, or neither.
 *  - Which: the analog output (pcmC<k>D0p) of the lowest card; only HDMI — once no other card is on its way: 5 s after
 *    the start of the system and no sound card that K1 still starts again (karta_ratunek.c). The same moment without any
 *    card: DZWIEK_BEZ_KARTY. The microphone: a card that only records, else the playback card's (k1_mikrofon_dzwieku).
 *  - From USB (ADR 0138): headphones, a microphone or speakers with the owner's consent (zgoda_usb.c) play and record instead
 *    of the computer's own card while they are in — the service starts again with them, and again when they are gone. One that
 *    does not take the sound of K1 is left out (DZWIEK_ODMOWA, dzwiek_odmowa.c).
 *  - The nodes are opened and sent by a child process (dziecko.c): opening them wakes the codec. One at a time.
 *  - DZWIEK_OBUDZ: the service closed its playback and recording nodes and needs them again — with a = 1 only after the
 *    codec slept (the kernel sets it up anew when it wakes): we look at its state in sysfs instead of counting seconds.
 *  - A card that went and came back (its controls node is another one), the analog output after an HDMI-only start, a
 *    card with only a microphone after the codec's: the service starts again with them (not counted as a failure). */
#include "nadzorca.h"

#include <sys/mman.h>

#include "k1_dzwiek.h"
#include "k1_karty.h"
#include "k1_urz_wejscia.h"

#define PO_STARCIE_S 5.0  /* since the start of the system: HDMI alone, or no card at all */
#define SZUKA_S 0.5       /* a look without a kernel event while the service waits for its first card, */
#define PATRZ_S 2.0       /* …and later */
#define SEN_CO_S 0.05     /* is the codec asleep yet */
#define SEN_MAKS_S 3.0    /* …at most this long (the kernel needs 1–1.5 s); then the nodes anyway */
#define PONOW_S 0.25      /* a node did not open: again, */
#define PONOW_RAZY 8      /* …this many times, then every PATRZ_S */

/* What the child opens and sends. */
struct wezly {
    int karta, urz;         /* the playback device */
    int mik, mik_urz;       /* the recording one, mik -1 none */
    int kontrolki;          /* the controls too: a service that does not have this card yet */
    unsigned long long znak; /* the controls node this card had, */
    unsigned long long znak_mik; /* …the microphone's card */
    int usb, mik_usb;
};

static struct wezly ma = { .karta = -1, .mik = -1 }; /* what the service has */
static struct wezly w_pracy;
static int bez_karty_wyslano;
static struct {
    pid_t pid;                       /* the child, 0 none */
    int stara;                       /* for a service that is gone meanwhile: its result does not count */
    struct { int blad, mik; } *wynik; /* shared with it: errno of what did not open or go; of the microphone's node */
} praca;
static int czeka_na_nowa;    /* the service was told to end: nothing for it any more */
static double nastepne;      /* the next look for a card */
static int nieudane;         /* nodes that did not open in a row */
static double sen_od;        /* DZWIEK_OBUDZ: since when we wait for the codec's sleep, 0 not */
static int obudz;            /* DZWIEK_OBUDZ waits (for the sleep, for the child) */
static unsigned odmowy;      /* DZWIEK_ODMOWA, bits 1 << K1_DZW_WEZEL_*: wait for the child that sent the nodes */
static int sam_mikrofon = -1; /* another card's microphone the service started again for (once: a node that fails) */

void dzwiek_karta_nowa_usluga(void)
{
    ma = (struct wezly){ .karta = -1, .mik = -1 };
    bez_karty_wyslano = obudz = nieudane = czeka_na_nowa = 0;
    odmowy = 0;
    sen_od = nastepne = 0;
    praca.stara = 1;
}

/* ---- what the kernel has ---- */

static int liczba(const char **s, int *v)
{
    int n = 0;
    *v = 0;
    while (**s >= '0' && **s <= '9' && n < 3) {
        *v = *v * 10 + (**s - '0');
        (*s)++;
        n++;
    }
    return n > 0 && *v <= K1_DZW_KARTA_NR_MAKS ? 0 : -1;
}

/* "pcmC<k>D<u><rodzaj>" exactly (rodzaj 'p': playback, 'c': capture; k, u: 0..K1_DZW_KARTA_NR_MAKS) */
static int wezel(const char *nazwa, char rodzaj, struct k1_wezel_dzwieku *w)
{
    const char *s = nazwa;
    if (strncmp(s, "pcmC", 4) != 0)
        return -1;
    s += 4;
    if (liczba(&s, &w->karta) != 0 || *s++ != 'D' || liczba(&s, &w->urz) != 0)
        return -1;
    return s[0] == rodzaj && s[1] == '\0' ? 0 : -1;
}

struct karty {
    struct k1_wezel_dzwieku odtw[32], nagr[16];
    int n, m;
};

/* The controls node of card `karta`: another number when the kernel made it anew (devtmpfs), 0 when it is gone. */
unsigned long long dzwiek_znak_karty(int karta)
{
    char p[64];
    struct stat st;
    snprintf(p, sizeof p, DEV "/snd/controlC%d", karta);
    if (karta < 0 || lstat(p, &st) != 0)
        return 0;
    return ((unsigned long long)st.st_ino << 32 ^ (unsigned long long)st.st_ctim.tv_sec << 20 ^
            (unsigned long long)st.st_ctim.tv_nsec) | 1;
}

/* 0: a card of the computer, 1: one from USB that may work, -1: from USB, without the consent. */
static int karta_usb(int nr)
{
    static unsigned long long zgodne[K1_DZW_KARTA_NR_MAKS + 1]; /* the card (its controls node) that got it, also without asking */
    char p[96], cel[256], v[64];
    uint8_t znak[6] = { 0 };
    unsigned id[2] = { 0, 0 };
    ssize_t n;
    char *k;
    snprintf(p, sizeof p, SYS "/class/sound/card%d", nr); /* -> ../../devices/pci…/usb1/1-2/1-2:1.0/sound/card1 */
    n = readlink(p, cel, sizeof cel - 1);
    cel[n > 0 ? n : 0] = '\0';
    if (!k1_urz_na_usb(cel))
        return 0;
    if (zgodne[nr] != 0 && zgodne[nr] == dzwiek_znak_karty(nr))
        return 1;
    for (int i = 0; i < 2; i++) { /* the interface's parent: the device */
        snprintf(p, sizeof p, SYS "/class/sound/card%d/device/../%s", nr, i == 0 ? "idVendor" : "idProduct");
        if (energia_czytaj_sys(p, v, sizeof v) == 0)
            id[i] = (unsigned)strtoul(v, &k, 16) & 0xffff;
    }
    snprintf(p, sizeof p, SYS "/class/sound/card%d/device/../serial", nr);
    if (energia_czytaj_sys(p, v, sizeof v) == 0)
        for (size_t i = 0; v[i] != '\0'; i++)
            znak[i % sizeof znak] = (uint8_t)(znak[i % sizeof znak] * 31 + (uint8_t)v[i]);
    snprintf(p, sizeof p, "%04x:%04x", id[0], id[1]);
    if (!zgoda_usb(K1_URZ_DZWIEK, p, id[0] << 16 | id[1], znak))
        return -1;
    zgodne[nr] = dzwiek_znak_karty(nr);
    return 1;
}

/* Without the cards that have no consent; the others marked. */
static int za_zgoda(struct k1_wezel_dzwieku *w, int n, const int *usb)
{
    int ile = 0;
    for (int i = 0; i < n; i++)
        if (usb[w[i].karta] >= 0) {
            w[ile] = w[i];
            w[ile++].usb = usb[w[i].karta];
        }
    return ile;
}

/* The devices of the ready cards. The controls first: once they are there, so is every other node of that card. */
static void zbierz(struct karty *k)
{
    DIR *d = opendir(SYS "/class/sound");
    struct dirent *e;
    unsigned gotowe = 0;
    int nr, usb[K1_DZW_KARTA_NR_MAKS + 1];
    memset(k, 0, sizeof *k);
    k->n = k->m = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        const char *s = e->d_name + 8;
        if (strncmp(e->d_name, "controlC", 8) == 0 && liczba(&s, &nr) == 0 && *s == '\0')
            gotowe |= 1u << nr;
    }
    if (d != NULL)
        rewinddir(d);
    while (d != NULL && (e = readdir(d)) != NULL)
        if (k->n < (int)N(k->odtw) && wezel(e->d_name, 'p', &k->odtw[k->n]) == 0)
            k->n++;
        else if (k->m < (int)N(k->nagr) && wezel(e->d_name, 'c', &k->nagr[k->m]) == 0)
            k->m++;
    if (d != NULL)
        closedir(d);
    for (nr = 0; nr < (int)N(usb); nr++)
        usb[nr] = gotowe >> nr & 1u ? karta_usb(nr) : 0;
    zgoda_usb_koniec_przegladu(K1_URZ_DZWIEK);
    k->n = dzwiek_bez_odmow(k->odtw, za_zgoda(k->odtw, k1_dzwiek_gotowe(k->odtw, k->n, gotowe), usb), K1_DZW_WEZEL_ODTWARZANIE);
    k->m = dzwiek_bez_odmow(k->nagr, za_zgoda(k->nagr, k1_dzwiek_gotowe(k->nagr, k->m, gotowe), usb), K1_DZW_WEZEL_NAGRYWANIE);
    dzwiek_usb_wyslij(0);
}

/* No other card is on its way: HDMI alone will do, or there is no card. */
static int koniec_czekania(void)
{
    return od_startu_systemu() >= PO_STARCIE_S && !karta_ratunek_dzwieku();
}

/* The card for the service now: 0, or -1 (none yet). */
static int wybierz(struct wezly *w)
{
    struct karty k;
    int i, j;
    zbierz(&k);
    if ((i = k1_karta_dzwieku(k.odtw, k.n, koniec_czekania())) < 0)
        return -1;
    j = k1_mikrofon_dzwieku(k.nagr, k.m, k.odtw, k.n, k.odtw[i].karta);
    *w = (struct wezly){ .karta = k.odtw[i].karta, .urz = k.odtw[i].urz, .mik = j >= 0 ? k.nagr[j].karta : -1,
                         .mik_urz = j >= 0 ? k.nagr[j].urz : 0, .znak = dzwiek_znak_karty(k.odtw[i].karta), .usb = k.odtw[i].usb,
                         .mik_usb = j >= 0 && k.nagr[j].usb,
                         .znak_mik = j >= 0 ? dzwiek_znak_karty(k.nagr[j].karta) : 0 };
    return w->znak != 0 ? 0 : -1;
}

/* 1 when an analog output is ready: K1's own for a computer (karta_ratunek.c: no card to start again then). */
int dzwiek_karta_analogowa(void)
{
    struct karty k;
    int i, n = 0;
    zbierz(&k);
    for (i = 0; i < k.n; i++)
        if (!k.odtw[i].usb)
            k.odtw[n++] = k.odtw[i];
    return k1_karta_dzwieku(k.odtw, n, 0) >= 0;
}

/* Every codec of the card sleeps (runtime PM), or none can: a device whose power saving is off never does. */
static int kodeki_spia(int karta)
{
    DIR *d = opendir(SYS "/bus/hdaudio/devices");
    struct dirent *e;
    char przed[24];
    int spia = 1;
    snprintf(przed, sizeof przed, "hdaudioC%dD", karta);
    while (d != NULL && spia && (e = readdir(d)) != NULL) {
        char p[128], b[24];
        if (strncmp(e->d_name, przed, strlen(przed)) != 0 || strlen(e->d_name) > 31)
            continue;
        snprintf(p, sizeof p, SYS "/bus/hdaudio/devices/%.31s/power/control", e->d_name);
        if (energia_czytaj_sys(p, b, sizeof b) != 0 || strncmp(b, "auto", 4) != 0)
            continue;
        snprintf(p, sizeof p, SYS "/bus/hdaudio/devices/%.31s/power/runtime_status", e->d_name);
        spia = energia_czytaj_sys(p, b, sizeof b) != 0 || strncmp(b, "suspended", 9) == 0 ||
               strncmp(b, "unsupported", 11) == 0;
    }
    if (d != NULL)
        closedir(d);
    return spia;
}

/* ---- the child: the nodes opened, then sent ---- */

static int otworz_wezel(const char *wzor, int karta, int urz, int flagi)
{
    char p[64];
    snprintf(p, sizeof p, DEV "/snd/%s%d", wzor, karta);
    if (urz >= 0)
        snprintf(p + strlen(p), sizeof p - strlen(p), "D%d%c", urz, flagi == O_RDONLY ? 'c' : 'p');
    return open(p, flagi | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
}

static int wyslij(int kanal, int rodzaj, int karta, int urz, int fd)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_KARTA, 0, rodzaj, karta, urz, 0, 0);
    return k1_kanal_wyslij(kanal, &k, sizeof k, fd);
}

static void praca_wezly(const void *co, int kanal)
{
    const struct wezly *w = co;
    int kon = -1, kon_mik = -1, odt, mik = -1;
    errno = 0;
    if (w->kontrolki && (kon = otworz_wezel("controlC", w->karta, -1, O_RDWR)) < 0) {
        praca.wynik->blad = errno;
        return;
    }
    odt = otworz_wezel("pcmC", w->karta, w->urz, O_RDWR);
    if (odt < 0) {
        praca.wynik->blad = errno;
        return;
    }
    if (w->mik >= 0 && (mik = otworz_wezel("pcmC", w->mik, w->mik_urz, O_RDONLY)) < 0)
        praca.wynik->mik = errno; /* K1 plays without a microphone */
    if (mik >= 0 && w->kontrolki && w->mik != w->karta) /* without them it records as the card is set now */
        kon_mik = otworz_wezel("controlC", w->mik, -1, O_RDWR);
    if ((kon >= 0 && wyslij(kanal, K1_DZW_WEZEL_KONTROLKI, w->karta, 0, kon) != 0) ||
        (kon_mik >= 0 && wyslij(kanal, K1_DZW_WEZEL_KONTROLKI_MIK, w->mik, 0, kon_mik) != 0) ||
        wyslij(kanal, K1_DZW_WEZEL_ODTWARZANIE, w->karta, w->urz, odt) != 0 ||
        (mik >= 0 && wyslij(kanal, K1_DZW_WEZEL_NAGRYWANIE, w->mik, w->mik_urz, mik) != 0))
        praca.wynik->blad = errno ? errno : EIO;
}

/* Starts the child for `w`: 0, or -1. */
static int uruchom_prace(const struct wezly *w)
{
    pid_t pid;
    if (praca.wynik == NULL) {
        void *m = mmap(NULL, sizeof *praca.wynik, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        if (m == MAP_FAILED)
            return -1;
        praca.wynik = m;
    }
    praca.wynik->blad = praca.wynik->mik = 0;
    w_pracy = *w;
    if ((pid = dziecko(praca_wezly, &w_pracy, dzwiek_kanal)) < 0)
        return -1;
    praca.pid = pid;
    praca.stara = 0;
    return 0;
}

static void usluga_od_nowa(void)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_DZWIEK);
    czeka_na_nowa = 1;
    if (u->pid <= 0)
        return;
    u->bez_liczenia = 1;
    kill(u->pid, SIGTERM);
}

static void udane(void)
{
    const struct wezly *w = &w_pracy;
    int pierwszy = w->kontrolki;
    nieudane = 0;
    if (pierwszy) {
        k1_log(TAG, "dźwięk: karta %d, urządzenie %d dla usługi dźwięku%s", w->karta, w->urz, w->usb ? " (USB)" :
               w->urz != 0 ? " (bez wyjścia analogowego — czekamy dalej na głośniki)" : "");
        if (w->mik >= 0)
            k1_log(TAG, "dźwięk: mikrofon — karta %d, urządzenie %d%s", w->mik, w->mik_urz,
                   w->mik_usb ? " (USB)" : "");
        else
            k1_log(TAG, "dźwięk: karta %d nie ma mikrofonu", w->karta);
        if (praca.wynik->mik != 0)
            k1_log(TAG, "dźwięk: mikrofon się nie otworzył: %s", strerror(praca.wynik->mik));
    }
    ma = *w;
}

/* The child ended (sygnaly in main.c): 1 when `pid` was ours. */
int dzwiek_karta_koniec(pid_t pid, int status)
{
    static int blad; /* the last one said: a node that fails is not said every time */
    int e;
    if (praca.pid == 0 || pid != praca.pid)
        return 0;
    praca.pid = 0;
    if (praca.stara)
        return 1;
    e = !WIFEXITED(status) || WEXITSTATUS(status) != 0 ? EIO : praca.wynik->blad;
    if (e == 0) {
        blad = 0;
        udane();
        return 1;
    }
    if (e != blad)
        k1_log(TAG, "dźwięk: karta %d nie dała się otworzyć albo wysłać: %s — ponawiam", w_pracy.karta, strerror(e));
    blad = e;
    nastepne = k1_teraz() + (nieudane++ < PONOW_RAZY ? PONOW_S : PATRZ_S);
    return 1;
}

/* ---- the loop ---- */

/* DZWIEK_OBUDZ. A repeated one changes nothing while the first waits. */
void dzwiek_karta_prosba(int po_snie)
{
    if (ma.karta < 0 || obudz)
        return;
    obudz = 1;
    sen_od = po_snie ? k1_teraz() : 0;
}

static void obsluz_prosbe(double t)
{
    struct wezly w = ma;
    if (sen_od > 0 && !kodeki_spia(ma.karta)) {
        if (t - sen_od < SEN_MAKS_S)
            return;
        k1_log(TAG, "dźwięk: kodek karty %d nie zasnął przez %.0f s — węzły mimo to", ma.karta, SEN_MAKS_S);
    }
    sen_od = 0;
    obudz = 0;
    w.kontrolki = 0;
    if (dzwiek_znak_karty(ma.karta) != ma.znak)
        nastepne = 0; /* the card is gone or made anew: inna_karta decides */
    else
        uruchom_prace(&w); /* not started: the service asks again */
}

/* The service has a card: is there a better one now, or did the kernel make it anew? */
static void inna_karta(void)
{
    struct wezly w;
    const char *co = NULL;
    int nr;
    static unsigned long long zniknela; /* the card said gone (once) */
    if (dzwiek_znak_karty(ma.karta) == 0 && zniknela != ma.znak) {
        zniknela = ma.znak;
        k1_log(TAG, "dźwięk: karta %d zniknęła", ma.karta);
        if (!ma.usb) /* somebody pulled it out */
            karta_ratunek_dzwiek_zniknal();
    }
    if (wybierz(&w) != 0)
        return; /* not back yet */
    nr = w.karta;
    if (w.karta == ma.karta && w.znak != ma.znak)
        co = "wróciła";
    else if (w.usb && w.karta != ma.karta)
        co = "z USB gra i nagrywa";
    else if (w.urz == 0 && ma.urz != 0 && !ma.usb)
        co = "z wyjściem analogowym pojawiła się później";
    else if (w.karta != ma.karta && dzwiek_znak_karty(ma.karta) != ma.znak)
        co = "zastępuje kartę, której już nie ma";
    else if (w.mik >= 0 && w.mik != ma.karta && w.mik != ma.mik && w.mik != sam_mikrofon)
        co = "z mikrofonem pojawiła się później", nr = sam_mikrofon = w.mik;
    else if (ma.mik >= 0 && ma.mik != ma.karta && dzwiek_znak_karty(ma.mik) != ma.znak_mik)
        co = "z mikrofonem zniknęła", nr = ma.mik, sam_mikrofon = -1;
    if (co == NULL)
        return;
    k1_log(TAG, "dźwięk: karta %d %s — usługa dźwięku od nowa", nr, co);
    usluga_od_nowa();
}

/* DZWIEK_ODMOWA — taken up once the child that sent the nodes ended (`ma` is then what the service has). */
void dzwiek_karta_odmowa(int wezel)
{
    odmowy |= 1u << wezel;
}

static void obsluz_odmowy(void)
{
    int od_nowa = 0;
    if (odmowy & 1u << K1_DZW_WEZEL_ODTWARZANIE && ma.usb)
        dzwiek_odmowil(K1_DZW_WEZEL_ODTWARZANIE, ma.karta), od_nowa = 1;
    if (odmowy & 1u << K1_DZW_WEZEL_NAGRYWANIE && ma.mik >= 0 && ma.mik_usb)
        dzwiek_odmowil(K1_DZW_WEZEL_NAGRYWANIE, ma.mik), od_nowa = 1;
    odmowy = 0;
    if (od_nowa)
        usluga_od_nowa();
}

/* How many entries of sysfs class sound begin with `przedrostek` and (koniec != 0) end with it — for the log. */
static int ile_wezlow(const char *przedrostek, char koniec)
{
    DIR *d = opendir(SYS "/class/sound");
    struct dirent *e;
    int n = 0;
    while (d != NULL && (e = readdir(d)) != NULL)
        n += strncmp(e->d_name, przedrostek, strlen(przedrostek)) == 0 &&
             (koniec == 0 || e->d_name[strlen(e->d_name) - 1] == koniec);
    if (d != NULL)
        closedir(d);
    return n;
}

static void brak_karty(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_BEZ_KARTY, 0, 0, 0, 0, 0, 0);
    k1_kanal_wyslij(dzwiek_kanal, &k, sizeof k, -1);
    k1_log(TAG, "dźwięk: brak karty dźwiękowej (w jądrze: kart %d, gotowych %d, węzłów odtwarzania %d)",
           ile_wezlow("card", 0), ile_wezlow("controlC", 0), ile_wezlow("pcmC", 'p'));
    bez_karty_wyslano = 1;
}

/* Every pass while the service runs; `zdarzenie`: a kernel event of "sound" came. */
void dzwiek_karta_okresowe(double t, int zdarzenie)
{
    struct wezly w;
    if (zdarzenie)
        nastepne = 0; /* also after the child that works now (its end wakes the loop) */
    if (praca.pid != 0 || czeka_na_nowa)
        return;
    if (odmowy != 0) {
        obsluz_odmowy();
        return;
    }
    if (obudz)
        obsluz_prosbe(t);
    if (praca.pid != 0 || t < nastepne)
        return;
    nastepne = t + (ma.karta < 0 && !bez_karty_wyslano ? SZUKA_S : PATRZ_S);
    if (ma.karta >= 0) {
        inna_karta();
        return;
    }
    if (wybierz(&w) == 0) {
        w.kontrolki = 1;
        if (uruchom_prace(&w) != 0)
            nastepne = t + PONOW_S;
    } else if (!bez_karty_wyslano && koniec_czekania()) {
        brak_karty();
    }
}

/* When the loop has to look again (poll), 0: only on an event. */
double dzwiek_karta_kiedy(double t)
{
    if (dzwiek_kanal < 0 || praca.pid != 0 || czeka_na_nowa)
        return 0;
    if (odmowy != 0)
        return t;
    if (obudz)
        return t + SEN_CO_S;
    return ma.karta < 0 && !bez_karty_wyslano ? (nastepne > 0 ? nastepne : t) : 0;
}
