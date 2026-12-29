#include "k1_klient.h"
#include "k1_opis_klient.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "k1_czas.h"
#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_znaki_rys.h"

#ifndef MFD_NOEXEC_SEAL
#define MFD_NOEXEC_SEAL 0x0008U
#endif

/* 0.21.0 (ADR 0089): the roles that lay out in interface px — the applications (step 3), the shell and the password and
 * rescue screens (step 5); a zone's window and the test client count in screen px. */
static int w_skali(int rola)
{
    return rola == K1_ROLA_APLIKACJA || rola == K1_ROLA_POWLOKA || rola == K1_ROLA_LOGOWANIE;
}

/* A message from ekran in interface px: sizes cover the screen, positions land in the interface pixel drawn there. */
static void od_ekranu(struct k1_komunikat *m)
{
    switch (m->typ) {
    case K1_KOM_WITAJ:
        m->a = k1_na_interfejs(m->a);
        m->b = k1_na_interfejs(m->b);
        break;
    case K1_KOM_WSKAZNIK:
    case K1_KOM_PRZEWIN:
    case K1_KOM_SZCZYPANIE:
    case K1_KOM_UPUSZCZANIE:
        m->a = k1_punkt_interfejsu(m->a);
        m->b = k1_punkt_interfejsu(m->b);
        break;
    case K1_KOM_STREFA_PLIKI_KLIK:
        m->b = k1_punkt_interfejsu(m->b);
        m->c = k1_punkt_interfejsu(m->c);
        break;
    default:
        break;
    }
}

/* WITAJ: the role, the scale that came just before it, the screen's size. */
static void witaj(struct k1_klient *k, struct k1_komunikat *m)
{
    int stara = k1_skala();
    if (k1_skala_ustaw(w_skali(m->c) ? k->ustawienia[K1_UST_SKALA_EKRANU] : 100) != 0)
        k1_skala_ustaw(100); /* none came: 100 % */
    k->rola = m->c;
    k->aplikacja = m->d;
    k->nowa_skala = k->szer_px != 0 && k1_skala() != stara;
    k->nowy_rozmiar = k->szer_px != 0 && (k->szer_px != m->a || k->wys_px != m->b || k->nowa_skala);
    k->szer_px = m->a;
    k->wys_px = m->b;
    od_ekranu(m);
    k->szer_ekranu = m->a;
    k->wys_ekranu = m->b;
    k->hz_ekranu = m->e;
}

void k1_wyslij(struct k1_klient *k, struct k1_komunikat m)
{
    int i;
    if (m.typ == K1_KOM_PRZESUN) { /* a panel's place, in screen px (ADR 0089) */
        m.a = k1_na_ekran(m.a);
        m.b = k1_na_ekran(m.b);
    }
    for (i = 0; i < 200; i++) {
        if (k1_kanal_wyslij(k->fd, &m, sizeof m, -1) == 0)
            return;
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != ENOBUFS)
            break;
        struct pollfd p = { k->fd, POLLOUT, 0 };
        poll(&p, 1, 10);
    }
    k1_koniec(k->tag, "kanał do ekranu: %s", strerror(errno));
}

/* 0.28.0 (ADR 0100): in the tests (the description of the screen is on), a text drawn in Polish while the language is
 * English goes to the log, each once — scripts/test-jezyk.sh finds what has no English there. */
static void proba_jezyka(const char *t, int uciety)
{
    static uint32_t byly[64];
    static unsigned n;
    uint32_t h = 2166136261u;
    int polski = k1_jezyk_polski_tekst(t);
    if (!polski && !(uciety && k1_jezyk_angielski_tekst(t)))
        return;
    for (const char *z = t; *z != '\0'; z++)
        h = (h ^ (uint8_t)*z) * 16777619u;
    for (unsigned i = 0; i < n && i < 64; i++)
        if (byly[i] == h)
            return;
    byly[n++ % 64] = h;
    k1_log("K1-JEZYK", "%s: %s", polski ? "polski tekst na ekranie po angielsku" : "angielski tekst się nie mieści", t);
}

