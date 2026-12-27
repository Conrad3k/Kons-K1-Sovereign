/* K1 gosc — where an application's package comes from (0.14.0 step 3, ADR 0070 T7; 0.32.6, ADR 0132: two kinds of a
 * maker's site; aplikacja.h): the newest version from the address of its row and the package itself, by curl through the
 * relay — the zone's only way out. PRZEKIEROWANIE: the answers' redirections followed by us, each checked (https, one of
 * the row's hosts). SPIS_APT: the maker's own Debian repository — its list names the package, its size and its SHA-256
 * (aplikacja_spis.c). The log has versions and error numbers, never an address. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define CURL "/usr/bin/curl"
#define PRZEKAZNIK_ADRES "127.0.0.1:1080"
#define ADRES_TESTU "https://10.0.2.2:8443/"
#define HOST_TESTU "10.0.2.2:8443"
#define NAGLOWKI "/tmp/k1-naglowki"
#define SKOKI_MAKS 4 /* redirections followed */

#define X_PACZKA(o, zr, ad, h, pl, kat, mp, mr) { o, APL_##zr, ad, h, pl, kat, mp, mr },
static const struct apl_paczka paczki[] = { K1_APL_PACZKI(X_PACZKA) };

const struct apl_paczka *apl_paczka(const char *obraz)
{
    for (size_t i = 0; i < sizeof paczki / sizeof paczki[0]; i++)
        if (strcmp(paczki[i].obraz, obraz) == 0)
            return &paczki[i];
    return NULL;
}

static int host_dobry(const char *hosty, const char *h, size_t dl)
{
    const char *p = hosty;
    while (*p) {
        size_t n = strcspn(p, " ");
        if (dl == n && memcmp(h, p, n) == 0)
            return 1;
        if (dl > n + 1 && h[dl - n - 1] == '.' && memcmp(h + dl - n, p, n) == 0)
            return 1;
        p += n;
        while (*p == ' ')
            p++;
    }
    return 0;
}

int apl_adres_dobry(const struct apl_paczka *z, const char *adres, int test)
{
    const char *h = adres + 8;
    size_t dl, i;
    if (strncmp(adres, "https://", 8) != 0 || strlen(adres) >= APL_ADRES_MAKS)
        return 0;
    for (i = 0; adres[i]; i++)
        if ((unsigned char)adres[i] <= 0x20 || (unsigned char)adres[i] >= 0x7f)
            return 0;
    dl = strcspn(h, "/");
    if (h[dl] != '/')
        return 0;
    if (test)
        return dl == strlen(HOST_TESTU) && memcmp(h, HOST_TESTU, dl) == 0;
    for (i = 0; i < dl; i++)
        if (!((h[i] >= 'a' && h[i] <= 'z') || (h[i] >= '0' && h[i] <= '9') || h[i] == '.' || h[i] == '-'))
            return 0;
    return host_dobry(z->hosty, h, dl);
}

/* The version of a redirection's address is digits and dots only. */
int apl_wersja_z_adresu(const struct apl_paczka *z, const char *adres, char *w)
{
    size_t dl = strlen(adres), dp = strlen(z->plik), i, od;
    int cyfra = 0;
    if (dl < dp + 3 || strcmp(adres + dl - dp, z->plik) != 0 || adres[dl - dp - 1] != '/' || strchr(adres, '?'))
        return 0;
    i = dl - dp - 1; /* the '/' before the file: the version is the part before it */
    od = i;
    while (od > 0 && adres[od - 1] != '/')
        od--;
    if (i - od == 0 || i - od > APL_WERSJA_MAKS)
        return 0;
    for (size_t k = od; k < i; k++) {
        if (adres[k] != '.' && (adres[k] < '0' || adres[k] > '9'))
            return 0;
        cyfra |= adres[k] != '.';
    }
    if (!cyfra || adres[od] == '.' || adres[i - 1] == '.')
        return 0;
    memcpy(w, adres + od, i - od);
    w[i - od] = '\0';
    return 1;
}

