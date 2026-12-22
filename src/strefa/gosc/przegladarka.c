/* K1 gosc — the browser zone (0.10.0 step 2, ADR 0043): when the zone image has the compositor, gosc (PID 1 of the
 * machine) does not draw its test pattern but starts, in this order: the relay (przekaznik: the browser's only way
 * out), the compositor (kompozytor: the guest's display and input) and the browser, as user 1000 with its home on the
 * session's disk (0.10.0 step 5: a session that remembers — logins, bookmarks, history stay) or on tmpfs (a session
 * that forgets: everything goes when the machine ends). It reaps every child; when the browser ends,
 * the machine ends; when the VMM says "zamknij", the browser's windows are closed (the compositor, SIGUSR1) and it
 * quits by itself, saving its profile; SIGTERM only when it has not quit in 15 s, the end in 20 s (zamykanie_*).
 * 0.10.0 step 3 (S26): the VMM hears why the browser ended by itself ("koniec pamiec|awaria|sam" — K1 tells the user)
 * and when a page ended for lack of memory ("pamiec strona"); the browser goes last when memory runs out (pamiec.c).
 * 0.10.1 step 1 (S13, S15): every 5 s the counters ("liczniki", pamiec.c) and, when the browser or the compositor ends
 * by itself, who it was ("kto": numbers only, with the compositor's rule the browser broke, if any).
 * 0.10.9 step 6: a session with fast graphics (k1.grafika=1 from the VMM — it has a graphics broker) — the compositor
 * takes the card's buffers (K1_GRAFIKA=1: linux-dmabuf) and the profile's user.js lets Firefox draw with the card
 * (Mesa's iris with intel-virtio in the image); without it user.js keeps drawing with the processor. user.js is written
 * at every start (its values outlive it in prefs.js, so both ways are written, never just removed).
 * 0.11.0 step 1 (D1): the compositor's "pelny 1/0" (a window asks for full screen / none any more) go to the VMM as they
 * are; "pelny 0" from the VMM (K1 ended the full screen: the user's way out) — SIGUSR2 to the compositor.
 * 0.11.0 step 2 (ADR 0052): the agent (/usr/lib/k1/agent) watches the folder of downloads and tells the VMM of a finished
 * one on the files port — K1 asks the user whether to save it in Pliki.
 * 0.14.0 step 3: what every session with a window has (the home, the relay, the agent, the compositor, the loop and
 * closing) moved to sesja.c and sesja_petla.c — here only what is the browser's. Paths here are the zone image's. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "gosc.h"

#define PRZEGLADARKA "/usr/lib/firefox-esr/firefox-esr"
/* Closing (0.10.0 step 5): Firefox saves its profile (cookies, logins) only when it quits by itself — on SIGTERM it
 * ends at once (0.3 s, CI run 136) and the session forgot its newest cookie. So its windows are closed first, as if by
 * hand; SIGTERM only for one that did not quit in ZAMKNIJ_OKNA_MS. */
#define ZAMKNIJ_OKNA_MS 15000

int przegladarka_jest(void)
{
    return sesja_kompozytor_jest() && access(PRZEGLADARKA, X_OK) == 0;
}

/* 0.28.0 (ADR 0103): K1's language in user.js — the interface (intl.locale.requested: Polish from the package
 * firefox-esr-l10n-pl, English built in; the pages are asked for in it too) and the folder of downloads, named in it. At
 * every start: a session that remembers follows K1 after a change of the language. */
static int prefy_jezyka(int fd)
{
    int r = dprintf(fd, "// K1: język systemu (0.28.0)\nuser_pref(\"intl.locale.requested\", \"%s\");\n"
                        "user_pref(\"browser.download.dir\", \"%s\");\n",
                    sesja_angielski() ? "en-US" : "pl", sesja_folder(SESJA_POBRANE));
    loguj("przeglądarka: język %s", sesja_angielski() ? "angielski" : "polski");
    return r > 0 ? 0 : -1;
}

