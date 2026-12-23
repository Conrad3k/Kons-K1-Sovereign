/* K1 — host test of K1's module of GTK (0.28.5, ADR 0105; src/strefa/modul/main.c) with a GTK this file plays: one
 * dialog, its interface with get_files at the place the module proves, its handlers of "response". What the program gets
 * is checked as the program sees it: the answer of its dialog and gtk_file_chooser_get_files().
 * The real GTK, LibreOffice and Firefox: testy/stanowisko/okno_plikow.py. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "gtk.h"
#include "k1_test_host.h"
#include "okno_gniazdo.h"

void gtk_module_init(int *argc, char ***argv);

/* --- the GTK --- */
struct dialog {
    void *klasa;
    int akcja, widoczny, modalny, przyciski[4]; /* the buttons -3, -5, -8, -10 */
    const char *nazwa;
    struct { const char *klucz; void *dane; void (*zwolnij)(void *); } d[8];
    void (*odpowiedz)(void *, int, void *), (*zniszcz)(void *, void *);
};
struct gtk g;
static void *iface[16];
static int bez_get_files; /* a GTK whose get_files lies elsewhere */
static struct dialog okno;
static void (*pokaz)(void *);
static int zniszczone, zapory, wlasna_blokuje = 1, odpowiedz, n_odpowiedzi, zamek;
static int (*zrodlo_f)(int, int, void *), zrodlo_fd = -1;
static void *zrodlo_d;
static struct lista element;
static char wybrana[1100];

