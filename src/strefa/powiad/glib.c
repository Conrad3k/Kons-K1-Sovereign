/* K1 libnotify — the functions it calls (glib.h), found in the GObject the program has loaded (never loaded by us). */
#include <dlfcn.h>
#include <string.h>

#include "glib.h"

struct glib g;

int glib_znajdz(void)
{
    void *b = dlopen("libgobject-2.0.so.0", RTLD_NOLOAD | RTLD_LAZY | RTLD_LOCAL), *p;
    if (b == NULL)
        return -1;
    /* dlsym on a library looks into the ones it needs too: GLib */
#define X_ZNAJDZ(wynik, nazwa, arg) \
    if ((p = dlsym(b, #nazwa)) == NULL) \
        return -1; \
    memcpy(&g.nazwa, &p, sizeof p);
    GLIB_FUNKCJE(X_ZNAJDZ)
#undef X_ZNAJDZ
    return 0;
}
