/* K1 kompozytor — start and the loop (kompozytor.h). Arguments: [socket path [keymap path]]; by default
 * /run/k1/wayland-0 (gosc gives the browser XDG_RUNTIME_DIR=/run/k1, WAYLAND_DISPLAY=wayland-0) and the keymap of
 * the zone image. Draws at most every 16 ms, only when something changed. SIGUSR1 (from gosc, when the zone closes):
 * every window gets xdg_toplevel.close, so the browser quits by itself and saves its profile (0.10.0 step 5). SIGUSR2
 * (from gosc, 0.11.0 step 1): K1 ended the full screen — the windows leave it. SIGRTMIN / SIGRTMIN + 1 (from gosc,
 * 0.20.10): K1 minimized the window / shows it again — while hidden nothing is drawn and the frame callbacks wait
 * (scena.c), so the program draws no frames for nobody. SIGRTMIN + 2 (from gosc, 0.20.17): which buffer of the card
 * K1's screen shows — the replaced ones before it go back to their clients (zawartosc.c). K1_UKRYJ_PASEK=N (0.15.0, gosc: the
 * application's row) — the main window's top N rows are above the display (xdg.c). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "kms.h"
#include "linki.h"
#include "kompozytor.h"

/* A frame of the display at its refresh in microseconds (e.g. 6944 us at 144 Hz, 16666 us at 60 Hz). */
#define KLATKA_US ((uint64_t)1000000u / (uint64_t)(ekran.hz > 0 ? (unsigned)ekran.hz : 60u))
#define FLIP_CZEKAJ_US (50ull * 1000u) /* how often the loop looks at a flip still on its way */
#define FD_ZGLOSZEN 3 /* from gosc */
#define PASEK_MAKS 96 /* K1_UKRYJ_PASEK: at most this many rows of the window are hidden */

void kloguj(const char *fmt, ...)
{
    char b[200];
    va_list a;
    int n;
    va_start(a, fmt);
    n = vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    if (n < 0)
        return;
    dprintf(2, KTAG ": %.*s\n", n >= (int)sizeof b ? (int)sizeof b - 1 : n, b);
}

void zglos(const char *linia, size_t n)
{
    if (fcntl(FD_ZGLOSZEN, F_GETFD) >= 0 && write(FD_ZGLOSZEN, linia, n) != (ssize_t)n)
        kloguj("zgłoszenie dla gosc: %s", strerror(errno));
}

void zglos_okno(void)
{
    static int bylo;
    if (!bylo)
        zglos("okno\n", 5);
    bylo = 1;
}

void zglos_regule(int regula)
{
    char l[24];
    int n = snprintf(l, sizeof l, "regula %d\n", regula);
    if (n > 0 && n < (int)sizeof l)
        zglos(l, (size_t)n);
}

static uint64_t teraz_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000ull + (uint64_t)t.tv_nsec / 1000ull;
}

uint32_t teraz_ms(void)
{
    return (uint32_t)(teraz_us() / 1000u);
}

/* The socket: the browser runs as another user of the zone (gosc: 1000); only the zone's own processes see it. */
static int gniazdo(const char *sciezka)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int fd;
    if (strlen(sciezka) >= sizeof a.sun_path)
        return -1;
    strcpy(a.sun_path, sciezka);
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    unlink(sciezka);
    if (fd < 0 || bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || chmod(sciezka, 0777) != 0 || listen(fd, 4) != 0) {
        kloguj("gniazdo %s: %s", sciezka, strerror(errno));
        return -1;
    }
    return fd;
}

static void przyjmij(int g)
{
    int fd = accept4(g, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    struct ucred kto = { 0, 0, 0 };
    socklen_t dl = sizeof kto;
    struct klient *k;
    if (fd < 0)
        return;
    if ((k = klient_nowy(fd)) == NULL) {
        kloguj("za dużo klientów");
        close(fd);
        return;
    }
    k->poza_pomiarem = getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &kto, &dl) == 0 && kto.uid == LINKI_UZYTKOWNIK;
    kloguj("klient połączony");
}

/* gosc asks to close the windows (SIGUSR1), tells that K1 ended the full screen (SIGUSR2), that K1 minimized the
 * window / shows it again (SIGRTMIN / SIGRTMIN + 1, 0.20.10) or which buffer of the card K1's screen shows
 * (SIGRTMIN + 2 with its resource, 0.20.17), read from the signalfd — every one waiting */
