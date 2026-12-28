/* K1 — the program that plays Spotify in scripts/test-spotify.sh (0.32.6, ADR 0132): the test server packs it as
 * usr/share/spotify/spotify in a .deb; gosc/aplikacja.c in the zone unpacks it and runs it as Spotify. It tells the test
 * what it found by its exit code (the VMM logs it): 50 — not the arguments, the proxy or the language Spotify gets; 54 —
 * no PulseAudio; 55 — no session bus, without which Spotify's window never opens (gosc/szyna.c); 56 — not K1's settings;
 * 57 — no network card, without which Chromium says it is offline (gosc/karta.c). In the first start also the browser of
 * its links (gosc/linki.c), as in a login: an address with the port the program listens on, then the answer there — 58: no
 * browser came to the compositor, 59: it did not close after the answer, 60: the program can read the browser's memory;
 * 61: /etc/machine-id is invalid, changed between restarts, or /home/.k1-machine-id is accessible to user 1000.
 * Version 1 then ends (51). Version 2 first takes the whole session's disk, which K1 lets grow meanwhile (dysk_rosnie.c),
 * to its end (52; 53: the disk did not grow) — the next version has to fit on it all the same. Static, built like gosc. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef WERSJA
#error "WERSJA (1 or 2) from the build"
#endif

static int rowne(const char *zmienna, const char *ma_byc)
{
    const char *s = getenv(zmienna);
    return s != NULL && strcmp(s, ma_byc) == 0;
}

static int polacz(const char *gniazdo)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    strncpy(a.sun_path, gniazdo, sizeof a.sun_path - 1);
    if (fd >= 0 && connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/* The bus knows its user and takes a client (D-Bus: AUTH EXTERNAL with the uid as hexadecimal text: "1000") */
static int szyna_dziala(void)
{
    static const char z[] = "\0AUTH EXTERNAL 31303030\r\n";
    char b[4] = "";
    int fd = rowne("DBUS_SESSION_BUS_ADDRESS", "unix:path=/run/k1/szyna/gniazdo") ? polacz("/run/k1/szyna/gniazdo") : -1;
    int ok = fd >= 0 && write(fd, z, sizeof z - 1) == (ssize_t)sizeof z - 1 && read(fd, b, 3) == 3 && memcmp(b, "OK ", 3) == 0;
    if (fd >= 0)
        close(fd);
    return ok;
}

static int ustawienia_k1(void)
{
    char b[512];
    int fd = open("/home/k1/.config/spotify/prefs", O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
    if (fd >= 0)
        close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    return strstr(b, "ui.minimize_to_tray=false\n") != NULL && strstr(b, "network.proxy.mode=2\n") != NULL &&
           strstr(b, "network.proxy.addr=\"127.0.0.1:1081@http\"\n") != NULL &&
           (access("/home/k1/linki-sprawdzone", F_OK) != 0 || strstr(b, "moja=1\n") != NULL);
}

/* A card other than the loopback, up, with a carrier and an address — what Chromium looks for */
static int karta_jest(void)
{
    struct ifaddrs *a, *i;
    const unsigned chce = IFF_UP | IFF_RUNNING;
    int jest = 0;
    if (getifaddrs(&a) != 0)
        return 0;
    for (i = a; i != NULL; i = i->ifa_next)
        jest |= i->ifa_addr != NULL && i->ifa_addr->sa_family == AF_INET && (i->ifa_flags & IFF_LOOPBACK) == 0 &&
                (i->ifa_flags & chce) == chce;
    freeifaddrs(a);
    return jest;
}

#if WERSJA == 1
#define PORT 4381
#define SPRAWDZONE "/home/k1/linki-sprawdzone"
#define ADRES "https://logowanie.k1.test/?redirect_uri=http%3A%2F%2F127.0.0.1%3A4381%2Flogin"
#define PRZEGLADARKA_S 240 /* in the emulation */

static int otworz(const char *program, const char *adres) /* its exit code */
{
    int st = -1;
    pid_t p = fork();
    if (p == 0) {
        execlp(program, program, adres, (char *)NULL); /* by PATH, as Chromium does */
        _exit(127);
    }
    return p > 0 && waitpid(p, &st, 0) == p && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* The oldest process of Firefox, 0: none */
static int firefox(void)
{
    DIR *d = opendir("/proc");
    struct dirent *e;
    int pid = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[64], b[16] = "";
        int nr = atoi(e->d_name), fd;
        snprintf(p, sizeof p, "/proc/%d/comm", nr);
        if (nr <= 0 || (fd = open(p, O_RDONLY | O_CLOEXEC)) < 0)
            continue;
        if (read(fd, b, 11) == 11 && strcmp(b, "firefox-esr") == 0 && (pid == 0 || nr < pid))
            pid = nr;
        close(fd);
    }
    if (d != NULL)
        closedir(d);
    return pid;
}

static int czekaj_na_firefoksa(int jest, int sekund)
{
    const struct timespec t = { 1, 0 };
    for (int i = 0; i < sekund && (firefox() != 0) != jest; i++)
        nanosleep(&t, NULL);
    return (firefox() != 0) == jest;
}

/* 1: a client is connected to the zone's compositor — this program is none, so it is Firefox. A line of /proc/net/unix:
 * "0000: 00000003 00000000 00000000 0001 03 1234 /run/k1/wayland-0", 03: connected, 01: the one that listens. */
static int okno_firefoksa(void)
{
    char w[256];
    int jest = 0;
    FILE *f = fopen("/proc/net/unix", "re");
    while (f != NULL && fgets(w, sizeof w, f) != NULL)
        jest |= strstr(w, "/wayland-0") != NULL && strstr(w, " 0001 03 ") != NULL;
    if (f != NULL)
        fclose(f);
    return jest;
}

/* A login's way: 0, or the exit code */
static int linki(void)
{
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(PORT), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    const struct timespec t = { 1, 0 };
    char p[64];
    int s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), k = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), pid;
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 4) != 0)
        return 58;
    if (otworz("xdg-open", "file:///home/k1/.config/spotify/prefs") != 0 || czekaj_na_firefoksa(1, 5)) /* K1 refuses it */
        return 58;
    if (otworz("xdg-open", ADRES) != 0 || !czekaj_na_firefoksa(1, PRZEGLADARKA_S))
        return 58;
    for (int i = 0; i < PRZEGLADARKA_S && !okno_firefoksa(); i++)
        nanosleep(&t, NULL);
    if ((pid = firefox()) == 0 || !okno_firefoksa())
        return 58;
    snprintf(p, sizeof p, "/proc/%d/mem", pid);
    if (open(p, O_RDONLY | O_CLOEXEC) >= 0) /* another user's */
        return 60;
    if (connect(k, (struct sockaddr *)&a, sizeof a) != 0) /* the page's answer */
        return 58;
    return czekaj_na_firefoksa(0, 60) ? 0 : 59;
}

