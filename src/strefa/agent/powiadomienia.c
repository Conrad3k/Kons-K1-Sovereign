/* K1 agent — the notifications of the zone's programs (0.32.0, ADR 0128): our libnotify in a program talks to the socket
 * gosc made (powiad_gniazdo.h); each notification gets a number of ours, its text is made one of K1 (k1_powiad_popraw: no
 * control or invisible characters, one line, cut to its length) and goes to K1 as POWIAD. The user's click or the end comes
 * back as POWIAD_ODP and goes to the program that showed it. Without K1 (the port is not there) it ends at once. */
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "agent.h"
#include "k1_powiad.h"
#include "powiad_gniazdo.h"

#define KLIENTOW (AGENT_POWIAD_FD - 1)
#define ZNANYCH 32

static int nasluch = -1, klient[KLIENTOW];
static struct {
    uint32_t nr; /* ours, 0: free */
    int k;
    uint32_t id; /* the program's */
} znane[ZNANYCH];
static uint32_t ostatni;

void powiad_start(int gniazdo)
{
    nasluch = gniazdo;
    for (int i = 0; i < KLIENTOW; i++)
        klient[i] = -1;
}

static void do_programu(int k, char co, uint32_t id)
{
    char b[POWIAD_G_NAGLOWEK];
    b[0] = co;
    memcpy(b + 1, &id, sizeof id);
    if (k >= 0 && klient[k] >= 0 && send(klient[k], b, sizeof b, MSG_NOSIGNAL | MSG_DONTWAIT) != (ssize_t)sizeof b)
        loguj("powiadomienia: program nie czyta odpowiedzi");
}

static int szukaj(int k, uint32_t id)
{
    for (int i = 0; i < ZNANYCH; i++)
        if (znane[i].nr != 0 && znane[i].k == k && znane[i].id == id)
            return i;
    return -1;
}

static void wyslij(struct k1_ps_ramka *r)
{
    if (vs >= 0 && ramka(r) != 0)
        rozlacz();
}

/* A place for a new one; the oldest ends when there is none. */
static int miejsce(void)
{
    int stary = 0;
    for (int i = 0; i < ZNANYCH; i++) {
        if (znane[i].nr == 0)
            return i;
        if (znane[i].nr < znane[stary].nr)
            stary = i;
    }
    wyslij(&(struct k1_ps_ramka){ .typ = K1_PS_POWIAD_KONIEC, .nr = znane[stary].nr });
    do_programu(znane[stary].k, POWIAD_G_KONIEC, znane[stary].id);
    znane[stary].nr = 0;
    return stary;
}

static void nowe(int k, uint32_t id, const char *tytul, const char *tresc)
{
    uint8_t b[K1_POWIAD_MAKS];
    struct k1_ps_ramka r = { .typ = K1_PS_POWIAD, .dane = b };
    struct k1_powiad p;
    int i = szukaj(k, id);
    if (vs < 0 || k1_powiad_popraw(tytul, tresc, &p) != 0 || (r.dl = (uint32_t)k1_powiad_zapisz(&p, b, sizeof b)) == 0) {
        do_programu(k, POWIAD_G_KONIEC, id);
        return;
    }
    if (i < 0) {
        i = miejsce();
        ostatni = ostatni >= K1_PS_NR_MAKS ? 1 : ostatni + 1;
        znane[i].nr = ostatni, znane[i].k = k, znane[i].id = id;
    }
    r.nr = znane[i].nr;
    if (r.nr <= 3)
        loguj("powiadomienie %u od programu", r.nr);
    wyslij(&r);
}

static void program_odszedl(int k)
{
    close(klient[k]);
    klient[k] = -1;
    for (int i = 0; i < ZNANYCH; i++) /* what it showed stays with K1, nobody hears of a click */
        if (znane[i].nr != 0 && znane[i].k == k)
            znane[i].nr = 0;
}

static void od_programu(int k)
{
    static char b[POWIAD_G_MAKS + 1];
    ssize_t n = recv(klient[k], b, POWIAD_G_MAKS, MSG_DONTWAIT | MSG_TRUNC);
    uint32_t id;
    char *t = b + POWIAD_G_NAGLOWEK;
    if (n < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (n < POWIAD_G_NAGLOWEK || n > POWIAD_G_MAKS || (b[0] != POWIAD_G_NOWE && b[0] != POWIAD_G_KONIEC)) {
        program_odszedl(k);
        return;
    }
    memcpy(&id, b + 1, sizeof id);
    b[n] = '\0';
    if (b[0] == POWIAD_G_NOWE) {
        size_t dl = strlen(t);
        nowe(k, id, t, t + dl < b + n ? t + dl + 1 : "");
        return;
    }
    if ((n = szukaj(k, id)) < 0)
        return;
    wyslij(&(struct k1_ps_ramka){ .typ = K1_PS_POWIAD_KONIEC, .nr = znane[n].nr });
    do_programu(k, POWIAD_G_KONIEC, id);
    znane[n].nr = 0;
}

void powiad_pollfd(struct pollfd p[AGENT_POWIAD_FD])
{
    p[0] = (struct pollfd){ nasluch, POLLIN, 0 };
    for (int i = 0; i < KLIENTOW; i++)
        p[1 + i] = (struct pollfd){ klient[i], POLLIN, 0 };
}

void powiad_zdarzenia(const struct pollfd p[AGENT_POWIAD_FD])
{
    for (int i = 0; i < KLIENTOW; i++)
        if (klient[i] >= 0 && p[1 + i].fd == klient[i] && (p[1 + i].revents & (POLLIN | POLLHUP | POLLERR)))
            od_programu(i);
    if (nasluch >= 0 && (p[0].revents & POLLIN)) {
        int fd = accept4(nasluch, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK), i = 0;
        while (i < KLIENTOW && klient[i] >= 0)
            i++;
        if (fd >= 0 && i < KLIENTOW)
            klient[i] = fd;
        else if (fd >= 0)
            close(fd); /* too many programs: this one shows nothing */
    }
}

/* POWIAD_ODP from K1. */
void powiad_ramka(const struct k1_ps_ramka *r)
{
    for (int i = 0; i < ZNANYCH; i++)
        if (znane[i].nr == r->nr) {
            do_programu(znane[i].k, r->wynik == K1_POWIAD_KLIK ? POWIAD_G_KLIK : POWIAD_G_KONIEC, znane[i].id);
            znane[i].nr = 0;
        }
}