static void prosba_zamkniecia(int sfd)
{
    struct signalfd_siginfo si;
    while (read(sfd, &si, sizeof si) == (ssize_t)sizeof si) {
        if (si.ssi_signo == (uint32_t)SIGRTMIN + 2)
            zawartosc_k1_pokazuje((uint32_t)si.ssi_int);
        else if (si.ssi_signo == (uint32_t)SIGRTMIN || si.ssi_signo == (uint32_t)SIGRTMIN + 1)
            scena_ukryta(si.ssi_signo == (uint32_t)SIGRTMIN);
        else if (si.ssi_signo == SIGUSR2)
            kloguj("K1 zakończył pełny ekran: okien %u", xdg_bez_pelnego());
        else {
            kloguj("prośba o zamknięcie okien: %u", xdg_zamknij_okna());
            zywy_zapytaj();
        }
    }
}

static int64_t krocej_us(int64_t czekaj, int ms) /* the sooner of two waits (-1: none) */
{
    int64_t us = ms >= 0 ? (int64_t)ms * 1000 : -1;
    return us >= 0 && (czekaj < 0 || us < czekaj) ? us : czekaj;
}

static int czekaj_ppoll(struct pollfd *p, unsigned n, int64_t us)
{
    struct timespec ts = { .tv_sec = us / 1000000, .tv_nsec = (us % 1000000) * 1000 };
    return ppoll(p, n, us >= 0 ? &ts : NULL, NULL);
}

/* K1 gave the window another size, or its display another refresh (the plan of power): the programs hear it. */
static void nowy_ekran(void)
{
    int z = ekran_zmiana();
    if (z == 0)
        return;
    kloguj("ekran %dx%d, %d Hz", ekran.szer, ekran.wys, ekran.hz);
    for (unsigned i = 0; i < KLIENCI_MAKS; i++)
        if (klienci[i] != NULL)
            wyjscie_nowy_rozmiar(klienci[i]);
    if (z == KMS_ROZMIAR)
        xdg_nowy_rozmiar();
}

static void petla(int g, int sfd)
{
    uint64_t ostatnia = 0;
    for (;;) {
        struct pollfd p[1 + KLIENCI_MAKS + 4 + 4 + 8];
        struct klient *kl[KLIENCI_MAKS];
        unsigned n = 1, nk = 0, i, nw, ns;
        short zd;
        int64_t czekaj = -1;
        uint64_t t = teraz_us(), klatka = KLATKA_US;
        pomiar_zglos();
        if (t - ostatnia >= klatka) {
            if (scena_rysuj())
                ostatnia = t;
        } else {
            czekaj = (int64_t)(klatka - (t - ostatnia));
        }
        czekaj = krocej_us(czekaj, wejscie_czekaj()); /* the fingers' gesture ends on time, also with nothing else */
        czekaj = krocej_us(czekaj, dane_czekaj());    /* 0.11.0 step 4: the drop of files from K1 on time */
        czekaj = krocej_us(czekaj, zywy_czekaj());    /* 0.28.5: the answer to a ping on time */
        czekaj = krocej_us(czekaj, zawartosc_czekaj()); /* 0.20.17: a display buffer K1 never confirmed goes back */
        p[0] = (struct pollfd){ g, POLLIN, 0 };
        for (i = 0; i < KLIENCI_MAKS; i++)
            if (klienci[i] != NULL) {
                if (klient_wyslij_bufor(klienci[i]) != 0 || klienci[i]->zly) {
                    kloguj("klient rozłączony");
                    klient_koniec(klienci[i]);
                    continue;
                }
                kl[nk++] = klienci[i];
                p[n++] = (struct pollfd){ klienci[i]->fd, (short)(POLLIN | (klienci[i]->wy_n ? POLLOUT : 0)), 0 };
            }
        for (nw = 0; wejscie_fd(nw) >= 0 && nw < 4; nw++)
            p[n++] = (struct pollfd){ wejscie_fd(nw), POLLIN, 0 };
        for (ns = 0; schowek_fd(ns, &zd) >= -1 && ns < 8; ns++) /* 0.11.0 step 5: the clipboard's pipes */
            p[n++] = (struct pollfd){ schowek_fd(ns, &zd), zd, 0 };
        p[n++] = (struct pollfd){ otworz_fd(), POLLIN, 0 };      /* 0.11.0 step 3: "Otwórz w…" from the agent */
        p[n++] = (struct pollfd){ ekran_zmiany_fd(), POLLIN, 0 }; /* 0.10.5 step 4: K1 resized the window */
        p[n++] = (struct pollfd){ ekran_flip_fd(), POLLIN, 0 }; /* 0.20.11: the flip done (negative: ignored) */
        p[n++] = (struct pollfd){ sfd, POLLIN, 0 }; /* negative: ignored */
        if (ekran_flip_fd() >= 0 && (czekaj < 0 || czekaj > (int64_t)FLIP_CZEKAJ_US))
            czekaj = (int64_t)FLIP_CZEKAJ_US; /* a flip without its event ends on time too */
        if (czekaj_ppoll(p, n, czekaj) < 0 && errno != EINTR)
            return;
        if (p[n - 2].revents & POLLIN)
            ekran_flip_zdarzenia();
        scena_po_flipie();
        if (p[n - 3].revents & POLLIN)
            nowy_ekran();
        wejscie_czas();
        dane_czas();
        zawartosc_czas();
        if (p[n - 4].revents & POLLIN)
            otworz_czytaj();
        if (p[n - 1].revents & POLLIN)
            prosba_zamkniecia(sfd);
        if (p[0].revents & POLLIN)
            przyjmij(g);
        for (i = 0; i < nk; i++)
            if ((p[1 + i].revents & (POLLIN | POLLHUP | POLLERR)) && klient_czytaj(kl[i]) != 0) {
                klient_wyslij_bufor(kl[i]); /* the error, if there is one */
                kloguj("klient rozłączony");
                klient_koniec(kl[i]);
            }
        for (i = 0; i < nw; i++)
            if (p[1 + nk + i].revents & POLLIN)
                wejscie_czytaj(i);
        for (i = 0; i < ns; i++)
            if (p[1 + nk + nw + i].revents)
                schowek_obsluz(i);
        zywy_czas(); /* after the answers of this round */
    }
}

