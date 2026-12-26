/* K1 gosc — the loop of a session with a window (sesja.c; split from przegladarka.c in 0.14.0 step 3): until the
 * program of the session (the browser, an application from the Sklep) or the compositor ends, or the VMM closes the
 * machine. What the VMM hears: "koniec pamiec|awaria|sam" (0.10.0 step 3, S26), "kto" (0.10.1 step 1, S15), "pamiec
 * strona", the counters every 5 s, the compositor's "etap okno", "pomiar …", "pelny 1/0" (0.11.0 step 1), and when
 * closing — "zamykanie gotowe|sygnal|po czasie" (0.10.0 step 5). From the VMM: "zamknij", "pelny 0", "widoczne 0/1"
 * (0.20.10), "pokazany <res>" (0.20.17) — to the compositor as signals; 0.28.5: "popros" — the windows of a program of
 * documents are asked to close, the session goes on (its own "Save changes?" stays on the screen); 0.29.0: "czas S MS" —
 * the computer slept, the clock is set (czas.c). */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "czas.h"
#include "gosc.h"
#include "od_nowa.h"

#define PILNUJ_PIERWSZY_MS 2000u
#define PILNUJ_MS 5000u
#define WZNOWIENIE_MS 60000u
#define ZAMYKANIE_RESZTA_MS 5000 /* after SIGTERM: the end */

static uint64_t teraz_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static void czas_od_k1(const char *b)
{
    struct timespec t, bylo;
    if (!czas_z_linii(b, &t))
        return;
    clock_gettime(CLOCK_REALTIME, &bylo);
    if (clock_settime(CLOCK_REALTIME, &t) == 0)
        loguj("zegar po śnie komputera: przestawiony o %lld s", (long long)(t.tv_sec - bylo.tv_sec));
    else
        loguj("zegar po śnie komputera: %s", strerror(errno));
}

static void do_vmm(int ster, const char *l)
{
    if (ster >= 0 && write(ster, l, strlen(l)) != (ssize_t)strlen(l))
        loguj("kanał sterujący: zapis nieudany");
}

/* Why the program ended by itself, as the VMM's line (src/strefa/vsock.c): killed by the guest kernel for lack of
 * memory, crashed (it or the compositor), or closed by the user from its own menu. */
static const char *powod(pid_t p, pid_t glowny, int st, unsigned long zabite_od)
{
    if (p == glowny && WIFEXITED(st) && WEXITSTATUS(st) == 0)
        return "koniec sam\n";
    if (p == glowny && WIFSIGNALED(st) && WTERMSIG(st) == SIGKILL && pamiec_zabite() > zabite_od)
        return "koniec pamiec\n";
    return "koniec awaria\n";
}

/* Who ended, as numbers for the VMM's log (0.10.1 step 1, S15): "kto <1 the program, 2 the compositor> <exit code, or
 * 128 + signal> <the compositor's rule the program broke last, 0: none>" — before "koniec …". */
static void kto(int ster, int program, int st, int regula)
{
    char l[48];
    int n = snprintf(l, sizeof l, "kto %d %d %d\n", program ? 1 : 2,
                     WIFEXITED(st) ? WEXITSTATUS(st) : WIFSIGNALED(st) ? 128 + WTERMSIG(st) : 255, regula);
    if (n > 0 && n < (int)sizeof l)
        do_vmm(ster, l);
}

struct petla {
    struct sesja *s;
    pid_t glowny;
    int koniec, regula; /* koniec 2: the program out of time */
    unsigned long zabite, zabite_od;
    int zamyka, sygnal, ster_zamykania; /* ster_zamykania: where to say how closing went (-1: nowhere) */
    uint64_t zamyka_od;                 /* ms (CLOCK_MONOTONIC) */
    int okno;                           /* 0.20.17: the compositor said "okno" (the program's first window) */
    uint64_t okno_od, od;               /* ms: when it did; the loop's start */
    uint64_t nast_pilnuj;               /* ms: next periodic OOM / memory counters check */
    uint64_t start;                     /* ms: the program's start */
};

/* 0.30.2 (#168): the program quit normally and left a new main process of itself (od_nowa.c) — an application that
 * updated itself and started again. 1: the session goes on — K1 starts the program (aplikacja.c). One that does it
 * WZNOWIENIA_MAKS times in a row, each within WZNOWIENIE_MS, does not live under K1's hand: the last new process stays. */