static void ustaw(struct k1_klient *k, const struct k1_komunikat *m, struct k1_powierzchnia **pow, int n)
{
    if (m->a >= 1 && m->a <= K1_UST_MAKS)
        k->ustawienia[m->a] = m->b;
    if (m->a == K1_UST_JEZYK && m->b != k1_jezyk()) { /* 0.28.0 (ADR 0100): every text in the new language */
        k1_jezyk_ustaw(m->b);
        for (int i = 0; i < n; i++)
            if (pow[i] != NULL)
                pow[i]->brudna = 1;
    }
    if (m->a == K1_UST_STREFA_CZASU && m->b != k1_strefa_czasu()) { /* 0.32.12: clocks and dates in the new zone */
        k1_strefa_czasu_ustaw(m->b);
        for (int i = 0; i < n; i++)
            if (pow[i] != NULL)
                pow[i]->brudna = 1;
    }
    if (m->a == K1_UST_OPIS) { /* 0.10.2 step 2: draw again — the elements go with the commit */
        k1_opis_ustaw(m->b);
        k1_tekst_proba = m->b ? proba_jezyka : NULL;
        for (int i = 0; i < n; i++)
            if (pow[i] != NULL)
                pow[i]->brudna = 1;
    }
}

int k1_odbierz(struct k1_klient *k, struct k1_powierzchnia **pow, int n, struct k1_komunikat *m)
{
    return k1_odbierz_fd(k, pow, n, m, NULL);
}

int k1_odbierz_fd(struct k1_klient *k, struct k1_powierzchnia **pow, int n, struct k1_komunikat *m, int *fd)
{
    if (fd != NULL)
        *fd = -1;
    for (;;) {
        struct k1_odebrane o;
        enum k1_kanal_wynik w = k1_kanal_odbierz(k->fd, &o);
        int i;
        if (w == K1_KANAL_PUSTO)
            return 0;
        if (w != K1_KANAL_KOMUNIKAT)
            k1_koniec(k->tag, "ekran zamknął kanał");
        if (o.obciete || k1_komunikat_sprawdz(o.dane, o.dlugosc, K1_KIER_OD_EKRANU, m) != 0 ||
            (o.fd >= 0) != k1_komunikat_z_deskryptorem((enum k1_komunikat_typ)m->typ, K1_KIER_OD_EKRANU) ||
            (o.fd >= 0 && fd == NULL && m->typ != K1_KOM_ZNAKI)) {
            if (o.fd >= 0)
                close(o.fd); /* not trusting ekran blindly either; a text of the clipboard nobody here takes */
            continue;
        }
        if (m->typ == K1_KOM_ZNAKI) { /* 0.31.0 (ADR 0123): for the text of this program from now on; nothing for the program */
            if (k1_znaki_z_fd(o.fd) != 0)
                k1_log(k->tag, "zapasowe znaki: plik nie do użycia");
            close(o.fd);
            continue;
        }
        if (o.fd >= 0)
            *fd = o.fd; /* only SCHOWEK (0.11.0 step 5) */
        if (m->typ == K1_KOM_RAMKA)
            for (i = 0; i < n; i++)
                if (pow[i] != NULL && pow[i]->id == m->obiekt)
                    pow[i]->czeka = 0;
        if (m->typ == K1_KOM_USTAWIENIE)
            ustaw(k, m, pow, n);
        if (m->typ == K1_KOM_WITAJ)
            witaj(k, m);
        else
            od_ekranu(m);
        if (m->typ == K1_KOM_OKNO_SESJI)
            k->okno_szer = m->a, k->okno_wys = m->b;
        if (m->typ == K1_KOM_TRYB) {
            k->tryby[m->obiekt].szer = m->a;
            k->tryby[m->obiekt].wys = m->b;
            k->tryby[m->obiekt].hz = m->c;
            if (m->d)
                k->zalecany = (int)m->obiekt;
            if ((int)m->obiekt > k->n_trybow)
                k->n_trybow = (int)m->obiekt;
        }
        if (m->typ == K1_KOM_ODSWIEZANIE) { /* one by one, the first starts the list again */
            k->odswiezania[m->obiekt - 1] = m->a;
            k->n_odswiezan = (int)m->obiekt;
        }
        return 1;
    }
}

