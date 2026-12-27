/* K1 libnotify (src/strefa/powiad/) — what it takes from the GObject and GLib of the zone (glib.c). No headers of GLib: the
 * names are looked up in the library the program has loaded already; the types below are its own, as far as we need them
 * (GLib 2's ABI, which does not change). */
#ifndef K1_POWIAD_GLIB_H
#define K1_POWIAD_GLIB_H

#include <stddef.h>
#include <stdint.h>

typedef size_t GType;
typedef void (*Funkcja)(void);
struct pytanie_typu { /* GTypeQuery */
    GType typ;
    const char *nazwa;
    unsigned klasa, obiekt; /* the sizes */
};
enum { TYP_NIC = 1 << 2, TYP_OBIEKT = 20 << 2 };      /* G_TYPE_NONE, G_TYPE_OBJECT */
enum { SYGNAL_PIERWSZY = 1 };                         /* G_SIGNAL_RUN_FIRST */
enum { FD_WEJSCIE = 1, FD_BLAD = 8, FD_KONIEC = 16 }; /* GIOCondition */

/* X(result, name, arguments) — each a pointer g.<name> */
#define GLIB_FUNKCJE(X) \
    X(void, g_type_query, (GType, struct pytanie_typu *)) \
    X(GType, g_type_register_static_simple, (GType, const char *, unsigned, Funkcja, unsigned, Funkcja, int)) \
    X(unsigned, g_signal_new, (const char *, GType, int, unsigned, void *, void *, void *, GType, unsigned, ...)) \
    X(void, g_signal_emit, (void *, unsigned, uint32_t, ...)) \
    X(void *, g_object_new, (GType, const char *, ...)) \
    X(void *, g_object_ref, (void *)) \
    X(void, g_object_unref, (void *)) \
    X(void *, g_object_get_data, (void *, const char *)) \
    X(void, g_object_set_data_full, (void *, const char *, void *, void (*)(void *))) \
    X(char *, g_strdup, (const char *)) \
    X(void *, g_list_prepend, (void *, void *)) \
    X(void *, g_variant_ref_sink, (void *)) \
    X(void, g_variant_unref, (void *)) \
    X(uint32_t, g_quark_from_static_string, (const char *)) \
    X(void *, g_error_new_literal, (uint32_t, int, const char *)) \
    X(unsigned, g_unix_fd_add, (int, int, int (*)(int, int, void *), void *))

struct glib {
#define X_POLE(wynik, nazwa, arg) wynik (*nazwa) arg;
    GLIB_FUNKCJE(X_POLE)
#undef X_POLE
};
extern struct glib g;

int glib_znajdz(void); /* fills g: 0, or -1 when this program has no GObject */

#endif
