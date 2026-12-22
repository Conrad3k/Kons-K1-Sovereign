/* K1 gosc — K1's language in a session (0.28.0, ADR 0103): " k1.jezyk=en" from the VMM at the session's start (Polish
 * without it), the session's folders named in it and the program's environment. Everything here is for what the user
 * sees in the session's own program; the zone's log stays Polish. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "gosc.h"

static const char *const nazwy[SESJA_FOLDEROW][2] = { [SESJA_POBRANE] = { "Pobrane", "Downloads" },
                                                      [SESJA_Z_K1] = { "Z K1", "From K1" } };

int sesja_angielski(void)
{
    static int angielski = -1;
    if (angielski < 0)
        angielski = sesja_z_linii(" k1.jezyk=en");
    return angielski;
}

/* A folder of the other language goes under this one's name with all it has; when both have files (the user made one by
 * hand), both stay: the program lists them, nothing is lost. 1: renamed. */
int jezyk_przenies(const char *dom, enum sesja_folder f, int angielski)
{
    char stary[200], nowy[200];
    snprintf(stary, sizeof stary, "%s/%s", dom, nazwy[f][!angielski]);
    snprintf(nowy, sizeof nowy, "%s/%s", dom, nazwy[f][angielski != 0]);
    if (rename(stary, nowy) == 0)
        return 1;
    if (errno != ENOENT)
        loguj("folder sesji: zmiana nazwy na język systemu nieudana (%s)", strerror(errno));
    return 0;
}

char *sesja_folder(enum sesja_folder f)
{
    static char sciezki[SESJA_FOLDEROW][64];
    snprintf(sciezki[f], sizeof sciezki[f], SESJA_DOM "/%s", nazwy[f][sesja_angielski()]);
    return sciezki[f];
}

void sesja_foldery(void)
{
    for (int f = 0; f < SESJA_FOLDEROW; f++) {
        if (jezyk_przenies(SESJA_DOM, (enum sesja_folder)f, sesja_angielski()))
            loguj("folder sesji %d: nazwa w języku systemu", f);
        sesja_katalog(sesja_folder((enum sesja_folder)f));
    }
}
