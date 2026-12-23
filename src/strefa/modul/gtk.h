/* K1 module of GTK (src/strefa/modul/) — what it takes from the GTK 3 of the zone (gtk.c). No headers of GTK or GLib:
 * the names are looked up in the libraries the program has loaded already; the types below are theirs, as far as we need
 * them (GLib's and GTK 3's ABI, which does not change any more). */
#ifndef K1_MODUL_GTK_H
#define K1_MODUL_GTK_H

#include <stddef.h>

typedef size_t GType;
typedef void (*Funkcja)(void);
struct lista { /* GSList */
    void *dane;
    struct lista *nast;
};
struct wartosc { /* GValue */
    GType typ;
    unsigned long long dane[2];
};
enum { AKCJA_OTWORZ = 0, AKCJA_ZAPISZ = 1 };       /* GtkFileChooserAction; 2, 3: folders */
enum { ODP_ANULUJ = -6 };                          /* GTK_RESPONSE_CANCEL */
enum { FD_WEJSCIE = 1, FD_BLAD = 8, FD_KONIEC = 16 }; /* GIOCondition */

/* X(result, name, arguments) — each a pointer g.<name> */
#define GTK_FUNKCJE(X) \
    X(GType, gtk_file_chooser_dialog_get_type, (void)) \
    X(GType, gtk_file_chooser_get_type, (void)) \
    X(struct lista *, gtk_file_chooser_get_files, (void *)) \
    X(int, gtk_file_chooser_get_action, (void *)) \
    X(char *, gtk_file_chooser_get_current_name, (void *)) \
    X(void *, gtk_dialog_get_widget_for_response, (void *, int)) \
    X(void, gtk_dialog_response, (void *, int)) \
    X(void, gtk_widget_show, (void *)) \
    X(void, gtk_widget_destroy, (void *)) \
    X(int, gtk_window_get_modal, (void *)) \
    X(void *, gtk_invisible_new, (void)) \
    X(void, gtk_grab_add, (void *)) \
    X(void, gtk_grab_remove, (void *)) \
    X(void, gdk_threads_enter, (void)) \
    X(void, gdk_threads_leave, (void)) \
    X(void *, g_type_class_ref, (GType)) \
    X(void *, g_type_interface_peek, (void *, GType)) \
    X(unsigned, g_signal_override_class_handler, (const char *, GType, Funkcja)) \
    X(void, g_signal_chain_from_overridden_handler, (void *, ...)) \
    X(unsigned, g_signal_lookup, (const char *, GType)) \
    X(unsigned long, g_signal_handler_find, (void *, int, unsigned, unsigned, void *, void *, void *)) \
    X(void, g_signal_handler_block, (void *, unsigned long)) \
    X(void, g_signal_handler_unblock, (void *, unsigned long)) \
    X(unsigned long, g_signal_connect_data, (void *, const char *, Funkcja, void *, void *, int)) \
    X(void *, g_object_ref, (void *)) \
    X(void, g_object_unref, (void *)) \
    X(void *, g_object_get_data, (void *, const char *)) \
    X(void, g_object_set_data_full, (void *, const char *, void *, void (*)(void *))) \
    X(void *, g_file_new_for_path, (const char *)) \
    X(struct lista *, g_slist_prepend, (struct lista *, void *)) \
    X(void, g_slist_free_full, (struct lista *, void (*)(void *))) \
    X(void, g_free, (void *)) \
    X(unsigned, g_unix_fd_add, (int, int, int (*)(int, int, void *), void *)) \
    X(int, g_source_remove, (unsigned)) \
    X(int, g_signal_handler_is_connected, (void *, unsigned long)) \
    X(GType, gtk_window_get_type, (void)) \
    X(void *, gtk_window_get_focus, (void *)) \
    X(int, gtk_widget_get_mapped, (void *)) \
    X(void, gtk_widget_grab_focus, (void *)) \
    X(GType, gtk_container_get_type, (void)) \
    X(void, gtk_container_forall, (void *, void (*)(void *, void *), void *)) \
    X(const char *, g_type_name_from_instance, (void *)) \
    X(int, g_type_check_instance_is_a, (void *, GType)) \
    X(void *, g_value_get_object, (const struct wartosc *)) \
    X(unsigned, gdk_threads_add_idle, (int (*)(void *), void *)) \
    X(unsigned long, g_signal_add_emission_hook, \
      (unsigned, unsigned, int (*)(const void *, unsigned, const struct wartosc *, void *), void *, void (*)(void *)))

struct gtk {
#define X_POLE(wynik, nazwa, arg) wynik (*nazwa) arg;
    GTK_FUNKCJE(X_POLE)
#undef X_POLE
};
extern struct gtk g;

int gtk_znajdz(void); /* fills g: 0, or -1 when this program has no GTK 3 as we know it */

#endif
