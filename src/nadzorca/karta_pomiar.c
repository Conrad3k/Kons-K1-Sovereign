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
 * draw and the zones belong to the measured card). Part of nadzorca. */
#include "nadzorca.h"

#include <dirent.h>
#include <inttypes.h>
#include <libgen.h>

#include "k1_karta_pomiar.h"

/* One graphics card Zasoby show (0.24.2: each measured on its own). */
static struct karta_z {
    int nr;           /* N of drm/cardN */
    char sciezka[64]; /* SYS "/class/drm/cardN" of an i915 or amdgpu card (what can be measured), "" another */
    int fd;           /* that directory, open; -1 none */
    int amd;          /* it is an amdgpu card */
    uint16_t producent, urzadzenie;
    uint8_t rewizja;
    uint64_t rc6_0; /* i915: the card's sleep at the last report, ms */
    int jest_rc6;
    char pdev[16];                 /* amdgpu: its PCI address ("0000:03:00.0"), as fdinfo names the card */
    struct k1_karta_praca praca;   /* amdgpu: the work on K1's requests at the last report */
    int jest_praca;
    double t0;
} karty[K1_ZASOBY_KARTY_MAKS];
static int n_kart;
static char rapl[96];  /* SYS "/class/powercap/intel-rapl:0:K" whose name is "uncore", "" none */
static uint64_t rapl_zakres;
static int szukano;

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

/* A hex number 0..0xffff of the card's device directory ("vendor", "device", "revision"); -1 when unreadable. */
static long liczba16(int nr, const char *plik)
{
    char s[96], b[16], *k;
    ssize_t n;
    long x;
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device/%s", nr, plik);
    n = k1_czytaj_plik(AT_FDCWD, s, b, sizeof b - 1);
    if (n <= 0)
        return -1;
    b[n] = '\0';
    x = strtol(b, &k, 16);
    return k != b && x >= 0 && x <= 0xffff ? x : -1;
}

/* The card measured (0.15.5, audit of fast graphics #2): the card of fast graphics, where the zones' work goes
 * (karta_grafiki — the screen's card when the broker knows its family, ADR 0080); else the card of the screen. With
 * two cards Zasoby looked only at the screen's and showed 0 % while the other one drew. */
static int mierzona(void)
{
    int rodzina = 0, r = karta_grafiki(&rodzina), nr = r >= 0 ? karta_nr_dla_render(r) : -1;
    return nr >= 0 ? nr : karta_ekranu_nr;
}

/* Card N into the list when it is a PCI device (its vendor readable) and the list has room. */
static void dodaj(int nr)
{
    char s[128], cel[128];
    long v = nr >= 0 ? liczba16(nr, "vendor") : -1, d = nr >= 0 ? liczba16(nr, "device") : -1,
         r = nr >= 0 ? liczba16(nr, "revision") : -1;
    struct karta_z *z = &karty[n_kart];
    ssize_t n;
    if (n_kart >= K1_ZASOBY_KARTY_MAKS || v <= 0 || d < 0)
        return;
    *z = (struct karta_z){ .nr = nr, .fd = -1, .producent = (uint16_t)v, .urzadzenie = (uint16_t)d,
                           .rewizja = r >= 0 && r <= 0xff ? (uint8_t)r : 0 };
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device/driver", nr);
    n = readlink(s, cel, sizeof cel - 1);
    if (n > 0) {
        cel[n] = '\0';
        z->amd = strcmp(basename(cel), "amdgpu") == 0;
        snprintf(s, sizeof s, SYS "/class/drm/card%d/device", nr);
        n = readlink(s, cel, sizeof cel - 1);
        if (n > 0 && (cel[n] = '\0', strlen(basename(cel)) < sizeof z->pdev))
            snprintf(z->pdev, sizeof z->pdev, "%s", basename(cel));
        if (z->amd || strcmp(basename(cel), "i915") == 0)
            snprintf(z->sciezka, sizeof z->sciezka, SYS "/class/drm/card%d", nr);
    }
    if (z->sciezka[0])
        z->fd = open(z->sciezka, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    n_kart++;
    k1_log(TAG, "zasoby: karta graficzna %d — card%d %04x:%04x rew. %02x%s", n_kart - 1, nr, (unsigned)z->producent,
           (unsigned)z->urzadzenie, (unsigned)z->rewizja, z->sciezka[0] ? (z->amd ? " (amdgpu)" : " (i915)") : "");
}

static void znajdz(void)
{
    char s[128];
    int m = mierzona();
    szukano = 1;
    dodaj(m);
    for (int nr = 0; nr < 16; nr++) /* the other cards in drm's order (card0, card1 …) */
        if (nr != m)
            dodaj(nr);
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
    k1_log(TAG, "zasoby: kart graficznych %d; pobór mocy karty: %s", n_kart, rapl[0] ? "RAPL uncore" : "nieznany (brak RAPL)");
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

/* Card `z` now: how busy ‰ and its clocks MHz, -1 each unknown (an i915 card: from its sleep since the last report). */
static void zmierz(struct karta_z *z, double t, int32_t *obciazenie, int32_t *akt_mhz, int32_t *rp0_mhz)
{
    uint64_t rc6 = 0, akt = UINT64_MAX, rp0 = UINT64_MAX;
    int ma_rc6 = 0;
    *obciazenie = -1;
    if (z->amd) {
        static struct k1_karta_praca p;
        int ma = z->pdev[0] && praca(z->pdev, &p) == 0;
        karta_amd(z, obciazenie, &akt, &rp0);
        if (ma && z->jest_praca && t - z->t0 <= PRACA_MAKS_S) /* else the firmware's look, once */
            *obciazenie = k1_karta_obciazenie_pracy(&z->praca, &p, t - z->t0);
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

/* ZASOBY_KARTY for every card, ZASOBY_KARTA (the measured card, with the power draw and the zones) and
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
    if (!szukano)
        znajdz();
    for (int i = 0; i < n_kart; i++) {
        k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTY, 0, i, karty[i].producent, karty[i].urzadzenie, karty[i].rewizja, n_kart);
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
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
