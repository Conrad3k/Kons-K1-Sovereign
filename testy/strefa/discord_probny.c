/* K1 — the program that plays Discord in scripts/test-discord.sh (0.14.0 step 3, ADR 0070): the test server packs it as
 * Discord/discord in its "Discord.tar.gz"; gosc/aplikacja.c in the zone unpacks it and runs it as Discord. It tells the
 * test what it found by its exit code (the VMM logs it): whether it got the arguments and the proxy the launcher gives
 * Discord, which version it is (WERSJA, from the build), and — version 2 — whether HTTP CONNECT through the zone's relay
 * (127.0.0.1:1081, przekaznik/http.c) reaches the test server through K1's lacznik, and (0.32.4) whether K1 takes its
 * notification (49: it finds no K1's libnotify first, 48: K1 refused it). Versions 3 and 4 start themselves
 * again as a Discord that updated itself (0.30.2, #168): a process of its own session with no arguments, and the first one
 * quits with 0. Version 3 does it once (45: K1 started it again with its arguments), version 4 every time (46: after a
 * few such starts K1 left the program its own process). Static, built like gosc. */
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "powiad_gniazdo.h"

#ifndef WERSJA
#error "WERSJA (1 to 4) from the build"
#endif

static int przez_przekaznik(void)
{
    static const char z[] = "CONNECT 10.0.2.2:8443 HTTP/1.1\r\nHost: 10.0.2.2:8443\r\n\r\n";
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(1081), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    char b[64] = { 0 };
    size_t n = 0;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0 || connect(fd, (struct sockaddr *)&a, sizeof a) != 0 || write(fd, z, sizeof z - 1) != (ssize_t)sizeof z - 1)
        return 0;
    while (n < 39) {
        ssize_t r = read(fd, b + n, sizeof b - 1 - n);
        if (r <= 0)
            break;
        n += (size_t)r;
    }
    close(fd);
    return strncmp(b, "HTTP/1.1 200 ", 13) == 0;
}

static int pulseaudio_dziala(void)
{
    const char *s = getenv("PULSE_SERVER");
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int fd, ok;
    if (s == NULL || strcmp(s, "unix:/run/k1/pulse/native") != 0)
        return 0;
    strcpy(a.sun_path, "/run/k1/pulse/native");
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return 0;
    ok = connect(fd, (struct sockaddr *)&a, sizeof a) == 0;
    close(fd);
    return ok;
}

#if WERSJA == 2
/* What Discord's libnotify says to the agent, said here: the program is static. K1 answers one it does not take at once. */
static int powiadomienie(void)
{
    static const char tekst[] = "Ola\0Hej! Gramy dzisiaj o ósmej?";
    const char *l = getenv("LD_LIBRARY_PATH");
    struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = POWIAD_GNIAZDO };
    struct pollfd p = { .events = POLLIN };
    char b[POWIAD_G_NAGLOWEK + sizeof tekst - 1] = { POWIAD_G_NOWE };
    uint32_t id = 1;
    if (l == NULL || strcmp(l, "/usr/lib/k1") != 0 || access("/usr/lib/k1/libnotify.so.4", R_OK) != 0)
        return 49;
    memcpy(b + 1, &id, sizeof id);
    memcpy(b + POWIAD_G_NAGLOWEK, tekst, sizeof tekst - 1);
    p.fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
    if (p.fd < 0 || connect(p.fd, (struct sockaddr *)&a, sizeof a) != 0 || write(p.fd, b, sizeof b) != (ssize_t)sizeof b)
        return 48;
    return poll(&p, 1, 4000) == 0 ? 0 : 48;
}
#endif

#if WERSJA >= 3
extern char **environ;
/* As Discord does it: the new process is running before this one ends (the pipe closes at its execve). */
static int od_nowa(void)
{
    static char *const nic[] = { "discord", NULL };
    int p[2];
    char b;
    if (pipe2(p, O_CLOEXEC) != 0)
        return 47;
    if (fork() == 0) {
        setsid();
        execve("/proc/self/exe", nic, environ);
        _exit(47);
    }
    close(p[1]);
    return read(p[0], &b, 1) == 0 ? 0 : 47;
}

static int juz_byl(void) /* the first start of version 3 leaves a file in the session's home */
{
    int fd = open("/home/k1/.config/discord/od-nowa", O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd >= 0)
        close(fd);
    return fd < 0;
}
#endif

int main(int argc, char **argv)
{
    const char *p = getenv("HTTPS_PROXY");
    int wayland = 0;
#if WERSJA >= 3
    if (argc == 1) { /* the process it started: K1 ends it, or leaves it as the session's program */
        sleep(5);
        return 46;
    }
#endif
    for (int i = 1; i < argc; i++)
        wayland |= strcmp(argv[i], "--ozone-platform=wayland") == 0;
    if (!wayland || p == NULL || strcmp(p, "http://127.0.0.1:1081") != 0)
        return 40; /* not started as Discord */
    if (!pulseaudio_dziala())
        return 44; /* PulseAudio server not ready or not reachable */
#if WERSJA >= 3
    return WERSJA == 3 && juz_byl() ? 45 : od_nowa();
#endif
#if WERSJA == 2
    int zle = powiadomienie();
    if (zle)
        return zle;
#endif
    if (WERSJA == 1)
        return 41;
    return przez_przekaznik() ? 42 : 43;
}
