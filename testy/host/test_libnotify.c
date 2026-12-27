/* K1 — host test: K1's libnotify (src/strefa/powiad/) and the zone's agent (src/strefa/agent/powiadomienia.c) over a real
 * socket, with the GLib of this computer (the zone's Firefox brings its own): the calls Firefox and Electron make, what the agent
 * tells K1 (the frames), the click and the end back in the program — and the agent or the port gone. */
#include <dlfcn.h>
#include <poll.h>
#include <stdarg.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "agent.h"
#include "k1_powiad.h"
#include "k1_test_host.h"
#include "powiad_gniazdo.h"

/* the library, as Firefox sees it */
int notify_init(const char *aplikacja);
int notify_is_initted(void);
void *notify_get_server_caps(void);
int notify_get_server_info(char **nazwa, char **autor, char **wersja, char **protokol);
void notify_notification_set_urgency(void *n, int waga);
void notify_notification_set_image_from_pixbuf(void *n, void *obraz);
void *notify_notification_new(const char *tytul, const char *tresc, const char *ikona);
int notify_notification_show(void *n, void **blad);
int notify_notification_close(void *n, void **blad);
void notify_notification_set_hint(void *n, const char *klucz, void *wartosc);
void notify_notification_add_action(void *n, const char *akcja, const char *napis, void (*a)(void *, char *, void *), void *dane,
                                    void (*zwolnij)(void *));

struct lista { /* GList */
    void *dane;
    struct lista *nast, *poprz;
};
struct blad { /* GError */
    uint32_t domena;
    int kod;
    char *tekst;
};
static int (*obrot_glib)(void *, int);
static unsigned long (*polacz_sygnal)(void *, const char *, void (*)(void), void *, void *, int);
static void (*oddaj)(void *);
static void *(*wariant)(int);
static void (*zwolnij_liste)(void *, void (*)(void *));
static void (*zwolnij_glib)(void *);
static void (*zwolnij_blad)(void *);

/* the agent's surroundings */
int vs = 1;
static struct k1_ps_ramka ramki[64];
static struct k1_powiad teksty[64];
static int n_ramek;

void loguj(const char *fmt, ...)
{
    (void)fmt;
}

int ramka(const struct k1_ps_ramka *r)
{
    EXPECT(n_ramek < 64 && (r->typ == K1_PS_POWIAD || r->typ == K1_PS_POWIAD_KONIEC));
    memset(&teksty[n_ramek], 0, sizeof teksty[0]);
    if (r->typ == K1_PS_POWIAD)
        EXPECT(k1_powiad_czytaj(r->dane, r->dl, &teksty[n_ramek]) == 0);
    ramki[n_ramek++] = *r;
    return 0;
}

void rozlacz(void)
{
    vs = -1;
}

static int klikniec, koncow;
static void *klikniete, *zakonczone;

static void klik(void *n, char *akcja, void *dane)
{
    EXPECT(strcmp(akcja, "default") == 0 && dane == &klikniec);
    klikniec++, klikniete = n;
}

static void zamkniete(void *n, void *dane)
{
    EXPECT(dane == &koncow);
    koncow++, zakonczone = n;
}

/* Both sides until nothing happens. */
static void obroc(void)
{
    for (int i = 0, cicho = 0; i < 200 && cicho < 3; i++) {
        struct pollfd p[AGENT_POWIAD_FD];
        powiad_pollfd(p);
        cicho = poll(p, AGENT_POWIAD_FD, 1) > 0 ? 0 : cicho + 1;
        powiad_zdarzenia(p);
        while (obrot_glib(NULL, 0))
            cicho = 0;
    }
}

