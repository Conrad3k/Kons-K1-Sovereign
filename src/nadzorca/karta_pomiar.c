/* K1 nadzorca — the graphics card in Zasoby (0.10.10 step 2; the owner's choice of 2026-11-20: a tab "Karta graficzna"
 * with how busy the card is, its clock, the power draw of the card and of the whole laptop). Once a second while Zasoby
 * runs (raport_zasobow), from sysfs, for the card of fast graphics (0.15.5: the one the zones draw with — mierzona();
 * before, the card of the screen — 0.14.8 step 3 — showed 0 % on a laptop whose other card drew):
 *   - an i915 card: the time the card slept (RC6, and RC6p / RC6pp where it has them — k1_karta_sen) — busy = the rest
 *     of the time; its clock now and its highest — each from gt/gt0/ or the card's own file (k1_karta_pomiar.c,
 *     K1_KARTA_PLIKI: Meteor Lake has two parts of the card, 0.10.11 step 3);
 *   - an amdgpu card (0.14.8 step 3, ADR 0077): how busy — 0.25.7: from the time the card worked on K1's requests, the
 *     kernel's count per open file of the card (fdinfo of the brokers' files — praca(), k1_karta_fdinfo); before the
 *     first counting device/gpu_busy_percent or vcn_busy_percent (the busier: one look of the firmware at an instant,
 *     once a second it jumped between 0 and 100 %); the clocks from device/pp_dpm_sclk
 *     (k1_karta_amd_takt); the files of a sleeping card give an error (amdgpu does not wake it) — then unknown;
 *   - RAPL (powercap, CONFIG_INTEL_RAPL): the domain "uncore" of the processor (the card of Intel's laptop processors) —
 *     energy_uj, which wraps at max_energy_range_uj; only root reads it (the kernel: 0400), nadzorca sends 1 s averages.
 *     AMD processors have no "uncore" domain: the card's power is unknown there.
 * Another card (QEMU's, simpledrm) or no RAPL: -1, Zasoby say "unknown".
 * 0.24.2 (the owner's wish of 2026-12-19: "pokazywane są oba GPU, jeśli są dwa"): every graphics card with a PCI device
 * (simpledrm has none), at most K1_ZASOBY_KARTY_MAKS — the measured card first — goes to Zasoby as numbers
 * (ZASOBY_KARTY: vendor, device, revision — Zasoby name it); the others' busy and clocks in ZASOBY_KARTA_INNA (the power
 * draw and the zones belong to the measured card).
 * #123: a graphics card of the PCI bus without a drm node (no driver, or it failed) is on the list too; the list is read
 * again when a card comes or goes (karta_pomiar_odswiez). The state of each card and why it (does not) sleep:
 * ZASOBY_KARTA_STAN (karta_stan.c), to Zasoby and to Ustawienia → Zasilanie. Part of nadzorca. */
#include "nadzorca.h"

#include <dirent.h>
#include <inttypes.h>
#include <libgen.h>

#include "k1_energia.h"
#include "k1_karta_pomiar.h"
#include "k1_rodziny_kart.h"

/* One graphics card Zasoby show (0.24.2: each measured on its own). */
static struct karta_z {
    int nr;           /* N of drm/cardN; -1: on the PCI bus only */
    char sciezka[64]; /* SYS "/class/drm/cardN" of a card that can be measured (K1_POMIAR_*), "" another */
    int fd;           /* that directory, open; -1 none */
    const struct k1_rodzina_kart *rodzina; /* its driver's row of K1_RODZINY_KART (how it is measured) */
    uint16_t producent, urzadzenie;
    uint8_t rewizja;
    uint64_t rc6_0; /* i915: the card's sleep at the last report, ms */
    int jest_rc6;
    char pdev[24];                 /* its PCI address ("0000:03:00.0"), as fdinfo names the card; "" not on PCI */
    struct k1_karta_praca praca;   /* amdgpu: the work on K1's requests at the last report */
    int jest_praca;
    double t0;
} karty[K1_ZASOBY_KARTY_MAKS];
static int n_kart;
static char rapl[96];  /* SYS "/class/powercap/intel-rapl:0:K" whose name is "uncore", "" none */
static uint64_t rapl_zakres;
static int szukano;
static struct k1_komunikat ust_ma[2 * K1_ZASOBY_KARTY_MAKS]; /* what Ustawienia got about each card */