static int uruchomil_sie_od_nowa(struct petla *p, int st)
{
    pid_t nowy;
    if (p->s->wznowienia == 0 || p->zamyka || !WIFEXITED(st) || WEXITSTATUS(st) != 0 || (nowy = od_nowa_szukaj()) <= 0)
        return 0;
    if (teraz_ms() - p->start > WZNOWIENIE_MS)
        p->s->wznowienia = WZNOWIENIA_MAKS;
    if (--p->s->wznowienia == 0) {
        loguj("program sesji znów uruchomił się od nowa — zostaje jego własny proces");
        p->glowny = nowy;
        pamiec_chron(nowy);
        return 1;
    }
    loguj("program sesji uruchomił się od nowa (aktualizacja) — sesja trwa, K1 uruchamia go ponownie");
    kill(-p->glowny, SIGKILL); /* what is left of the old one */
    od_nowa_zakoncz(nowy);
    p->s->ponownie = KOD_OD_NOWA_SAM;
    p->koniec = 1;
    return 1;
}

static void sprzataj(struct petla *p, int ster)
{
    pid_t q;
    int st;
    while ((q = waitpid(-1, &st, WNOHANG)) > 0)
        if (q == p->glowny && uruchomil_sie_od_nowa(p, st)) {
            continue;
        } else if (q == p->glowny && p->s->proba && !p->okno && !p->zamyka) { /* 0.20.17 (#19): only the try ended */
            kill(-q, SIGKILL); /* what is left of its group (the GPU process of a Chromium) */
            loguj("program sesji zakończony przed pierwszym oknem (%d) — próba z szybką grafiką nieudana",
                  WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
            p->s->bez_okna = 1;
            p->koniec = 1;
        } else if (q == p->glowny && p->s->dokumenty && !p->zamyka && WIFEXITED(st) &&
                   (WEXITSTATUS(st) == KOD_OD_NOWA || WEXITSTATUS(st) == KOD_OD_NOWA_AWARIA)) {
            loguj("program sesji prosi o ponowne uruchomienie (%d)", WEXITSTATUS(st));
            p->s->ponownie = WEXITSTATUS(st), p->s->od_nowa = 1;
            p->koniec = 1;
        } else if (q == p->glowny || q == p->s->komp) {
            loguj("%s zakończony (%d)", q == p->glowny ? "program sesji" : "kompozytor",
                  WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st));
            if (ster >= 0 && !p->koniec) {
                kto(ster, q == p->glowny, st, p->regula);
                do_vmm(ster, powod(q, p->glowny, st, p->zabite_od));
            }
            p->koniec = 1;
        }
}

/* Every PILNUJ_MS: the program's other processes go first, the VMM hears of any page killed for memory, and memory
 * counters go to the VMM (0.10.1 step 1). Driven by CLOCK_MONOTONIC (never by poll wake-ups from frame notifications). */
static void pilnuj(struct petla *p, int ster)
{
    unsigned long z = pamiec_zabite();
    pamiec_kolejnosc(SESJA_UZYTKOWNIK, p->glowny);
    if (z > p->zabite)
        do_vmm(ster, "pamiec strona\n");
    p->zabite = z;
    pamiec_liczniki(ster);
}

/* A line of the compositor on its pipe: "okno" — its first window (0.10.0 step 3, S30): "etap okno" to the VMM;
 * "regula N" — it disconnected the program for breaking its rule N (0.10.1 step 1): kept for "kto"; "pomiar …" (0.10.11
 * step 1), "pelny 1" and "pelny 0" (0.11.0 step 1): to the VMM as they are. */
static void od_kompozytora(struct petla *p, int ster)
{
    char b[512], w[200];
    int *okno = p->s->okno;
    ssize_t n = read(okno[0], b, sizeof b - 1);
    char *l, *z;
    if (n < 0 && errno == EAGAIN)
        return;
    if (n <= 0) {
        close(okno[0]);
        okno[0] = -1;
        return;
    }
    b[n] = '\0';
    for (l = strtok_r(b, "\n", &z); l != NULL; l = strtok_r(NULL, "\n", &z))
        if (strcmp(l, "okno") == 0)
            p->okno = p->s->okno_bylo = 1, p->okno_od = teraz_ms(), do_vmm(ster, "etap okno\n");
        else if (strcmp(l, "wisi") == 0) /* 0.28.5: asked to close, it does not answer */
            do_vmm(ster, "nie odpowiada\n");
        else if (strncmp(l, "regula ", 7) == 0)
            p->regula = atoi(l + 7) > 0 && atoi(l + 7) < 1000 ? atoi(l + 7) : 0;
        else if (strncmp(l, "pomiar ", 7) == 0 || strcmp(l, "pelny 1") == 0 || strcmp(l, "pelny 0") == 0) {
            int k = snprintf(w, sizeof w, "%s\n", l);
            if (k > 0 && k < (int)sizeof w)
                do_vmm(ster, w);
        }
}

