/* K1 nadzorca — isolated kernel module loader lifecycle, cold-plug, and hotplug (ADR 0134, 0138).
 *
 * ladowacz is spawned BEFORE klatka_nadzorcy() closes (just like the test program in test.c) so nadzorca stays without
 * CAP_SYS_MODULE, mount, or finit_module (ADR 0112). After ratunek_sprawdz(), nadzorca verifies sterowniki.img via
 * dm-verity and hands the block fd to ladowacz to mount on /rdzen/jadro/sterowniki.
 * What the devices call themselves (modalias) waits in one queue that grows with the computer; it goes to ladowacz package by
 * package and the answers come back on the channel, from the main loop: a driver that starts slowly holds nobody. Only at the start
 * of K1 nadzorca waits for the drivers — the screen needs its card — and not longer than START_S. New modules mean new
 * devices: they are looked for again, a few times. An error loses one package, not the loader. */
#include "nadzorca.h"

#include <sys/prctl.h>

#include "k1_moduly.h"
#include "k1_verity.h"

#define LADOWACZ_PROG "/rdzen/system/ladowacz"
#define MONTOWANIE_S 20.0 /* the image mounted and its index read */
#define START_S 30.0      /* the services wait this long for the drivers, then start; the rest is loaded beside them */
#define DLUGO_S 20.0      /* one package this long: said in the log */
#define PRZEBIEGI 6       /* looking for devices again after new modules */
#define CISZA_S 0.15      /* …this much later: a driver finds its devices beside us */
#define KOLEJKA_MAKS (4u << 20)
#define BLEDY_MAKS 20     /* answers nobody understands: the loader is not ours any more */

struct usluga ladowacz_usluga = { .nazwa = "ladowacz", .program = LADOWACZ_PROG, .tag = "K1-LADOWACZ", .log = -1 };
int lad_kanal = -1;
static int lad_zalegle; /* 1: hotplug modalias arrived while locked or on login screen — rescan on unlock/login */

struct paczka {
    char *buf;
    size_t dl, miejsce;
};

static struct {
    struct paczka p;    /* NUL-separated, waiting from `wyslane` on */
    size_t wyslane;
    int czeka;          /* 1: a package is with ladowacz */
    double od;          /* since when */
    int dlugo;          /* said that it takes long */
    int przebiegi;      /* how many times the devices may still be looked for again */
    double skanuj_o;    /* the next look, 0: none */
    int nowe, swieze;   /* modules since the last look; since the last line in the log */
    int zgloszone;      /* of `swieze`: those who look for devices know about them */
    int runda;          /* 1: a round of loading goes on: after it — the devices still without a driver */
    int poczatek;       /* 1: still the devices found at the start of K1 — they do not wait for the desktop */
    int status;         /* the last answer: 0, -1 */
    int razem, bledy, pominiete;
    const char *powod;  /* for the log: why it works now */
} kol;

/* A device's name for itself into `p`, once. */
static void paczka_dodaj(struct paczka *p, const char *s, size_t n)
{
    if (n == 0 || n >= K1_MOD_ALIAS_MAKS || p->dl + n + 1 > KOLEJKA_MAKS) {
        if (n > 0 && kol.pominiete++ == 0)
            k1_log(TAG, "sterowniki: urządzenie z opisem %zu B pominięte (kolejka %zu B)", n, p->dl);
        return;
    }
    for (size_t i = 0; i < p->dl; i += strlen(p->buf + i) + 1) /* processors and ACPI say the same many times */
        if (strcmp(p->buf + i, s) == 0)
            return;
    if (p->dl + n + 1 > p->miejsce) {
        size_t m = p->miejsce == 0 ? K1_LAD_PACZKA_MAKS : 2 * p->miejsce;
        char *b = realloc(p->buf, m);
        if (b == NULL) {
            kol.pominiete++;
            return;
        }
        p->buf = b, p->miejsce = m;
    }
    memcpy(p->buf + p->dl, s, n);
    p->buf[p->dl + n] = '\0';
    p->dl += n + 1;
}

static void oproznij(void)
{
    kol.p.dl = kol.wyslane = 0;
    kol.skanuj_o = 0;
}

static void zamknij_kanal(void)
{
    if (lad_kanal >= 0) {
        close(lad_kanal);
        lad_kanal = -1;
    }
    kol.czeka = 0;
    oproznij();
}

