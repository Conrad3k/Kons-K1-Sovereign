/* K1 gosc — the session bus (D-Bus) of an application from the Sklep whose layer includes dbus-daemon (Spotify; 0.32.6,
 * ADR 0132). A zone has no D-Bus and its programs do without it, but Spotify's window waits for the bus's answer about its
 * own name: with none it waits forever, with no window at all. The bus is the zone's own: only the session's programs can
 * reach its socket, nothing of it leaves the machine, and it starts no other program (no <servicedir> in its settings).
 * Discord and LibreOffice have no dbus-daemon in their layers and start as before: with no bus. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define SZYNA_BIN "/usr/bin/dbus-daemon"
#define SZYNA_KAT "/run/k1/szyna"
#define SZYNA_GNIAZDO SZYNA_KAT "/gniazdo"
#define SZYNA_USTAWIENIA SZYNA_KAT "/ustawienia"
#define SZYNA_CZEKAJ_MS 10000

/* What Debian's session.conf lets its user do, without the folders of services to start on demand */
static const char ustawienia[] =
    "<busconfig><type>session</type><listen>unix:path=" SZYNA_GNIAZDO "</listen><auth>EXTERNAL</auth>"
    "<policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/>"
    "<allow own=\"*\"/></policy></busconfig>\n";

static int zapisz_ustawienia(void)
{
    const size_t n = sizeof ustawienia - 1;
    int fd = open(SZYNA_USTAWIENIA, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0444);
    int ok = fd >= 0 && write(fd, ustawienia, n) == (ssize_t)n;
    if (!ok)
        loguj("szyna: ustawienia: %s", strerror(errno));
    if (fd >= 0)
        close(fd);
    return ok;
}

int szyna_start(void)
{
    static char *const argv[] = { "dbus-daemon", "--nofork", "--nopidfile", "--nosyslog",
                                  "--config-file=" SZYNA_USTAWIENIA, NULL };
    static char *const env[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, NULL };
    const struct timespec t = { 0, 20 * 1000 * 1000 };
    pid_t pid;
    if (access(SZYNA_BIN, X_OK) != 0 || sesja_katalog(SZYNA_KAT) != 0 || !zapisz_ustawienia() ||
        (pid = sesja_uruchom(SZYNA_BIN, argv, env, SESJA_UZYTKOWNIK, -1)) < 0)
        return 0;
    for (int ms = 0; ms < SZYNA_CZEKAJ_MS; ms += 20) {
        int st;
        if (access(SZYNA_GNIAZDO, F_OK) == 0) {
            loguj("szyna sesji gotowa");
            return 1;
        }
        if (waitpid(pid, &st, WNOHANG) == pid)
            break;
        nanosleep(&t, NULL);
    }
    loguj("szyna sesji nie wystartowała");
    return 0;
}