/* 0.20.10: "widoczne 0" / "widoczne 1" from the VMM — nobody sees the window / it is shown again; the last one in the read
 * counts. 1 / 0, or -1: none in b. Logged here (test-strefa reads it); the session's loop tells the compositor. */
int widocznosc_od_k1(const char *b)
{
    const char *l = NULL, *t = b;
    while ((t = strstr(t, "widoczne ")) != NULL)
        l = t, t += 9;
    if (l == NULL || (l[9] != '0' && l[9] != '1'))
        return -1;
    loguj("okno %s (K1)", l[9] == '1' ? "pokazane" : "niewidoczne");
    return l[9] == '1';
}

/* The compositor hears it as a signal (SIGRTMIN: hidden, SIGRTMIN + 1: shown) and holds or gives the frames. */
static void widocznosc(const char *b, pid_t komp)
{
    int w = widocznosc_od_k1(b);
    if (w >= 0 && komp > 0)
        kill(komp, w ? SIGRTMIN + 1 : SIGRTMIN);
}

/* 0.20.17 (#28, #32): "pokazany <res>" — the buffer of the card K1's screen shows now (0: none); the last whole line of
 * the read counts (a line cut by the read is left: the next frame says it again). To the compositor as SIGRTMIN + 2
 * with the number: it gives the browser back only the buffers K1 no longer shows. */
static void pokazany(const char *b, pid_t komp)
{
    const char *t = b;
    long ost = -1;
    while ((t = strstr(t, "pokazany ")) != NULL) {
        char *k;
        long r;
        t += 9;
        errno = 0;
        r = strtol(t, &k, 10);
        if (k != t && *k == '\n' && errno == 0 && r >= 0 && r <= INT32_MAX)
            ost = r;
    }
    if (ost >= 0 && komp > 0)
        sigqueue(komp, SIGRTMIN + 2, (union sigval){ .sival_int = (int)ost });
}

static void zamykanie_start(struct petla *p, int odpowiedz)
{
    loguj("zamykam (prośba VMM)");
    if (odpowiedz)
        do_vmm(p->s->ster, "zamykam\n");
    kill(p->s->komp, SIGUSR1); /* the compositor: xdg_toplevel.close to every window */
    p->zamyka = 1;
    p->zamyka_od = teraz_ms();
    p->ster_zamykania = odpowiedz ? p->s->ster : -1;
}

static void zamykanie_krok(struct petla *p, int zamknij_okna_ms)
{
    uint64_t t = teraz_ms() - p->zamyka_od;
    if (!p->zamyka || p->koniec)
        return;
    if (!p->sygnal && t > (uint64_t)zamknij_okna_ms) {
        loguj("program sesji nie zamknął się po zamknięciu okien — SIGTERM");
        kill(p->glowny, SIGTERM);
        p->sygnal = 1;
    }
    if (t > (uint64_t)zamknij_okna_ms + ZAMYKANIE_RESZTA_MS)
        p->koniec = 2;
}

/* To the VMM: "zamykanie gotowe" (quit by itself, its data saved), "zamykanie sygnal" (only after SIGTERM — what it
 * had not saved may be gone), "zamykanie po czasie" (killed). */
static void zamykanie_koniec(const struct petla *p)
{
    do_vmm(p->ster_zamykania, p->koniec == 2 ? "zamykanie po czasie\n" : p->sygnal ? "zamykanie sygnal\n"
                                                                                 : "zamykanie gotowe\n");
}

static void skroc_termin(int *czas, uint64_t teraz, uint64_t cel)
{
    int ms = cel <= teraz ? 0 : (cel - teraz > 60000u ? 60000 : (int)(cel - teraz));
    if (*czas < 0 || ms < *czas)
        *czas = ms;
}

/* When the files that wait on the FIFO may go to the program: 0 now, else in so many ms; -1 there is no FIFO. */
static int pliki_za_ms(const struct petla *p)
{
    uint64_t t = teraz_ms();
    if (p->s->pliki < 0 || p->zamyka)
        return -1;
    return apl_pliki_za_ms(p->okno ? (int64_t)(t - p->okno_od) : -1, p->s->od_nowa, t - p->od);
}