int main(int argc, char **argv)
{
    int g, sfd;
    sigset_t m;
    signal(SIGPIPE, SIG_IGN);
    sigemptyset(&m);
    sigaddset(&m, SIGUSR1);
    sigaddset(&m, SIGUSR2);
    sigaddset(&m, SIGRTMIN);     /* 0.20.10: the window minimized */
    sigaddset(&m, SIGRTMIN + 1); /* … and shown again */
    sigaddset(&m, SIGRTMIN + 2); /* 0.20.17: the buffer of the card K1's screen shows */
    sfd = sigprocmask(SIG_BLOCK, &m, NULL) == 0 ? signalfd(-1, &m, SFD_CLOEXEC | SFD_NONBLOCK) : -1;
    if (sfd < 0)
        kloguj("signalfd nieudane — zamknięcie okien tylko sygnałem dla przeglądarki");
    if (argc > 2)
        mapa_klawiatury = argv[2];
    dmabuf_wlaczony = getenv("K1_GRAFIKA") != NULL && strcmp(getenv("K1_GRAFIKA"), "1") == 0; /* 0.10.9 step 6 */
    if (getenv("K1_UKRYJ_PASEK") != NULL) { /* 0.15.0: gosc, from the application's row (aplikacja.h) */
        long n = strtol(getenv("K1_UKRYJ_PASEK"), NULL, 10);
        xdg_pasek = n > 0 && n <= PASEK_MAKS ? (int32_t)n : 0;
        kloguj("własny pasek aplikacji ukryty: %d px", xdg_pasek);
    }
    if (dmabuf_wlaczony)
        kloguj("szybka grafika: bufory karty (linux-dmabuf) %s", dmabuf_dostepny() ? "przyjmowane" : "NIEDOSTĘPNE");
    if (ekran_start() != 0)
        return 1;
    kloguj("urządzenia wejścia: %d", wejscie_start());
    g = gniazdo(argc > 1 ? argv[1] : "/run/k1/wayland-0");
    if (g < 0)
        return 1;
    otworz_start(argc > 1 ? argv[1] : "/run/k1/wayland-0");
    schowek_start(argc > 1 ? argv[1] : "/run/k1/wayland-0"); /* 0.11.0 step 5 */
    scena_zmiana(0, 0, ekran.szer, ekran.wys);
    kloguj("gotowy %dx%d", ekran.szer, ekran.wys);
    petla(g, sfd);
    return 1;
}