static GType typ(void) { return 77; }
static struct lista *gtk_pliki(void *o) { (void)o; return NULL; }
static struct lista *f_get_files(void *o)
{
    struct lista *(*f)(void *);
    memcpy(&f, &iface[bez_get_files ? 11 : 10], sizeof f);
    return f(o);
}
static int f_akcja(void *o) { return ((struct dialog *)o)->akcja; }
static char *f_nazwa(void *o) { return ((struct dialog *)o)->nazwa != NULL ? strdup(((struct dialog *)o)->nazwa) : NULL; }
static void *f_przycisk(void *o, int r)
{
    static const int odp[] = { -3, -5, -8, -10 };
    for (int i = 0; i < 4; i++)
        if (odp[i] == r && ((struct dialog *)o)->przyciski[i])
            return o;
    return NULL;
}
static void f_response(void *o, int r)
{
    if (r != -6 && wlasna_blokuje) /* GTK's own first handler: nothing is selected */
        return;
    okno.odpowiedz(o, r, NULL);
    odpowiedz = r, n_odpowiedzi++;
}
static void f_show(void *o) { if (!((struct dialog *)o)->widoczny) pokaz(o); }
static void f_destroy(void *o) { (void)o; }
static int f_modal(void *o) { return ((struct dialog *)o)->modalny; }
static void *f_invisible(void) { return &zapory; }
static void f_grab(void *o) { (void)o; zapory++; }
static void f_ungrab(void *o) { (void)o; zapory--; }
static void f_enter(void) { zamek++; }
static void f_leave(void) { zamek--; }
static void *f_ref(GType t) { return t == 77 ? &iface : NULL; }
static void *f_iface(void *k, GType t) { (void)t; return k == (void *)&iface ? iface : NULL; }
static unsigned f_override(const char *s, GType t, Funkcja f)
{
    EXPECT(strcmp(s, "show") == 0 && t == 77);
    memcpy(&pokaz, &f, sizeof f);
    return 1;
}
static void f_chain(void *o, ...) { ((struct dialog *)o)->widoczny = 1; }
static unsigned f_lookup(const char *s, GType t) { return strcmp(s, "response") == 0 && t == 77 ? 5 : t == 78 ? 6 : 0; }
static unsigned long f_find(void *o, int m, unsigned s, unsigned q, void *c, void *f, void *d)
{
    (void)o, (void)q, (void)c, (void)f, (void)d;
    return m == 1 && s == 5 ? 9 : 0;
}
static void f_block(void *o, unsigned long h) { (void)o; wlasna_blokuje -= h == 9; }
static void f_unblock(void *o, unsigned long h) { (void)o; wlasna_blokuje += h == 9; }
static unsigned long f_connect(void *o, const char *s, Funkcja f, void *d, void *z, int fl)
{
    struct dialog *w = o;
    (void)d, (void)z, (void)fl;
    if (strcmp(s, "response") == 0)
        memcpy(&w->odpowiedz, &f, sizeof f);
    else
        memcpy(&w->zniszcz, &f, sizeof f);
    return 1;
}
static void *f_oref(void *o) { return o; }
static void f_unref(void *o) { (void)o; }
static void *f_dane(void *o, const char *k)
{
    struct dialog *w = o;
    for (int i = 0; i < 8; i++)
        if (w->d[i].klucz != NULL && strcmp(w->d[i].klucz, k) == 0)
            return w->d[i].dane;
    return NULL;
}
static void f_ustaw(void *o, const char *k, void *v, void (*z)(void *))
{
    struct dialog *w = o;
    int i, wolny = -1;
    for (i = 7; i >= 0; i--)
        if (w->d[i].klucz == NULL)
            wolny = i;
        else if (strcmp(w->d[i].klucz, k) == 0)
            break;
    if (i < 0 && v == NULL)
        return;
    if (i < 0)
        i = wolny;
    else if (w->d[i].zwolnij != NULL)
        w->d[i].zwolnij(w->d[i].dane);
    w->d[i].klucz = v != NULL ? k : NULL, w->d[i].dane = v, w->d[i].zwolnij = v != NULL ? z : NULL;
}
static void *f_gfile(const char *p) { snprintf(wybrana, sizeof wybrana, "%s", p); return wybrana; }
static struct lista *f_prepend(struct lista *l, void *d) { element.dane = d, element.nast = l; return &element; }
static void f_lfree(struct lista *l, void (*z)(void *)) { (void)l, (void)z; }
static unsigned f_fd(int fd, int c, int (*f)(int, int, void *), void *d)
{
    EXPECT(c == (1 | 8 | 16));
    zrodlo_fd = fd, zrodlo_f = f, zrodlo_d = d;
    return 3;
}
static int f_polaczony(void *o, unsigned long h) { (void)o; return h == 9 && !zniszczone; }
/* the keyboard (fokus.c): a window (typ 78) with a page of LibreOffice in a box */
static struct { const char *typ; int zmapowany; } strona = { "OOoFixed", 1 }, pudelko = { "GtkBox", 1 };
static void *fokus;
static int (*set_focus)(const void *, unsigned, const struct wartosc *, void *);
static int (*bezczynnie)(void *);
static void *bezczynnie_d;
static GType typ_okna(void) { return 78; }
static GType typ_pojemnika(void) { return 79; }
static void *f_fokus(void *o) { (void)o; return fokus; }
static int f_zmapowany(void *o) { return o == (void *)&strona ? strona.zmapowany : 1; }
static void f_grab_focus(void *o) { fokus = o; }
static void f_forall(void *o, void (*f)(void *, void *), void *d) { f(o == (void *)&okno ? (void *)&pudelko : (void *)&strona, d); }
static const char *f_nazwa_typu(void *o) { return o == (void *)&strona ? strona.typ : o == (void *)&pudelko ? "GtkBox" : "GtkWindow"; }
static int f_jest(void *o, GType t) { return t == 79 && o != (void *)&strona; }
static void *f_wartosc(const struct wartosc *w) { return (void *)(uintptr_t)w->dane[0]; }
static unsigned f_idle(int (*f)(void *), void *d) { bezczynnie = f, bezczynnie_d = d; return 4; }
static unsigned long f_hook(unsigned s, unsigned q, int (*f)(const void *, unsigned, const struct wartosc *, void *), void *d,
                            void (*z)(void *))
{
    (void)d, (void)z;
    EXPECT(s == 6 && q == 0);
    set_focus = f;
    return 1;
}
static int f_source(unsigned n) { EXPECT(n == 3); zrodlo_fd = -1; return 1; }