/* The profile's user.js: how Firefox draws in this session (Firefox ESR 153, modules/libpref/init/StaticPrefList.yaml:
 * gfx.webrender.software — the processor; widget.dmabuf.force-enabled — the card's buffers on Wayland). 0.15.5 (audit
 * of fast graphics, #6): the zone has no PCI bus, so Firefox's GfxInfo finds "no GPUs" and its list of blocked drivers may
 * keep WebRender, Canvas 2D and WebGL on the processor — with fast graphics they are forced on (gfx.webrender.all,
 * gfx.canvas.accelerated[.force-enabled], webgl.force-enabled; all four in libxul of 153.8.0esr), else forced off.
 * 0.13.2 step 4 (ADR 0063 pkt 7, plan D2): films by the card (k1.filmy=1 — only with fast graphics) — VA-API on (our VA
 * driver, gosc/va), force-enabled past Firefox's list of blocked drivers (it does not know ours; it never skips the
 * check for drawing with the card — L2), and the pages get no VP9 and AV1 to offer, so they send H.264 (the card decodes
 * nothing else). Without films: VA-API off and VP9/AV1 as Firefox has them. Both ways are written at every start.
 * 0.24.0 (#68, ADR 0093): with an AMD card (k1.filmy=2) Mesa's VA driver radeonsi decodes on the card's own video engines
 * (VCN, through the native context) — LIBVA_DRIVER_NAME picks it (libva would ask the virtio_gpu node and take ours, which
 * talks to K1's film decoder: Intel only); VA-API forced on as for Intel, and VP9 and AV1 stay (VCN 3 decodes them).
 * 0.24.4 (#68): with films by the card both ways also media.hardware-video-decoding.failed = false — Firefox writes it
 * to the profile's prefs.js when decoding with the card once failed (its RDD process crashed) and from then on never
 * tries again, and Ogólna remembers its profile: one bad moment turned films by the card off for good; user.js wins over
 * prefs.js at every start. With AMD also media.ffvpx-hw.enabled — VP9 and AV1 (what YouTube sends most) go through
 * Firefox's own ffvpx, which decodes with the card only with it; H.264 goes through our FFmpeg (scripts/zbuduj-ffmpeg.sh).
 * 0.21.0 step 7 (ADR 0089 pkt 9): K1's scale (sesja_skala) — layout.css.devPixelsPerPx, how many pixels of the zone's
 * display one CSS pixel takes (the page and Firefox's own bars, menus and panels); at 100 % "-1.0", Firefox's default, as
 * before (the compositor says scale 1). The picture stays sharp: the display is in screen px. */
static void prefy(int grafika, int filmy, int skala)
{
    const char *t = grafika ? "// K1: szybka grafika (0.10.9) — rysuje karta; 0.15.5: też Canvas 2D i WebGL\n"
                              "user_pref(\"gfx.webrender.software\", false);\n"
                              "user_pref(\"gfx.webrender.all\", true);\n"
                              "user_pref(\"gfx.canvas.accelerated\", true);\n"
                              "user_pref(\"gfx.canvas.accelerated.force-enabled\", true);\n"
                              "user_pref(\"webgl.force-enabled\", true);\n"
                              "user_pref(\"gfx.egl.prefer-gles.enabled\", true);\n"
                              "user_pref(\"widget.dmabuf.force-enabled\", true);\n"
                            : "// K1: rysuje procesor\n"
                              "user_pref(\"gfx.webrender.software\", true);\n"
                              "user_pref(\"gfx.webrender.all\", false);\n"
                              "user_pref(\"gfx.canvas.accelerated\", false);\n"
                              "user_pref(\"gfx.canvas.accelerated.force-enabled\", false);\n"
                              "user_pref(\"webgl.force-enabled\", false);\n"
                              "user_pref(\"gfx.egl.prefer-gles.enabled\", false);\n"
                              "user_pref(\"widget.dmabuf.force-enabled\", false);\n";
    const char *f = filmy == 2 ? "// K1: filmy kartą AMD (0.24.0) — rozpakowuje karta (VCN) przez sterownik VA radeonsi\n"
                                 "user_pref(\"media.hardware-video-decoding.enabled\", true);\n"
                                 "user_pref(\"media.hardware-video-decoding.force-enabled\", true);\n"
                                 "user_pref(\"media.hardware-video-decoding.failed\", false);\n"
                                 "user_pref(\"media.ffvpx-hw.enabled\", true);\n"
                                 "user_pref(\"media.mediasource.vp9.enabled\", true);\n"
                                 "user_pref(\"media.av1.enabled\", true);\n"
                  : filmy ? "// K1: filmy kartą (0.13.2) — H.264 rozpakowuje karta przez dekoder filmów K1\n"
                            "user_pref(\"media.hardware-video-decoding.enabled\", true);\n"
                            "user_pref(\"media.hardware-video-decoding.force-enabled\", true);\n"
                            "user_pref(\"media.hardware-video-decoding.failed\", false);\n"
                            "user_pref(\"media.mediasource.vp9.enabled\", false);\n"
                            "user_pref(\"media.av1.enabled\", false);\n"
                          : "// K1: filmy rozpakowuje procesor\n"
                            "user_pref(\"media.hardware-video-decoding.enabled\", false);\n"
                            "user_pref(\"media.hardware-video-decoding.force-enabled\", false);\n"
                            "user_pref(\"media.mediasource.vp9.enabled\", true);\n"
                            "user_pref(\"media.av1.enabled\", true);\n";
    char sk[160];
    int n = skala == 100 ? snprintf(sk, sizeof sk, "// K1: skala 100 %% (0.21.0)\nuser_pref(\"layout.css.devPixelsPerPx\", \"-1.0\");\n")
                         : snprintf(sk, sizeof sk, "// K1: skala %d %% (0.21.0)\nuser_pref(\"layout.css.devPixelsPerPx\", \"%d.%02d\");\n",
                                    skala, skala / 100, skala % 100);
    int fd = open("/home/k1/profil/user.js", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd < 0 || write(fd, t, strlen(t)) != (ssize_t)strlen(t) || write(fd, f, strlen(f)) != (ssize_t)strlen(f) ||
        n <= 0 || write(fd, sk, (size_t)n) != n || prefy_jezyka(fd) != 0 || fchown(fd, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) != 0)
        loguj("user.js: %s", strerror(errno));
    if (fd >= 0)
        close(fd);
    loguj("przeglądarka: %s%s, skala %d %%", grafika ? "szybka grafika — rysuje karta" : "rysuje procesor",
          filmy == 2 ? ", filmy kartą AMD" : filmy ? ", filmy kartą" : "", skala);
}

