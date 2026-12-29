/* K1 gosc — the program that starts an application from the Sklep in its zone (0.14.0 step 3, ADR 0070; aplikacja.h).
 * The zone's image is the base image with the application's layer; k1.aplikacja=<obraz> on the command line (the VMM,
 * from the row of K1_STREFY) names its row of K1_APL_STREFY. Every start is a session as the browser's (sesja.c — the home
 * on the session's disk, the relay, the agent, the compositor), then the settings K1 needs and the program
 * as user 1000 until it ends or the VMM closes the machine (sesja_petla).
 * WARSTWA (0.26.0, ADR 0097) — the program is a file of the layer (Debian's packages), checked by K1 block by block like
 * the rest of it: nothing to download, a home from which nothing runs.
 * PACZKA — the layer has only its libraries (no files of the application: ADR 0064 pkt 5); at every start the newest
 * package from the maker's site when it is newer than the one on the disk (aplikacja_paczka.c; K1's start screen shows
 * "Pobieram: Discord… N %" from "etap pobieranie N"). No package on the disk and no answer from the maker (the first start
 * without the network): K1's start screen says the application needs the internet the first time ("etap bez-sieci"), and
 * the program asks again every BEZ_SIECI_S seconds. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"
#include "linki.h"

#define BEZ_SIECI_S 10

#define X_WIERSZ(o, skad, pr, silnik, ust, tr, za, ms, pa) { o, APL_##skad, pr, APL_##silnik, ust, tr, za, ms, pa },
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

#define USTAWIENIA_MAKS 262144

/* The lines of the row that hold at every start, back in the settings file p: a new file in its place, or none at all. */
static void ustawienia_zawsze(const char *p, const char *zawsze)
{
    static char b[USTAWIENIA_MAKS], w[USTAWIENIA_MAKS];
    char nowy[220];
    size_t n = 0;
    ssize_t r = -1;
    int dl, ok, fd = open(p, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    while (fd >= 0 && n < sizeof b && (r = read(fd, b + n, sizeof b - n)) > 0)
        n += (size_t)r;
    if (fd >= 0)
        close(fd);
    dl = r == 0 ? apl_ustawienia_zawsze(b, n, zawsze, w, sizeof w) : -1;
    if (dl == 0)
        return;
    snprintf(nowy, sizeof nowy, "%s.k1", p);
    unlink(nowy);
    fd = dl > 0 ? open(nowy, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600) : -1;
    ok = fd >= 0 && write(fd, w, (size_t)dl) == dl && fchown(fd, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) == 0;
    if (fd >= 0 && close(fd) != 0)
        ok = 0;
    if (ok && rename(nowy, p) == 0) {
        loguj("aplikacja: stałe ustawienia K1 zapisane");
        return;
    }
    loguj("aplikacja: stałe ustawienia K1 nieudane");
    unlink(nowy);
}

/* The settings file of the row under the home, written once (the user's own changes then stay): its folders too. */
static void ustawienia_raz(const struct apl_strefy *a, char *p)
{
    char *k;
    int fd;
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

static void ustawienia(const struct apl_strefy *a)
{
    char p[200];
    if (a->ustawienia[0] == '\0')
        return;
    snprintf(p, sizeof p, SESJA_DOM "/%s", a->ustawienia);
    ustawienia_raz(a, p);
    if (a->ustawienia_zawsze[0] != '\0')
        ustawienia_zawsze(p, a->ustawienia_zawsze);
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

/* The program of a PACZKA row: the newest package on the disk first (the relay is up), its path into `sciezka` and
 * its version into `wersja`. 0, or -1: the VMM closed the machine meanwhile, or the row has no package. */
static int z_paczki(const struct apl_strefy *a, int ster, int test, char *sciezka, size_t n, char *wersja)
{
    struct apl_pobieranie p = { apl_paczka(a->obraz), a->program, test, ster, "" };
    int r;
    if (p.z == NULL) { /* scripts/sprawdz-czytelnosc.py keeps the two tables together */
        loguj("aplikacja %s: brak wiersza paczki", a->obraz);
        return -1;
    }
    r = apl_odswiez(&p);
    if (r == APL_BRAK)
        r = czekaj_na_siec(&p);
    if (r != APL_JEST)
        return -1;
    snprintf(sciezka, n, "%s/%s", apl_katalog(p.z), a->program);
    snprintf(wersja, APL_WERSJA_MAKS + 1, "%s", p.wersja);
    return 0;
}

#define ENV_MAKS 28

/* The paths of the program: with a browser for its links (linki.c) also where its libraries learn of otworz-link. */
#define SCIEZKI_LINKOW "XDG_DATA_DIRS=" LINKI_KAT ":/usr/local/share:/usr/share"

/* The program's environment: GSettings not in dconf (it needs D-Bus), the relay as the proxy, PulseAudio and the session
 * bus when they run. LANG: LibreOffice takes its language, the measures and the page from it (its layer has these two).
 * przekaznik/http.c serves the relay's HTTP CONNECT: Discord's updater knows no SOCKS5; Chromium and curl take the same
 * from the environment. */
static void srodowisko(const struct apl_strefy *a, int pulse, int szyna, int linki, char *env[ENV_MAKS])
{
    static char *const wspolne[] = {
        "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_CONFIG_HOME=" SESJA_DOM "/.config", "XDG_RUNTIME_DIR=/run/k1",
        "WAYLAND_DISPLAY=wayland-0", "XDG_SESSION_TYPE=wayland", "GSETTINGS_BACKEND=memory", SESJA_MODUL_GTK,
        "HTTPS_PROXY=http://127.0.0.1:1081", "HTTP_PROXY=http://127.0.0.1:1081", "https_proxy=http://127.0.0.1:1081",
        "http_proxy=http://127.0.0.1:1081", "NO_PROXY=127.0.0.1,localhost", "no_proxy=127.0.0.1,localhost" };
    static char *const z_pulse[] = { "PULSE_SERVER=unix:" PULSE_GNIAZDO, "PULSE_AUTOSPAWN=no" };
    size_t n = sizeof wspolne / sizeof wspolne[0];
    _Static_assert(sizeof wspolne / sizeof wspolne[0] + 11 <= ENV_MAKS, "miejsce na środowisko programu");
    memcpy(env, wspolne, sizeof wspolne);
    env[n++] = (char *)sesja_tz(a->silnik == APL_CHROMIUM); /* 0.32.12: IANA for Chromium ICU, POSIX for glibc */
    env[n++] = sesja_angielski() ? "LANGUAGE=en" : "LANGUAGE=pl"; /* 0.28.0 (ADR 0103): K1's language */
    env[n++] = a->silnik != APL_DOKUMENTY ? "LANG=C.UTF-8" : sesja_angielski() ? "LANG=en_GB.UTF-8" : "LANG=pl_PL.UTF-8";
    if (a->silnik == APL_CHROMIUM) {
        env[n++] = "ELECTRON_OZONE_PLATFORM_HINT=wayland";
        env[n++] = "LD_LIBRARY_PATH=/usr/lib/k1"; /* 0.32.4: K1's libnotify, before Debian's in the application's layer */
    }
    if (a->silnik == APL_DOKUMENTY) { /* its window by GTK, in K1's theme at the start (strefy/libreoffice/) */
        int ciemny = sesja_z_linii(" k1.motyw=ciemny");
        env[n++] = "SAL_USE_VCLPLUGIN=gtk3";
        env[n++] = ciemny ? "GTK_THEME=K1:dark" : "GTK_THEME=K1";
        env[n++] = ciemny ? "K1_MOTYW=ciemny" : "K1_MOTYW=jasny";
    }
    if (pulse) {
        env[n++] = z_pulse[0];
        env[n++] = z_pulse[1];
    }
    if (szyna)
        env[n++] = "DBUS_SESSION_BUS_ADDRESS=" SZYNA_ADRES;
    if (linki) {
        env[0] = "PATH=/usr/bin:" LINKI_KAT; /* xdg-open there is otworz-link too */
        env[n++] = SCIEZKI_LINKOW;
    }
    env[n] = NULL;
}

/* The program's name for itself: the file's name — LibreOffice needs the whole path: it finds its own files by argv[0]
 * (sal: osl_setCommandArgs), and with the name alone it ends at once (DeploymentException, signal 6). */
static const char *argv0(const struct apl_strefy *a, const char *program)
{
    return a->silnik == APL_DOKUMENTY ? program : strrchr(program, '/') + 1;
}

/* The program until its session ends. Chromium: without fast graphics the processor draws (as the browser); 0.20.17
 * (#19): with it, its GPU process without its own sandbox (the zone is the sandbox: a machine of its own) — and a try: no
 * window, then again without it. 0.21.0: no --force-device-scale-factor at K1's scale — without wp_fractional_scale_v1 in
 * our compositor Chromium falls back to a buffer scale of 2 and draws into a quarter of its window (the stand,
 * 2026-12-13). An ordinary program: no options; Mesa finds the card by itself, or none. One of documents: the files the
 * session was opened for — also when it asks for another start (81: its very first one only makes its profile, and shows
 * its splash screen for that, so a window tells nothing); not after its crash (79: it offers the documents back itself).
 * LibreOffice's own starter does the same (oosplash). One that updated itself and started again (KOD_OD_NOWA_SAM): started
 * by K1 from the package's launcher, which takes the newest version. */
static void uruchamiaj(struct sesja *s, const struct apl_strefy *a, const char *program, const char *wersja, char *env[])
{
    char *argv[APL_PLIKOW + 2] = { (char *)argv0(a, program) };
    int chromium = a->silnik == APL_CHROMIUM, z_grafika = s->grafika;
    if (s->dokumenty && sesja_z_linii(" k1.otworz=1"))
        apl_pliki_na_start(s->pliki, argv + 1);
    for (;; z_grafika = z_grafika && !s->bez_okna) {
        if (chromium) {
            argv[1] = "--ozone-platform=wayland";
            argv[2] = sesja_angielski() ? "--lang=en-US" : "--lang=pl"; /* 0.28.0 (ADR 0103) */
            argv[3] = z_grafika ? "--disable-gpu-sandbox" : "--disable-gpu";
            argv[4] = z_grafika ? "--ignore-gpu-blocklist" : NULL;
        }
        s->proba = chromium && z_grafika && !s->okno_bylo;
        pid_t pid = sesja_uruchom(program, argv, env, SESJA_UZYTKOWNIK, -1);
        loguj("aplikacja %s uruchomiona (%s%s%s)", a->obraz, a->skad == APL_PACZKA ? "wersja " : "program z warstwy",
              wersja, z_grafika ? ", szybka grafika" : "");
        sesja_petla(s, pid, a->zamknij_ms);
        if (s->ponownie) {
            if (s->ponownie == KOD_OD_NOWA_AWARIA)
                argv[1] = NULL;
            s->ponownie = 0;
            continue;
        }
        if (!s->bez_okna)
            return;
        loguj("aplikacja: z szybką grafiką bez okna — od nowa bez niej");
        if (s->ster >= 0 && write(s->ster, "grafika bez\n", 12) != 12)
            loguj("kanał sterujący: zapis nieudany");
    }
}

void aplikacja(int ster, int test)
{
    const struct apl_strefy *a = wiersz();
    char program[300], wersja[APL_WERSJA_MAKS + 1] = "", *env[ENV_MAKS];
    struct sesja s;
    sesja_przygotuj(&s, ster, a->skad == APL_PACZKA); /* PACZKA: the application runs from its home */
    s.wznowienia = a->skad == APL_PACZKA ? WZNOWIENIA_MAKS : 0; /* 0.30.2 (#168): it updates itself and starts again */
    s.pasek = a->pasek;   /* 0.15.0: its own top bar hidden by the compositor */
    if (a->silnik == APL_DOKUMENTY) { /* 0.28.5: before the agent, which writes to it; "pyta": the frame's X only asks */
        s.dokumenty = 1;
        s.pliki = apl_pliki_kolejka();
        if (ster >= 0 && write(ster, "pyta\n", 5) != 5)
            loguj("kanał sterujący: zapis nieudany");
    }
    if (a->silnik == APL_CHROMIUM && !rozmowy_jest())
        karta_bez_drogi();
    s.linki = linki_start(); /* 0.32.7: before the relay and the program */
    sesja_kompozytor(&s); /* the relay first: the package comes through it */
    if (a->skad == APL_WARSTWA)
        snprintf(program, sizeof program, "%s", a->program);
    else if (z_paczki(a, ster, test, program, sizeof program, wersja) != 0) {
        loguj("aplikacja: zamknięta przed startem");
        sesja_koniec(&s);
        return;
    }
    ustawienia(a);
    srodowisko(a, pulse_serwer(ster), szyna_start(), s.linki >= 0, env);
    apl_pliki_program(program, env);
    uruchamiaj(&s, a, program, wersja, env);
    sesja_koniec(&s);
}