static void *nowe(const char *tytul, const char *tresc)
{
    void *n = notify_notification_new(tytul, tresc, NULL);
    EXPECT(n != NULL);
    notify_notification_add_action(n, "default", "Activate", klik, &klikniec, NULL);
    notify_notification_add_action(n, "inna", "Inna", klik, NULL, NULL);
    notify_notification_set_hint(n, "suppress-sound", wariant(1));
    polacz_sygnal(n, "closed", (void (*)(void))zamkniete, &koncow, NULL, 0);
    return n;
}

static void odpowiedz(uint32_t nr, int wynik)
{
    powiad_ramka(&(struct k1_ps_ramka){ .typ = K1_PS_POWIAD_ODP, .nr = nr, .wynik = (uint32_t)wynik });
}

static void zwykle(void)
{
    void *a = nowe("Ola", "Hej!\nBędziesz jutro?"), *b = nowe("", "Sama treść"), *blad = NULL;
    EXPECT(notify_notification_show(a, &blad) == 1 && blad == NULL && notify_notification_show(b, NULL) == 1);
    obroc();
    EXPECT(n_ramek == 2 && ramki[0].nr == 1 && strcmp(teksty[0].tytul, "Ola") == 0 && strcmp(teksty[0].tresc, "Hej! Będziesz jutro?") == 0);
    EXPECT(ramki[1].nr == 2 && strcmp(teksty[1].tytul, "Sama treść") == 0 && klikniec == 0 && koncow == 0);
    EXPECT(notify_notification_show(a, NULL) == 1); /* once more: the same number */
    obroc();
    EXPECT(n_ramek == 3 && ramki[2].nr == 1);
    odpowiedz(1, K1_POWIAD_KLIK);
    obroc();
    EXPECT(klikniec == 1 && klikniete == a && koncow == 1 && zakonczone == a);
    odpowiedz(1, K1_POWIAD_KLIK); /* it is over */
    odpowiedz(2, K1_POWIAD_ZAMKNIETE);
    obroc();
    EXPECT(klikniec == 1 && koncow == 2 && zakonczone == b);
    oddaj(a), oddaj(b);
    a = nowe("Trzecie", "");
    notify_notification_show(a, NULL);
    obroc();
    EXPECT(notify_notification_close(a, NULL) == 1); /* the page took it back */
    obroc();
    EXPECT(n_ramek == 5 && ramki[4].typ == K1_PS_POWIAD_KONIEC && ramki[4].nr == ramki[3].nr && koncow == 3 && klikniec == 1);
    oddaj(a);
}

/* What Electron does besides (Discord, 0.32.4): who shows them, how much it matters, a picture. */
static void electron(void)
{
    char *kto[4] = { NULL };
    void *n = nowe("Discord", "Ola: Hej!");
    int byly = n_ramek;
    EXPECT(notify_get_server_info(&kto[0], &kto[1], NULL, &kto[3]) == 1 && strcmp(kto[0], "K1") == 0 && kto[1] != NULL &&
           strcmp(kto[3], "1.2") == 0);
    for (int i = 0; i < 4; i++)
        zwolnij_glib(kto[i]);
    notify_notification_set_urgency(n, 2);
    notify_notification_set_image_from_pixbuf(n, &byly); /* never looked at */
    EXPECT(notify_notification_show(n, NULL) == 1);
    obroc();
    EXPECT(n_ramek == byly + 1 && strcmp(teksty[byly].tytul, "Discord") == 0 && strcmp(teksty[byly].tresc, "Ola: Hej!") == 0);
    EXPECT(notify_notification_close(n, NULL) == 1);
    obroc();
    oddaj(n);
    n_ramek = 5, klikniec = 1, koncow = 3; /* as after zwykle() */
}