static int liczba(const char *dir, const char *plik, uint64_t *v)
{
    char s[160], b[32], *k;
    ssize_t n;
    if (!dir[0])
        return -1;
    snprintf(s, sizeof s, "%s/%s", dir, plik);
    n = k1_czytaj_plik(AT_FDCWD, s, b, sizeof b - 1);
    if (n <= 0)
        return -1;
    b[n] = '\0';
    *v = strtoull(b, &k, 10);
    return k != b ? 0 : -1;
}

/* A hex number 0..maks of a card's device directory `kat` ("vendor", "device", "revision", "class"); -1: unreadable. */
static long liczba16(const char *kat, const char *plik, long maks)
{
    char s[128], b[16], *k;
    long x;
    snprintf(s, sizeof s, "%s/%s", kat, plik);
    if (energia_czytaj_sys(s, b, sizeof b) != 0)
        return -1;
    x = strtol(b, &k, 16);
    return k != b && x >= 0 && x <= maks ? x : -1;
}

/* The card measured (0.15.5, audit of fast graphics #2): the card of fast graphics, where the zones' work goes
 * (karta_grafiki — the screen's card when the broker knows its family, ADR 0080); else the card of the screen. With
 * two cards Zasoby looked only at the screen's and showed 0 % while the other one drew. */
static int mierzona(void)
{
    int rodzina = 0, r = karta_grafiki(&rodzina), nr = r >= 0 ? karta_nr_dla_render(r) : -1;
    return nr >= 0 ? nr : karta_ekranu_nr;
}

/* The last part of the link `s` ("…/amdgpu" → "amdgpu"), "" when there is none. */
static void koniec_linku(const char *s, char *buf, size_t n)
{
    char cel[160];
    ssize_t r = readlink(s, cel, sizeof cel - 1);
    cel[r > 0 ? r : 0] = '\0';
    snprintf(buf, n, "%s", r > 0 ? basename(cel) : "");
}

/* A card into the list when its ids can be read and there is room: `kat` its device directory. */
static struct karta_z *dodaj_z(const char *kat, int nr)
{
    long v = liczba16(kat, "vendor", 0xffff), d = liczba16(kat, "device", 0xffff), r = liczba16(kat, "revision", 0xff);
    struct karta_z *z = &karty[n_kart];
    if (n_kart >= K1_ZASOBY_KARTY_MAKS || v <= 0 || d < 0)
        return NULL;
    *z = (struct karta_z){ .nr = nr, .fd = -1, .rodzina = k1_rodzina_kart(0), .producent = (uint16_t)v, .urzadzenie = (uint16_t)d,
                           .rewizja = r >= 0 ? (uint8_t)r : 0 };
    n_kart++;
    return z;
}

/* Card N of drm. */
static void dodaj(int nr)
{
    char kat[64], s[96], sterownik[32];
    struct karta_z *z;
    snprintf(kat, sizeof kat, SYS "/class/drm/card%d/device", nr);
    if (nr < 0 || (z = dodaj_z(kat, nr)) == NULL)
        return;
    karta_slot(nr, z->pdev, sizeof z->pdev);
    snprintf(s, sizeof s, "%s/driver", kat);
    koniec_linku(s, sterownik, sizeof sterownik);
    z->rodzina = k1_rodzina_sterownika(sterownik);
    if (z->rodzina->pomiar != K1_POMIAR_BRAK) {
        snprintf(z->sciezka, sizeof z->sciezka, SYS "/class/drm/card%d", nr);
        z->fd = open(z->sciezka, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    }
}

/* The graphics cards of the PCI bus (class 03) drm does not know: without a driver, or it did not start. */
static void dodaj_bez_drm(void)
{
    DIR *d = opendir(SYS "/bus/pci/devices");
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char kat[96];
        struct karta_z *z;
        int i = 0;
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof z->pdev)
            continue;
        while (i < n_kart && strcmp(karty[i].pdev, e->d_name) != 0)
            i++;
        snprintf(kat, sizeof kat, SYS "/bus/pci/devices/%s", e->d_name);
        if (i == n_kart && liczba16(kat, "class", 0xffffff) >> 16 == 0x03 && (z = dodaj_z(kat, -1)) != NULL)
            snprintf(z->pdev, sizeof z->pdev, "%s", e->d_name);
    }
    if (d != NULL)
        closedir(d);
}

