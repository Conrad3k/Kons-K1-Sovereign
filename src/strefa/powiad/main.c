/* K1 libnotify (libnotify.so.4 of a zone; 0.32.0, ADR 0128) — runs INSIDE the zone, in the program itself. The desktop
 * library for notifications speaks D-Bus to a server; a zone has neither. This one has the same functions, as many as
 * Firefox (nsAlertsIconListener) and Electron (0.32.4: Discord; without any one of them it takes none) look up, and says a notification to the zone's agent instead (powiad_gniazdo.h):
 * its title and its text, nothing of its picture, its sound or its buttons. The user's click comes back as the action
 * "default", the end as the signal "closed" — what both wait for. Without the agent's socket notify_init says no, and
 * the program does what it does on a desktop without notifications.
 * K1 believes nothing the zone says: this library is a convenience, not a guard. All calls come from the program's main
 * thread, as with the real one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "glib.h"
#include "powiad_gniazdo.h"

#define DANE "k1-powiadomienie"
#define DOMYSLNA "default"

typedef void (*Akcja)(void *n, char *akcja, void *dane);

struct dane {
    uint32_t id;
    int widac;        /* it is with K1: we hold a reference */
    char *tytul, *tresc;
    Akcja klik;
    void *klik_dane;
    void *obiekt;
    struct dane *nast; /* those with K1 */
};

static int gotowe, polaczenie = -1;
static GType typ;
static unsigned zamkniete; /* the signal "closed" */
static uint32_t ostatni;
static struct dane *widoczne;

/* ---- the agent ---- */

static struct dane *zdejmij(struct dane *d)
{
    struct dane **p = &widoczne;
    while (*p != NULL && *p != d)
        p = &(*p)->nast;
    if (*p != NULL)
        *p = d->nast;
    d->nast = NULL;
    d->widac = 0;
    return d;
}

/* It is over: clicked, closed, or the agent went. The program hears it once. */
static void koniec(struct dane *d, int klik)
{
    void *n = zdejmij(d)->obiekt;
    char akcja[] = DOMYSLNA;
    if (klik && d->klik != NULL)
        d->klik(n, akcja, d->klik_dane);
    g.g_signal_emit(n, zamkniete, 0);
    g.g_object_unref(n);
}

static int od_agenta(int fd, int co, void *nic)
{
    char b[16];
    ssize_t n = recv(fd, b, sizeof b, MSG_DONTWAIT);
    uint32_t id;
    struct dane *d;
    (void)nic;
    if (n < POWIAD_G_NAGLOWEK && (n >= 0 || (co & (FD_BLAD | FD_KONIEC)))) {
        close(fd);
        polaczenie = -1;
        while (widoczne != NULL)
            koniec(widoczne, 0);
        return 0; /* GLib watches it no more */
    }
    if (n < POWIAD_G_NAGLOWEK)
        return 1;
    memcpy(&id, b + 1, sizeof id);
    for (d = widoczne; d != NULL && d->id != id; d = d->nast)
        ;
    if (d != NULL)
        koniec(d, b[0] == POWIAD_G_KLIK);
    return 1;
}

static int polacz(void)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = POWIAD_GNIAZDO };
    int fd;
    if (polaczenie >= 0)
        return 0;
    fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0 || connect(fd, (struct sockaddr *)&a, sizeof a) != 0 ||
        g.g_unix_fd_add(fd, FD_WEJSCIE | FD_BLAD | FD_KONIEC, od_agenta, NULL) == 0) {
        if (fd >= 0)
            close(fd);
        return -1;
    }
    polaczenie = fd;
    return 0;
}

/* `co` about number id, with the texts of `d` (NULL: none); 0 or -1. A text longer than a message is cut: the agent makes
 * it much shorter still, at a whole character. */
static int powiedz(char co, uint32_t id, const struct dane *d)
{
    char b[POWIAD_G_MAKS];
    size_t n = POWIAD_G_NAGLOWEK;
    b[0] = co;
    memcpy(b + 1, &id, sizeof id);
    if (d != NULL) {
        size_t a = strnlen(d->tytul, sizeof b / 4), t;
        memcpy(b + n, d->tytul, a);
        b[n + a] = '\0';
        n += a + 1;
        t = strnlen(d->tresc, sizeof b - n);
        memcpy(b + n, d->tresc, t);
        n += t;
    }
    return send(polaczenie, b, n, MSG_NOSIGNAL | MSG_DONTWAIT) == (ssize_t)n ? 0 : -1;
}

/* ---- what the program calls ---- */

#pragma GCC visibility push(default)
int notify_init(const char *aplikacja);
int notify_is_initted(void);
void notify_uninit(void);
void *notify_get_server_caps(void);
int notify_get_server_info(char **nazwa, char **autor, char **wersja, char **protokol);
GType notify_notification_get_type(void);
void *notify_notification_new(const char *tytul, const char *tresc, const char *ikona);
int notify_notification_update(void *n, const char *tytul, const char *tresc, const char *ikona);
int notify_notification_show(void *n, void **blad);
int notify_notification_close(void *n, void **blad);
void notify_notification_set_timeout(void *n, int ms);
void notify_notification_set_urgency(void *n, int waga);
void notify_notification_set_icon_from_pixbuf(void *n, void *obraz);
void notify_notification_set_image_from_pixbuf(void *n, void *obraz);
void notify_notification_set_hint(void *n, const char *klucz, void *wartosc);
void notify_notification_add_action(void *n, const char *akcja, const char *napis, Akcja a, void *dane, void (*zwolnij)(void *));
const char *notify_notification_get_activation_token(void *n);
#pragma GCC visibility pop

