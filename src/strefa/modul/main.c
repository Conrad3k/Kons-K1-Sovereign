/* K1 module of GTK (libk1-pliki.so; 0.28.5, ADR 0105) — runs INSIDE the zone, in the program itself: GTK loads it at
 * its start (GTK_MODULES, gosc). The window "Otwórz" or "Zapisz jako" of a program (GtkFileChooserDialog — LibreOffice,
 * Firefox, Chromium) does not open: its "show" asks the zone's agent for K1's window (okno_gniazdo.h), and the program
 * hears the answer as if the user had picked it in the window — "response", and gtk_file_chooser_get_files() says the
 * path (every other function of GTK about the chosen file goes through it). While K1's window is open, the program's
 * windows take no clicks, as with its own (a grab — what GTK does itself for a portal).
 * The program's own window opens as ever when K1 shows none ("g": no fresh click of the user, no agent), for a folder,
 * and in a GTK that is not as we know it: the place of get_files in the table of the interface is proved by a call
 * before it is used. One file at a time, also where the program would take more.
 * K1 believes nothing the zone says: this module is a convenience, not a guard. It says and does nothing by itself. */
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "gtk.h"
#include "modul.h"
#include "okno_gniazdo.h"

#define PROSBA "k1-prosba"   /* the request of a window (struct prosba), while K1's is open */
#define SCIEZKA "k1-sciezka" /* the path the user picked */
#define WLASNE "k1-wlasne"   /* the window shows itself: K1 has none for it */
#define GET_FILES (2 + 8)    /* get_files in GtkFileChooserIface: after GTypeInterface (two words) and eight functions */

typedef struct lista *(*Pliki)(void *);

struct prosba {
    void *okno, *zapora; /* the dialog; what takes the clicks (NULL: the program did not ask for it) */
    int fd;
    unsigned zrodlo; /* the watch of fd, 0: over */
};

static Pliki pliki_gtk;     /* GTK's own get_files */
static const void *proba;   /* a dialog whose get_files should come to us */
static int jest_nasza = -1; /* 1: get_files is ours; 0: not the table we know — the module does nothing */

/* get_files of every GtkFileChooserDialog: the file K1's window gave, else GTK's own answer. */
static struct lista *pliki(void *okno)
{
    const char *s = g.g_object_get_data(okno, SCIEZKA);
    if (okno == proba) {
        proba = NULL;
        return NULL;
    }
    return s != NULL ? g.g_slist_prepend(NULL, g.g_file_new_for_path(s)) : pliki_gtk(okno);
}

/* Puts `pliki` into the table of the dialog's interface — and proves that this is where GTK looks. */
static int podmien(void *okno)
{
    Pliki *t = g.g_type_interface_peek(*(void **)okno, g.gtk_file_chooser_get_type());
    struct lista *l;
    if (jest_nasza >= 0 || t == NULL)
        return jest_nasza == 1;
    pliki_gtk = t[GET_FILES];
    t[GET_FILES] = pliki;
    proba = okno;
    l = g.gtk_file_chooser_get_files(okno);
    jest_nasza = proba == NULL && l == NULL;
    if (!jest_nasza) {
        t[GET_FILES] = pliki_gtk;
        g.g_slist_free_full(l, g.g_object_unref);
    }
    proba = NULL;
    return jest_nasza;
}

/* ---- the end of a request ---- */

/* The request is over: nobody watches the socket (closed: the agent forgets it), the program's windows take clicks. */
static void zakoncz(struct prosba *p)
{
    if (p->zrodlo != 0)
        g.g_source_remove(p->zrodlo);
    if (p->fd >= 0)
        close(p->fd);
    if (p->zapora != NULL) {
        g.gtk_grab_remove(p->zapora);
        g.gtk_widget_destroy(p->zapora);
    }
    p->zrodlo = 0, p->fd = -1, p->zapora = NULL;
}

static void zwolnij(void *v)
{
    zakoncz(v);
    free(v);
}

/* The dialog ended without K1's answer (the program closed it, or itself). */
static void porzuc(void *okno)
{
    struct prosba *p = g.g_object_get_data(okno, PROSBA);
    if (p != NULL && p->zrodlo != 0)
        zakoncz(p);
}

static void na_odpowiedz(void *okno, int odp, void *nic)
{
    (void)odp, (void)nic;
    porzuc(okno);
}

static void na_koniec(void *okno, void *nic)
{
    (void)nic;
    porzuc(okno);
}

/* The program hears that the user picked: "response" with the number of its button that accepts. GTK's own first handler
 * (response_cb of the dialog, there since the dialog was made) would stop it: nothing is selected in a list that never
 * showed — so it rests meanwhile. */
static void przyjmij(void *okno)
{
    static const int odp[] = { -3, -5, -8, -10 }; /* ACCEPT, OK, YES, APPLY — in GTK's order */
    unsigned sygnal = g.g_signal_lookup("response", g.gtk_file_chooser_dialog_get_type());
    unsigned long pierwsza = g.g_signal_handler_find(okno, 1 /* G_SIGNAL_MATCH_ID */, sygnal, 0, NULL, NULL, NULL);
    int i = 0;
    while (i < 3 && g.gtk_dialog_get_widget_for_response(okno, odp[i]) == NULL)
        i++;
    if (pierwsza != 0)
        g.g_signal_handler_block(okno, pierwsza);
    g.gtk_dialog_response(okno, g.gtk_dialog_get_widget_for_response(okno, odp[i]) != NULL ? odp[i] : odp[0]);
    if (pierwsza != 0 && g.g_signal_handler_is_connected(okno, pierwsza)) /* Firefox destroys the dialog in its handler */
        g.g_signal_handler_unblock(okno, pierwsza);
}