static void lista(void)
{
    int m = mierzona();
    n_kart = 0;
    dodaj(m);
    for (int nr = 0; nr < 16; nr++) /* the other cards in drm's order (card0, card1 …) */
        if (nr != m)
            dodaj(nr);
    dodaj_bez_drm();
}

static void loguj_liste(void)
{
    for (int i = 0; i < n_kart; i++) {
        const struct karta_z *z = &karty[i];
        char wezel[16] = "PCI", opis[40] = "";
        if (z->nr >= 0)
            snprintf(wezel, sizeof wezel, "card%d", z->nr);
        if (z->rodzina->nr != 0 || z->nr < 0)
            snprintf(opis, sizeof opis, " (%s)", z->nr < 0 ? "bez węzła drm" : z->rodzina->sterownik);
        k1_log(TAG, "zasoby: karta graficzna %d — %s %04x:%04x rew. %02x%s", i, wezel, (unsigned)z->producent,
               (unsigned)z->urzadzenie, (unsigned)z->rewizja, opis);
    }
    k1_log(TAG, "zasoby: kart graficznych %d; pobór mocy karty: %s", n_kart, rapl[0] ? "RAPL uncore" : "nieznany (brak RAPL)");
}

static void znajdz(void)
{
    char s[128];
    if (szukano++)
        return;
    lista();
    for (int i = 0; i < 8 && !rapl[0]; i++) {
        char nazwa[16] = "";
        ssize_t n;
        snprintf(s, sizeof s, SYS "/class/powercap/intel-rapl:0:%d/name", i);
        n = k1_czytaj_plik(AT_FDCWD, s, nazwa, sizeof nazwa - 1);
        if (n > 0 && strncmp(nazwa, "uncore", 6) == 0)
            snprintf(rapl, sizeof rapl, SYS "/class/powercap/intel-rapl:0:%d", i);
    }
    if (rapl[0] && liczba(rapl, "max_energy_range_uj", &rapl_zakres) != 0)
        rapl_zakres = 0;
    loguj_liste();
}

/* A graphics card came or went (uevent.c): the list again — the measurements of a card that stayed go on. */
void karta_pomiar_odswiez(void)
{
    struct karta_z stare[K1_ZASOBY_KARTY_MAKS];
    int n_starych = n_kart, zmiana;
    if (!szukano)
        return; /* nobody asked yet: the first question finds them all */
    memcpy(stare, karty, sizeof stare);
    lista();
    zmiana = n_kart != n_starych;
    for (int i = 0; i < n_kart; i++)
        for (int j = 0; j < n_starych; j++)
            if (karty[i].pdev[0] && strcmp(karty[i].pdev, stare[j].pdev) == 0 && karty[i].nr == stare[j].nr &&
                karty[i].rodzina == stare[j].rodzina && (karty[i].fd >= 0) == (stare[j].fd >= 0)) {
                int fd = karty[i].fd;
                karty[i] = stare[j]; /* the counters of the last report go on; its file too */
                stare[j].fd = fd;
                zmiana |= i != j;
                stare[j].pdev[0] = '\0';
                break;
            }
    for (int j = 0; j < n_starych; j++) {
        zmiana |= stare[j].pdev[0] != '\0';
        if (stare[j].fd >= 0)
            close(stare[j].fd);
    }
    if (zmiana)
        loguj_liste();
}

int karta_pomiar_ile(void)
{
    znajdz();
    return n_kart;
}

int karta_pomiar_znany_producent(void)
{
    znajdz();
    for (int i = 0; i < n_kart; i++)
        if (k1_producent_kart(karty[i].producent))
            return 1;
    return 0;
}

int karta_pomiar_stan(int i)
{
    int powod, control_on;
    znajdz();
    return i >= 0 && i < n_kart && karty[i].pdev[0] ? karta_stan(karty[i].pdev, 0, &powod, &control_on)
                                                    : K1_KARTA_STAN_NIEZNANY;
}

