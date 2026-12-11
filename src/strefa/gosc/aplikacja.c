/* K1 gosc — the program that starts an application from the Sklep in its zone (0.14.0 step 3, ADR 0070; aplikacja.h).
 * The zone's image is the base image with the application's layer (its libraries — no files of the application: ADR
 * 0064 pkt 5); k1.aplikacja=<obraz> on the command line (the VMM, from the row of K1_STREFY) names its row of
 * K1_APL_STREFY. At every start, in a session as the browser's (sesja.c — the home on the session's disk, the relay, the
 * agent, the compositor): the newest package from the maker's site when it is newer than the one on the disk
 * (aplikacja_paczka.c; K1's start screen shows "Pobieram: Discord… N %" from "etap pobieranie N"), the settings K1 needs
 * written once, then the program as user 1000 until it ends or the VMM closes the machine (sesja_petla). No package on
 * the disk and no answer from the maker (the first start without the network): K1's start screen says the application
 * needs the internet the first time ("etap bez-sieci"), and the program asks again every BEZ_SIECI_S seconds. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define BEZ_SIECI_S 10
#define PULSE_BIN "/usr/bin/pulseaudio"
#define PULSE_KAT "/run/k1/pulse"
#define PULSE_GNIAZDO PULSE_KAT "/native"

#define X_WIERSZ(o, ad, h, pl, kat, pr, ust, tr, ms, pa) { o, ad, h, pl, kat, pr, ust, tr, ms, pa },
static const struct apl_strefy apl_strefy[] = { K1_APL_STREFY(X_WIERSZ) };

/* The row named by k1.aplikacja=<obraz> on the kernel's command line, or NULL. */
static const struct apl_strefy *wiersz(void)
{
    char b[2048], n[64];
    const char *p;
    ssize_t r;
    size_t i;
    int fd = open("/proc/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return NULL;
    r = read(fd, b, sizeof b - 1);
    close(fd);
    if (r <= 0)
        return NULL;
    b[r] = '\0';
    if ((p = strstr(b, " k1.aplikacja=")) == NULL)
        return NULL;
    p += 14;
    for (i = 0; i + 1 < sizeof n && p[i] != '\0' && p[i] != ' ' && p[i] != '\n'; i++)
        n[i] = p[i];
    n[i] = '\0';
    for (i = 0; i < sizeof apl_strefy / sizeof apl_strefy[0]; i++)
        if (strcmp(apl_strefy[i].obraz, n) == 0)
            return &apl_strefy[i];
    return NULL;
}

int aplikacja_jest(void)
{
    return wiersz() != NULL && sesja_kompozytor_jest();
}

/* The settings file of the row under the home, written once (the user's own changes then stay): its folders too. */
static void ustawienia(const struct apl_strefy *a)
{
    char p[200], *k;
    int fd;
    if (a->ustawienia[0] == '\0')
        return;
    snprintf(p, sizeof p, SESJA_DOM "/%s", a->ustawienia);
    for (k = strchr(p + strlen(SESJA_DOM) + 1, '/'); k != NULL; k = strchr(k + 1, '/')) {
        *k = '\0';
        sesja_katalog(p);
        *k = '/';
    }
    fd = open(p, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        if (errno != EEXIST)
            loguj("aplikacja: ustawienia: %s", strerror(errno));
        return;
    }
    if (write(fd, a->ustawienia_tresc, strlen(a->ustawienia_tresc)) != (ssize_t)strlen(a->ustawienia_tresc) ||
        fchown(fd, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) != 0)
        loguj("aplikacja: ustawienia: %s", strerror(errno));
    close(fd);
    loguj("aplikacja: ustawienia K1 zapisane (pierwszy start)");
}

/* No package and no answer: "etap bez-sieci" once, then again every BEZ_SIECI_S s until there is one — APL_JEST — or
 * the VMM closes the machine — APL_ZAMKNIJ. */
static int czekaj_na_siec(struct apl_pobieranie *p)
{
    int r;
    loguj("aplikacja: pierwszy start bez sieci — czekam");
    if (p->ster >= 0 && write(p->ster, "etap bez-sieci\n", 15) != 15)
        loguj("kanał sterujący: zapis nieudany");
    for (;;) {
        struct pollfd f = { p->ster, POLLIN, 0 };
        if (poll(&f, p->ster >= 0, BEZ_SIECI_S * 1000) > 0) {
            char b[64];
            ssize_t n = read(p->ster, b, sizeof b - 1);
            if (n <= 0 || (b[n] = '\0', strstr(b, "zamknij") != NULL))
                return APL_ZAMKNIJ;
            continue;
        }
        if ((r = apl_odswiez(p)) != APL_BRAK)
            return r;
    }
}

/* 0.20.15 (#15): minimal PulseAudio server when the application's layer includes it (Discord): direct ALSA sink on
 * virtio-snd, ALSA source only when the microphone switch exposed /dev/snd/pcmC0D0c, idle suspend after 1 s (T4: the
 * capture device stays closed whenever no call uses it), local socket in /run/k1/pulse/native. 0.20.17 (#15): a module
 * given with -L that fails ends the whole server — then it starts again without the source (sound without the
 * microphone, said in the log), and a server that ended is not waited for. The pid, or -1. */
static pid_t pulse_start(int mik)
{
    static char *const env_pa[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_RUNTIME_DIR=/run/k1",
                                    "PULSE_RUNTIME_PATH=" PULSE_KAT, "PULSE_STATE_PATH=" PULSE_KAT, NULL };
    static char *const stale[] = { "pulseaudio", "-n", "--realtime=no", "--high-priority=no", "--no-cpu-limit=yes",
                                   "--disallow-exit=yes", "--disallow-module-loading=yes", "--exit-idle-time=-1",
                                   "--use-pid-file=no", "--daemonize=no", "--log-target=stderr", "--log-level=error" };
    char *argv[24];
    unsigned n = 0;
    for (; n < sizeof stale / sizeof stale[0]; n++)
        argv[n] = stale[n];
    if (access("/dev/snd/pcmC0D0p", F_OK) == 0) {
        argv[n++] = "-L";
        argv[n++] = "module-alsa-sink device=hw:0,0 sink_name=k1_wyjscie format=s16le rate=48000 channels=2 "
                    "fragments=4 fragment_size=4096 tsched=0 sink_properties=device.description=K1";
    }
    if (mik) {
        argv[n++] = "-L";
        argv[n++] = "module-alsa-source device=hw:0,0 source_name=k1_mikrofon format=s16le rate=48000 channels=2 "
                    "fragments=4 fragment_size=4096 tsched=0 source_properties=device.description=Mikrofon";
    }
    argv[n++] = "-L";
    argv[n++] = "module-native-protocol-unix socket=" PULSE_GNIAZDO " auth-anonymous=1 auth-cookie-enabled=0";
    argv[n++] = "-L";
    argv[n++] = "module-suspend-on-idle timeout=1";
    argv[n] = NULL;
    return sesja_uruchom(PULSE_BIN, argv, env_pa, SESJA_UZYTKOWNIK, -1);
}

/* 1: its socket is there; -1: it ended (reaped here); 0: still starting after 10 s (slow under emulation — not a
 * failure: a second server would only fight it for the card). */
static int pulse_gotowy(pid_t pid)
{
    for (int i = 0; i < 200; i++) {
        struct timespec t = { 0, 50 * 1000 * 1000 };
        int st;
        if (access(PULSE_GNIAZDO, F_OK) == 0)
            return 1;
        if (waitpid(pid, &st, WNOHANG) == pid) {
            loguj("dźwięk: serwer PulseAudio zakończony (%d)", WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
            return -1;
        }
        nanosleep(&t, NULL);
    }
    return access(PULSE_GNIAZDO, F_OK) == 0;
}

static int dzwiek_serwer(void)
{
    pid_t pid;
    int mik;
    if (access(PULSE_BIN, X_OK) != 0 || sesja_katalog(PULSE_KAT) != 0)
        return 0;
    mik = access("/dev/snd/pcmC0D0c", F_OK) == 0;
    if ((pid = pulse_start(mik)) < 0)
        return 0;
    if (pulse_gotowy(pid) < 0 && mik) {
        loguj("dźwięk: wejście PulseAudio (mikrofon) nie wystartowało — serwer bez mikrofonu");
        mik = 0;
        if ((pid = pulse_start(0)) < 0)
            return 0;
        pulse_gotowy(pid);
    }
    if (access(PULSE_GNIAZDO, F_OK) != 0) {
        loguj("dźwięk: serwer PulseAudio nie wystartował");
        return 0;
    }
    loguj("dźwięk: serwer PulseAudio gotowy (mikrofon: %s)", mik ? "tak" : "nie");
    return 1;
}

void aplikacja(int ster, int test)
{
    char *env[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_CONFIG_HOME=" SESJA_DOM "/.config",
                    "XDG_RUNTIME_DIR=/run/k1", "WAYLAND_DISPLAY=wayland-0", "XDG_SESSION_TYPE=wayland",
                    "ELECTRON_OZONE_PLATFORM_HINT=wayland", "LANG=C.UTF-8", "GSETTINGS_BACKEND=memory",
                    /* the relay's HTTP CONNECT (przekaznik/http.c): Discord's updater knows no SOCKS5;
                     * Chromium takes the same from the environment */
                    "HTTPS_PROXY=http://127.0.0.1:1081", "HTTP_PROXY=http://127.0.0.1:1081",
                    "https_proxy=http://127.0.0.1:1081", "http_proxy=http://127.0.0.1:1081",
                    "NO_PROXY=127.0.0.1,localhost", "no_proxy=127.0.0.1,localhost",
                    NULL, NULL, NULL }; /* no D-Bus in the zone: GSettings not in dconf; +2 slots for PulseAudio */
    const struct apl_strefy *a = wiersz();
    struct apl_pobieranie p = { a, test, ster, "" };
    struct sesja s;
    char program[300];
    char *argv[] = { NULL, "--ozone-platform=wayland", NULL, NULL };
    int z_grafika;
    pid_t pid;
    int r;
    sesja_przygotuj(&s, ster, 1); /* its home exec: the application runs from it (aplikacja_paczka.c, its updater) */
    s.pasek = a->pasek;           /* 0.15.0: its own top bar hidden by the compositor */
    sesja_kompozytor(&s); /* the relay first: the package comes through it */
    r = apl_odswiez(&p);
    if (r == APL_BRAK)
        r = czekaj_na_siec(&p);
    if (r != APL_JEST) {
        loguj("aplikacja: zamknięta przed startem");
        sesja_koniec(&s);
        return;
    }
    ustawienia(a);
    if (dzwiek_serwer()) {
        env[15] = "PULSE_SERVER=unix:" PULSE_GNIAZDO;
        env[16] = "PULSE_AUTOSPAWN=no";
    }
    snprintf(program, sizeof program, "%s/%s", apl_katalog(a), a->program);
    argv[0] = (char *)a->program;
    /* without fast graphics the processor draws (as the browser); 0.20.17 (#19): with it, Chromium's GPU process without
     * its own sandbox (the zone is the sandbox: a machine of its own) — and a try: no window, then again without it */
    for (z_grafika = s.grafika;; z_grafika = 0) {
        argv[2] = z_grafika ? "--disable-gpu-sandbox" : "--disable-gpu";
        s.proba = z_grafika;
        pid = sesja_uruchom(program, argv, env, SESJA_UZYTKOWNIK, -1);
        loguj("aplikacja %s uruchomiona (wersja %s%s)", a->obraz, p.wersja, z_grafika ? ", szybka grafika" : "");
        sesja_petla(&s, pid, a->zamknij_ms);
        if (!s.bez_okna)
            break;
        loguj("aplikacja: z szybką grafiką bez okna — od nowa bez niej");
        if (ster >= 0 && write(ster, "grafika bez\n", 12) != 12)
            loguj("kanał sterujący: zapis nieudany");
    }
    sesja_koniec(&s);
}
