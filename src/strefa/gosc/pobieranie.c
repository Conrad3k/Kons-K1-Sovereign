/* K1 gosc — the download zone (0.10.5 step 2, ADR 0046 T5): with k1.pobierz=<what> on its command line (the VMM puts
 * it there for the row of K1_STREFY without a window) the zone downloads one file of K1's releases over HTTPS and gives
 * its bytes to K1. The relay (przekaznik) runs as in the browser's zone; a SOCKS5 connection to LACZNIK_POBRANE:1 is
 * K1's end (the VMM asks nadzorca for the socket to the writing program); curl (Debian's, in the browser's image) goes
 * through the relay too (--socks5-hostname: names are looked up by K1's connector, which knows only GitHub's hosts) and
 * writes the file straight into that connection. TLS is curl's; what K1 trusts is the signature it checks itself.
 * In the test of updates (k1.tryb = K1_STREFA_TRYB_AKTUALIZACJA): the test server on QEMU's "router", its certificate
 * not checked (-k). The log has curl's exit code only — never an address.
 * 0.13.0 (ADR 0056 point 3, Issue Kons-OS#238 p. 2): curl writes the server's header "Date" of the last answer into a file of the
 * zone's tmpfs (--write-out %output{…}%header{date}); after a whole file (curl's code 0) the zone sends its footer
 * (k1_stopka.h) with that time — what K1 counts the freshness of an announcement and the waiting of a release by.
 * 0.19.0 (ADR 0085): the file is asked of K1's sources of releases in their order (k1_wydania.h) — the next one only
 * when curl says the server has no such file (code 22: an HTTP error, nothing was written into K1's connection); any
 * other failure ends it, since bytes may have gone already. */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "gosc.h"
#include "k1_stopka.h"
#include "k1_wydania.h"

#define PRZEKAZNIK "/usr/lib/k1/przekaznik"
#define CURL "/usr/bin/curl"
#define BEZ_PLIKU 22 /* curl --fail: the server answered with an HTTP error — the next source */
#define ZRODLO(a) a,
#define UZYTKOWNIK 1000
#define POBRANE "pobrane.k1" /* LACZNIK_POBRANE (src/lacznik/protokoly.h) */
#define DATA "/tmp/k1-data"     /* the header "Date" curl wrote (0.13.0) */