int apl_adres_z_repo(const struct apl_paczka *z, const char *plik, int test, char *adres)
{
    const char *k = strstr(z->adres, "/dists/"); /* the repository's root is before it */
    int n = -1;
    if (k != NULL && test)
        n = snprintf(adres, APL_ADRES_MAKS, ADRES_TESTU "%s/%s", z->obraz, plik);
    else if (k != NULL)
        n = snprintf(adres, APL_ADRES_MAKS, "%.*s/%s", (int)(k - z->adres), z->adres, plik);
    return n > 0 && n < APL_ADRES_MAKS && apl_adres_dobry(z, adres, test);
}

/* curl as the session's user (through the relay), its output into the file `fd`. Its process, or -1. */
static pid_t curl_start(char *const *argv, int fd)
{
    static char *const env[] = { "PATH=/usr/bin", NULL };
    pid_t pid = fork();
    if (pid == 0) {
        if (dup2(fd, 1) != 1)
            _exit(126);
        if (setgid(SESJA_UZYTKOWNIK) != 0 || setuid(SESJA_UZYTKOWNIK) != 0)
            _exit(126);
        execve(CURL, argv, env);
        _exit(127);
    }
    return pid;
}

/* The same, its output into `wyj` (at most n - 1 bytes, *dl of them; more: curl fails). Its exit code, or -1. */
static int curl(char *const *argv, char *wyj, size_t n, size_t *dl)
{
    int p[2], st;
    pid_t pid;
    size_t m = 0;
    ssize_t r;
    if (pipe2(p, O_CLOEXEC) != 0)
        return -1;
    pid = curl_start(argv, p[1]);
    close(p[1]);
    while (pid > 0 && m + 1 < n && (r = read(p[0], wyj + m, n - 1 - m)) > 0)
        m += (size_t)r;
    wyj[m] = '\0';
    *dl = m;
    close(p[0]);
    if (pid < 0 || waitpid(pid, &st, 0) != pid)
        return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* PRZEKIEROWANIE: the address of the newest package (the redirections followed one by one, each checked). 1, 0: none. */
static int z_przekierowan(const struct apl_pobieranie *p, struct apl_nowa *w)
{
    char b[APL_ADRES_MAKS + 16];
    size_t dl;
    if (p->test)
        snprintf(w->adres, APL_ADRES_MAKS, ADRES_TESTU "%s/najnowsza", p->z->obraz);
    else
        snprintf(w->adres, APL_ADRES_MAKS, "%s", p->z->adres);
    for (int i = 0; i < SKOKI_MAKS; i++) {
        char *argv[] = { "curl", "-sS", "--proto", "=https", "--max-time", "30", "--socks5-hostname", PRZEKAZNIK_ADRES,
                         "-o", "/dev/null", "--max-filesize", "1048576", "-w", "%{redirect_url}",
                         p->test ? "-k" : "-q", w->adres, NULL }; /* an answer, not a file: at most 1 MiB of it */
        int kod = curl(argv, b, sizeof b, &dl);
        if (kod != 0) {
            loguj("aplikacja: pytanie o najnowszą wersję — curl %d", kod);
            return 0;
        }
        if (b[0] == '\0') { /* an answer with no redirection (404, an error page): no package named */
            loguj("aplikacja: producent nie wskazał paczki");
            return 0;
        }
        if (!apl_adres_dobry(p->z, b, p->test)) {
            loguj("aplikacja: odpowiedź z nieznanego adresu — odrzucona");
            return 0;
        }
        memcpy(w->adres, b, strlen(b) + 1); /* shorter than APL_ADRES_MAKS: apl_adres_dobry */
        if (apl_wersja_z_adresu(p->z, w->adres, w->wersja))
            return 1;
    }
    loguj("aplikacja: za dużo przekierowań");
    return 0;
}

/* SPIS_APT: the list of the maker's repository, the newest version in it. 1, 0: none. */
static int ze_spisu(const struct apl_pobieranie *p, struct apl_nowa *w)
{
    char *b = malloc(SPIS_BAJTOW + 1);
    size_t dl = 0;
    int kod, r = 0;
    char *argv[] = { "curl", "-sS", "--fail", "--proto", "=https", "--max-time", "30", "--socks5-hostname",
                     PRZEKAZNIK_ADRES, "--max-filesize", "1048576", p->test ? "-k" : "-q", w->adres, NULL };
    if (b == NULL)
        return 0;
    if (!apl_adres_z_repo(p->z, strstr(p->z->adres, "/dists/") + 1, p->test, w->adres)) {
        free(b);
        return 0;
    }
    kod = curl(argv, b, SPIS_BAJTOW + 1, &dl);
    if (kod != 0)
        loguj("aplikacja: spis repozytorium producenta — curl %d", kod);
    else if (!spis_najnowsza(b, dl, p->z->plik, &w->spis) || !apl_adres_z_repo(p->z, w->spis.plik, p->test, w->adres))
        loguj("aplikacja: spis repozytorium producenta bez dobrej paczki");
    else
        r = 1;
    free(b);
    if (r)
        memcpy(w->wersja, w->spis.wersja, sizeof w->spis.wersja);
    return r;
}

int apl_najnowsza(const struct apl_pobieranie *p, struct apl_nowa *w)
{
    memset(w, 0, sizeof *w);
    return p->z->zrodlo == APL_SPIS_APT ? ze_spisu(p, w) : z_przekierowan(p, w);
}

/* Content-Length of the latest answer in curl's header file (0: not yet). */
static unsigned long long dlugosc(void)
{
    char b[4096];
    unsigned long long v = 0;
    int fd = open(NAGLOWKI, O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
    if (fd >= 0)
        close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    for (char *l = b; (l = strcasestr(l, "content-length:")) != NULL; l += 15)
        v = strtoull(l + 15, NULL, 10);
    return v;
}

/* The VMM's word while curl works, for 200 ms at most: 1 — the machine closes. */
static int zamyka(int ster)
{
    struct pollfd f = { ster, POLLIN, 0 };
    char b[64];
    ssize_t n;
    if (poll(&f, ster >= 0, 200) <= 0)
        return 0;
    n = read(ster, b, sizeof b - 1);
    return n <= 0 || (b[n] = '\0', strstr(b, "zamknij") != NULL);
}

/* "etap pobieranie N" when N changed */
static void postep(int ster, unsigned long long jest, unsigned long long cale, int *ostatni)
{
    int pr = cale > 0 ? (int)(jest * 100 / cale) : -1;
    char l[40];
    int k;
    if (pr == *ostatni || pr < 0 || pr > 100)
        return;
    k = snprintf(l, sizeof l, "etap pobieranie %d\n", pr);
    if (ster >= 0 && write(ster, l, (size_t)k) != k)
        loguj("kanał sterujący: zapis nieudany");
    *ostatni = pr;
}

int apl_pobierz(const struct apl_pobieranie *p, const struct apl_nowa *w, int fd)
{
    char maks[24];
    unsigned long long limit = w->spis.rozmiar ? w->spis.rozmiar : (unsigned long long)p->z->paczka_mib << 20;
    /* a slow network may take long — one that stopped ends after a minute */
    char *argv[] = { "curl", "-sS", "--fail", "--proto", "=https", "--connect-timeout", "30", "--speed-limit", "1024",
                     "--speed-time", "60", "--max-filesize", maks, "--socks5-hostname", PRZEKAZNIK_ADRES, "-D",
                     NAGLOWKI, p->test ? "-k" : "-q", (char *)w->adres, NULL };
    pid_t pid;
    int st = -1, ostatni = -1;
    struct stat s = { 0 };
    if (w->spis.rozmiar > (unsigned long long)p->z->paczka_mib << 20) {
        loguj("aplikacja: paczka za duża (%llu MiB)", (unsigned long long)w->spis.rozmiar >> 20);
        return -1;
    }
    snprintf(maks, sizeof maks, "%llu", limit);
    unlink(NAGLOWKI);
    if ((pid = curl_start(argv, fd)) < 0)
        return -1;
    while (waitpid(pid, &st, WNOHANG) != pid) {
        int koniec = zamyka(p->ster);
        if (koniec || (fstat(fd, &s) == 0 && (unsigned long long)s.st_size > limit)) {
            kill(pid, SIGKILL);
            waitpid(pid, NULL, 0);
            if (!koniec)
                loguj("aplikacja: paczka większa, niż miała być");
            return koniec ? APL_ZAMKNIJ : -1;
        }
        postep(p->ster, (unsigned long long)s.st_size, w->spis.rozmiar ? w->spis.rozmiar : dlugosc(), &ostatni);
    }
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        loguj("aplikacja: pobieranie paczki — curl %d", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
        return -1;
    }
    return 0;
}