static void trudne(void)
{
    static char d[9000];
    void *a, *b, *blad = NULL, *wiele[40];
    int bylo = koncow, byly;
    memset(d, 'x', sizeof d - 1);
    a = nowe(d, d); /* far longer than a message */
    b = nowe("\x1b\x01", " \n");
    EXPECT(notify_notification_show(a, NULL) == 1 && notify_notification_show(b, NULL) == 1);
    obroc();
    EXPECT(strlen(teksty[n_ramek - 1].tytul) == K1_POWIAD_TYTUL && strlen(teksty[n_ramek - 1].tresc) == K1_POWIAD_TRESC);
    EXPECT(koncow == bylo + 1 && zakonczone == b); /* nothing to show: over at once */
    oddaj(b);
    byly = n_ramek;
    for (int i = 0; i < 40; i++) { /* more than the agent knows: the oldest ends */
        wiele[i] = nowe("W", "");
        notify_notification_show(wiele[i], NULL);
        obroc();
        if (i == 30)
            n_ramek = byly;
    }
    EXPECT(koncow == bylo + 1 + 9);
    n_ramek = 0;
    vs = -1; /* K1 does not listen */
    b = nowe("Bez K1", "");
    notify_notification_show(b, NULL);
    obroc();
    EXPECT(n_ramek == 0 && zakonczone == b);
    vs = 1;
    bylo = koncow;
    for (int i = 3; i < 60; i++) { /* the agent goes (its ends have the socket's name): every one is over */
        struct sockaddr_un u = { 0 };
        socklen_t du = sizeof u;
        if (getsockname(i, (struct sockaddr *)&u, &du) == 0 && u.sun_family == AF_UNIX && strcmp(u.sun_path, POWIAD_GNIAZDO) == 0)
            close(i);
    }
    while (obrot_glib(NULL, 0))
        ;
    EXPECT(koncow == bylo + 32);
    unlink(POWIAD_GNIAZDO);
    EXPECT(notify_notification_show(b, &blad) == 0 && blad != NULL && ((struct blad *)blad)->tekst != NULL);
    zwolnij_blad(blad);
    EXPECT(notify_notification_close(b, NULL) == 0);
    oddaj(a), oddaj(b);
    for (int i = 0; i < 40; i++)
        oddaj(wiele[i]);
}

int main(void)
{
    struct sockaddr_un adr = { .sun_family = AF_UNIX, .sun_path = POWIAD_GNIAZDO };
    void *glib = dlopen("libgobject-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL), *f;
    int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    struct lista *l;
    if (glib == NULL) {
        printf("test_libnotify: BRAK GLib (libgobject-2.0.so.0) na tym komputerze — pominięty\n");
        return 0;
    }
#define ZNAJDZ(gdzie, nazwa) \
    f = dlsym(glib, nazwa); \
    EXPECT(f != NULL); \
    memcpy(&gdzie, &f, sizeof f);
    ZNAJDZ(obrot_glib, "g_main_context_iteration")
    ZNAJDZ(polacz_sygnal, "g_signal_connect_data")
    ZNAJDZ(oddaj, "g_object_unref")
    ZNAJDZ(wariant, "g_variant_new_boolean")
    ZNAJDZ(zwolnij_liste, "g_list_free_full")
    ZNAJDZ(zwolnij_glib, "g_free")
    ZNAJDZ(zwolnij_blad, "g_error_free")
    unlink(POWIAD_GNIAZDO);
    EXPECT(notify_init("Firefox") == 0 && !notify_is_initted()); /* no agent: the program shows its own */
    EXPECT(notify_get_server_info(NULL, NULL, NULL, NULL) == 0);
    EXPECT(bind(s, (struct sockaddr *)&adr, sizeof adr) == 0 && listen(s, 4) == 0);
    powiad_start(s);
    EXPECT(notify_init("Firefox") == 1 && notify_is_initted() && notify_init("Firefox") == 1);
    l = notify_get_server_caps();
    EXPECT(l != NULL && strcmp(l->dane, "actions") == 0 && l->nast != NULL && strcmp(l->nast->dane, "body") == 0);
    zwolnij_liste(l, zwolnij_glib); /* the caller's, as Firefox does it */
    zwykle();
    electron();
    trudne();
    return K1_TEST_KONIEC("test_libnotify");
}
