/* K1 module of GTK — the keyboard in LibreOffice after its start window (0.28.5). A document opened in the window of
 * its start ("Ctrl+N", a file from Pliki while it runs) takes the place of the list that had the focus: GTK leaves the
 * window with none, LibreOffice gives it to nobody, and what the user types is lost until the first click into the page.
 * So when a window is left without a focus, and still has none when GTK is idle, its page (OOoFixed, LibreOffice's own
 * type) gets it — what that click does. Other programs have no such widget: nothing happens there. */
#include <string.h>

#include "gtk.h"
#include "modul.h"

static void znajdz(void *w, void *wynik)
{
    if (*(void **)wynik != NULL)
        return;
    if (strcmp(g.g_type_name_from_instance(w), "OOoFixed") == 0 && g.gtk_widget_get_mapped(w))
        *(void **)wynik = w;
    else if (g.g_type_check_instance_is_a(w, g.gtk_container_get_type()))
        g.gtk_container_forall(w, znajdz, wynik);
}

static int daj(void *okno) /* idle, under GDK's lock */
{
    void *strona = NULL;
    if (g.gtk_window_get_focus(okno) == NULL && g.gtk_widget_get_mapped(okno))
        znajdz(okno, &strona);
    if (strona != NULL)
        g.gtk_widget_grab_focus(strona);
    g.g_object_unref(okno);
    return 0;
}

/* Every "set-focus" of a window: (the window, the widget or none). 1: go on listening. */
static int zmiana(const void *skad, unsigned n, const struct wartosc *w, void *nic)
{
    (void)skad, (void)nic;
    if (n == 2 && g.g_value_get_object(&w[1]) == NULL)
        g.gdk_threads_add_idle(daj, g.g_object_ref(g.g_value_get_object(&w[0])));
    return 1;
}

void fokus_start(void)
{
    GType okno = g.gtk_window_get_type();
    unsigned sygnal;
    g.g_type_class_ref(okno);
    if ((sygnal = g.g_signal_lookup("set-focus", okno)) != 0)
        g.g_signal_add_emission_hook(sygnal, 0, zmiana, NULL, NULL);
}
