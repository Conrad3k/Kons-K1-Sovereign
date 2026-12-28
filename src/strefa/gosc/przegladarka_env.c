/* K1 gosc — the environment Firefox starts with (0.28.5: out of przegladarka.c, with a host test). What every session has,
 * then what only fast graphics or the AMD card's films need — added after it, never in its place: until 0.28.1 the first
 * of them was written over GSETTINGS_SCHEMA_DIR, so in a session with fast graphics Firefox never heard of K1's dark
 * theme (motyw.c). Pure (host test: test_jezyk_strefy). */
#include <stddef.h>

#include "gosc.h"

void przegladarka_srodowisko(int grafika, int filmy, const char *tz, char *env[PRZEGLADARKA_ENV])
{
    /* Firefox's own Wayland proxy (a socket of its own in XDG_RUNTIME_DIR) stays off — with it Firefox never reached the
     * compositor in the zone. */
    static char *const zawsze[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_RUNTIME_DIR=/run/k1",
                                    "WAYLAND_DISPLAY=wayland-0", "MOZ_ENABLE_WAYLAND=1", "LANG=C.UTF-8",
                                    "MOZ_CRASHREPORTER_DISABLE=1", "MOZ_DISABLE_WAYLAND_PROXY=1",
                                    SESJA_MODUL_GTK,
                                    "GSETTINGS_BACKEND=keyfile", /* no D-Bus in the zone: GSettings not in dconf (motyw.c) */
                                    "GSETTINGS_SCHEMA_DIR=/usr/share/k1/schematy" }; /* K1's theme: only Firefox has its schema */
    size_t n = 0;
    _Static_assert(sizeof zawsze / sizeof zawsze[0] + 4 < PRZEGLADARKA_ENV, "przeglądarka: room for its environment");
    for (; n < sizeof zawsze / sizeof zawsze[0]; n++)
        env[n] = zawsze[n];
    if (tz != NULL && tz[0] != '\0')
        env[n++] = (char *)tz;
    if (grafika) { /* reinforce user.js before profile load */
        env[n++] = "MOZ_WEBRENDER=1";
        env[n++] = "MOZ_ACCELERATED=1";
    }
    if (filmy == 2) /* 0.24.0 (#68): Mesa's VA driver for the AMD card */
        env[n++] = "LIBVA_DRIVER_NAME=radeonsi";
    env[n] = NULL;
}
