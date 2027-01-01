/* K1 ladowacz — isolated kernel module loader (0.33.0, ADR 0134).
 *
 * Started by nadzorca before nadzorca's own sandbox closes (ladowacz.c) so nadzorca keeps zero CAP_SYS_MODULE and zero
 * mount/finit_module calls (ADR 0112). Lifecycle:
 *   1. Waits on fd 3 for K1_KOM_LAD_ZAMONTUJ from UID 0 (or clean EOF: rescue mode, no image → locks
 *      kernel.modules_disabled=1 via a private detached proc mount and exits 0).
 *   2. Verifies the block fd matches /rdzen/jadro/dev/dm-N, mounts SquashFS RO/NOSUID/NODEV/NOEXEC on
 *      /rdzen/jadro/sterowniki, opens a directory fd to it, and closes the block fd.
 *   3. Locks itself down irreversibly: UID/GID 116 (K1_UID_LADOWACZ), CAP_SYS_MODULE alone (all other capabilities
 *      removed from CapBnd/CapPrm/CapEff, securebits locked), NO_NEW_PRIVS, dumpable=0, Landlock RO on
 *      /rdzen/jadro/sterowniki only, seccomp (wywolania.h + no execve/execveat).
 *   4. Reads and validates /rdzen/jadro/sterowniki/indeks.bin (k1_moduly.c).
 *   5. Forks a worker (ADR 0138), which serves K1_KOM_LAD_ALIAS / K1_KOM_LAD_MODUL from UID 0 until EOF, and watches it: a worker
 *      that ends, or waits in the kernel too long for one module, gets a successor that leaves that module out — nadzorca
 *      could not start the loader again, it no longer has the capability. What is loaded they share in memory. */
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <linux/capability.h>
#include <linux/landlock.h>

#include "k1_filtr.h"
#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_moduly.h"
#include "k1_odbior.h"
#include "k1_uprawnienia.h"
#include "k1_uslugi.h"
#include "wywolania.h"

#define TAG "K1-LADOWACZ"
#define KANAL 3
#define STER_KAT "/rdzen/jadro/sterowniki"
#define N(t) ((unsigned)(sizeof(t) / sizeof((t)[0])))

#define PRACOWNICY 6         /* workers one after another: a loader that keeps failing gives up */
#define MODUL_MS 60000       /* one module's start may take this long (a card that loads its maker's file); then a new worker */
#define PATRZ_MS 5000        /* how often the one that watches looks while a worker works; it sleeps otherwise */

static struct k1_mod_indeks indeks;
/* What a worker and its successor share (memory mapped before the fork). */
static struct wspolne {
    uint8_t zaladowane[K1_MOD_MAKS];
    uint8_t probowane[K1_MOD_MAKS]; /* 1: never again, 2: perhaps after another module */
    int razem;       /* loaded so far */
    int teraz;       /* the module the kernel starts now, its number + 1; 0: none */
    int odpowiada;   /* 1: nadzorca waits for an answer */
} *ws;
static int ster_dir = -1;
static int puls = -1; /* the worker's end of the pipe to the one that watches: a byte when it starts and ends its work */

static void zabronione(int sig, siginfo_t *si, void *ctx)
{
    (void)sig;
    (void)ctx;
    k1_log(TAG, "zabronione wywołanie systemowe nr %d — koniec", si->si_syscall);
    _exit(K1_KOD_SECCOMP);
}

static int czekaj_komunikat(struct k1_komunikat *k, int *fd)
{
    for (;;) {
        struct pollfd p = { .fd = KANAL, .events = POLLIN };
        int r = poll(&p, 1, -1);
        if (r < 0 && errno == EINTR)
            continue;
        if (r < 0)
            return -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(KANAL, 0, K1_KIER_DO_LADOWACZA, k, fd);
        if (w == K1_ODB_PUSTO)
            continue;
        if (w == K1_ODB_KONIEC)
            return 0;
        if (w != K1_ODB_JEST) {
            k1_log(TAG, "odrzucono komunikat od nadzorcy");
            return -1;
        }
        return 1;
    }
}

