/* K1 agent — K1's window of files for a program of the zone (0.28.5, ADR 0105). "Otwórz" and "Zapisz jako" of GTK go
 * through our module (src/strefa/modul/): it connects to the socket gosc made (fd 3 here) and says what the program wants
 * (okno_gniazdo.h). We ask K1 (OKNO) and answer once: a path, "the user changed their mind", or "your own window" — when
 * K1 shows none (no fresh click of the user, no port) or another request waits: one at a time.
 * A place to save (MIEJSCE: K1's number and name) is a hidden folder of its own in "Z K1" with nothing in it, so the
 * program sees the very name the user gave and never asks about a file that is there; what it writes under that name,
 * now and with every Ctrl+S later, is told as a new version of that number (okno_dotyczy; foldery.c). When the session ends, the
 * places whose files are in K1 go; what a broken session left moves to "Z K1" at the next start.
 * K1 believes nothing of this: the place is known to nadzorca by its number, and a file under a wrong number is only a
 * new download. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "agent.h"

#define PRZEDROSTEK ".k1-m"
#define GLEBOKOSC 6 /* a saved page brings a folder of its pictures */

static int nasluch = -1, klient = -1, katalog = -1;
static const char *folder;
static uint32_t nr_prosby, nr_ostatni; /* 0: K1 was not asked yet (the client said nothing) */
static struct miejsce {
    uint32_t nr;  /* K1's number, 0: free */
    int w_k1;     /* the last version is in Pliki */
    char nazwa[K1_PS_NAZWA_MAKS + 1];
} miejsca[AGENT_MIEJSC];
static unsigned n_miejsc;

/* ---- the folders of the places ---- */

static void usun(int kat, const char *nazwa, int gleb)
{
    int fd = openat(kat, nazwa, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    DIR *d = fd >= 0 ? fdopendir(fd) : NULL;
    struct dirent *e;
    while (d != NULL && gleb < GLEBOKOSC && (e = readdir(d)) != NULL)
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0 && unlinkat(fd, e->d_name, 0) != 0)
            usun(fd, e->d_name, gleb + 1);
    if (d != NULL)
        closedir(d);
    unlinkat(kat, nazwa, AT_REMOVEDIR);
}

/* What a session that did not end left in the places: visible in "Z K1" again. */
static void odzyskaj(const char *nazwa)
{
    char nowa[K1_PS_NAZWA_MAKS + 16];
    int fd = openat(katalog, nazwa, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    DIR *d = fd >= 0 ? fdopendir(fd) : NULL;
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL)
        if (e->d_name[0] != '.' && odbior_wolna(e->d_name, nowa, sizeof nowa) == 0)
            renameat(fd, e->d_name, katalog, nowa);
    if (d != NULL)
        closedir(d);
    usun(katalog, nazwa, 0);
}

