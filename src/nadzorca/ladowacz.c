/* K1 nadzorca — isolated kernel module loader lifecycle, cold-plug, and hotplug (0.33.0, ADR 0134).
 *
 * ladowacz is spawned BEFORE klatka_nadzorcy() closes (just like the test program in test.c) so nadzorca stays without
 * CAP_SYS_MODULE, mount, or finit_module (ADR 0112). After ratunek_sprawdz(), nadzorca verifies sterowniki.img via
 * dm-verity, hands the block fd to ladowacz to mount on /rdzen/jadro/sterowniki, runs multi-pass cold-plug across
 * /rdzen/jadro/sys/devices before starting services, and forwards hotplug MODALIAS events when unlocked. */
#include "nadzorca.h"

#include <sys/prctl.h>

#include "k1_moduly.h"
#include "k1_verity.h"

#define LADOWACZ_PROG "/rdzen/system/ladowacz"
#define LAD_CZEKAJ_MS 20000
#define LAD_PRZEBIEGI 6

struct usluga ladowacz_usluga = { .nazwa = "ladowacz", .program = LADOWACZ_PROG, .tag = "K1-LADOWACZ", .log = -1 };
static int lad_kanal = -1;
static int lad_zalegle; /* 1: hotplug modalias arrived while locked or on login screen — rescan on unlock/login */
static char hot_buf[K1_LAD_PACZKA_MAKS];
static size_t hot_dl;

struct paczka {
    char *buf;
    size_t dl, maks;
};

static void paczka_dodaj(struct paczka *p, const char *s, size_t n)
{
    if (n == 0 || n >= K1_MOD_ALIAS_MAKS || p->dl + n + 1 > p->maks)
        return;
    memcpy(p->buf + p->dl, s, n);
    p->buf[p->dl + n] = '\0';
    p->dl += n + 1;
}

static void zamknij_kanal(void)
{
    if (lad_kanal >= 0) {
        close(lad_kanal);
        lad_kanal = -1;
    }
    hot_dl = 0;
}

/* Waits synchronously for one K1_KOM_LAD_WYNIK while draining ladowacz's log pipe. */
static int czekaj_wynik(struct k1_komunikat *odp, uid_t oczekiwany_uid)
{
    double koniec = k1_teraz() + (double)LAD_CZEKAJ_MS / 1000.0;
    while (lad_kanal >= 0) {
        struct pollfd p[2] = { { lad_kanal, POLLIN, 0 }, { ladowacz_usluga.log, POLLIN, 0 } };
        int ms = (int)((koniec - k1_teraz()) * 1000.0);
        if (ms <= 0)
            break;
        int r = poll(p, ladowacz_usluga.log >= 0 ? 2 : 1, ms > 250 ? 250 : ms);
        if (r < 0 && errno == EINTR)
            continue;
        if (ladowacz_usluga.log >= 0 && (p[1].revents & (POLLIN | POLLHUP | POLLERR)))
            czytaj_log(&ladowacz_usluga);
        if (p[0].revents & (POLLIN | POLLHUP | POLLERR)) {
            enum k1_odbior_wynik w = k1_odbierz_komunikat(lad_kanal, oczekiwany_uid, K1_KIER_OD_LADOWACZA, odp, NULL);
            if (w == K1_ODB_PUSTO)
                continue;
            return w == K1_ODB_JEST && odp->typ == K1_KOM_LAD_WYNIK ? 0 : -1;
        }
    }
    return -1;
}