static int linki_raz(void)
{
    static const char zmiana[] = "ui.minimize_to_tray=false\nnetwork.proxy.mode=0\nmoja=1\n";
    int w, fd;
    if (access(SPRAWDZONE, F_OK) == 0)
        return 0;
    if ((w = linki()) != 0)
        return w;
    fd = open("/home/k1/.config/spotify/prefs", O_WRONLY | O_TRUNC | O_CLOEXEC);
    if (fd < 0 || write(fd, zmiana, sizeof zmiana - 1) != (ssize_t)(sizeof zmiana - 1) || close(fd) != 0)
        return 56;
    if ((fd = open(SPRAWDZONE, O_WRONLY | O_CREAT | O_CLOEXEC, 0600)) >= 0)
        close(fd);
    return 0;
}
#else
#define KAWALEK (16 << 20)
#define ZOSTAJE (8 << 20) /* less than K1 keeps free beside a new version (gosc/aplikacja_paczka.c: ZAPAS_MIB) */
#define CALY_MIB 3800     /* of the 4 GiB the disk may have */
#define CZEKAJ_S 300

/* 1: the disk is as big as it can be and full */
static int zajmij_dysk(void)
{
    const struct timespec t = { 1, 0 };
    off_t n;
    int fd = open("/home/k1/zajete", O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0 || (n = lseek(fd, 0, SEEK_END)) < 0)
        return 0;
    for (int i = 0; i < CZEKAJ_S; i++, nanosleep(&t, NULL)) {
        struct statvfs s;
        while (fallocate(fd, 0, n, KAWALEK) == 0)
            n += KAWALEK;
        if (errno != ENOSPC || fstatvfs(fd, &s) != 0)
            return 0;
        if (((unsigned long long)s.f_blocks * s.f_frsize >> 20) >= CALY_MIB)
            return ((unsigned long long)s.f_bavail * s.f_frsize) >= ZOSTAJE || ftruncate(fd, n - ZOSTAJE) == 0;
    }
    return 0;
}
#endif

/* 0.32.10: /etc/machine-id stays the same across restarts of a persistent session (Spotify encrypts its saved login with
 * it), and the root-only backing file /home/.k1-machine-id is not readable or removable by the application (UID 1000). */
static int id_maszyny_ok(void)
{
    char b[34], zapisane[34];
    int fd = open("/etc/machine-id", O_RDONLY | O_CLOEXEC), niezero = 0;
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b) : -1;
    if (fd >= 0)
        close(fd);
    if (n != 33 || b[32] != '\n')
        return 0;
    for (int i = 0; i < 32; i++) {
        if (!((b[i] >= '0' && b[i] <= '9') || (b[i] >= 'a' && b[i] <= 'f')))
            return 0;
        niezero |= b[i] != '0';
    }
    if (!niezero)
        return 0;
    if ((fd = open("/home/.k1-machine-id", O_RDONLY | O_CLOEXEC)) >= 0) {
        close(fd);
        return 0;
    }
    if (errno != EACCES || unlink("/home/.k1-machine-id") == 0 || errno != EACCES)
        return 0;
    fd = open("/home/k1/id-maszyny", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        n = read(fd, zapisane, sizeof zapisane);
        close(fd);
        return n == 33 && memcmp(b, zapisane, 33) == 0;
    }
    if (errno != ENOENT)
        return 0;
    fd = open("/home/k1/id-maszyny", O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    n = fd >= 0 ? write(fd, b, 33) : -1;
    return fd >= 0 && close(fd) == 0 && n == 33;
}

int main(int argc, char **argv)
{
    int wayland = 0, jezyk = 0, fd;
    for (int i = 1; i < argc; i++) {
        wayland |= strcmp(argv[i], "--ozone-platform=wayland") == 0;
        jezyk |= strcmp(argv[i], "--lang=pl") == 0;
    }
    if (!wayland || !jezyk || !rowne("LANGUAGE", "pl") || !rowne("HTTPS_PROXY", "http://127.0.0.1:1081"))
        return 50;
    if ((fd = polacz("/run/k1/pulse/native")) < 0)
        return 54;
    close(fd);
    if (!szyna_dziala())
        return 55;
    if (!ustawienia_k1())
        return 56;
    if (!karta_jest())
        return 57;
    if (!id_maszyny_ok())
        return 61;
#if WERSJA == 1
    return (fd = linki_raz()) != 0 ? fd : 51;
#else
    return zajmij_dysk() ? 52 : 53;
#endif
}