void okno_start(const char *z_k1, int gniazdo)
{
    char stare[64][32];
    int n = 0;
    DIR *d;
    struct dirent *e;
    folder = z_k1;
    nasluch = gniazdo;
    katalog = open(z_k1, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (katalog < 0 || (d = fdopendir(dup(katalog))) == NULL)
        return;
    while (n < 64 && (e = readdir(d)) != NULL)
        if (strncmp(e->d_name, PRZEDROSTEK, strlen(PRZEDROSTEK)) == 0 && strlen(e->d_name) < sizeof stare[0])
            strcpy(stare[n++], e->d_name);
    closedir(d);
    for (int i = 0; i < n; i++)
        odzyskaj(stare[i]);
}

static struct miejsce *miejsce(uint32_t nr)
{
    for (int i = 0; nr != 0 && i < AGENT_MIEJSC; i++)
        if (miejsca[i].nr == nr)
            return &miejsca[i];
    return NULL;
}

/* A new place: its folder made and watched, the path of the file into `sciezka`; 0 or -1. */
static int nowe_miejsce(const struct k1_ps_ramka *r, char *sciezka, size_t n)
{
    struct miejsce *m = &miejsca[n_miejsc++ % AGENT_MIEJSC];
    char f[32], p[600];
    if (m->nr != 0)
        foldery_bez_miejsca(m->nr); /* the oldest: its folder stays until the session ends, its changes are not told */
    m->nr = 0;
    snprintf(f, sizeof f, PRZEDROSTEK "%u", r->nr);
    if (r->nazwa[0] == '.' || strchr(r->nazwa, '/') != NULL || snprintf(p, sizeof p, "%s/%s", folder, f) >= (int)sizeof p ||
        snprintf(sciezka, n, "%s/%s", p, r->nazwa) >= (int)n)
        return -1;
    usun(katalog, f, 0);
    if (mkdirat(katalog, f, 0700) != 0 || foldery_miejsce(p, r->nr) != 0)
        return -1;
    m->nr = r->nr, m->w_k1 = 0;
    snprintf(m->nazwa, sizeof m->nazwa, "%s", r->nazwa);
    return 0;
}

uint32_t okno_dotyczy(uint32_t nr, const char *nazwa)
{
    const struct miejsce *m = miejsce(nr);
    size_t dl = m != NULL ? strlen(m->nazwa) : 0;
    /* the name the user gave, or with the ending the program adds ("Raport" → "Raport.odt") */
    return m != NULL && strncmp(nazwa, m->nazwa, dl) == 0 && (nazwa[dl] == '\0' || nazwa[dl] == '.') ? nr : 0;
}

void okno_zapisany(uint32_t nr, int dobrze)
{
    struct miejsce *m = miejsce(nr);
    if (m != NULL)
        m->w_k1 = dobrze;
}

void okno_sprzatnij(void)
{
    int n = 0;
    for (int i = 0; i < AGENT_MIEJSC; i++)
        if (miejsca[i].nr != 0 && miejsca[i].w_k1) {
            char f[32];
            snprintf(f, sizeof f, PRZEDROSTEK "%u", miejsca[i].nr);
            usun(katalog, f, 0);
            n++;
        }
    if (n > 0)
        loguj("koniec sesji: %d zapisanych plików ma K1", n);
}

/* ---- the program ---- */

static void odpowiedz(char co, const char *sciezka)
{
    char b[1 + OKNO_SCIEZKA_MAKS];
    size_t dl = strlen(sciezka);
    if (klient < 0)
        return;
    b[0] = co;
    memcpy(b + 1, sciezka, dl);
    if (send(klient, b, 1 + dl, MSG_NOSIGNAL | MSG_DONTWAIT) != (ssize_t)(1 + dl))
        loguj("okno plików: program nie czeka już na odpowiedź");
    close(klient);
    klient = -1;
    nr_prosby = 0;
}

/* The client's request: to K1. */
static void prosba(void)
{
    char b[1 + K1_PS_NAZWA_MAKS + 1];
    ssize_t n = recv(klient, b, sizeof b - 1, MSG_DONTWAIT);
    struct k1_ps_ramka r = { .typ = K1_PS_OKNO };
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (n <= 0 || nr_prosby != 0) { /* it gave up (its window was closed), or says something odd */
        close(klient);
        klient = -1;
        nr_prosby = 0;
        return;
    }
    r.dodatek = b[0] == OKNO_OTWORZ ? K1_OKNO_OTWORZ : K1_OKNO_ZAPISZ;
    b[n] = '\0';
    if (r.dodatek == K1_OKNO_ZAPISZ) {
        r.nl = (uint8_t)strlen(b + 1);
        memcpy(r.nazwa, b + 1, r.nl);
    }
    if ((b[0] != OKNO_OTWORZ && b[0] != OKNO_ZAPISZ) || (r.dodatek == K1_OKNO_ZAPISZ && r.nl == 0) || vs < 0) {
        odpowiedz(OKNO_WLASNE, "");
        return;
    }
    nr_ostatni = nr_ostatni >= K1_PS_NR_MAKS ? 1 : nr_ostatni + 1;
    r.nr = nr_prosby = nr_ostatni;
    loguj("okno plików: program chce %s plik — prośba %u", r.dodatek == K1_OKNO_OTWORZ ? "otworzyć" : "zapisać", r.nr);
    if (ramka(&r) != 0)
        rozlacz();
}

void okno_pollfd(struct pollfd p[2])
{
    p[0] = (struct pollfd){ nasluch, POLLIN, 0 };
    p[1] = (struct pollfd){ klient, POLLIN, 0 };
}

void okno_zdarzenia(const struct pollfd p[2])
{
    if (klient >= 0 && p[1].fd == klient && (p[1].revents & (POLLIN | POLLHUP | POLLERR)))
        prosba();
    if (nasluch >= 0 && (p[0].revents & POLLIN)) {
        int fd = accept4(nasluch, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
        if (fd >= 0 && klient >= 0) { /* one at a time: this one opens its own window */
            char g = OKNO_WLASNE, b[8];
            while (recv(fd, b, sizeof b, MSG_DONTWAIT) > 0) /* a socket closed with words unread loses the answer */
                ;
            send(fd, &g, 1, MSG_NOSIGNAL | MSG_DONTWAIT);
            close(fd);
        } else if (fd >= 0) {
            klient = fd;
            nr_prosby = 0;
        }
    }
}

/* ---- K1's answer ---- */

void okno_ramka(const struct k1_ps_ramka *r)
{
    char p[OKNO_SCIEZKA_MAKS];
    if (klient < 0 || nr_prosby == 0)
        return;
    if (r->typ == K1_PS_OKNO_KONIEC) {
        if (r->nr != nr_prosby)
            return;
        loguj("okno plików: prośba %u — %s", r->nr, r->wynik == K1_OKNO_ANULOWANE ? "anulowana" : "bez okna K1");
        odpowiedz(r->wynik == K1_OKNO_ANULOWANE ? OKNO_ANULUJ : OKNO_WLASNE, "");
        return;
    }
    if (nowe_miejsce(r, p, sizeof p) != 0) {
        loguj("okno plików: miejsce %u — nie można zrobić folderu", r->nr);
        odpowiedz(OKNO_WLASNE, "");
        return;
    }
    loguj("okno plików: miejsce %u na plik programu", r->nr);
    odpowiedz(OKNO_SCIEZKA, p);
}

void okno_plik(const char *nazwa)
{
    char p[OKNO_SCIEZKA_MAKS];
    if (klient < 0 || nr_prosby == 0)
        return;
    if (nazwa != NULL && snprintf(p, sizeof p, "%s/%s", folder, nazwa) < (int)sizeof p)
        odpowiedz(OKNO_SCIEZKA, p);
    else
        odpowiedz(OKNO_WLASNE, "");
}

void okno_rozlacz(void)
{
    if (nr_prosby != 0)
        odpowiedz(OKNO_WLASNE, "");
}