/* Ends with the last of the settings ekran sends after WITAJ (0.28.5): the first frame is in the user's language and
 * theme, and what comes after them (the windows, for a restarted shell) stays for the program's own loop. */
void k1_klient_start(struct k1_klient *k, const char *tag)
{
    int i, ustawiony = 0;
    memset(k, 0, sizeof *k);
    k->fd = K1_FD_EKRAN;
    k->tag = tag;
    k->ustawienia[K1_UST_MYSZ] = 2;
    k->ustawienia[K1_UST_GLADZIK] = K1_GLADZIK_DOMYSLNY;
    if (fcntl(k->fd, F_SETFL, O_NONBLOCK) != 0)
        k1_koniec(tag, "brak kanału do ekranu (fd %d)", k->fd);
    for (i = 0; i < 1000 && !ustawiony; i++) {
        struct k1_komunikat m;
        struct pollfd p = { k->fd, POLLIN, 0 };
        poll(&p, 1, 10);
        while (!ustawiony && k1_odbierz(k, NULL, 0, &m))
            ustawiony = m.typ == K1_KOM_USTAWIENIE && m.a == K1_UST_MAKS;
    }
    if (k->szer_ekranu == 0)
        k1_koniec(tag, "ekran nie odpowiedział");
}

/* A sealed memfd of `rozmiar` bytes, mapped here (*mem); its descriptor. Ends the program on failure. */
static int pamiec_powierzchni(struct k1_klient *k, size_t rozmiar, uint32_t **mem)
{
    int fd = (int)syscall(SYS_memfd_create, "k1-okno", MFD_CLOEXEC | MFD_ALLOW_SEALING | MFD_NOEXEC_SEAL);
    void *m;
    if (fd < 0 || ftruncate(fd, (off_t)rozmiar) != 0)
        k1_koniec(k->tag, "pamięć powierzchni: %s", strerror(errno));
    m = mmap(NULL, rozmiar, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED)
        k1_koniec(k->tag, "mmap powierzchni: %s", strerror(errno));
    /* Sealed: ekran maps it read-only and can rely on the size never changing. */
    if (fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL) != 0)
        k1_koniec(k->tag, "pieczęcie memfd: %s", strerror(errno));
    *mem = m;
    return fd;
}

/* The size of a surface (ADR 0089): in screen px its memory — never larger than the screen (a full-screen one: the
 * screen's width in interface px may round one screen px past it; ekran refuses that) — and in interface px what covers
 * it exactly. */
static void rozmiar_pow(const struct k1_klient *k, struct k1_powierzchnia *p, int32_t szer, int32_t wys)
{
    p->szer_px = k1_na_ekran(szer);
    p->wys_px = k1_na_ekran(wys);
    if (k->szer_px > 0 && p->szer_px > k->szer_px)
        p->szer_px = k->szer_px;
    if (k->wys_px > 0 && p->wys_px > k->wys_px)
        p->wys_px = k->wys_px;
    p->szer = k1_na_interfejs(p->szer_px);
    p->wys = k1_na_interfejs(p->wys_px);
}

static size_t bajty_pow(const struct k1_powierzchnia *p)
{
    return (size_t)p->szer_px * (size_t)p->wys_px * 4u * 2u;
}

void k1_pow_utworz(struct k1_klient *k, struct k1_powierzchnia *p, uint32_t id, int32_t szer, int32_t wys, int rodzaj,
                   int32_t x, int32_t y)
{
    int panel = rodzaj == K1_POW_PANEL || rodzaj == K1_POW_ZABEZPIECZENIA;
    struct k1_komunikat m;
    uint32_t *mem;
    int fd;
    memset(p, 0, sizeof *p);
    rozmiar_pow(k, p, szer, wys);
    m = k1_komunikat_nowy(K1_KOM_POWIERZCHNIA, id, p->szer_px, p->wys_px, rodzaj, /* a window: x is K1_POW_SRODEK or 0 */
                          panel ? k1_na_ekran(x) : rodzaj == K1_POW_OKNO ? x : 0,
                          panel ? k1_na_ekran(y) : 0);
    fd = pamiec_powierzchni(k, bajty_pow(p), &mem);
    p->id = id;
    p->pamiec = mem;
    p->pokazywana = -1;
    p->brudna = 1;
    if (k1_kanal_wyslij(k->fd, &m, sizeof m, fd) != 0)
        k1_koniec(k->tag, "nowa powierzchnia: %s", strerror(errno));
    close(fd);
}