/* The agent's answer (or its end) on the socket. */
static int odpowiedz(int fd, int co, void *v)
{
    struct prosba *p = v;
    void *okno = p->okno;
    char b[OKNO_SCIEZKA_MAKS];
    ssize_t n = recv(fd, b, sizeof b - 1, MSG_DONTWAIT);
    (void)co;
    if (n < 0)
        n = 0;
    b[n] = '\0';
    g.gdk_threads_enter(); /* LibreOffice's own lock: GTK calls every handler of the window with it held */
    g.g_object_ref(okno);
    p->zrodlo = 0; /* this handler returns 0: GLib removes the watch itself */
    zakoncz(p);
    if (n > 1 && b[0] == OKNO_SCIEZKA) {
        g.g_object_set_data_full(okno, SCIEZKA, strdup(b + 1), free);
        przyjmij(okno);
    } else if (n > 0 && b[0] == OKNO_ANULUJ) {
        g.gtk_dialog_response(okno, ODP_ANULUJ);
    } else {
        g.g_object_set_data_full(okno, WLASNE, okno, NULL);
        g.gtk_widget_show(okno);
    }
    g.g_object_unref(okno);
    g.gdk_threads_leave();
    return 0;
}

/* ---- the window shows ---- */

/* A connection to the agent with what the window wants said; -1: none. */
static int popros(void *okno, int akcja)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX, .sun_path = OKNO_GNIAZDO };
    char b[1 + 256], *nazwa = akcja == AKCJA_ZAPISZ ? g.gtk_file_chooser_get_current_name(okno) : NULL;
    size_t dl = nazwa != NULL ? strlen(nazwa) : 0;
    int fd = -1;
    b[0] = akcja == AKCJA_ZAPISZ ? OKNO_ZAPISZ : OKNO_OTWORZ;
    if (dl < sizeof b && (akcja == AKCJA_OTWORZ || dl > 0)) {
        if (dl > 0)
            memcpy(b + 1, nazwa, dl);
        fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        if (fd >= 0 && (connect(fd, (struct sockaddr *)&a, sizeof a) != 0 ||
                        send(fd, b, 1 + dl, MSG_NOSIGNAL) != (ssize_t)(1 + dl))) {
            close(fd);
            fd = -1;
        }
    }
    g.g_free(nazwa);
    return fd;
}

/* "show" of a GtkFileChooserDialog: not yet when K1's window opens for it. */
static void pokaz(void *okno)
{
    struct prosba *p = g.g_object_get_data(okno, PROSBA);
    int akcja = g.gtk_file_chooser_get_action(okno), fd = -1;
    if (p != NULL && p->zrodlo != 0)
        return; /* shown again meanwhile (gtk_window_present): K1's is open */
    if (g.g_object_get_data(okno, WLASNE) == NULL && (akcja == AKCJA_OTWORZ || akcja == AKCJA_ZAPISZ) && podmien(okno))
        fd = popros(okno, akcja);
    g.g_object_set_data_full(okno, WLASNE, NULL, NULL); /* once: the next time K1 is asked again */
    g.g_object_set_data_full(okno, SCIEZKA, NULL, NULL);
    if (fd >= 0 && p == NULL && (p = calloc(1, sizeof *p)) != NULL) {
        g.g_object_set_data_full(okno, PROSBA, p, zwolnij);
        g.g_signal_connect_data(okno, "response", (Funkcja)na_odpowiedz, NULL, NULL, 0);
        g.g_signal_connect_data(okno, "destroy", (Funkcja)na_koniec, NULL, NULL, 0);
    }
    if (fd < 0 || p == NULL) {
        if (fd >= 0)
            close(fd);
        g.g_signal_chain_from_overridden_handler(okno);
        return;
    }
    p->okno = okno, p->fd = fd;
    p->zapora = g.gtk_window_get_modal(okno) ? g.gtk_invisible_new() : NULL;
    if (p->zapora != NULL)
        g.gtk_grab_add(p->zapora);
    p->zrodlo = g.g_unix_fd_add(fd, FD_WEJSCIE | FD_BLAD | FD_KONIEC, odpowiedz, p);
}

/* GTK calls this once, when the program starts it. */
__attribute__((visibility("default"))) void gtk_module_init(int *argc, char ***argv);
void gtk_module_init(int *argc, char ***argv)
{
    GType okno;
    (void)argc, (void)argv;
    if (access(OKNO_GNIAZDO, W_OK) != 0 || gtk_znajdz() != 0)
        return;
    okno = g.gtk_file_chooser_dialog_get_type();
    g.g_type_class_ref(okno); /* "show" is looked up in the class */
    g.g_signal_override_class_handler("show", okno, (Funkcja)pokaz);
    fokus_start();
}
