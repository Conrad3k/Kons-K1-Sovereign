/* K1 gosc — the PulseAudio server of an application from the Sklep whose layer includes it (Discord; 0.20.15, #15):
 * started before the application, as user 1000, on the zone's sound card (virtio-snd of the VMM); the application talks
 * to it through PULSE_GNIAZDO (aplikacja.h). */
#include <stdio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define PULSE_BIN "/usr/bin/pulseaudio"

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

int pulse_serwer(void)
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
