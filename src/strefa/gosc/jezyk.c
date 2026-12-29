/* K1 gosc — K1's language in a session (0.28.0, ADR 0103): " k1.jezyk=en" from the VMM at the session's start (Polish
 * without it), the session's folders named in it and the program's environment. Everything here is for what the user
 * sees in the session's own program; the zone's log stays Polish. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "gosc.h"
#include "k1_czas.h"

#define X_TZ(k, n, nr, o, l, iana, posix) { k, "TZ=" iana, "TZ=" posix },
static const struct {
    const char *klucz, *iana, *posix;
} strefy_tz[] = { K1_MIASTA(X_TZ) };
#undef X_TZ

static const char *const nazwy[SESJA_FOLDEROW][2] = { [SESJA_POBRANE] = { "Pobrane", "Downloads" },
                                                      [SESJA_Z_K1] = { "Z K1", "From K1" } };

int sesja_angielski(void)
{
    static int angielski = -1;
    if (angielski < 0)
        angielski = sesja_z_linii(" k1.jezyk=en");
    return angielski;
}

const char *sesja_tz_z_linii(const char *linia, int iana)
{
    const char *p = linia != NULL ? strstr(linia, " k1.czas=") : NULL;
    if (p != NULL) {
        size_t n;
        p += 9;
        n = strcspn(p, " \t\r\n");
        for (size_t i = 0; i < sizeof strefy_tz / sizeof strefy_tz[0]; i++)
            if (strlen(strefy_tz[i].klucz) == n && memcmp(strefy_tz[i].klucz, p, n) == 0)
                return iana ? strefy_tz[i].iana : strefy_tz[i].posix;
    }
    return iana ? "TZ=Europe/Warsaw" : "TZ=CET-1CEST,M3.5.0,M10.5.0/3";
}

const char *sesja_tz(int iana)
{
    static const char *cache[2];
    if (cache[0] == NULL) {
        char b[2048];
        const char *linia = sesja_linia(b, sizeof b) == 0 ? b : NULL;
        cache[0] = sesja_tz_z_linii(linia, 0);
        cache[1] = sesja_tz_z_linii(linia, 1);
    }
    return cache[iana != 0];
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
