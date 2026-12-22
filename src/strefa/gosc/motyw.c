/* K1 gosc — K1's theme in a session (0.28.0, ADR 0103): light or dark, " k1.motyw=ciemny" from the VMM at the session's
 * start and "motyw ciemny" / "motyw jasny" when the user changes it. GTK (Firefox draws with its colours, its windows
 * are GTK's) takes the name of its theme from GSettings with the backend "keyfile": one file in the user's home, which
 * GLib watches — written here anew (a file beside it, then renamed: never half of one), so an open window follows at
 * once and Firefox tells its pages too (prefers-color-scheme). The keys: strefy/przegladarka/k1-motyw.gschema.xml, the
 * dark theme: adwaita-dark.css. What GTK itself kept in the file (the size of its file chooser) starts anew with every
 * session. A theme of Firefox the user chose by hand stays theirs. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "gosc.h"

#define KAT SESJA_DOM "/.config"

static void zapisz(int ciemny)
{
    static const char *const foldery[] = { KAT, KAT "/glib-2.0", KAT "/glib-2.0/settings" };
    const char *plik = KAT "/glib-2.0/settings/keyfile", *nowy = KAT "/glib-2.0/settings/.k1-motyw";
    int fd, dobrze;
    for (size_t i = 0; i < sizeof foldery / sizeof foldery[0]; i++)
        sesja_katalog(foldery[i]);
    unlink(nowy);
    fd = open(nowy, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    dobrze = fd >= 0 && dprintf(fd, "[org/gnome/desktop/interface]\ngtk-theme='%s'\n", ciemny ? "Adwaita-dark" : "Adwaita") > 0 &&
             fchown(fd, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) == 0;
    if (fd >= 0)
        close(fd);
    if (dobrze && rename(nowy, plik) == 0)
        loguj("motyw: %s", ciemny ? "ciemny" : "jasny");
    else
        loguj("motyw: %s", strerror(errno));
}

void motyw_start(void)
{
    zapisz(sesja_z_linii(" k1.motyw=ciemny"));
}

int motyw_od_k1(const char *b)
{
    const char *l = NULL;
    int ciemny;
    for (const char *t = b; (t = strstr(t, "motyw ")) != NULL; t += 6)
        l = t; /* the last one in the read counts */
    if (l == NULL)
        return -1;
    ciemny = strncmp(l + 6, "ciemny\n", 7) == 0;
    if (!ciemny && strncmp(l + 6, "jasny\n", 6) != 0)
        return -1;
    zapisz(ciemny);
    return ciemny;
}
