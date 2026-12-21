/* K1 nadzorca — the graphics card in Zasoby (0.10.10 step 2; 0.24.2: all GPUs; 0.25.12: also sleeping or unbound PCI
 * GPUs with power state and reason, and i915 driver check fixed). Part of nadzorca. */
#include "nadzorca.h"

#include <dirent.h>
#include <inttypes.h>
#include <libgen.h>

#include "k1_energia.h"
#include "k1_karta_pomiar.h"

#define PCI_URZADZENIA SYS "/bus/pci/devices"

/* One graphics card Zasoby and Ustawienia show (each measured/classified on its own). */
static struct karta_z {
    int nr;           /* N of drm/cardN, or -1 if PCI card has no DRM node (unbound/disabled) */
    char sciezka[64]; /* SYS "/class/drm/cardN" of an i915 or amdgpu card (what can be measured), "" another */
    int fd;           /* that directory, open; -1 none */
    int amd;          /* it is an amdgpu card */
    int ma_sterownik; /* PCI device/driver link exists */
    int stan;         /* K1_KARTA_STAN_* */
    int powod;        /* K1_KARTA_POW_* */
    int control_on;   /* 1 when power/control is "on" */
    uint16_t producent, urzadzenie;
    uint8_t rewizja;
    uint64_t rc6_0; /* i915: the card's sleep at the last report, ms */
    int jest_rc6;
    char pdev[24];                 /* PCI slot ("0000:03:00.0") */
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

static long liczba16_kat(const char *kat, const char *plik)
{
    char s[160], b[24], *k;
    ssize_t n;
    long x;
    snprintf(s, sizeof s, "%s/%s", kat, plik);
    n = k1_czytaj_plik(AT_FDCWD, s, b, sizeof b - 1);
    if (n <= 0)
        return -1;
    b[n] = '\0';
    x = strtol(b, &k, 16);
    return k != b && x >= 0 && x <= 0xffffff ? x : -1;
}

static long liczba16(int nr, const char *plik)
{
    char kat[96];
    snprintf(kat, sizeof kat, SYS "/class/drm/card%d/device", nr);
    return liczba16_kat(kat, plik);
}

/* The card measured (0.15.5): the card of fast graphics (karta_grafiki); else the card of the screen. */
static int mierzona(void)
{
    int rodzina = 0, r = karta_grafiki(&rodzina), nr = r >= 0 ? karta_nr_dla_render(r) : -1;
    return nr >= 0 ? nr : karta_ekranu_nr;
}

static int ma_slot(const char *slot)
{
    for (int i = 0; i < n_kart; i++)
        if (slot[0] && strcmp(karty[i].pdev, slot) == 0)
            return 1;
    return 0;
}

static void loguj_karte(int i)
{
    const struct karta_z *z = &karty[i];
    if (z->nr >= 0)
        k1_log(TAG, "zasoby: karta graficzna %d — card%d %04x:%04x rew. %02x%s", i, z->nr,
               (unsigned)z->producent, (unsigned)z->urzadzenie, (unsigned)z->rewizja,
               z->sciezka[0] ? (z->amd ? " (amdgpu)" : " (i915)") : "");
    else
        k1_log(TAG, "zasoby: karta graficzna %d — PCI %s %04x:%04x rew. %02x%s", i, z->pdev,
               (unsigned)z->producent, (unsigned)z->urzadzenie, (unsigned)z->rewizja,
               z->ma_sterownik ? " (bez DRM)" : " (bez sterownika)");
}

/* Card N into the list when it is a PCI device (its vendor readable) and the list has room. */
static void dodaj_drm(int nr, int cicho)
{
    char s[128], cel[128], ster[32] = "";
    long v = nr >= 0 ? liczba16(nr, "vendor") : -1, d = nr >= 0 ? liczba16(nr, "device") : -1,
         r = nr >= 0 ? liczba16(nr, "revision") : -1;
    struct karta_z *z = &karty[n_kart];
    ssize_t n;
    if (n_kart >= K1_ZASOBY_KARTY_MAKS || v <= 0 || v > 0xffff || d < 0 || d > 0xffff)
        return;
    *z = (struct karta_z){ .nr = nr, .fd = -1, .producent = (uint16_t)v, .urzadzenie = (uint16_t)d,
                           .rewizja = r >= 0 && r <= 0xff ? (uint8_t)r : 0 };
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device/driver", nr);
    n = readlink(s, cel, sizeof cel - 1);
    if (n > 0) {
        cel[n] = '\0';
        z->ma_sterownik = 1;
        snprintf(ster, sizeof ster, "%s", basename(cel));
        z->amd = strcmp(ster, "amdgpu") == 0;
        if (z->amd || strcmp(ster, "i915") == 0)
            snprintf(z->sciezka, sizeof z->sciezka, SYS "/class/drm/card%d", nr);
    }
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device", nr);
    n = readlink(s, cel, sizeof cel - 1);
    if (n > 0) {
        cel[n] = '\0';
        snprintf(z->pdev, sizeof z->pdev, "%s", basename(cel));
    }
    if (z->sciezka[0])
        z->fd = open(z->sciezka, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    n_kart++;
    if (!cicho)
        loguj_karte(n_kart - 1);
}

/* Any PCI GPU (class 0x03xxxx) not yet listed from DRM — e.g. unbound or disabled cards. */
static void dodaj_pci_bez_drm(int cicho)
{
    DIR *d = opendir(PCI_URZADZENIA);
    struct dirent *de;
    if (d == NULL)
        return;
    while (n_kart < K1_ZASOBY_KARTY_MAKS && (de = readdir(d)) != NULL) {
        char kat[160], drv[192];
        struct stat st;
        long klasa, v, dev, r;
        struct karta_z *z;
        if (de->d_name[0] == '.' || strlen(de->d_name) >= sizeof z->pdev || ma_slot(de->d_name))
            continue;
        snprintf(kat, sizeof kat, PCI_URZADZENIA "/%s", de->d_name);
        klasa = liczba16_kat(kat, "class");
        if (klasa < 0 || (klasa >> 16) != 0x03)
            continue;
        v = liczba16_kat(kat, "vendor");
        dev = liczba16_kat(kat, "device");
        r = liczba16_kat(kat, "revision");
        if (v <= 0 || v > 0xffff || dev < 0 || dev > 0xffff)
            continue;
        z = &karty[n_kart];
        *z = (struct karta_z){ .nr = -1, .fd = -1, .producent = (uint16_t)v, .urzadzenie = (uint16_t)dev,
                               .rewizja = r >= 0 && r <= 0xff ? (uint8_t)r : 0 };
        snprintf(z->pdev, sizeof z->pdev, "%s", de->d_name);
        snprintf(drv, sizeof drv, "%s/driver", kat);
        z->ma_sterownik = lstat(drv, &st) == 0;
        n_kart++;
        if (!cicho)
            loguj_karte(n_kart - 1);
    }
    closedir(d);
}

static void znajdz_rapl(void)
{
    char s[128];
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
}

static void znajdz(int cicho)
{
    int m = mierzona();
    szukano = 1;
    dodaj_drm(m, cicho);
    for (int nr = 0; nr < 16; nr++) /* the other cards in drm's order (card0, card1 …) */
        if (nr != m)
            dodaj_drm(nr, cicho);
    dodaj_pci_bez_drm(cicho);
    if (!rapl[0])
        znajdz_rapl();
    if (!cicho)
        k1_log(TAG, "zasoby: kart graficznych %d; pobór mocy karty: %s", n_kart,
               rapl[0] ? "RAPL uncore" : "nieznany (brak RAPL)");
}

void karta_pomiar_odswiez(void)
{
    struct karta_z stare[K1_ZASOBY_KARTY_MAKS];
    int n_stare = n_kart, zmieniono = 0;
    if (!szukano) {
        znajdz(0);
        return;
    }
    memcpy(stare, karty, sizeof stare);
    for (int i = 0; i < n_kart; i++)
        if (karty[i].fd >= 0)
            close(karty[i].fd);
    memset(karty, 0, sizeof karty);
    n_kart = 0;
    znajdz(1);
    if (n_kart != n_stare)
        zmieniono = 1;
    for (int i = 0; !zmieniono && i < n_kart; i++) {
        if (stare[i].nr != karty[i].nr || stare[i].producent != karty[i].producent ||
            stare[i].urzadzenie != karty[i].urzadzenie || stare[i].ma_sterownik != karty[i].ma_sterownik ||
            strcmp(stare[i].pdev, karty[i].pdev) != 0)
            zmieniono = 1;
    }
    if (zmieniono) {
        for (int i = 0; i < n_kart; i++)
            loguj_karte(i);
        k1_log(TAG, "zasoby: kart graficznych %d; pobór mocy karty: %s", n_kart,
               rapl[0] ? "RAPL uncore" : "nieznany (brak RAPL)");
    } else {
        for (int i = 0; i < n_kart; i++) {
            karty[i].rc6_0 = stare[i].rc6_0;
            karty[i].jest_rc6 = stare[i].jest_rc6;
            karty[i].praca = stare[i].praca;
            karty[i].jest_praca = stare[i].jest_praca;
            karty[i].t0 = stare[i].t0;
        }
    }
}

/* Reads cached PCI power attributes without waking a D3cold-suspended card. */
static void odczytaj_stan_karty(struct karta_z *z, int idx, int strefy_aktywne)
{
    char p[160], pstate[24] = "", rstat[24] = "", ctrl[16] = "";
    ssize_t n;
    if (z->pdev[0]) {
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power_state", z->pdev);
        if ((n = k1_czytaj_plik(AT_FDCWD, p, pstate, sizeof pstate - 1)) > 0)
            pstate[n] = '\0';
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/runtime_status", z->pdev);
        if ((n = k1_czytaj_plik(AT_FDCWD, p, rstat, sizeof rstat - 1)) > 0)
            rstat[n] = '\0';
        snprintf(p, sizeof p, PCI_URZADZENIA "/%s/power/control", z->pdev);
        if ((n = k1_czytaj_plik(AT_FDCWD, p, ctrl, sizeof ctrl - 1)) > 0)
            ctrl[n] = '\0';
    }
    z->control_on = strncmp(ctrl, "on", 2) == 0;
    z->stan = k1_energia_karta_stan_z_sysfs(pstate, rstat, z->ma_sterownik);
    if (!z->ma_sterownik)
        z->powod = K1_KARTA_POW_BRAK_STER;
    else if (z->stan == K1_KARTA_STAN_D3HOT || z->stan == K1_KARTA_STAN_D3COLD)
        z->powod = K1_KARTA_POW_OSZCZEDZANIE;
    else if (z->nr >= 0 && z->nr == karta_ekranu_nr)
        z->powod = K1_KARTA_POW_EKRAN;
    else if (idx == 0 && strefy_aktywne != 0)
        z->powod = K1_KARTA_POW_SESJE;
    else if (z->control_on && energia_gpu_sen() == K1_GPU_SEN_AKTYWNA)
        z->powod = K1_KARTA_POW_PLAN;
    else if (z->stan == K1_KARTA_STAN_AKTYWNA && idx == 0)
        z->powod = K1_KARTA_POW_SESJE;
    else
        z->powod = K1_KARTA_POW_NIEZNANY;
}

int karta_pomiar_ile(void)
{
    if (!szukano)
        znajdz(0);
    return n_kart;
}

int karta_pomiar_jest_ekranem_slot(const char *slot)
{
    char s[96], cel[128];
    ssize_t n;
    if (slot == NULL || !slot[0] || karta_ekranu_nr < 0)
        return 0;
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device", karta_ekranu_nr);
    n = readlink(s, cel, sizeof cel - 1);
    if (n <= 0)
        return 0;
    cel[n] = '\0';
    return strcmp(basename(cel), slot) == 0;
}

void karta_pomiar_dla_ustawien(int kanal)
{
    int strefy = 0;
    if (!szukano)
        znajdz(0);
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (posrednik_dziala(nr))
            strefy |= 1 << (nr - 1);
    for (int i = 0; i < n_kart; i++) {
        struct k1_komunikat k;
        odczytaj_stan_karty(&karty[i], i, strefy);
        k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTY, 0, i, karty[i].producent, karty[i].urzadzenie, karty[i].rewizja, n_kart);
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
        k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA_STAN, 0, i, karty[i].stan, karty[i].powod, karty[i].control_on, 0);
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
    }
}

