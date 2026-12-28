/* K1 gosc — the session of a zone with a window (split from przegladarka.c in 0.14.0 step 3, readability rule 7: the
 * same for the browser and an application from the Sklep — Discord). gosc (PID 1 of the machine) prepares the session —
 * tmpfs for /tmp, /run, /dev/shm; the home of user 1000 on the session's disk (a session that remembers, 0.10.0 step 5)
 * or on tmpfs; the loopback; the sound card's nodes for the user; a machine id — and starts, in this order, the relay
 * (przekaznik: the only way out), the agent (files into Pliki, 0.11.0 step 2) and the compositor (the guest's display and
 * input). Then the program of the session (the browser, the application) runs as user 1000; sesja_petla() reaps every
 * child, passes the compositor's lines to the VMM and the VMM's "pelny 0" and "widoczne 0/1" (0.20.10) to the
 * compositor, and closes: on "zamknij" the windows are closed (the compositor, SIGUSR1) and the program quits by itself,
 * saving its data; SIGTERM only when it has not quit in the row's time, the end ZAMYKANIE_RESZTA_MS later.
 * 0.10.0 step 3 (S26): the VMM hears why the program ended by itself ("koniec pamiec|awaria|sam"), and when a page ended
 * for lack of memory ("pamiec strona"); the program goes last when memory runs out (pamiec.c). 0.10.1 step 1 (S13,
 * S15): every 5 s the counters, and who ended ("kto"). Paths here are the zone image's (Debian's tree), never K1's. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <net/if.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "k1_skala.h"
#include "okno_gniazdo.h"
#include "powiad_gniazdo.h"

#include "gosc.h"

#define KOMPOZYTOR "/usr/lib/k1/kompozytor"
#define PRZEKAZNIK "/usr/lib/k1/przekaznik"
#define AGENT "/usr/lib/k1/agent"           /* 0.11.0 step 2 (ADR 0052): the files of the session into Pliki */
#define SCHOWEK "/run/k1/schowek"           /* 0.11.0 step 5: the compositor's FIFO to the agent (the clipboard) */
#define WAYLAND "/run/k1/wayland-0"
#define AGENT_KONCZY_MS 12000

int sesja_kompozytor_jest(void)
{
    return access(KOMPOZYTOR, X_OK) == 0;
}

void katalog_tmpfs(const char *gdzie, const char *opcje, uid_t wlasciciel)
{
    mkdir(gdzie, 0755);
    if (mount("tmpfs", gdzie, "tmpfs", MS_NOSUID | MS_NODEV, opcje) != 0)
        loguj("montowanie %s: %s", gdzie, strerror(errno));
    else if (wlasciciel != 0 && chown(gdzie, wlasciciel, wlasciciel) != 0)
        loguj("chown %s: %s", gdzie, strerror(errno));
}

/* 0.12.0 step 3: the sound card's nodes (/dev/snd: virtio-snd of the VMM — root's only in devtmpfs) for the program's
 * user, which plays through ALSA (T6 = A). */
void sesja_dzwiek_dla_uzytkownika(void)
{
    DIR *d = opendir("/dev/snd");
    struct dirent *e;
    int n = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[300];
        if (e->d_name[0] == '.')
            continue;
        snprintf(p, sizeof p, "/dev/snd/%s", e->d_name);
        n += chown(p, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) == 0;
    }
    if (d != NULL)
        closedir(d);
    loguj("dźwięk: %d węzłów karty dla programu sesji", n);
}

/* 0.15.5 (audit of fast graphics, #1): the card's render nodes for the program's user. devtmpfs makes every node
 * root's with 0600 unless the subsystem's devnode() says otherwise (drivers/base/devtmpfs.c), and drm_devnode()
 * (drivers/gpu/drm/drm_sysfs.c) gives only the name — without udev the browser (user 1000) got EACCES on
 * /dev/dri/renderD128, and Firefox, Mesa and our VA driver quietly drew and decoded with the processor. Only the render
 * nodes: card0 (the display, DRM master) stays the compositor's. The number of nodes given. */
int sesja_karta_dla_uzytkownika(void)
{
    DIR *d = opendir("/dev/dri");
    struct dirent *e;
    int n = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[300];
        if (strncmp(e->d_name, "renderD", 7) != 0)
            continue;
        snprintf(p, sizeof p, "/dev/dri/%s", e->d_name);
        n += chown(p, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) == 0;
    }
    if (d != NULL)
        closedir(d);
    loguj("szybka grafika: %d węzłów render karty dla programu sesji", n);
    return n;
}

/* The loopback: the program reaches the relay on 127.0.0.1 (the zone has no other interface). */
void petla_zwrotna(void)
{
    struct ifreq r;
    int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    memset(&r, 0, sizeof r);
    strcpy(r.ifr_name, "lo");
    if (s < 0 || ioctl(s, SIOCGIFFLAGS, &r) != 0 || (r.ifr_flags |= IFF_UP, ioctl(s, SIOCSIFFLAGS, &r)) != 0)
        loguj("lo: %s", strerror(errno));
    if (s >= 0)
        close(s);
}