int pobieranie_cel(char *cel, size_t n)
{
    char b[2048];
    const char *p;
    size_t i;
    ssize_t r;
    int fd = open("/proc/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return 0;
    r = read(fd, b, sizeof b - 1);
    close(fd);
    if (r <= 0)
        return 0;
    b[r] = '\0';
    p = strstr(b, "k1.pobierz=");
    if (p == NULL)
        return 0;
    p += 11;
    for (i = 0; i + 1 < n && p[i] != '\0' && p[i] != ' ' && p[i] != '\n'; i++)
        cel[i] = p[i];
    cel[i] = '\0';
    return i > 0;
}

static int pelny_zapis(int fd, const void *b, size_t n)
{
    return write(fd, b, n) == (ssize_t)n ? 0 : -1;
}

static int pelny_odczyt(int fd, uint8_t *b, size_t n)
{
    size_t m = 0;
    while (m < n) {
        ssize_t r = read(fd, b + m, n - m);
        if (r <= 0)
            return -1;
        m += (size_t)r;
    }
    return 0;
}

/* A SOCKS5 connection through the relay to K1's end (LACZNIK_POBRANE, port 1): the socket, or -1. The relay may still
 * be starting: up to 10 s of tries. */
static int do_k1(void)
{
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(1080), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
    uint8_t prosba[7 + sizeof POBRANE - 1], o[10];
    int i, fd = -1;
    for (i = 0; i < 100; i++) {
        struct timespec t = { 0, 100 * 1000 * 1000 };
        fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd >= 0 && connect(fd, (struct sockaddr *)&a, sizeof a) == 0)
            break;
        if (fd >= 0)
            close(fd);
        fd = -1;
        nanosleep(&t, NULL);
    }
    if (fd < 0)
        return -1;
    prosba[0] = 5, prosba[1] = 1, prosba[2] = 0, prosba[3] = 3, prosba[4] = sizeof POBRANE - 1;
    memcpy(prosba + 5, POBRANE, sizeof POBRANE - 1);
    prosba[5 + sizeof POBRANE - 1] = 0, prosba[6 + sizeof POBRANE - 1] = 1; /* port 1 */
    if (pelny_zapis(fd, "\x05\x01\x00", 3) != 0 || pelny_odczyt(fd, o, 2) != 0 || o[0] != 5 || o[1] != 0 ||
        pelny_zapis(fd, prosba, sizeof prosba) != 0 || pelny_odczyt(fd, o, 10) != 0 || o[1] != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static pid_t uruchom(const char *program, char *const argv[], int wyjscie)
{
    static char *const env[] = { "PATH=/usr/bin", "HOME=/tmp", "LANG=C.UTF-8", NULL };
    pid_t p = fork();
    if (p == 0) {
        if ((wyjscie >= 0 && dup2(wyjscie, 1) != 1) || setgroups(0, NULL) != 0 || setgid(UZYTKOWNIK) != 0 ||
            setuid(UZYTKOWNIK) != 0)
            _exit(126);
        execve(program, argv, env);
        _exit(127);
    }
    return p;
}

/* 0.13.0: the footer after the file — the server's time from curl's DATA (0 when there is none or it is not one). */
static void stopka(int fd)
{
    char t[96];
    uint8_t b[K1_STOPKA];
    ssize_t n = -1;
    uint64_t czas;
    int f = open(DATA, O_RDONLY | O_CLOEXEC);
    if (f >= 0) {
        n = read(f, t, sizeof t);
        close(f);
    }
    czas = n > 0 ? k1_data_http(t, (size_t)n) : 0;
    k1_stopka_zbuduj(czas, b);
    if (pelny_zapis(fd, b, sizeof b) != 0)
        loguj("pobieranie: stopka nie poszła do K1");
    else
        loguj("pobieranie: stopka (czas serwera %s)", czas ? "jest" : "brak");
}

static const char *const ZRODLA[] = { K1_WYDANIA(ZRODLO) };
static const char *const ZRODLA_TESTU[] = { K1_WYDANIA_TESTU(ZRODLO) };
#define N_ZRODEL (sizeof ZRODLA / sizeof ZRODLA[0])
_Static_assert(sizeof ZRODLA_TESTU == sizeof ZRODLA, "the test has as many pretend repositories as K1 has sources");

/* curl for one address, its output straight into K1's connection: curl's exit code (-1: it did not run). */
static int curl_do(char *const a_curl[], int fd)
{
    int st = 0;
    pid_t curl = uruchom(CURL, a_curl, fd);
    if (curl < 0 || waitpid(curl, &st, 0) != curl)
        return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}

void pobieranie(const char *cel, int test)
{
    char *a_prze[] = { "przekaznik", NULL }, adres[K1_WYDANIA_ADRES_MAKS + 128];
    char *a_curl[] = { "curl", "--fail", "--silent", "--show-error", "--location", "--max-redirs", "5", "--proto", "=https",
                       "--proto-redir", "=https", "--tlsv1.2", "--socks5-hostname", "127.0.0.1:1080", "--connect-timeout",
                       "30", "--speed-limit", "1024", "--speed-time", "120", "--max-filesize", "600000000", "--output",
                       "-", "--write-out", "%output{" DATA "}%header{date}", adres, test ? "--insecure" : NULL, NULL };
    int fd, kod = -1;
    katalog_tmpfs("/tmp", "mode=1777", 0);
    petla_zwrotna();
    if (uruchom(PRZEKAZNIK, a_prze, -1) < 0) {
        loguj("pobieranie: przekaźnik się nie uruchomił");
        return;
    }
    fd = do_k1();
    if (fd < 0) {
        loguj("pobieranie: K1 nie przyjął połączenia");
        return;
    }
    for (size_t i = 0; i < N_ZRODEL; i++) { /* 0.19.0: the sources in order (k1_wydania.h) — never an address in the log */
        snprintf(adres, sizeof adres, "%s%s", test ? ZRODLA_TESTU[i] : ZRODLA[i], cel);
        kod = curl_do(a_curl, fd);
        if (kod < 0)
            loguj("pobieranie: curl się nie uruchomił");
        else
            loguj("pobieranie: curl zakończył się (kod %d, źródło %zu z %zu)", kod, i + 1, N_ZRODEL);
        if (kod != BEZ_PLIKU)
            break;
    }
    if (kod == 0)
        stopka(fd); /* only after a whole file: without it K1 takes nothing */
    /* the end of the file: K1 gets it once the relay has passed on everything — it closes when the writing program
     * has read all and ended (at most 2 min more) */
    shutdown(fd, SHUT_WR);
    for (int i = 0; i < 1200; i++) {
        struct pollfd p = { fd, POLLIN, 0 };
        char x[64];
        if (poll(&p, 1, 100) > 0 && read(fd, x, sizeof x) <= 0)
            break;
    }
    close(fd);
    kill(-1, SIGKILL);
    while (waitpid(-1, NULL, 0) > 0)
        ;
}
