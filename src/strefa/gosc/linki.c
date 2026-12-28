/* K1 gosc — the browser of an application's links (0.32.7, ADR 0133). A zone sees no other zone, so a link its application
 * opens has to open here. Spotify needs that to log in: "Zaloguj się" opens accounts.spotify.com in the computer's browser,
 * and the page brings the answer back to Spotify's own small server on 127.0.0.1 of the same computer.
 * The zone has the browser's layer of this K1 (Firefox and its settings) under the application's own (warstwa.c). The
 * application's libraries find /usr/lib/k1/otworz-link as the program for links (LINKI_KAT; a zone has no xdg-open), which
 * writes the address to our FIFO; Firefox starts with it:
 * - as another user than the application (1001), so what is typed into it — a password — is not in the reach of the
 *   application's processes; its connections go through the relay as the browser's do, only 127.0.0.1 is the zone's own;
 * - with a profile in memory, gone when it closes: it remembers no logins, and they are not on the session's disk;
 * - drawn by the processor: the card's nodes are the application's. The compositor leaves its pictures out of the
 *   measurement of what the session draws with (kompozytor/main.c; 0.32.8 — a login made K1 say "Spotify rysuje procesorem").
 * It covers the application's window (the compositor shows the newest one) and closes by itself LINKI_POWROT_MS after the
 * application got its answer, or when the user closes its last tab. One at a time: a new link ends the one before. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "gosc.h"
#include "linki.h"

#define FIREFOX "/usr/lib/firefox-esr/firefox-esr"
#define DOM "/run/linki"
#define PROFIL DOM "/profil"
/* Firefox's settings that differ from the browser's (strefy/przegladarka/k1-linki.js) over the file they are in there */
#define USTAWIENIA "/usr/share/k1/k1-linki.js"
#define USTAWIENIA_CEL "/etc/firefox-esr/k1-sesja.js"
#define LINKI_POWROT_MS 4000 /* the page that says it went well stays this long */
#define SPRAWDZAJ_MS 500
#define ZABIJ_MS 5000
#define POLACZEN 64

static struct {
    pid_t pid;                       /* 0: it does not run */
    int port;                        /* where the application waits for the answer, 0: nowhere */
    uint16_t stare[POLACZEN];        /* the connections there from before it (of an earlier try) */
    int n_starych;
    int64_t zamknij_o, zabij_o;      /* ms: when it is asked to close, when it is killed; 0: not */
    char nastepny[LINKI_ADRES_MAKS + 1]; /* the link that opens when it has ended */
    char linia[LINKI_ADRES_MAKS + 2];
    size_t dl;
} l;