static void wyslij_wynik(int32_t status, int32_t nowe, int32_t bledy)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_LAD_WYNIK, 0, status, nowe, bledy, ws != NULL ? ws->razem : 0, 0);
    if (k1_kanal_wyslij(KANAL, &k, sizeof k, -1) != 0)
        k1_log(TAG, "odpowiedź: %s", strerror(errno));
    if (ws != NULL)
        ws->odpowiada = 0;
}

static void limit_ustaw(int zasob, rlim_t v)
{
    struct rlimit r = { v, v };
    if (setrlimit(zasob, &r) != 0)
        k1_koniec(TAG, "setrlimit: %s", strerror(errno));
}

/* Drops to UID/GID 116 keeping CAP_SYS_MODULE alone, then closes Landlock and seccomp. Fail closed on every step. */
static void zamknij_klatke(int kat_fd)
{
    struct __user_cap_header_struct h = { .version = _LINUX_CAPABILITY_VERSION_3, .pid = 0 };
    struct __user_cap_data_struct d[2];
    const struct k1_regula r = { STER_KAT, kat_fd, LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR };
    static const struct k1_profil p = { .nazwa = "ladowacz", .wywolania = sc_ladowacz, .n_wywolan = K1_LAD_N_WYWOLAN,
                                        .warunki = wa_ladowacz, .n_warunkow = N(wa_ladowacz) };
    static struct k1_filtr f, bez;
    struct sigaction sa = { .sa_sigaction = zabronione, .sa_flags = SA_SIGINFO };

    limit_ustaw(RLIMIT_CORE, 0);
    limit_ustaw(RLIMIT_FSIZE, 0);
    limit_ustaw(RLIMIT_NOFILE, 16);
    if (prctl(PR_SET_KEEPCAPS, 1, 0, 0, 0) != 0 || setgroups(0, NULL) != 0 ||
        setresgid(K1_UID_LADOWACZ, K1_UID_LADOWACZ, K1_UID_LADOWACZ) != 0 ||
        setresuid(K1_UID_LADOWACZ, K1_UID_LADOWACZ, K1_UID_LADOWACZ) != 0)
        k1_koniec(TAG, "zmiana UID: %s", strerror(errno));
    memset(d, 0, sizeof d);
    d[0].permitted = d[0].effective = (uint32_t)(K1_UPR(CAP_SETPCAP) | K1_UPR(CAP_SYS_MODULE));
    if (syscall(SYS_capset, &h, d) != 0 || prctl(PR_SET_KEEPCAPS, 0, 0, 0, 0) != 0 ||
        k1_uprawnienia_zostaw(K1_UPR(CAP_SYS_MODULE)) != 0)
        k1_koniec(TAG, "uprawnienia: %s", strerror(errno));
    if (prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) != 0 || prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0)
        k1_koniec(TAG, "prctl: %s", strerror(errno));
    if (k1_landlock(&r, 1, LANDLOCK_ACCESS_NET_BIND_TCP | LANDLOCK_ACCESS_NET_CONNECT_TCP,
                    LANDLOCK_SCOPE_ABSTRACT_UNIX_SOCKET | LANDLOCK_SCOPE_SIGNAL) != 0)
        k1_koniec(TAG, "Landlock: %s", strerror(errno));
    sigemptyset(&sa.sa_mask);
    k1_filtr_bez_execve(&bez);
    if (sigaction(SIGSYS, &sa, NULL) != 0 || k1_filtr_profilu(&f, &p) != 0 || k1_filtr_zaladuj(&f) != 0 ||
        k1_filtr_zaladuj(&bez) != 0)
        k1_koniec(TAG, "seccomp: %s", strerror(errno));
    k1_log(TAG, "klatka zamknięta: UID %d, tylko CAP_SYS_MODULE, Landlock RO, seccomp", K1_UID_LADOWACZ);
}