/* ZASOBY_KARTY and ZASOBY_KARTA_STAN of card i into k[0], k[1]. */
static void komunikaty_karty(int i, struct k1_komunikat k[2])
{
    struct karta_z *z = &karty[i];
    int sesje = 0, powod = K1_KARTA_POW_NIEZNANY, control_on = 0, stan = K1_KARTA_STAN_NIEZNANY;
    for (int nr = 1; i == 0 && nr <= K1_STREFY_MAKS; nr++) /* the zones draw with the measured card */
        sesje |= posrednik_dziala(nr);
    if (z->pdev[0])
        stan = karta_stan(z->pdev, sesje, &powod, &control_on);
    k[0] = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTY, 0, i, z->producent, z->urzadzenie, z->rewizja, n_kart);
    k[1] = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA_STAN, 0, i, stan, powod, control_on, 0);
}

/* ZASOBY_KARTY of card i alone (komputer.c). */
struct k1_komunikat karta_pomiar_opis(int i)
{
    struct k1_komunikat k[2];
    komunikaty_karty(i, k);
    return k[0];
}

/* The cards and their states to Ustawienia (`od_nowa`: a new channel), only what changed; -1: the channel is full. */
int karta_pomiar_dla_ustawien(int kanal, int od_nowa)
{
    znajdz();
    if (od_nowa)
        memset(ust_ma, 0, sizeof ust_ma);
    for (int i = 0; i < n_kart; i++) {
        struct k1_komunikat k[2];
        komunikaty_karty(i, k);
        for (int j = 0; j < 2; j++) {
            if (memcmp(&k[j], &ust_ma[2 * i + j], sizeof k[j]) == 0)
                continue;
            if (k1_kanal_wyslij(kanal, &k[j], sizeof k[j], -1) != 0)
                return -1;
            ust_ma[2 * i + j] = k[j];
        }
    }
    return 0;
}

/* An amdgpu card: how busy (‰) and its clocks; -1 / UINT64_MAX each that is unknown (a sleeping card: the read fails). */
static void karta_amd(const struct karta_z *z, int32_t *obciazenie, uint64_t *akt, uint64_t *rp0)
{
    char b[512];
    uint64_t proc;
    ssize_t n;
    if (k1_karta_uspiona(z->fd))
        return;
    if (liczba(z->sciezka, "device/gpu_busy_percent", &proc) == 0 && proc <= 100)
        *obciazenie = (int32_t)proc * 10;
    /* 0.25.6: gpu_busy_percent is the 3D part alone — a film decoded by the card (VCN) left it near 0 %. Where the
     * driver gives the video part too (APUs like Rembrandt: vcn_busy_percent), the busier of the two, as Windows does. */
    if (liczba(z->sciezka, "device/vcn_busy_percent", &proc) == 0 && proc <= 100 && (int32_t)proc * 10 > *obciazenie)
        *obciazenie = (int32_t)proc * 10;
    n = z->fd >= 0 ? k1_czytaj_plik(z->fd, "device/pp_dpm_sclk", b, sizeof b - 1) : -1;
    if (n > 0) {
        b[n] = '\0';
        if (k1_karta_amd_takt(b, akt, rp0) != 0)
            *akt = *rp0 = UINT64_MAX;
    }
}

/* 0.25.7: the work of card `pdev` on K1's requests now — every open file of the card in the zones' brokers (the only
 * processes that give the card work: the screen shows its buffers, the zones draw through their brokers). 0, or -1 (a
 * broker's files not readable). */
#define PRACA_MAKS_S 5.0 /* a longer gap between two reports (Zasoby were closed): the firmware's look once */
static int praca(const char *pdev, struct k1_karta_praca *p)
{
    char s[96], b[2048];
    p->n = 0;
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++) {
        struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
        struct dirent *e;
        DIR *d;
        int dfd;
        if (u == NULL || u->pid <= 0)
            continue;
        snprintf(s, sizeof s, "/rdzen/jadro/proc/%d/fdinfo", (int)u->pid);
        if ((d = opendir(s)) == NULL) {
            static int zgloszono;
            if (!zgloszono++)
                k1_log(TAG, "zasoby: praca karty z plików pośrednika: %s", strerror(errno));
            return -1;
        }
        dfd = dirfd(d);
        while ((e = readdir(d)) != NULL) {
            ssize_t n = e->d_name[0] != '.' ? k1_czytaj_plik(dfd, e->d_name, b, sizeof b - 1) : -1;
            if (n > 0) {
                b[n] = '\0';
                k1_karta_fdinfo(b, pdev, p);
            }
        }
        closedir(d);
    }
    return 0;
}