/* GLib (D-Bus) wants a machine id: /etc/machine-id in the image points here — a new one for every machine. */
static void id_maszyny(void)
{
    unsigned char b[16];
    char h[34];
    int i, fd;
    if (getrandom(b, sizeof b, 0) != (ssize_t)sizeof b)
        return;
    for (i = 0; i < 16; i++) {
        h[2 * i] = "0123456789abcdef"[b[i] >> 4];
        h[2 * i + 1] = "0123456789abcdef"[b[i] & 15];
    }
    h[32] = '\n';
    fd = open("/run/machine-id", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0444);
    if (fd < 0 || write(fd, h, 33) != 33)
        loguj("machine-id: %s", strerror(errno));
    if (fd >= 0)
        close(fd);
}

pid_t sesja_uruchom(const char *program, char *const argv[], char *const env[], uid_t uid, int fd3)
{
    const int fd[2] = { fd3, -1 };
    return sesja_uruchom_z(program, argv, env, uid, fd);
}

pid_t sesja_uruchom_z(const char *program, char *const argv[], char *const env[], uid_t uid, const int fd[2])
{
    pid_t p = fork();
    if (p == 0) {
        setpgid(0, 0); /* 0.20.17: its own group — a failed try ends with all its children (sesja_petla) */
        int k[2] = { -1, -1 }; /* out of the way of 3 and 4 first; dup2 clears CLOEXEC */
        for (int i = 0; i < 2; i++)
            if (fd[i] >= 0 && (k[i] = fcntl(fd[i], F_DUPFD_CLOEXEC, 10)) < 0)
                _exit(126);
        for (int i = 0; i < 2; i++)
            if (k[i] >= 0 && dup2(k[i], 3 + i) != 3 + i)
                _exit(126);
        if (uid != 0 && (setgroups(0, NULL) != 0 || setgid(uid) != 0 || setuid(uid) != 0))
            _exit(126);
        execve(program, argv, env);
        _exit(127);
    }
    if (p < 0)
        loguj("fork: %s", strerror(errno));
    return p;
}

int sesja_katalog(const char *sciezka)
{
    if ((mkdir(sciezka, 0700) != 0 && errno != EEXIST) || chown(sciezka, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) != 0) {
        loguj("katalog domowy: %s", strerror(errno));
        return -1;
    }
    return 0;
}

/* The kernel's command line into b (n bytes); 0, or -1 when it cannot be read. */
static int linia_jadra(char *b, size_t n)
{
    ssize_t r;
    int fd = open("/proc/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    r = read(fd, b, n - 1);
    close(fd);
    if (r <= 0)
        return -1;
    b[r] = '\0';
    return 0;
}

int sesja_z_linii(const char *opcja)
{
    char b[2048];
    return linia_jadra(b, sizeof b) == 0 && strstr(b, opcja) != NULL;
}

int sesja_skala(void)
{
    char b[2048];
    const char *p;
    long v;
    if (linia_jadra(b, sizeof b) != 0 || (p = strstr(b, " k1.skala=")) == NULL)
        return 100;
    v = strtol(p + strlen(" k1.skala="), NULL, 10);
    return v >= 0 && v <= 1000 && k1_skala_jest((int32_t)v) ? (int)v : 100;
}

void sesja_przygotuj(struct sesja *s, int ster, int wykonywalny)
{
    s->ster = ster;
    s->komp = s->agent = -1;
    s->pasek = 0;
    s->proba = s->bez_okna = s->okno_bylo = s->wznowienia = s->ponownie = s->od_nowa = 0;
    s->pliki = s->linki = -1;
    s->dokumenty = 0;
    s->okno[0] = s->okno[1] = -1;
    if (ster >= 0 && write(ster, "etap start\n", 11) != 11) /* 0.10.2 step 1: the start screen until "etap okno" */
        loguj("kanał sterujący: zapis nieudany");
    katalog_tmpfs("/tmp", "mode=1777", 0);
    katalog_tmpfs("/run", "mode=0755", 0);
    s->dysk = dysk_montuj("/home", wykonywalny) == 0; /* a session that remembers (dysk.c); else in memory */
    if (s->dysk) {
        unsigned zapas = wykonywalny ? DYSK_ZAPAS_PROGRAMU : DYSK_ZAPAS;
        dysk_pilnuj("/home", dysk_powieksz("/home", zapas) < 0 ? 0 : zapas);
    } else
        katalog_tmpfs("/home", "mode=0755", 0);
    katalog_tmpfs("/dev/shm", "mode=1777", 0);
    /* XDG_RUNTIME_DIR of the program: root's, so only the compositor makes its socket there. */
    if (mkdir("/run/k1", 0755) != 0)
        loguj("/run/k1: %s", strerror(errno));
    id_maszyny();
    sesja_katalog(SESJA_DOM);
    sesja_foldery();
    motyw_start();
    petla_zwrotna();
    sesja_dzwiek_dla_uzytkownika();
    s->grafika = sesja_z_linii(" k1.grafika=1");
    if (s->grafika) /* without fast graphics the node stays root's: the program draws with the processor anyway */
        sesja_karta_dla_uzytkownika();
}

static void czekaj_na_gniazdo(void)
{
    int i;
    for (i = 0; i < 200 && access(WAYLAND, F_OK) != 0; i++) {
        struct timespec t = { 0, 50 * 1000 * 1000 };
        nanosleep(&t, NULL);
    }
}

/* A socket on which the session's programs talk to the agent, which listens: K1's window of files (0.28.5, ADR 0105:
 * src/strefa/modul/), notifications (0.32.0, ADR 0128: src/strefa/powiad/). -1: none — the program does without. */
static int gniazdo_agenta(const char *sciezka)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    snprintf(a.sun_path, sizeof a.sun_path, "%s", sciezka);
    if (fd < 0 || bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || chown(sciezka, SESJA_UZYTKOWNIK, 0) != 0 ||
        chmod(sciezka, 0600) != 0 || listen(fd, 4) != 0) {
        loguj("%s: %s", sciezka, strerror(errno));
        if (fd >= 0)
            close(fd);
        unlink(sciezka);
        return -1;
    }
    return fd;
}