int gtk_znajdz(void)
{
    g = (struct gtk){ typ, typ, f_get_files, f_akcja, f_nazwa, f_przycisk, f_response, f_show, f_destroy, f_modal, f_invisible,
                      f_grab, f_ungrab, f_enter, f_leave, f_ref, f_iface, f_override, f_chain, f_lookup, f_find, f_block,
                      f_unblock, f_connect, f_oref, f_unref, f_dane, f_ustaw, f_gfile, f_prepend, f_lfree, free, f_fd, f_source,
                      f_polaczony, typ_okna, f_fokus, f_zmapowany, f_grab_focus, typ_pojemnika, f_forall, f_nazwa_typu, f_jest,
                      f_wartosc, f_idle, f_hook };
    return 0;
}

/* --- the agent --- */
static int nasluch = -1, agent = -1;
static char prosba[300];

static const char *slysze(void) /* what the module asks now; "" — nothing */
{
    ssize_t n = -1;
    agent = accept4(nasluch, NULL, NULL, SOCK_NONBLOCK);
    if (agent >= 0)
        n = recv(agent, prosba, sizeof prosba - 1, 0);
    prosba[n > 0 ? n : 0] = '\0';
    return prosba;
}

static void mowie(const char *t) /* …and what it hears: GLib's loop */
{
    if (t != NULL)
        EXPECT(send(agent, t, strlen(t), 0) == (ssize_t)strlen(t));
    close(agent);
    agent = -1;
    if (zrodlo_fd >= 0) {
        int fd = zrodlo_fd;
        zrodlo_fd = -1;
        EXPECT(zrodlo_f(fd, 1, zrodlo_d) == 0);
    }
    EXPECT(zamek == 0);
}

static void od_nowa(int akcja, const char *nazwa, int modalny)
{
    for (int i = 0; i < 8; i++)
        if (okno.d[i].klucz != NULL && okno.d[i].zwolnij != NULL)
            okno.d[i].zwolnij(okno.d[i].dane);
    memset(&okno, 0, sizeof okno);
    okno.klasa = &iface, okno.akcja = akcja, okno.nazwa = nazwa, okno.modalny = modalny, okno.przyciski[0] = 1;
    odpowiedz = 0;
}

static const char *plik(void) /* what the program reads */
{
    struct lista *l = g.gtk_file_chooser_get_files(&okno);
    return l != NULL ? l->dane : "";
}

static void przebieg(void)
{
    od_nowa(1, "Bez nazwy 1", 1);
    g.gtk_widget_show(&okno);
    EXPECT(!okno.widoczny && zapory == 1 && strcmp(slysze(), "zBez nazwy 1") == 0);
    g.gtk_widget_show(&okno); /* gtk_window_present: once more — nothing new */
    EXPECT(!okno.widoczny && accept4(nasluch, NULL, NULL, SOCK_NONBLOCK) < 0);
    mowie("p/home/k1/Z K1/.k1-m3/Praca.odt");
    EXPECT(odpowiedz == -3 && n_odpowiedzi == 1 && !okno.widoczny && zapory == 0 && wlasna_blokuje == 1);
    EXPECT(strcmp(plik(), "/home/k1/Z K1/.k1-m3/Praca.odt") == 0);

    g.gtk_widget_show(&okno); /* the same window again: asks again, the last answer is forgotten */
    EXPECT(strcmp(plik(), "") == 0 && slysze()[0] == 'z');
    mowie("a");
    EXPECT(odpowiedz == -6 && !okno.widoczny && zapory == 0);

    od_nowa(0, NULL, 0); /* it opens; a button OK in place of ACCEPT; not modal */
    okno.przyciski[0] = 0, okno.przyciski[1] = 1;
    g.gtk_widget_show(&okno);
    EXPECT(strcmp(slysze(), "o") == 0 && zapory == 0);
    mowie("p/home/k1/Z K1/umowa.odt");
    EXPECT(odpowiedz == -5 && strcmp(plik(), "/home/k1/Z K1/umowa.odt") == 0);
}

