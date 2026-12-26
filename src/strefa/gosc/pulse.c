/* K1 gosc — the PulseAudio server of an application from the Sklep whose layer includes it (Discord; 0.20.15, #15):
 * started before the application, as user 1000, on the zone's sound card (virtio-snd of the VMM); the application talks
 * to it through PULSE_GNIAZDO (aplikacja.h). Direct ALSA sink on the card, ALSA source only when the microphone switch
 * exposed the card's input, idle suspend after 1 s (T4: the capture device stays closed whenever no call uses it).
 *
 * 0.20.18 (Discord ended on the Zephyrus with two crashes of its window, signal 11): PulseAudio does not end when a
 * module given with -L fails — it runs on without that device, and with no output at all Discord's window crashes at
 * once and Discord quits (reproduced on the stand: a server with only a source, or with no device). So the server
 * always has an output: the card's, or a silent one in its place when the card's did not start or the zone has none.
 * Which module failed — from the server's own log (PULSE_LOG, errors only); a server that ended drops the microphone
 * first, then the card's output. The VMM hears "dzwiek W M" (numbers only — sterowanie.c logs them in fixed words). */
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define PULSE_BIN "/usr/bin/pulseaudio"
#define PULSE_LOG PULSE_KAT "/log"
#define WYJSCIE "/dev/snd/pcmC0D0p"
#define WEJSCIE "/dev/snd/pcmC0D0c"
#define KARTA_CZEKAJ_MS 3000
#define GOTOWY_MS 40000
#define STARTY 3

enum { W_KARTA = 1, W_CISZA_BLAD = 2, W_CISZA_BRAK = 3 }; /* the output: "dzwiek W …" */
enum { M_BRAK = 0, M_KARTA = 1, M_BLAD = 2 };              /* the microphone: "dzwiek … M" */

static void czekaj_ms(long ms)
{
    struct timespec t = { ms / 1000, (ms % 1000) * 1000 * 1000 };
    nanosleep(&t, NULL);
}