/* An amdgpu card: how busy (‰) and its clocks; -1 / UINT64_MAX each that is unknown (a sleeping card: skipped). */
static void karta_amd(const struct karta_z *z, int32_t *obciazenie, uint64_t *akt, uint64_t *rp0)
{
    char b[512];
    uint64_t proc;
    ssize_t n;
    if (z->fd < 0 || k1_karta_uspiona(z->fd))
        return;
    if (liczba(z->sciezka, "device/gpu_busy_percent", &proc) == 0 && proc <= 100)
        *obciazenie = (int32_t)proc * 10;
    if (liczba(z->sciezka, "device/vcn_busy_percent", &proc) == 0 && proc <= 100 && (int32_t)proc * 10 > *obciazenie)
        *obciazenie = (int32_t)proc * 10;
    n = k1_czytaj_plik(z->fd, "device/pp_dpm_sclk", b, sizeof b - 1);
    if (n > 0) {
        b[n] = '\0';
        if (k1_karta_amd_takt(b, akt, rp0) != 0)
            *akt = *rp0 = UINT64_MAX;
    }
}

#define PRACA_MAKS_S 5.0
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

static void zmierz(struct karta_z *z, double t, int32_t *obciazenie, int32_t *akt_mhz, int32_t *rp0_mhz)
{
    uint64_t rc6 = 0, akt = UINT64_MAX, rp0 = UINT64_MAX;
    int ma_rc6 = 0;
    *obciazenie = -1;
    if (z->amd && z->fd >= 0) {
        static struct k1_karta_praca p;
        int ma = z->pdev[0] && praca(z->pdev, &p) == 0;
        karta_amd(z, obciazenie, &akt, &rp0);
        if (ma && z->jest_praca && t - z->t0 <= PRACA_MAKS_S)
            *obciazenie = k1_karta_obciazenie_pracy(&z->praca, &p, t - z->t0);
        if (ma)
            z->praca = p;
        z->jest_praca = ma;
    } else if (z->fd >= 0) {
        ma_rc6 = k1_karta_sen(z->fd, &rc6) == 0;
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

#define KARTA_STARE_S 25.0
enum { RYSUJE_NIC_NIE_WIEMY, RYSUJE_KARTA, RYSUJE_PROCESOR, RYSUJE_NIC };
static struct {
    struct k1_komunikat k;
    double t;
    int rodzaj;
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
    if (r != w_strefie[nr].rodzaj)
        k1_log(TAG, "strefa %d: szybka grafika — rysuje %s; w 10 s: zgłoszenia karty %d, filmy kartą %d, bufory karty %d, "
                    "pamięci %d%s%s", nr, opis[r], k->a, k->b, k->c, k->d,
               (k->e & K1_STREFA_KARTA_FL_MOST) ? "" : "; bez mostu", (k->e & K1_STREFA_KARTA_FL_PADL) ? "; pośrednik zakończony" : "");
    w_strefie[nr].k = *k, w_strefie[nr].t = k1_teraz(), w_strefie[nr].rodzaj = r;
}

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

void raport_karty(int kanal)
{
    static uint64_t e_0;
    static int jest_e;
    static double te0;
    uint64_t e = 0;
    double t = k1_teraz();
    int32_t obciazenie = -1, akt = -1, rp0 = -1, moc = -1, strefy = 0;
    int ma_e, m;
    struct k1_komunikat k;
    if (!szukano)
        znajdz(0);
    else if (n_kart == 0 || ((m = mierzona()) >= 0 && m != karty[0].nr))
        karta_pomiar_odswiez();
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (posrednik_dziala(nr))
            strefy |= 1 << (nr - 1);
    for (int i = 0; i < n_kart; i++) {
        odczytaj_stan_karty(&karty[i], i, strefy);
        k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTY, 0, i, karty[i].producent, karty[i].urzadzenie, karty[i].rewizja, n_kart);
        k1_kanal_wyslij(kanal, &k, sizeof k, -1);
        k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA_STAN, 0, i, karty[i].stan, karty[i].powod, karty[i].control_on, 0);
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
    raport_stref(kanal, t);
    k = k1_komunikat_nowy(K1_KOM_ZASOBY_KARTA, 0, obciazenie, akt, rp0, moc, strefy);
    k1_kanal_wyslij(kanal, &k, sizeof k, -1);
}