static void wlasne_okno(void)
{
    od_nowa(0, NULL, 1);
    g.gtk_widget_show(&okno);
    slysze();
    mowie("g");
    EXPECT(okno.widoczny && zapory == 0 && odpowiedz == 0 && strcmp(plik(), "") == 0);
    okno.widoczny = 0; /* shown again later: K1 is asked again */
    g.gtk_widget_show(&okno);
    EXPECT(!okno.widoczny && strcmp(slysze(), "o") == 0);
    mowie(NULL); /* the agent ended */
    EXPECT(okno.widoczny && zapory == 0);
    od_nowa(0, NULL, 1);
    g.gtk_widget_show(&okno);
    slysze();
    mowie("p"); /* a path that is none */
    EXPECT(okno.widoczny && odpowiedz == 0);
    od_nowa(2, NULL, 1); /* a folder */
    g.gtk_widget_show(&okno);
    EXPECT(okno.widoczny && slysze()[0] == '\0');
    od_nowa(1, "", 1); /* a save without a name */
    g.gtk_widget_show(&okno);
    EXPECT(okno.widoczny && slysze()[0] == '\0');
}

static void porzucone(void)
{
    od_nowa(0, NULL, 1);
    g.gtk_widget_show(&okno);
    slysze();
    okno.zniszcz(&okno, NULL); /* the program closed its window meanwhile */
    EXPECT(zrodlo_fd == -1 && zapory == 0 && recv(agent, prosba, sizeof prosba, 0) == 0);
    close(agent);
    od_nowa(0, NULL, 1);
    g.gtk_widget_show(&okno);
    slysze();
    g.gtk_dialog_response(&okno, -6); /* …or answered itself */
    EXPECT(zrodlo_fd == -1 && zapory == 0);
    close(agent);
}

static void klawiatura(void)
{
    struct wartosc w[2] = { { 78, { (uintptr_t)&okno, 0 } }, { 80, { 0, 0 } } }; /* the window; no widget */
    EXPECT(set_focus != NULL && set_focus(NULL, 2, w, NULL) == 1 && bezczynnie_d == &okno);
    EXPECT(bezczynnie(bezczynnie_d) == 0 && fokus == (void *)&strona); /* nobody took it: the page */
    fokus = &pudelko; /* somebody did meanwhile */
    EXPECT(bezczynnie(&okno) == 0 && fokus == (void *)&pudelko);
    fokus = NULL, strona.typ = "GtkEntry"; /* another program: nothing */
    EXPECT(bezczynnie(&okno) == 0 && fokus == NULL);
    bezczynnie_d = NULL;
    w[1].dane[0] = (uintptr_t)&strona; /* the focus goes to a widget */
    EXPECT(set_focus(NULL, 2, w, NULL) == 1 && bezczynnie_d == NULL);
}

int main(int argc, char **argv)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = OKNO_GNIAZDO };
    struct lista *(*f)(void *) = gtk_pliki;
    memcpy(&iface[10], &f, sizeof f);
    unlink(OKNO_GNIAZDO);
    gtk_module_init(&argc, &argv);
    EXPECT(pokaz == NULL); /* no socket: a program outside a session of K1 */
    nasluch = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    EXPECT(bind(nasluch, (struct sockaddr *)&a, sizeof a) == 0 && listen(nasluch, 4) == 0);
    gtk_module_init(&argc, &argv);
    EXPECT(pokaz != NULL);
    if (argc > 1) { /* NEGATIVE, a process of its own: a GTK with another table — its window, its table as it was */
        void *przed[16];
        bez_get_files = 1;
        memcpy(&iface[11], &f, sizeof f);
        memcpy(przed, iface, sizeof iface);
        od_nowa(0, NULL, 1);
        g.gtk_widget_show(&okno);
        EXPECT(okno.widoczny && slysze()[0] == '\0' && memcmp(przed, iface, sizeof iface) == 0);
    } else {
        przebieg();
        wlasne_okno();
        porzucone();
        klawiatura();
        fflush(NULL);
        char *const inny[] = { argv[0], "inny-gtk", NULL };
        pid_t p = fork();
        int st = 1;
        if (p == 0) {
            execv(argv[0], inny);
            _exit(1);
        }
        EXPECT(p > 0 && waitpid(p, &st, 0) == p && st == 0);
    }
    od_nowa(0, NULL, 0);
    close(nasluch);
    unlink(OKNO_GNIAZDO);
    return K1_TEST_KONIEC("test_modul_gtk");
}