/* 1: the VMM gave the zone a sound card (a virtio device of type 25, VIRTIO_ID_SOUND) */
static int karta_w_strefie(void)
{
    DIR *d = opendir("/sys/bus/virtio/devices");
    struct dirent *e;
    int jest = 0;
    while (d != NULL && !jest && (e = readdir(d)) != NULL) {
        char p[300], typ[16] = "";
        FILE *f;
        if (e->d_name[0] == '.')
            continue;
        snprintf(p, sizeof p, "/sys/bus/virtio/devices/%s/device", e->d_name);
        if ((f = fopen(p, "r")) != NULL) {
            jest = fgets(typ, sizeof typ, f) != NULL && strncmp(typ, "0x0019", 6) == 0;
            fclose(f);
        }
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

/* The card's nodes may come after the session gave them to the user (sesja_przygotuj): wait for its output and give
 * them again, so that PulseAudio (user 1000) can open them. */
static void czekaj_na_karte(void)
{
    int ms = 0;
    if (!karta_w_strefie())
        return;
    for (; ms < KARTA_CZEKAJ_MS && access(WYJSCIE, F_OK) != 0; ms += 50)
        czekaj_ms(50);
    if (ms > 0)
        loguj("dźwięk: węzły karty po %d ms", ms);
    sesja_dzwiek_dla_uzytkownika();
}

/* The server with the card's output (karta) or a silent one in its place, with the card's input (mik) or none */
static pid_t pulse_start(int karta, int mik)
{
    static char *const env_pa[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_RUNTIME_DIR=/run/k1",
                                    "PULSE_RUNTIME_PATH=" PULSE_KAT, "PULSE_STATE_PATH=" PULSE_KAT, NULL };
    static char *const stale[] = { "pulseaudio", "-n", "--realtime=no", "--high-priority=no", "--no-cpu-limit=yes",
                                   "--disallow-exit=yes", "--disallow-module-loading=yes", "--exit-idle-time=-1",
                                   "--use-pid-file=no", "--daemonize=no", "--log-target=file:" PULSE_LOG,
                                   "--log-level=error" };
    char *argv[24];
    unsigned n = 0;
    for (; n < sizeof stale / sizeof stale[0]; n++)
        argv[n] = stale[n];
    argv[n++] = "-L";
    argv[n++] = karta ? "module-alsa-sink device=hw:0,0 sink_name=k1_wyjscie format=s16le rate=48000 channels=2 "
                        "fragments=4 fragment_size=4096 tsched=0 sink_properties=device.description=K1"
                      : "module-null-sink sink_name=k1_wyjscie format=s16le rate=48000 channels=2 "
                        "sink_properties=device.description=K1";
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
    unlink(PULSE_LOG);
    unlink(PULSE_GNIAZDO);
    return sesja_uruchom(PULSE_BIN, argv, env_pa, SESJA_UZYTKOWNIK, -1);
}

/* 1: its socket is there; -1: it ended (reaped here); 0: still starting after GOTOWY_MS — not a failure (a second server
 * would only fight it for the card), but the program would start without a sound server, and Discord crashes then: a slow
 * computer gets the time it needs (0.30.2; before, 10 s). */
static int pulse_gotowy(pid_t pid)
{
    for (int i = 0; i < GOTOWY_MS / 50; i++) {
        int st;
        if (access(PULSE_GNIAZDO, F_OK) == 0)
            return 1;
        if (waitpid(pid, &st, WNOHANG) == pid) {
            loguj("dźwięk: serwer PulseAudio zakończony (%d)", WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
            return -1;
        }
        czekaj_ms(50);
    }
    return access(PULSE_GNIAZDO, F_OK) == 0;
}

/* 1: the server's log says that the module did not load */
static int nie_wystartowal(const char *modul)
{
    char b[8192], wzor[96];
    ssize_t n;
    int fd = open(PULSE_LOG, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return 0;
    n = read(fd, b, sizeof b - 1);
    close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    snprintf(wzor, sizeof wzor, "Failed to load module \"%s\"", modul);
    return strstr(b, wzor) != NULL;
}

static void zatrzymaj(pid_t pid)
{
    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
}

int pulse_serwer(int ster)
{
    pid_t pid = -1;
    int w, m, r = -1, i;
    char linia[32];
    if (access(PULSE_BIN, X_OK) != 0 || sesja_katalog(PULSE_KAT) != 0)
        return 0;
    czekaj_na_karte();
    w = access(WYJSCIE, F_OK) == 0 ? W_KARTA : W_CISZA_BRAK;
    m = access(WEJSCIE, F_OK) == 0 ? M_KARTA : M_BRAK;
    for (i = 0; i < STARTY; i++) {
        int zle_w, zle_m;
        if ((pid = pulse_start(w == W_KARTA, m == M_KARTA)) < 0)
            return 0;
        r = pulse_gotowy(pid);
        /* a server that ended: the microphone first (0.20.15: its module ended it), then the card's output */
        zle_m = m == M_KARTA && (r < 0 || nie_wystartowal("module-alsa-source"));
        zle_w = w == W_KARTA && (r < 0 ? m != M_KARTA : nie_wystartowal("module-alsa-sink"));
        if (r >= 0 && !zle_w && !zle_m)
            break;
        if (r >= 0)
            zatrzymaj(pid);
        r = -1;
        if (zle_m)
            m = M_BLAD;
        if (zle_w)
            w = W_CISZA_BLAD;
    }
    snprintf(linia, sizeof linia, "dzwiek %d %d\n", w, m);
    if (ster >= 0 && write(ster, linia, strlen(linia)) != (ssize_t)strlen(linia))
        loguj("kanał sterujący: zapis nieudany");
    if (r < 0 || access(PULSE_GNIAZDO, F_OK) != 0) {
        loguj("dźwięk: serwer PulseAudio nie wystartował");
        return 0;
    }
    loguj("dźwięk: serwer PulseAudio gotowy (wyjście %d, mikrofon %d)", w, m);
    return 1;
}