/* The next package: as many whole names as fit. */
static void wyslij_nastepna(void)
{
    size_t dl = kol.p.dl - kol.wyslane;
    const char *od = kol.p.buf + kol.wyslane;
    struct k1_komunikat k;
    int mfd;
    if (lad_kanal < 0 || kol.czeka || dl == 0)
        return;
    if (dl > K1_LAD_PACZKA_MAKS)
        for (dl = K1_LAD_PACZKA_MAKS; od[dl - 1] != '\0'; dl--)
            ; /* a name is shorter than a package (K1_MOD_ALIAS_MAKS) */
    mfd = k1_memfd_z_danymi("k1-aliasy", od, dl);
    k = k1_komunikat_nowy(K1_KOM_LAD_ALIAS, 0, (int32_t)dl, 0, 0, 0, 0);
    if (mfd >= 0 && k1_kanal_wyslij(lad_kanal, &k, sizeof k, mfd) == 0)
        kol.czeka = 1, kol.od = k1_teraz(), kol.dlugo = 0;
    else
        k1_log(TAG, "sterowniki: paczka %zu B nie wysłana: %s", dl, strerror(errno));
    if (mfd >= 0)
        close(mfd);
    kol.wyslane += dl;
    if (kol.wyslane == kol.p.dl)
        kol.p.dl = kol.wyslane = 0;
}

/* PCI display class (03xx) goes first so i915/amdgpu initialize before snd_hda_intel (bc04). */
static int czy_audio_pci(const char *alias)
{
    return strncmp(alias, "pci:", 4) == 0 && strstr(alias, "bc04") != NULL;
}

static int czy_gpu_pci(const char *alias)
{
    return strncmp(alias, "pci:", 4) == 0 && strstr(alias, "bc03") != NULL;
}

/* 1: the firmware's screen is on this card (sysfs `boot_vga`). A card without the attribute has no screen of its own. */
static int karta_startowa(const char *kat)
{
    char p[520], w[8] = "";
    return snprintf(p, sizeof p, "%s/boot_vga", kat) < (int)sizeof p && k1_czytaj_plik(AT_FDCWD, p, w, sizeof w) > 0 && w[0] == '1';
}

static void skanuj_kat(const char *sciezka, int glebokosc, struct paczka *gpu, struct paczka *reszta, struct paczka *audio)
{
    static char b[K1_MOD_ALIAS_MAKS + 4]; /* from [1]: [0] is for K1_LAD_DRUGA */
    DIR *d;
    struct dirent *de;
    char p[512];
    if (glebokosc > 12 || (d = opendir(sciezka)) == NULL)
        return;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.')
            continue;
        if (snprintf(p, sizeof p, "%s/%s", sciezka, de->d_name) >= (int)sizeof p)
            continue;
        if (strcmp(de->d_name, "modalias") == 0) {
            ssize_t n = k1_czytaj_plik(AT_FDCWD, p, b + 1, sizeof b - 2);
            while (n > 0 && (b[n] == '\n' || b[n] == '\r'))
                n--;
            if (n > 0 && (size_t)n < K1_MOD_ALIAS_MAKS - 1) {
                b[n + 1] = '\0';
                int druga = czy_gpu_pci(b + 1) && !karta_startowa(sciezka);
                struct paczka *cel = czy_gpu_pci(b + 1) ? gpu : czy_audio_pci(b + 1) ? audio : reszta;
                b[0] = K1_LAD_DRUGA;
                paczka_dodaj(cel, b + !druga, (size_t)n + (size_t)druga);
            }
            continue;
        }
        if (de->d_type == DT_DIR) {
            skanuj_kat(p, glebokosc + 1, gpu, reszta, audio);
        } else if (de->d_type == DT_UNKNOWN) {
            struct stat st;
            if (lstat(p, &st) == 0 && S_ISDIR(st.st_mode))
                skanuj_kat(p, glebokosc + 1, gpu, reszta, audio);
        }
    }
    closedir(d);
}

/* Every device of the computer into the queue: graphics, the rest, sound. What the kernel said of new devices up to now is
 * in it; what it says from now on is new again (lad_zalegle) — USB finds its devices while K1 starts. */
static void skanuj(void)
{
    static struct paczka gpu, reszta, audio;
    const struct paczka *kolej[3] = { &gpu, &reszta, &audio };
    gpu.dl = reszta.dl = audio.dl = 0;
    lad_zalegle = 0;
    kol.skanuj_o = 0;
    skanuj_kat(SYS "/devices", 0, &gpu, &reszta, &audio);
    for (int i = 0; i < 3; i++)
        for (size_t z = 0; z < kolej[i]->dl; z += strlen(kolej[i]->buf + z) + 1)
            paczka_dodaj(&kol.p, kolej[i]->buf + z, strlen(kolej[i]->buf + z));
}