static int wyslij_paczke(const char *buf, size_t dl, struct k1_komunikat *odp)
{
    int mfd;
    struct k1_komunikat k;
    if (lad_kanal < 0 || dl == 0 || dl > K1_LAD_PACZKA_MAKS)
        return -1;
    mfd = k1_memfd_z_danymi("k1-aliasy", buf, dl);
    if (mfd < 0)
        return -1;
    k = k1_komunikat_nowy(K1_KOM_LAD_ALIAS, 0, (int32_t)dl, 0, 0, 0, 0);
    int r = k1_kanal_wyslij(lad_kanal, &k, sizeof k, mfd);
    close(mfd);
    if (r != 0)
        return -1;
    return czekaj_wynik(odp, K1_UID_LADOWACZ);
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

static void skanuj_kat(const char *sciezka, int glebokosc, struct paczka *gpu, struct paczka *reszta, struct paczka *audio)
{
    static char b[K1_MOD_ALIAS_MAKS + 4];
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
            ssize_t n = k1_czytaj_plik(AT_FDCWD, p, b, sizeof b - 1);
            while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r'))
                n--;
            if (n > 0 && (size_t)n < K1_MOD_ALIAS_MAKS) {
                b[n] = '\0';
                struct paczka *cel = czy_gpu_pci(b) ? gpu : czy_audio_pci(b) ? audio : reszta;
                paczka_dodaj(cel, b, (size_t)n);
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

static int przebieg_skanowania(int *razem)
{
    static char b_gpu[8192], b_reszta[K1_LAD_PACZKA_MAKS], b_audio[8192];
    struct paczka gpu = { b_gpu, 0, sizeof b_gpu };
    struct paczka reszta = { b_reszta, 0, sizeof b_reszta };
    struct paczka audio = { b_audio, 0, sizeof b_audio };
    struct paczka *kolej[3] = { &gpu, &reszta, &audio };
    int nowe = 0;

    skanuj_kat(SYS "/devices", 0, &gpu, &reszta, &audio);
    for (int i = 0; i < 3; i++) {
        struct k1_komunikat odp;
        if (kolej[i]->dl == 0)
            continue;
        if (wyslij_paczke(kolej[i]->buf, kolej[i]->dl, &odp) != 0) {
            zamknij_kanal();
            return -1;
        }
        nowe += odp.b;
        *razem = odp.d;
    }
    return nowe;
}

/* Waits briefly between cold-plug passes while async probes emit uevents (stops after 50 ms of quiet, max 150 ms). */
static void czekaj_na_zdarzenia(void)
{
    double koniec = k1_teraz() + 0.15;
    while (uevent_fd >= 0 && k1_teraz() < koniec) {
        struct pollfd p = { uevent_fd, POLLIN, 0 };
        if (poll(&p, 1, 50) <= 0)
            break;
        obsluz_uevent();
    }
}

/* Test image only (/rdzen/system/test-systemu exists): load virtual Wi-Fi / Bluetooth test drivers when requested. */
static void zaladuj_testowe(int *razem)
{
    struct k1_komunikat k, odp;
    if (lad_kanal < 0 || access(TEST, F_OK) != 0)
        return;
    if (dysk_ze_znakiem("k1-test-wifi")) {
        k = k1_komunikat_nowy(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_HWSIM, 7, 0, 0, 0);
        if (k1_kanal_wyslij(lad_kanal, &k, sizeof k, -1) == 0 && czekaj_wynik(&odp, K1_UID_LADOWACZ) == 0)
            *razem = odp.d;
    }
    if (lad_kanal >= 0 && dysk_ze_znakiem("k1-test-bluetooth")) {
        k = k1_komunikat_nowy(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_VHCI, 0, 0, 0, 0);
        if (k1_kanal_wyslij(lad_kanal, &k, sizeof k, -1) == 0 && czekaj_wynik(&odp, K1_UID_LADOWACZ) == 0)
            *razem = odp.d;
    }
}

/* Spawned before klatka_nadzorcy() closes (ADR 0112, 0134). */
void ladowacz_przygotuj(void)
{
    static const struct k1_profil grupa = { .nazwa = "ladowacz", .pamiec = 128u * 1024u * 1024u, .watki = 0 };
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

void ladowacz_start(void)
{
    int fd, dm_minor = -1, razem = 0;
    char nazwa_dm[48] = "";
    struct k1_komunikat k, odp;
    if (lad_kanal < 0)
        return;
    if (tryb_ratunkowy) {
        k1_log(TAG, "tryb ratunkowy — bez obrazu sterowników");
        zamknij_kanal();
        czekaj_koniec_logu();
        return;
    }
    fd = obraz_sterownikow_otworz(&dm_minor, nazwa_dm, sizeof nazwa_dm);
    if (fd < 0) {
        k1_log(TAG, "obraz sterowników niedostępny — działają sterowniki wbudowane");
        zamknij_kanal();
        czekaj_koniec_logu();
        return;
    }
    k = k1_komunikat_nowy(K1_KOM_LAD_ZAMONTUJ, 0, dm_minor, 0, 0, 0, 0);
    int wysl = k1_kanal_wyslij(lad_kanal, &k, sizeof k, fd);
    close(fd);
    int ok = wysl == 0 && czekaj_wynik(&odp, K1_UID_LADOWACZ) == 0 && odp.a == 0;
    if (nazwa_dm[0] != '\0')
        k1_verity_usun(DEV, nazwa_dm); /* deferred: stays alive while SquashFS is mounted */
    if (!ok) {
        k1_log(TAG, "montowanie obrazu sterowników nie powiodło się — działają sterowniki wbudowane");
        zamknij_kanal();
        czekaj_koniec_logu();
        return;
    }
    for (int p = 0; p < LAD_PRZEBIEGI && lad_kanal >= 0; p++) {
        int nowe = przebieg_skanowania(&razem);
        if (nowe <= 0)
            break;
        czekaj_na_zdarzenia();
    }
    hot_dl = 0; /* any uevents drained during cold-plug were already scanned */
    lad_zalegle = 0;
    zaladuj_testowe(&razem);
    k1_log(TAG, "sterowniki: załadowano %d modułów", razem);
}

static int ladowacz_wstrzymane(void)
{
    return blokada_trwa() || etap_startu() != E_PULPIT;
}

void ladowacz_modalias(const char *alias)
{
    if (lad_kanal < 0 || alias == NULL || alias[0] == '\0')
        return;
    if (ladowacz_wstrzymane()) {
        lad_zalegle = 1;
        return;
    }
    struct paczka p = { hot_buf, hot_dl, sizeof hot_buf };
    paczka_dodaj(&p, alias, strlen(alias));
    hot_dl = p.dl;
}

void ladowacz_okresowe(void)
{
    struct k1_komunikat odp;
    if (lad_kanal < 0 || hot_dl == 0 || ladowacz_wstrzymane())
        return;
    size_t dl = hot_dl;
    hot_dl = 0;
    if (wyslij_paczke(hot_buf, dl, &odp) != 0) {
        zamknij_kanal();
        return;
    }
    if (odp.b > 0) {
        k1_log(TAG, "sterowniki: gorące podłączenie — załadowano %d modułów (razem %d)", odp.b, odp.d);
        uevent_wejscie = uevent_dysk = uevent_siec = uevent_dzwiek = 1;
    }
}

void ladowacz_odblokowano(void)
{
    int razem = 0, dodano = 0;
    if (lad_kanal < 0 || !lad_zalegle || ladowacz_wstrzymane())
        return;
    lad_zalegle = 0;
    for (int p = 0; p < 3 && lad_kanal >= 0; p++) {
        int nowe = przebieg_skanowania(&razem);
        if (nowe <= 0)
            break;
        dodano += nowe;
        czekaj_na_zdarzenia();
    }
    if (dodano > 0) {
        k1_log(TAG, "sterowniki: po odblokowaniu — załadowano %d modułów (razem %d)", dodano, razem);
        uevent_wejscie = uevent_dysk = uevent_siec = uevent_dzwiek = 1;
    }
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