/* May the amdgpu card be asked for its clocks. Each such read puts the card's sleep off by 5 s (the driver counts it as
 * use: pm_runtime_put_autosuspend), so a question every second never let the second card fall asleep while Zasoby were
 * open. The card of the screen is awake anyway; another one only when it worked since the last report. */
static int wolno_pytac(const struct karta_z *z, int32_t z_pracy)
{
    return z->nr == karta_ekranu_nr || energia_gpu_sen() == K1_GPU_SEN_AKTYWNA || z_pracy > 0;
}

/* Card `z` now: how busy ‰ and its clocks MHz, -1 each unknown (an i915 card: from its sleep since the last report). */
static void zmierz(struct karta_z *z, double t, int32_t *obciazenie, int32_t *akt_mhz, int32_t *rp0_mhz)
{
    uint64_t rc6 = 0, akt = UINT64_MAX, rp0 = UINT64_MAX;
    int ma_rc6 = 0;
    *obciazenie = -1;
    if (z->rodzina->pomiar == K1_POMIAR_PRACA) {
        static struct k1_karta_praca p;
        int ma = z->pdev[0] && praca(z->pdev, &p) == 0;
        int32_t z_pracy = ma && z->jest_praca && t - z->t0 <= PRACA_MAKS_S ? k1_karta_obciazenie_pracy(&z->praca, &p, t - z->t0) : -1;
        if (wolno_pytac(z, z_pracy))
            karta_amd(z, obciazenie, &akt, &rp0);
        if (z_pracy >= 0) /* else the firmware's look, once */
            *obciazenie = z_pracy;
        if (ma)
            z->praca = p;
        z->jest_praca = ma;
    } else if (z->fd >= 0) {
        ma_rc6 = k1_karta_sen(z->fd, &rc6) == 0; /* 0.25.6: with RC6p and RC6pp — the X230 read 100 % */
        if (ma_rc6 && z->jest_rc6)
            *obciazenie = k1_karta_obciazenie(z->rc6_0, rc6, t - z->t0);
        if (k1_karta_czytaj(z->fd, K1_KARTA_TAKT, &akt) != 0)
            akt = UINT64_MAX;
        if (k1_karta_czytaj(z->fd, K1_KARTA_TAKT_NAJW, &rp0) != 0)
            rp0 = UINT64_MAX;
    }
    z->rc6_0 = rc6, z->jest_rc6 = ma_rc6, z->t0 = t;
    *akt_mhz = akt > K1_KARTA_MHZ_MAKS ? -1 : (int32_t)akt;
    *rp0_mhz = rp0 > K1_KARTA_MHZ_MAKS ? -1 : (int32_t)rp0;
}

/* 0.25.5 (the owner 2026-12-20: "wciąż nie wiadomo, czy ta akceleracja działa"): what each session with fast graphics
 * really draws with — STREFA_KARTA from its VMM after every measurement of its compositor (10 s). Zasoby show the last
 * one; a change of kind goes to the log, so the report on a pendrive has it. */
#define KARTA_STARE_S 25.0 /* no measurement for longer: the window draws nothing (the compositor says only changes) */
enum { RYSUJE_NIC_NIE_WIEMY, RYSUJE_KARTA, RYSUJE_PROCESOR, RYSUJE_NIC };
static struct {
    struct k1_komunikat k; /* the last measurement */
    double t;              /* when; 0: none in this life of the zone */
    int rodzaj;            /* RYSUJE_*, the last one in the log */
} w_strefie[K1_STREFY_MAKS + 1];

static int rodzaj_pomiaru(const struct k1_komunikat *k)
{
    if (!(k->e & K1_STREFA_KARTA_FL_MOST) || (k->e & K1_STREFA_KARTA_FL_PADL))
        return RYSUJE_PROCESOR;
    if (k->a > 0 || k->b > 0)
        return RYSUJE_KARTA;
    return k->c == 0 && k->d == 0 ? RYSUJE_NIC : RYSUJE_PROCESOR;
}