void sesja_kompozytor(struct sesja *s)
{
    static char *const env_k1[] = { "PATH=/usr/bin", NULL };
    char pasek[32], *env_komp[] = { "PATH=/usr/bin", NULL, NULL, NULL };
    char *a_komp[] = { "kompozytor", NULL }, *a_prze[] = { "przekaznik", NULL, NULL };
    char *a_agent[] = { "agent", sesja_folder(SESJA_POBRANE), sesja_folder(SESJA_Z_K1), SESJA_OTWORZ, SCHOWEK,
                        s->pliki >= 0 ? SESJA_OTWORZ_PROGRAM : "-", "-", "-", NULL };
    int karta = rozmowy_karta(); /* 0.14.0 step 4: voice calls — the card k1udp for the relay */
    const int gniazda[2] = { gniazdo_agenta(OKNO_GNIAZDO), gniazdo_agenta(POWIAD_GNIAZDO) };
    if (karta >= 0)
        a_prze[1] = "udp";
    sesja_uruchom(PRZEKAZNIK, a_prze, env_k1, SESJA_UZYTKOWNIK, karta);
    if (karta >= 0)
        close(karta);
    if (gniazda[0] >= 0)
        a_agent[6] = "okno";
    if (gniazda[1] >= 0)
        a_agent[7] = "powiadomienia";
    s->agent = sesja_uruchom_z(AGENT, a_agent, env_k1, SESJA_UZYTKOWNIK, gniazda); /* 0.11.0 step 2: finished downloads to K1 */
    for (int i = 0; i < 2; i++)
        if (gniazda[i] >= 0)
            close(gniazda[i]);
    if (pipe2(s->okno, O_CLOEXEC | O_NONBLOCK) != 0)
        s->okno[0] = s->okno[1] = -1;
    if (s->grafika)
        env_komp[1] = "K1_GRAFIKA=1";
    if (s->pasek > 0) { /* 0.15.0: an application's own top bar (aplikacja.h) */
        snprintf(pasek, sizeof pasek, "K1_UKRYJ_PASEK=%d", s->pasek);
        env_komp[s->grafika ? 2 : 1] = pasek;
    }
    s->komp = sesja_uruchom(KOMPOZYTOR, a_komp, env_komp, 0, s->okno[1]);
    if (s->okno[1] >= 0)
        close(s->okno[1]);
    s->okno[1] = -1;
    czekaj_na_gniazdo();
}

/* 0.28.5 (ADR 0104): the program ended — maybe right after its last Ctrl+S: the agent brings what it saved to K1 (its own
 * limit: KONIEC_MS), at most AGENT_KONCZY_MS. The compositor and the relay end with the machine. */
static void agent_konczy(pid_t agent)
{
    const struct timespec t = { 0, 20 * 1000 * 1000 };
    if (agent <= 0 || kill(agent, SIGTERM) != 0)
        return;
    for (int i = 0; i < AGENT_KONCZY_MS / 20; i++) {
        pid_t p;
        while ((p = waitpid(-1, NULL, WNOHANG)) > 0)
            if (p == agent)
                return;
        if (p < 0) /* no children: it had ended before */
            return;
        nanosleep(&t, NULL);
    }
    loguj("agent nie skończył na czas");
}

void sesja_koniec(struct sesja *s)
{
    agent_konczy(s->agent);
    kill(-1, SIGKILL);
    while (waitpid(-1, NULL, 0) > 0) /* nothing holds the disk any more */
        ;
    if (s->dysk)
        dysk_odmontuj("/home");
}
