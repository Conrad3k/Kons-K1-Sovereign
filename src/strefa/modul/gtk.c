/* K1 module of GTK — the functions it calls (gtk.h), found in the GTK 3 the program has loaded (never loaded by us). */
#include <dlfcn.h>
#include <string.h>

#include "gtk.h"

struct gtk g;

int gtk_znajdz(void)
{
    void *b = dlopen("libgtk-3.so.0", RTLD_NOLOAD | RTLD_LAZY | RTLD_LOCAL), *p;
    if (b == NULL)
        return -1;
    /* dlsym on a library looks into the ones it needs too: GDK, GObject, GIO, GLib */
#define X_ZNAJDZ(wynik, nazwa, arg) \
    if ((p = dlsym(b, #nazwa)) == NULL) \
        return -1; \
    memcpy(&g.nazwa, &p, sizeof p);
    GTK_FUNKCJE(X_ZNAJDZ)
#undef X_ZNAJDZ
    return 0;
}