static int pracuje(void)
{
    return lad_kanal >= 0 && (kol.czeka || kol.p.dl > 0 || kol.skanuj_o > 0);
}

static void wynik(const struct k1_komunikat *o)
{
    kol.czeka = 0;
    kol.razem = o->d;
    kol.status = o->a;
    kol.nowe += o->b, kol.swieze += o->b;
    if (kol.dlugo)
        k1_log(TAG, "sterowniki: ładowacz odpowiedział po %.0f s", k1_teraz() - kol.od);
    if (o->a != 0) { /* its worker ended in the middle (ladowacz says why): what was left of the package comes with a new look */
        k1_log(TAG, "sterowniki: paczka nie dokończona — szukam urządzeń jeszcze raz");
        kol.nowe++;
    }
}

/* ladowacz's answers (main.c). */
void obsluz_ladowacz(void)
{
    while (lad_kanal >= 0) {
        struct k1_komunikat o;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(lad_kanal, K1_UID_LADOWACZ, K1_KIER_OD_LADOWACZA, &o, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            zamknij_kanal();
            return;
        }
        if (w == K1_ODB_JEST && o.typ == K1_KOM_LAD_WYNIK && kol.czeka) {
            wynik(&o);
        } else if (++kol.bledy >= BLEDY_MAKS) {
            k1_log(TAG, "sterowniki: ładowacz odpowiada bez sensu — koniec ładowania");
            zamknij_kanal();
        }
    }
}

/* What comes next: another package, or another look at the devices — behind the lock (`wolno` 0) only when it opens: a device
 * plugged in meanwhile gets no driver. */
static void dalej(double t, int wolno)
{
    if (lad_kanal < 0 || kol.czeka)
        return;
    if (kol.p.dl == 0 && kol.skanuj_o <= 0 && kol.nowe > 0 && kol.przebiegi > 0) {
        kol.przebiegi--, kol.nowe = 0;
        kol.skanuj_o = t + CISZA_S;
    }
    if (kol.skanuj_o > 0 && !wolno)
        lad_zalegle = 1, kol.skanuj_o = 0;
    if (kol.skanuj_o > 0 && t >= kol.skanuj_o)
        skanuj();
    wyslij_nastepna();
}

/* The start of K1, before the main loop: waits for the channel, ladowacz's log and the kernel's events until `koniec`, or until
 * nothing is left to do. */
static void czekaj(double koniec)
{
    while (pracuje() && k1_teraz() < koniec) {
        struct pollfd p[3] = { { lad_kanal, POLLIN, 0 }, { ladowacz_usluga.log, POLLIN, 0 }, { uevent_fd, POLLIN, 0 } };
        if (poll(p, 3, kol.czeka ? 250 : 20) < 0 && errno != EINTR)
            return;
        if (ladowacz_usluga.log >= 0 && (p[1].revents & (POLLIN | POLLHUP | POLLERR)))
            czytaj_log(&ladowacz_usluga);
        if (p[2].revents & POLLIN)
            obsluz_uevent();
        if (p[0].revents & (POLLIN | POLLHUP | POLLERR))
            obsluz_ladowacz();
        dalej(k1_teraz(), 1);
    }
}

/* One request of the start and its answer: 0, or -1. */
static int popros(struct k1_komunikat k, int fd, double koniec)
{
    while (kol.czeka && lad_kanal >= 0 && k1_teraz() < koniec)
        czekaj(k1_teraz() + 0.1);
    if (kol.czeka || lad_kanal < 0 || k1_kanal_wyslij(lad_kanal, &k, sizeof k, fd) != 0)
        return -1;
    kol.czeka = 1, kol.od = k1_teraz();
    while (kol.czeka && lad_kanal >= 0 && k1_teraz() < koniec)
        czekaj(k1_teraz() + 0.1);
    return kol.czeka || lad_kanal < 0 ? -1 : kol.status;
}

