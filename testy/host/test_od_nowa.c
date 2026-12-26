/* Which process left by the session's program is the program itself, started again (src/strefa/gosc/od_nowa.c, #168).
 * The command lines are those of the real Discord 1.0.170 updating itself to 1.0.177 (the stand, 2026-12-26). */
#include "od_nowa.h"
#include "k1_test_host.h"

#define DOM "/home/k1"
#define NOWY DOM "/.config/discord/app-1.0.177/Discord"
#define GLOWNY(exe, c) od_nowa_glowny(DOM, exe, c, sizeof(c) - 1)

int main(void)
{
    /* the new version, started by the old one with no arguments; with some */
    EXPECT(GLOWNY(NOWY, NOWY "\0") == 1);
    EXPECT(GLOWNY(NOWY, NOWY "\0--ozone-platform=wayland\0--lang=pl\0") == 1);
    /* Electron's app.relaunch(): the process that waits for the end of the old one and starts the new */
    EXPECT(GLOWNY(NOWY, NOWY "\0--type=relauncher\0--\0" NOWY "\0") == 1);
    /* helpers of the old version that end a moment after it, also those that renamed themselves (spaces, no NUL) */
    EXPECT(GLOWNY(NOWY, NOWY "\0--type=zygote\0--no-zygote-sandbox\0") == 0);
    EXPECT(GLOWNY(NOWY, NOWY " --type=zygote --no-zygote-sandbox\0\0\0") == 0);
    EXPECT(GLOWNY(NOWY, NOWY " --type=gpu-process --use-gl=disabled") == 0);
    EXPECT(GLOWNY(NOWY, NOWY " --type=utility --utility-sub-type=network.mojom.NetworkService") == 0);
    EXPECT(GLOWNY(NOWY, NOWY "\0--type=renderer\0--type=relauncher\0") == 0); /* the first one counts */
    EXPECT(GLOWNY(NOWY, NOWY "\0--type=relauncherx\0") == 0);
    /* the crash handler: a program of its own that outlives every version */
    EXPECT(GLOWNY(DOM "/.config/discord/app-1.0.177/chrome_crashpad_handler",
                  "chrome_crashpad_handler\0--monitor-self-annotation=ptype=crashpad-handler\0") == 0);
    /* K1's own programs of the session and Debian's are not under the home; a home that only looks like it */
    EXPECT(GLOWNY("/usr/lib/k1/przekaznik", "przekaznik\0udp\0") == 0);
    EXPECT(GLOWNY("/usr/bin/pulseaudio", "/usr/bin/pulseaudio\0") == 0);
    EXPECT(GLOWNY("/home/k12/Discord", "Discord\0") == 0);
    /* a process that is ending has no command line; what is no path */
    EXPECT(od_nowa_glowny(DOM, NOWY, "", 0) == 0);
    EXPECT(GLOWNY("", "x\0") == 0);
    /* the option is read only at the start of an argument, and never past the end */
    EXPECT(GLOWNY(NOWY, NOWY "\0--url=a--type=zygote\0") == 1);
    EXPECT(GLOWNY(NOWY, NOWY "\0--type") == 1);
    EXPECT(GLOWNY(NOWY, NOWY "\0--type=") == 0);
    return K1_TEST_KONIEC("test_od_nowa");
}