static int czekaj_ms(const struct petla *p, int zamknij_okna_ms, int sfd)
{
    uint64_t t = teraz_ms();
    int czas = sfd < 0 ? 200 : -1, za = pliki_za_ms(p);
    if (!p->zamyka)
        skroc_termin(&czas, t, p->nast_pilnuj);
    else {
        uint64_t k1 = p->zamyka_od + (uint64_t)zamknij_okna_ms + 1u;
        uint64_t k2 = k1 + ZAMYKANIE_RESZTA_MS;
        skroc_termin(&czas, t, p->sygnal ? k2 : k1);
    }
    if (p->s->proba && !p->okno && !p->zamyka && p->od != 0)
        skroc_termin(&czas, t, p->od + SESJA_PROBA_MS);
    if (za > 0)
        skroc_termin(&czas, t, t + (uint64_t)za); /* files that wait for the program */
    return czas;
}

void sesja_petla(struct sesja *s, pid_t glowny, int zamknij_okna_ms)
{
    uint64_t start = teraz_ms();
    struct petla p = { s, glowny, 0, 0, pamiec_zabite(), 0, 0, 0, -1, 0, 0, 0, start, start + PILNUJ_PIERWSZY_MS, start };
    sigset_t maska, stara;
    int sfd;
    p.zabite_od = p.zabite;
    s->bez_okna = 0;
    pamiec_chron(glowny);
    sigemptyset(&maska);
    sigaddset(&maska, SIGCHLD);
    sigprocmask(SIG_BLOCK, &maska, &stara);
    sfd = signalfd(-1, &maska, SFD_CLOEXEC | SFD_NONBLOCK);
    sprzataj(&p, s->ster);
    while (!p.koniec) {
        int pliki = pliki_za_ms(&p) == 0 ? s->pliki : -1;
        struct pollfd f[4] = { { s->ster, POLLIN, 0 }, { s->okno[0], POLLIN, 0 }, { sfd, POLLIN, 0 }, { pliki, POLLIN, 0 } };
        int r = poll(f, 4, czekaj_ms(&p, zamknij_okna_ms, sfd)), ster = p.zamyka ? -1 : s->ster;
        if (r > 0 && (f[3].revents & POLLIN) && !p.zamyka)
            apl_pliki_czytaj(s->pliki);
        if (r > 0 && (f[1].revents & (POLLIN | POLLHUP)))
            od_kompozytora(&p, ster);
        if (sfd < 0 || (r > 0 && (f[2].revents & POLLIN))) {
            struct signalfd_siginfo si;
            while (sfd >= 0 && read(sfd, &si, sizeof si) == (ssize_t)sizeof si)
                ;
            sprzataj(&p, ster);
        }
        if (r > 0 && (f[0].revents & (POLLIN | POLLHUP)) && !p.zamyka) {
            char b[512]; /* 0.20.17: "pokazany" comes with each frame — more than one line per read */
            ssize_t n = read(s->ster, b, sizeof b - 1);
            if (n > 0 && (b[n] = '\0', strstr(b, "pelny 0") != NULL)) /* 0.11.0 step 1: K1 ended the full screen */
                kill(s->komp, SIGUSR2);
            if (n > 0) {
                widocznosc(b, s->komp); /* 0.20.10 */
                pokazany(b, s->komp);   /* 0.20.17 */
                motyw_od_k1(b);         /* 0.28.0 */
                czas_od_k1(b);          /* 0.29.0 */
            }
            if (n <= 0 || strstr(b, "zamknij") != NULL)
                zamykanie_start(&p, n > 0);
            else if (strstr(b, "popros") != NULL) {
                loguj("okna poproszone o zamknięcie");
                kill(s->komp, SIGUSR1);
            }
        }
        if (!p.koniec && !p.zamyka && teraz_ms() >= p.nast_pilnuj) {
            pilnuj(&p, ster);
            p.nast_pilnuj = teraz_ms() + PILNUJ_MS;
        }
        zamykanie_krok(&p, zamknij_okna_ms);
        if (s->proba && !p.okno && !p.zamyka && !p.koniec && teraz_ms() - p.od >= SESJA_PROBA_MS && p.od != 0) {
            loguj("program sesji bez okna po %d s — próba z szybką grafiką kończona", SESJA_PROBA_MS / 1000);
            kill(-glowny, SIGKILL); /* the program's group (sesja_uruchom): its children too */
            p.od = 0; /* once */
        }
    }
    if (sfd >= 0)
        close(sfd);
    sigprocmask(SIG_SETMASK, &stara, NULL);
    zamykanie_koniec(&p);
}