static int wczytaj_indeks(void)
{
    struct stat st;
    void *map;
    int fd = openat(ster_dir, "indeks.bin", O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        k1_log(TAG, "indeks.bin: %s", strerror(errno));
        return -1;
    }
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || (uint64_t)st.st_size > K1_MOD_INDEKS_MAKS) {
        close(fd);
        k1_log(TAG, "indeks.bin: zły rozmiar");
        return -1;
    }
    map = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED) {
        k1_log(TAG, "indeks.bin: mmap: %s", strerror(errno));
        return -1;
    }
    if (k1_moduly_otworz(map, (size_t)st.st_size, &indeks) != 0) {
        munmap(map, (size_t)st.st_size);
        k1_log(TAG, "indeks.bin: niepoprawny format");
        return -1;
    }
    k1_log(TAG, "indeks: %u modułów, %u wzorców", indeks.n_modulow, indeks.n_wzorcow);
    return 0;
}

static int zaleznosci_gotowe(uint32_t m)
{
    const struct k1_mod_wpis *w = &indeks.moduly[m];
    for (uint16_t k = 0; k < w->dep_ile; k++)
        if (!ws->zaladowane[indeks.zal[w->dep_od + k]])
            return 0;
    return 1;
}

static void wyczysc_bledne(void)
{
    for (uint32_t i = 0; i < indeks.n_modulow; i++)
        if (ws->probowane[i] == 2)
            ws->probowane[i] = 0;
}

static int zaladuj_jeden(uint32_t m, const char *param, int32_t *nowe, int32_t *bledy)
{
    const char *nazwa = k1_moduly_nazwa(&indeks, m);
    const char *sciezka = k1_moduly_sciezka(&indeks, m);
    int fd;
    long r;
    if (ws->zaladowane[m] || ws->probowane[m] != 0)
        return 0;
    if (!zaleznosci_gotowe(m)) {
        k1_log(TAG, "moduł %s: pominięty (brak załadowanej zależności)", nazwa);
        ws->probowane[m] = 2;
        (*bledy)++;
        return -1;
    }
    if (param == NULL)
        param = strcmp(nazwa, "video") == 0 ? "brightness_switch_enabled=0" : "";
    fd = openat(ster_dir, sciezka, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        k1_log(TAG, "moduł %s (%s): %s", nazwa, sciezka, strerror(errno));
        ws->probowane[m] = 2;
        (*bledy)++;
        return -1;
    }
    ws->teraz = (int)m + 1;
    r = syscall(SYS_finit_module, fd, param, 0);
    int e = errno;
    ws->teraz = 0;
    close(fd);
    if (r == 0) {
        ws->zaladowane[m] = 1;
        ws->razem++;
        (*nowe)++;
        wyczysc_bledne();
        return 0;
    }
    if (e == EEXIST) {
        ws->zaladowane[m] = 1;
        wyczysc_bledne();
        return 0;
    }
    if (e == ENODEV || e == EOPNOTSUPP) {
        ws->probowane[m] = 1;
        return -1;
    }
    ws->probowane[m] = 2;
    k1_log(TAG, "moduł %s: %s", nazwa, strerror(e));
    (*bledy)++;
    return -1;
}

static void obsluz_aliasy(int fd, size_t len)
{
    static char buf[K1_LAD_PACZKA_MAKS + 1];
    uint32_t cele[K1_MOD_MAKS], plan[K1_MOD_MAKS];
    unsigned n_celow = 0, n_plan;
    int32_t nowe = 0, bledy = 0;
    int r = k1_memfd_czytaj(fd, buf, len);
    close(fd);
    if (r != 0) {
        wyslij_wynik(-1, 0, 0);
        return;
    }
    buf[len] = '\0';
    for (size_t pos = 0; pos < len;) {
        size_t dl = strnlen(buf + pos, len - pos);
        if (dl > 0 && dl < K1_MOD_ALIAS_MAKS)
            n_celow = k1_moduly_dopasuj(&indeks, buf + pos, cele, n_celow, K1_MOD_MAKS);
        pos += dl + 1;
    }
    n_plan = k1_moduly_plan(&indeks, cele, n_celow, ws->zaladowane, plan, K1_MOD_MAKS);
    for (unsigned i = 0; i < n_plan; i++)
        zaladuj_jeden(plan[i], NULL, &nowe, &bledy);
    wyslij_wynik(0, nowe, bledy);
}