void przegladarka(int ster)
{
    static char *env_p[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_RUNTIME_DIR=/run/k1",
                             "WAYLAND_DISPLAY=wayland-0", "MOZ_ENABLE_WAYLAND=1", "LANG=C.UTF-8",
                             "MOZ_CRASHREPORTER_DISABLE=1", "MOZ_DISABLE_WAYLAND_PROXY=1",
                             "GSETTINGS_BACKEND=keyfile", /* no D-Bus in the zone: GSettings not in dconf (motyw.c) */
                             "GSETTINGS_SCHEMA_DIR=/usr/share/k1/schematy", /* K1's theme: only Firefox has its schema */
                             NULL, NULL, NULL, NULL };   /* optional: MOZ_WEBRENDER, MOZ_ACCELERATED, LIBVA_DRIVER_NAME */
    char *a_przegl[] = { "firefox-esr", "--no-remote", "--profile", SESJA_DOM "/profil", NULL };
    struct sesja s;
    size_t env_n = 9;
    pid_t przegl;
    /* Firefox's own Wayland proxy (a socket of its own in XDG_RUNTIME_DIR) stays off — with it Firefox never reached the
     * compositor in the zone. */
    sesja_przygotuj(&s, ster, 0); /* its home noexec: what it downloads never runs */
    sesja_katalog(SESJA_DOM "/profil");
    int filmy = !s.grafika ? 0 : sesja_z_linii(" k1.filmy=1") ? 1 : sesja_z_linii(" k1.filmy=2") ? 2 : 0;
    if (s.grafika) { /* reinforce user.js before profile load */
        env_p[env_n++] = (char *)"MOZ_WEBRENDER=1";
        env_p[env_n++] = (char *)"MOZ_ACCELERATED=1";
    }
    if (filmy == 2) /* 0.24.0 (#68): Mesa's VA driver for the AMD card, in the slot after the list */
        env_p[env_n++] = (char *)"LIBVA_DRIVER_NAME=radeonsi";
    prefy(s.grafika, filmy, sesja_skala());
    sesja_kompozytor(&s);
    przegl = sesja_uruchom(PRZEGLADARKA, a_przegl, env_p, SESJA_UZYTKOWNIK, -1);
    loguj("przeglądarka uruchomiona");
    sesja_petla(&s, przegl, ZAMKNIJ_OKNA_MS);
    sesja_koniec(&s);
}