static int64_t teraz(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

int linki_start(void)
{
    int fd;
    if (access(FIREFOX, X_OK) != 0)
        return -1;
    if (mount(USTAWIENIA, USTAWIENIA_CEL, NULL, MS_BIND, NULL) != 0 || mkfifo(LINKI_KOLEJKA, 0620) != 0 ||
        chown(LINKI_KOLEJKA, 0, SESJA_UZYTKOWNIK) != 0 || chmod(LINKI_KOLEJKA, 0620) != 0 ||
        (fd = open(LINKI_KOLEJKA, O_RDWR | O_NONBLOCK | O_CLOEXEC)) < 0) { /* O_RDWR: no end of file */
        loguj("linki: %s", strerror(errno));
        return -1;
    }
    loguj("linki aplikacji otwiera przeglądarka w tej strefie");
    return fd;
}

/* The connections to the application's server now, into `klienci`. */
static int polaczenia(uint16_t *klienci)
{
    static char b[65536];
    size_t n = 0;
    ssize_t r;
    int fd = l.port > 0 ? open("/proc/net/tcp", O_RDONLY | O_CLOEXEC) : -1;
    if (fd < 0)
        return 0;
    while (n < sizeof b - 1 && (r = read(fd, b + n, sizeof b - 1 - n)) > 0)
        n += (size_t)r;
    close(fd);
    b[n] = '\0';
    return linki_polaczenia(b, l.port, klienci, POLACZEN);
}

/* 1: something connected to the application's server since this browser started. */
static int wrocila_odpowiedz(void)
{
    uint16_t p[POLACZEN];
    int n = polaczenia(p);
    for (int i = 0; i < n; i++) {
        int znane = 0;
        for (int j = 0; j < l.n_starych; j++)
            znane |= l.stare[j] == p[i];
        if (!znane)
            return 1;
    }
    return 0;
}

/* Its profile's user.js: K1's language, scale and theme; the rest is in USTAWIENIA. */
static int profil(void)
{
    int skala = sesja_skala(), fd;
    umount2(DOM, MNT_DETACH); /* of the one before */
    katalog_tmpfs(DOM, "mode=0700", LINKI_UZYTKOWNIK);
    if (mkdir(PROFIL, 0700) != 0 || chown(PROFIL, LINKI_UZYTKOWNIK, LINKI_UZYTKOWNIK) != 0)
        return -1;
    fd = open(PROFIL "/user.js", O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0444);
    if (fd < 0)
        return -1;
    dprintf(fd, "user_pref(\"intl.locale.requested\", \"%s\");\nuser_pref(\"ui.systemUsesDarkTheme\", %d);\n"
                "user_pref(\"layout.css.devPixelsPerPx\", \"%d.%02d\");\n",
            sesja_angielski() ? "en-US" : "pl", sesja_z_linii(" k1.motyw=ciemny"), skala / 100, skala % 100);
    close(fd);
    return 0;
}

static void otworz(char *adres)
{
    static char *const env[] = { "PATH=/usr/bin", "HOME=" DOM, "XDG_RUNTIME_DIR=/run/k1", "WAYLAND_DISPLAY=wayland-0",
                                 "MOZ_ENABLE_WAYLAND=1", "LANG=C.UTF-8", "MOZ_CRASHREPORTER_DISABLE=1",
                                 "MOZ_DISABLE_WAYLAND_PROXY=1", "GSETTINGS_BACKEND=memory",
                                 "GSETTINGS_SCHEMA_DIR=/usr/share/k1/schematy", NULL };
    char *argv[] = { "firefox-esr", "--no-remote", "--profile", PROFIL, adres, NULL };
    pid_t p;
    if (profil() != 0) {
        loguj("linki: profil przeglądarki: %s", strerror(errno));
        return;
    }
    l.port = linki_adres_portu(adres);
    l.n_starych = polaczenia(l.stare);
    l.zamknij_o = l.zabij_o = 0;
    p = sesja_uruchom(FIREFOX, argv, env, LINKI_UZYTKOWNIK, -1);
    if (p <= 0) {
        umount2(DOM, MNT_DETACH);
        return;
    }
    l.pid = p;
    pamiec_pierwszy(p); /* out of memory, a login can be tried again; the application's music goes on */
    loguj("linki: przeglądarka uruchomiona%s", l.port > 0 ? " (logowanie — aplikacja czeka na odpowiedź)" : "");
}

/* An address nobody wants to read in K1's log (invariant 8): never logged. */
static void nowy(char *adres)
{
    if (!linki_adres_dobry(adres)) {
        loguj("linki: adres odrzucony");
    } else if (l.pid == 0) {
        otworz(adres);
    } else {
        memcpy(l.nastepny, adres, strlen(adres) + 1);
        l.zamknij_o = teraz();
    }
}

void linki_czytaj(int fd)
{
    char b[4096];
    ssize_t n = read(fd, b, sizeof b);
    for (ssize_t i = 0; i < n; i++) {
        if (b[i] != '\n') {
            if (l.dl < sizeof l.linia - 1)
                l.linia[l.dl++] = b[i];
            continue;
        }
        l.linia[l.dl] = '\0';
        l.dl = 0;
        nowy(l.linia);
    }
}

int linki_zakonczona(pid_t p)
{
    if (l.pid == 0 || p != l.pid)
        return 0;
    kill(-p, SIGKILL); /* what is left of its group */
    l.pid = 0;
    umount2(DOM, MNT_DETACH);
    loguj("linki: przeglądarka zamknięta");
    if (l.nastepny[0] != '\0') {
        otworz(l.nastepny);
        l.nastepny[0] = '\0';
    }
    return 1;
}

int linki_za_ms(void)
{
    int64_t kiedy = l.zabij_o > 0 ? l.zabij_o : l.zamknij_o, t;
    if (l.pid == 0 || (kiedy == 0 && l.port == 0))
        return -1;
    if (kiedy == 0)
        return SPRAWDZAJ_MS;
    t = kiedy - teraz();
    return t <= 0 ? 0 : t > ZABIJ_MS ? ZABIJ_MS : (int)t;
}

void linki_krok(void)
{
    int64_t t = teraz();
    if (l.pid == 0)
        return;
    if (l.zabij_o > 0) {
        if (t >= l.zabij_o) {
            kill(-l.pid, SIGKILL);
            l.zabij_o = t + ZABIJ_MS;
        }
    } else if (l.zamknij_o > 0) {
        if (t >= l.zamknij_o) {
            kill(l.pid, SIGTERM);
            l.zabij_o = t + ZABIJ_MS;
        }
    } else if (l.port > 0 && wrocila_odpowiedz()) {
        loguj("linki: aplikacja ma odpowiedź — przeglądarka zaraz się zamknie");
        l.zamknij_o = t + LINKI_POWROT_MS;
    }
}