struct k1_obraz *k1_pow_rysuj(struct k1_powierzchnia *p)
{
    int pol = p->pokazywana == 0 ? 1 : 0;
    if (p->czeka) {
        p->brudna = 1;
        return NULL;
    }
    p->obraz.px = p->pamiec + (size_t)pol * (size_t)p->szer_px * (size_t)p->wys_px;
    p->obraz.szer = (uint32_t)p->szer_px;
    p->obraz.wys = (uint32_t)p->wys_px;
    p->obraz.krok = (uint32_t)p->szer_px;
    k1_el_cel(p);
    return &p->obraz;
}

void k1_pow_zatwierdz(struct k1_klient *k, struct k1_powierzchnia *p)
{
    k1_pow_zatwierdz_obszar(k, p, 0, 0, 0, 0);
}

/* A changed rectangle in screen px (ADR 0089): its rounded edges and one pixel more around (smoothed edges, text),
 * within the surface; nothing left of it — the whole surface (w = h = 0). */
static void obszar_px(const struct k1_powierzchnia *p, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    int32_t x0 = k1_na_ekran(*x) - 1, y0 = k1_na_ekran(*y) - 1, x1 = k1_na_ekran(*x + *w) + 1,
            y1 = k1_na_ekran(*y + *h) + 1;
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > p->szer_px ? p->szer_px : x1;
    y1 = y1 > p->wys_px ? p->wys_px : y1;
    if (x1 <= x0 || y1 <= y0)
        x0 = y0 = x1 = y1 = 0;
    *x = x0, *y = y0, *w = x1 - x0, *h = y1 - y0;
}

void k1_pow_zatwierdz_obszar(struct k1_klient *k, struct k1_powierzchnia *p, int32_t x, int32_t y, int32_t w, int32_t h)
{
    int pol = p->pokazywana == 0 ? 1 : 0;
    if (w > 0 && h > 0 && k1_skala() != 100)
        obszar_px(p, &x, &y, &w, &h);
    k1_opis_wyslij(k, p); /* 0.10.2 step 2: only while ekran asks, and only a changed table */
    k1_wyslij(k, k1_komunikat_nowy(K1_KOM_ZATWIERDZ, p->id, pol, x, y, w, h));
    p->pokazywana = pol;
    p->czeka = 1;
    p->brudna = 0;
}

void k1_pow_zamien(struct k1_klient *k, struct k1_powierzchnia *p, int32_t szer, int32_t wys)
{
    struct k1_powierzchnia nowa = { 0 };
    struct k1_komunikat m;
    uint32_t *mem;
    int fd;
    rozmiar_pow(k, &nowa, szer, wys);
    m = k1_komunikat_nowy(K1_KOM_POWIERZCHNIA, p->id, nowa.szer_px, nowa.wys_px, K1_POW_OKNO, 0, 1);
    fd = pamiec_powierzchni(k, bajty_pow(&nowa), &mem);
    if (k1_kanal_wyslij(k->fd, &m, sizeof m, fd) != 0)
        k1_koniec(k->tag, "nowa powierzchnia okna: %s", strerror(errno));
    close(fd);
    if (p->pamiec != NULL)
        munmap(p->pamiec, bajty_pow(p));
    p->pamiec = mem;
    p->szer = nowa.szer;
    p->wys = nowa.wys;
    p->szer_px = nowa.szer_px;
    p->wys_px = nowa.wys_px;
    p->pokazywana = -1;
    p->czeka = 0; /* a RAMKA of the old one may still come: it says nothing about this one */
    p->brudna = 1;
}

void k1_pow_usun(struct k1_klient *k, struct k1_powierzchnia *p)
{
    k1_opis_usun(p);
    k1_wyslij(k, k1_komunikat_nowy(K1_KOM_USUN, p->id, 0, 0, 0, 0, 0));
    if (p->pamiec != NULL)
        munmap(p->pamiec, bajty_pow(p));
    memset(p, 0, sizeof *p);
}