/* Test image only (/rdzen/system/test-systemu exists): load virtual Wi-Fi / Bluetooth test drivers when requested. */
static void zaladuj_testowe(void)
{
    if (lad_kanal < 0 || access(TEST, F_OK) != 0)
        return;
    if (dysk_ze_znakiem("k1-test-wifi"))
        popros(k1_komunikat_nowy(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_HWSIM, 7, 0, 0, 0), -1, k1_teraz() + START_S);
    if (lad_kanal >= 0 && dysk_ze_znakiem("k1-test-bluetooth"))
        popros(k1_komunikat_nowy(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_VHCI, 0, 0, 0, 0), -1, k1_teraz() + START_S);
}

/* Spawned before klatka_nadzorcy() closes (ADR 0112, 0134). */
void ladowacz_przygotuj(void)
{
    static const struct k1_profil grupa = { .nazwa = "ladowacz", .pamiec = 128u * 1024u * 1024u, .watki = 6 /* its workers */ };
    int para[2], logp[2];
    pid_t pid;
    if (access(LADOWACZ_PROG, X_OK) != 0)
        return;
    if (k1_klatka_grupa(&grupa) != 0 || k1_kanal_utworz_obie(para) != 0 || pipe2(logp, O_CLOEXEC | O_NONBLOCK) != 0)
        k1_koniec(TAG, "ladowacz: przygotowanie: %s", strerror(errno));
    pid = fork();
    if (pid < 0)
        k1_koniec(TAG, "ladowacz: fork: %s", strerror(errno));
    if (pid == 0) {
        char *const argv[] = { (char *)LADOWACZ_PROG, NULL };
        char *const envp[] = { NULL };
        sigset_t none;
        int cg = open(K1_CGROUP "/ladowacz/cgroup.procs", O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
        if (cg < 0 || write(cg, "0", 1) != 1 || close(cg) != 0)
            _exit(126);
        if (prctl(PR_SET_PDEATHSIG, SIGKILL, 0, 0, 0) != 0)
            _exit(126);
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        if (dup2(zero, 0) < 0 || dup2(logp[1], 1) < 0 || dup2(logp[1], 2) < 0 ||
            (para[1] == 3 ? fcntl(3, F_SETFD, 0) != 0 : dup2(para[1], 3) < 0))
            _exit(126);
        execve(LADOWACZ_PROG, argv, envp);
        _exit(127);
    }
    close(para[1]);
    close(logp[1]);
    lad_kanal = para[0];
    ladowacz_usluga.pid = pid;
    ladowacz_usluga.log = logp[0];
    ladowacz_usluga.zetony = LOG_NARAZ;
    ladowacz_usluga.ost_zeton = k1_teraz();
}

/* Waits briefly after closing the channel on fallback startup so ladowacz sets modules_disabled=1 and flushes its log
 * before services start (no race with rescue mode or negative QEMU checks). */
static void czekaj_koniec_logu(void)
{
    double koniec = k1_teraz() + 2.0;
    while (ladowacz_usluga.log >= 0 && k1_teraz() < koniec) {
        struct pollfd p = { ladowacz_usluga.log, POLLIN, 0 };
        int ms = (int)((koniec - k1_teraz()) * 1000.0);
        if (ms <= 0)
            break;
        int r = poll(&p, 1, ms > 100 ? 100 : ms);
        if (r < 0 && errno == EINTR)
            continue;
        if (r > 0)
            czytaj_log(&ladowacz_usluga);
    }
}

static void bez_obrazu(const char *dlaczego)
{
    k1_log(TAG, "%s", dlaczego);
    zamknij_kanal();
    czekaj_koniec_logu();
}

void ladowacz_start(void)
{
    int fd, dm_minor = -1, ok;
    char nazwa_dm[48] = "";
    double t = k1_teraz();
    if (lad_kanal < 0)
        return;
    if (tryb_ratunkowy) {
        bez_obrazu("tryb ratunkowy — bez obrazu sterowników");
        return;
    }
    fd = obraz_sterownikow_otworz(&dm_minor, nazwa_dm, sizeof nazwa_dm);
    if (fd < 0) {
        bez_obrazu("obraz sterowników niedostępny — działają sterowniki wbudowane");
        return;
    }
    ok = popros(k1_komunikat_nowy(K1_KOM_LAD_ZAMONTUJ, 0, dm_minor, 0, 0, 0, 0), fd, t + MONTOWANIE_S) == 0;
    close(fd);
    if (nazwa_dm[0] != '\0')
        k1_verity_usun(DEV, nazwa_dm); /* deferred: stays alive while SquashFS is mounted */
    if (!ok) {
        bez_obrazu("montowanie obrazu sterowników nie powiodło się — działają sterowniki wbudowane");
        return;
    }
    kol.przebiegi = PRZEBIEGI - 1;
    kol.poczatek = 1;
    skanuj();
    wyslij_nastepna();
    czekaj(t + START_S);
    if (pracuje())
        k1_log(TAG, "sterowniki: ładowanie trwa dłużej niż %.0f s — usługi ruszają, reszta obok nich", START_S);
    else
        kol.poczatek = 0; /* a device the kernel found after the last look: at the desktop (ladowacz_odblokowano) */
    zaladuj_testowe();
    k1_log(TAG, "sterowniki: załadowano %d modułów", kol.razem);
    kol.swieze = kol.zgloszone = kol.nowe = 0;
    kol.powod = "dalszy ciąg startu";
}

static int ladowacz_wstrzymane(void)
{
    return blokada_trwa() || etap_startu() != E_PULPIT;
}

void ladowacz_modalias(const char *alias)
{
    static char druga[K1_MOD_ALIAS_MAKS];
    if (lad_kanal < 0 || alias == NULL || alias[0] == '\0')
        return;
    if (ladowacz_wstrzymane()) {
        lad_zalegle = 1;
        return;
    }
    if (!pracuje())
        kol.powod = "gorące podłączenie", kol.przebiegi = 2;
    if (czy_gpu_pci(alias)) /* plugged in while K1 works: never the card of the screen it started on */
        snprintf(druga, sizeof druga, "%c%s", K1_LAD_DRUGA, alias), alias = druga;
    paczka_dodaj(&kol.p, alias, strlen(alias));
}

/* What waited is looked for now — unless the lock or the login screen is there. */
static void zalegle(const char *powod)
{
    if (lad_kanal < 0 || !lad_zalegle || ladowacz_wstrzymane())
        return;
    lad_zalegle = 0;
    kol.przebiegi = 2;
    kol.powod = powod;
    kol.skanuj_o = k1_teraz();
}

void ladowacz_odblokowano(void)
{
    zalegle("po odblokowaniu");
}

/* Every turn of the main loop: what comes next, a line in the log when a round is over, those who look for devices told. */
void ladowacz_okresowe(void)
{
    double t = k1_teraz();
    int wolno;
    if (lad_kanal < 0)
        return;
    if (uevent_zalegle) { /* the kernel said more than its queue holds (a dock with many devices): which ones is not known */
        lad_zalegle = 1;
        zalegle("przegląd wszystkich urządzeń");
    }
    if (kol.czeka && !kol.dlugo && t - kol.od > DLUGO_S) {
        kol.dlugo = 1;
        k1_log(TAG, "sterowniki: ładowacz pracuje już %.0f s nad jedną paczką — K1 działa dalej", DLUGO_S);
    }
    wolno = !ladowacz_wstrzymane();
    if (!wolno && !kol.poczatek && (kol.p.dl > 0 || kol.skanuj_o > 0))
        lad_zalegle = 1, oproznij(); /* looked for again when the lock opens */
    dalej(t, wolno);
    if (kol.swieze > kol.zgloszone) {
        kol.zgloszone = kol.swieze;
        uevent_wejscie = uevent_dysk = uevent_siec = uevent_dzwiek = uevent_drm = 1;
    }
    if (pracuje()) {
        kol.runda = 1;
        return;
    }
    if (kol.runda)
        sprzet_brak_wyslij(0);
    if (kol.swieze > 0)
        k1_log(TAG, "sterowniki: %s — załadowano %d modułów (razem %d)", kol.powod, kol.swieze, kol.razem);
    kol.swieze = kol.zgloszone = kol.nowe = kol.poczatek = kol.runda = 0;
}

double ladowacz_kiedy(void)
{
    return lad_kanal >= 0 && !kol.czeka ? kol.skanuj_o : -1;
}

int ladowacz_koniec(pid_t pid, int status)
{
    if (ladowacz_usluga.pid <= 0 || pid != ladowacz_usluga.pid)
        return 0;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        opisz("ladowacz", status);
    zamknij_log(&ladowacz_usluga);
    zamknij_kanal();
    ladowacz_usluga.pid = 0;
    return 1;
}

void ladowacz_zamknij(void)
{
    zamknij_kanal();
}

void ladowacz_zwolnij_dysk(const char *dysk)
{
    if (lad_kanal < 0 || !obraz_sterownikow_na_dysku(dysk))
        return;
    k1_log(TAG, "sterowniki: zamykam ładowacz przed zapisem na %s", dysk);
    zamknij_kanal();
}