static void obsluz_test_modul(int32_t rodzaj, int32_t radios)
{
    const char *nazwa = rodzaj == K1_LAD_TEST_HWSIM ? "mac80211_hwsim" : "hci_vhci";
    char param[32] = "";
    int idx = k1_moduly_znajdz_nazwe(&indeks, nazwa);
    uint32_t cel, plan[K1_MOD_MAKS];
    unsigned n_plan;
    int32_t nowe = 0, bledy = 0;
    if (idx < 0) {
        wyslij_wynik(-1, 0, 0);
        return;
    }
    if (rodzaj == K1_LAD_TEST_HWSIM)
        snprintf(param, sizeof param, "radios=%d", radios);
    cel = (uint32_t)idx;
    n_plan = k1_moduly_plan(&indeks, &cel, 1, ws->zaladowane, plan, K1_MOD_MAKS);
    for (unsigned i = 0; i < n_plan; i++)
        zaladuj_jeden(plan[i], plan[i] == cel ? param : NULL, &nowe, &bledy);
    wyslij_wynik(bledy == 0 ? 0 : -1, nowe, bledy);
}

static int zamontuj_obraz(const struct k1_komunikat *k, int fd)
{
    char dm[64];
    struct stat st_fd, st_dev;
    snprintf(dm, sizeof dm, "/rdzen/jadro/dev/dm-%d", k->a);
    if (fd < 0 || fstat(fd, &st_fd) != 0 || !S_ISBLK(st_fd.st_mode) || stat(dm, &st_dev) != 0 ||
        !S_ISBLK(st_dev.st_mode) || st_fd.st_rdev != st_dev.st_rdev) {
        if (fd >= 0)
            close(fd);
        k1_log(TAG, "zły deskryptor obrazu sterowników (%s)", dm);
        return -1;
    }
    if (mount(dm, STER_KAT, "squashfs", MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, NULL) != 0) {
        k1_log(TAG, "mount %s: %s", dm, strerror(errno));
        close(fd);
        return -1;
    }
    close(fd);
    ster_dir = openat(AT_FDCWD, STER_KAT, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (ster_dir < 0)
        k1_koniec(TAG, "open %s: %s", STER_KAT, strerror(errno));
    return 0;
}

/* Irreversibly locks kernel module loading (rescue mode, no sterowniki.img or one that did not pass; ADR 0134).
 * Uses a private detached proc mount since /rdzen/jadro/proc has subset=pid. Only callable before zamknij_klatke(). */
static void zablokuj_moduly(void)
{
    int fs = (int)syscall(SYS_fsopen, "proc", 1u /* FSOPEN_CLOEXEC */);
    int m = -1, fd = -1, err = 0;
    ssize_t w = -1;
    if (fs < 0)
        err = errno;
    else if (syscall(SYS_fsconfig, fs, 6u /* FSCONFIG_CMD_CREATE */, NULL, NULL, 0) != 0 ||
             (m = (int)syscall(SYS_fsmount, fs, 1u /* FSMOUNT_CLOEXEC */, 0x2u | 0x4u | 0x8u)) < 0)
        err = errno;
    if (fs >= 0)
        close(fs);
    if (m >= 0) {
        fd = openat(m, "sys/kernel/modules_disabled", O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
        if (fd < 0) {
            err = errno;
        } else {
            do {
                w = write(fd, "1", 1);
            } while (w < 0 && errno == EINTR);
            if (w != 1)
                err = w < 0 ? errno : EIO;
            close(fd);
        }
        close(m);
    }
    if (w == 1)
        k1_log(TAG, "ładowanie modułów zablokowane (modules_disabled=1)");
    else
        k1_log(TAG, "modules_disabled=1: %s", strerror(err));
}

static void daj_puls(void)
{
    uint8_t b = 1;
    if (write(puls, &b, 1) < 0 && errno != EAGAIN)
        k1_log(TAG, "puls: %s", strerror(errno));
}

/* The worker: serves nadzorca until it closes the channel. A message it does not understand is answered, not the end. */
static int pracownik(void)
{
    struct k1_komunikat k;
    for (;;) {
        int fd = -1, r = czekaj_komunikat(&k, &fd);
        if (r == 0)
            return 0;
        ws->odpowiada = 1;
        daj_puls();
        if (r > 0 && k.typ == K1_KOM_LAD_ALIAS) {
            obsluz_aliasy(fd, (size_t)k.a);
        } else if (r > 0 && k.typ == K1_KOM_LAD_MODUL) {
            obsluz_test_modul(k.a, k.b);
        } else {
            if (r > 0 && fd >= 0)
                close(fd);
            wyslij_wynik(-1, 0, 0);
        }
        daj_puls();
    }
}

static pid_t nowy_pracownik(int *odczyt)
{
    int p[2];
    pid_t pid;
    if (pipe2(p, O_CLOEXEC | O_NONBLOCK) != 0)
        return -1;
    pid = fork();
    if (pid == 0) {
        close(p[0]);
        puls = p[1];
        _exit(prctl(PR_SET_PDEATHSIG, SIGKILL, 0, 0, 0) == 0 ? pracownik() : 1);
    }
    close(p[1]);
    *odczyt = p[0];
    return pid;
}

/* Waits until the worker ends or one module holds it too long (killed: the kernel lets it go when that module is done).
 * 1: nadzorca closed the channel, 0: a successor is needed. */
static int pilnuj(pid_t pid, int odczyt)
{
    int modul = 0, ile = 0, st;
    uint8_t b[16];
    for (;;) {
        struct pollfd p = { odczyt, POLLIN, 0 };
        int r = poll(&p, 1, ws->odpowiada ? PATRZ_MS : -1);
        if (r > 0 && (p.revents & POLLIN))
            while (read(odczyt, b, sizeof b) > 0)
                ;
        else if (r > 0) { /* the worker's end of the pipe is gone */
            while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
                ;
            return WIFEXITED(st) && WEXITSTATUS(st) == 0;
        }
        if (r == 0) {
            ile = ws->teraz != 0 && ws->teraz == modul ? ile + 1 : 0;
            modul = ws->teraz;
            if (ile < MODUL_MS / PATRZ_MS)
                continue;
            kill(pid, SIGKILL);
            return 0;
        }
    }
}

static int opiekun(void)
{
    for (int i = 0; i < PRACOWNICY; i++) {
        int odczyt = -1, koniec;
        pid_t pid = nowy_pracownik(&odczyt);
        if (pid < 0) {
            k1_log(TAG, "pracownik: %s", strerror(errno));
            return 1;
        }
        koniec = pilnuj(pid, odczyt);
        close(odczyt);
        if (koniec)
            return 0;
        if (ws->teraz > 0) {
            ws->probowane[ws->teraz - 1] = 1;
            k1_log(TAG, "moduł %s: zatrzymał ładowanie — pomijam go", k1_moduly_nazwa(&indeks, (uint32_t)ws->teraz - 1));
        } else {
            k1_log(TAG, "pracownik skończył się sam — następny");
        }
        ws->teraz = 0;
        if (ws->odpowiada)
            wyslij_wynik(-1, 0, 1);
    }
    return 1;
}

int main(void)
{
    struct k1_komunikat k;
    int fd = -1, r = czekaj_komunikat(&k, &fd);
    if (r == 0) {
        zablokuj_moduly();
        return 0; /* clean exit: rescue mode, or no sterowniki.img */
    }
    if (r < 0 || k.typ != K1_KOM_LAD_ZAMONTUJ) {
        if (fd >= 0)
            close(fd);
        zablokuj_moduly();
        return 1;
    }
    if (zamontuj_obraz(&k, fd) != 0) {
        zablokuj_moduly();
        return 1;
    }
    zamknij_klatke(ster_dir);
    if (wczytaj_indeks() != 0) {
        wyslij_wynik(-1, 0, 0);
        return 1;
    }
    ws = mmap(NULL, sizeof *ws, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (ws == MAP_FAILED)
        k1_koniec(TAG, "pamięć wspólna: %s", strerror(errno));
    wyslij_wynik(0, 0, 0);
    return opiekun();
}