void strefa_karta_start(int nr)
{
    memset(&w_strefie[nr], 0, sizeof w_strefie[nr]);
}

void strefa_karta(int nr, const struct k1_komunikat *k)
{
    static const char *const opis[] = { "", "kartą", "procesorem", "nic (okno stoi)" };
    int r = rodzaj_pomiaru(k);
    if (r != w_strefie[nr].rodzaj) /* numbers only; at most one line per 10 s of a zone */
        k1_log(TAG, "strefa %d: szybka grafika — rysuje %s; w 10 s: zgłoszenia karty %d, filmy kartą %d, bufory karty %d, "
                    "pamięci %d%s%s", nr, opis[r], k->a, k->b, k->c, k->d,
               (k->e & K1_STREFA_KARTA_FL_MOST) ? "" : "; bez mostu", (k->e & K1_STREFA_KARTA_FL_PADL) ? "; pośrednik zakończony" : "");
    w_strefie[nr].k = *k, w_strefie[nr].t = k1_teraz(), w_strefie[nr].rodzaj = r;
}

/* STREFA_KARTA to Zasoby for every zone with a window, its VMM running and fast graphics on in its session: the last
 * measurement, or none yet (FL_STARE; FL_MOST while its broker runs) — before ZASOBY_KARTA, which closes the second. */
static void raport_stref(int kanal, double t)
{
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++) {
        const struct k1_strefa_opis *z = k1_strefa(nr);
        struct usluga *u = z != NULL ? usluga_profilu(z->profil) : NULL;
        struct k1_komunikat k;
        if (z == NULL || !z->okno || u == NULL || u->pid <= 0 || (w_strefie[nr].t == 0 && !sesja_grafika(nr)))
            continue;
        if (w_strefie[nr].t == 0)
            k = k1_komunikat_nowy(K1_KOM_STREFA_KARTA, (uint32_t)nr, 0, 0, 0, 0,
                                  K1_STREFA_KARTA_FL_STARE | (posrednik_dziala(nr) ? K1_STREFA_KARTA_FL_MOST : 0));
        else {
            k = w_strefie[nr].k;
            k.obiekt = (uint32_t)nr;
            if (t - w_strefie[nr].t > KARTA_STARE_S)
                k.e |= K1_STREFA_KARTA_FL_STARE;
        }
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
    }
}

/* ZASOBY_KARTY and ZASOBY_KARTA_STAN for every card, ZASOBY_KARTA (the measured card, with the power draw and the zones) and
 * ZASOBY_KARTA_INNA (the others) to Zasoby (its channel `kanal`). */
void raport_karty(int kanal)
{
    static uint64_t e_0;
    static int jest_e;
    static double te0;
    uint64_t e = 0;
    double t = k1_teraz();
    int32_t obciazenie = -1, akt = -1, rp0 = -1, moc = -1, strefy = 0;
    int ma_e;
    struct k1_komunikat k;
    znajdz();
    for (int i = 0; i < n_kart; i++) {
        struct k1_komunikat kk[2];
        komunikaty_karty(i, kk);
        k1_kanal_wyslij(kanal, &kk[0], sizeof kk[0], -1);
        k1_kanal_wyslij(kanal, &kk[1], sizeof kk[1], -1);
    }
    for (int i = 1; i < n_kart; i++) {
        zmierz(&karty[i], t, &obciazenie, &akt, &rp0);
        k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA_INNA, 0, i, obciazenie, akt, rp0, 0);
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
    }
    obciazenie = akt = rp0 = -1;
    if (n_kart > 0)
        zmierz(&karty[0], t, &obciazenie, &akt, &rp0);
    ma_e = liczba(rapl, "energy_uj", &e) == 0;
    if (ma_e && jest_e)
        moc = k1_karta_moc_mw(e_0, e, rapl_zakres, t - te0);
    e_0 = e, jest_e = ma_e, te0 = t;
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (posrednik_dziala(nr))
            strefy |= 1 << (nr - 1);
    raport_stref(kanal, t);
    k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA, 0, obciazenie, akt, rp0, moc, strefy);
    k1_kanal_wyslij(kanal, &k, sizeof k, -1);
}