int notify_init(const char *aplikacja)
{
    struct pytanie_typu o = { 0 };
    (void)aplikacja;
    if (gotowe)
        return 1;
    if (access(POWIAD_GNIAZDO, W_OK) != 0 || glib_znajdz() != 0)
        return 0;
    if (typ == 0) {
        g.g_type_query(TYP_OBIEKT, &o);
        typ = o.typ == 0 ? 0 : g.g_type_register_static_simple(TYP_OBIEKT, "NotifyNotification", o.klasa, NULL, o.obiekt, NULL, 0);
        if (typ == 0)
            return 0;
        zamkniete = g.g_signal_new("closed", typ, SYGNAL_PIERWSZY, 0, NULL, NULL, NULL, TYP_NIC, 0);
    }
    gotowe = 1;
    return 1;
}

int notify_is_initted(void)
{
    return gotowe;
}

void notify_uninit(void)
{
    gotowe = 0;
}

GType notify_notification_get_type(void)
{
    return typ;
}

void *notify_get_server_caps(void) /* a GList of strings, the caller's: a text under the title, a click */
{
    void *l = NULL;
    if (gotowe) {
        l = g.g_list_prepend(l, g.g_strdup("body"));
        l = g.g_list_prepend(l, g.g_strdup("actions"));
    }
    return l;
}

/* Who shows them: strings of the caller, each only if it asks for it. */
int notify_get_server_info(char **nazwa, char **autor, char **wersja, char **protokol)
{
    char **co[] = { nazwa, autor, wersja, protokol };
    static const char *const tekst[] = { "K1", "K1", "1", "1.2" };
    for (int i = 0; gotowe && i < 4; i++)
        if (co[i] != NULL)
            *co[i] = g.g_strdup(tekst[i]);
    return gotowe;
}

static void zwolnij_dane(void *v)
{
    struct dane *d = v;
    free(d->tytul);
    free(d->tresc);
    free(d);
}

static struct dane *dane(void *n)
{
    return gotowe && n != NULL ? g.g_object_get_data(n, DANE) : NULL;
}

int notify_notification_update(void *n, const char *tytul, const char *tresc, const char *ikona)
{
    struct dane *d = dane(n);
    char *a = strdup(tytul != NULL ? tytul : ""), *b = strdup(tresc != NULL ? tresc : "");
    (void)ikona;
    if (d == NULL || a == NULL || b == NULL) {
        free(a);
        free(b);
        return 0;
    }
    free(d->tytul);
    free(d->tresc);
    d->tytul = a, d->tresc = b;
    return 1;
}

void *notify_notification_new(const char *tytul, const char *tresc, const char *ikona)
{
    struct dane *d;
    void *n;
    if (!gotowe || (d = calloc(1, sizeof *d)) == NULL)
        return NULL;
    n = g.g_object_new(typ, NULL);
    d->obiekt = n;
    d->id = ++ostatni;
    g.g_object_set_data_full(n, DANE, d, zwolnij_dane);
    if (!notify_notification_update(n, tytul, tresc, ikona)) {
        g.g_object_unref(n);
        return NULL;
    }
    return n;
}

static int nie(void **blad)
{
    if (blad != NULL && gotowe)
        *blad = g.g_error_new_literal(g.g_quark_from_static_string("k1-powiadomienia"), 1, "K1 takes no notifications now");
    return 0;
}

int notify_notification_show(void *n, void **blad)
{
    struct dane *d = dane(n);
    if (d == NULL || polacz() != 0 || powiedz(POWIAD_G_NOWE, d->id, d) != 0)
        return nie(blad);
    if (!d->widac) {
        g.g_object_ref(n);
        d->widac = 1;
        d->nast = widoczne;
        widoczne = d;
    }
    return 1;
}

int notify_notification_close(void *n, void **blad)
{
    struct dane *d = dane(n);
    if (d == NULL || !d->widac || polaczenie < 0 || powiedz(POWIAD_G_KONIEC, d->id, NULL) != 0)
        return nie(blad);
    return 1; /* "closed" comes with the agent's answer */
}

void notify_notification_add_action(void *n, const char *akcja, const char *napis, Akcja a, void *v, void (*zwolnij)(void *))
{
    struct dane *d = dane(n);
    char klucz[64];
    (void)napis;
    if (d == NULL || akcja == NULL)
        return;
    if (strcmp(akcja, DOMYSLNA) == 0)
        d->klik = a, d->klik_dane = v;
    if (zwolnij != NULL && v != NULL) { /* freed with the notification */
        snprintf(klucz, sizeof klucz, "k1-akcja-%s", akcja);
        g.g_object_set_data_full(n, klucz, v, zwolnij);
    }
}

void notify_notification_set_hint(void *n, const char *klucz, void *wartosc) /* a GVariant nobody holds yet: gone */
{
    (void)klucz;
    if (dane(n) != NULL && wartosc != NULL)
        g.g_variant_unref(g.g_variant_ref_sink(wartosc));
}

/* K1 says how long it shows and what matters more, and shows no pictures of the zone. */
void notify_notification_set_timeout(void *n, int ms)
{
    (void)n, (void)ms;
}

void notify_notification_set_urgency(void *n, int waga)
{
    (void)n, (void)waga;
}

void notify_notification_set_icon_from_pixbuf(void *n, void *obraz)
{
    (void)n, (void)obraz;
}

void notify_notification_set_image_from_pixbuf(void *n, void *obraz)
{
    (void)n, (void)obraz;
}

const char *notify_notification_get_activation_token(void *n) /* the window comes to the front by K1 itself */
{
    (void)n;
    return NULL;
}
