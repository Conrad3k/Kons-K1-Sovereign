/* K1 gosc — a program that starts itself again (0.30.2, the report #168). Discord updates itself: the old version
 * downloads the new one, starts it as a process of its own session (detached, with no arguments) and quits with code 0;
 * other changes restart it through Electron's --type=relauncher. For the session's loop that is the end of the program,
 * and K1 closed the zone in the very moment the new version came. Here the new main process is found, so that the
 * session goes on — with the program started by K1 again: only so does it get K1's arguments (Wayland, the language, the
 * card), which the new process does not have.
 * What a new main process is: a child of PID 1 (its parent has just ended), of the session's user, its executable under
 * the home (only an application that installs itself there can do this), and not a helper: Chromium's helpers have
 * --type=…, and its crash handler is a program of its own that outlives everyone. */
#include "od_nowa.h"

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "gosc.h"

#define RODZAJ "--type="
#define URUCHAMIAJACY "relauncher"
#define OBSLUGA_AWARII "crashpad_handler"

int od_nowa_glowny(const char *dom, const char *exe, const char *cmdline, size_t n)
{
    size_t d = strlen(dom), r = strlen(RODZAJ), u = strlen(URUCHAMIAJACY);
    const char *nazwa = strrchr(exe, '/');
    if (nazwa == NULL || strncmp(exe, dom, d) != 0 || exe[d] != '/' || strstr(nazwa, OBSLUGA_AWARII) != NULL)
        return 0;
    for (size_t i = 1; i + r <= n; i++) { /* a helper that renamed itself has spaces between its arguments */
        if ((cmdline[i - 1] != '\0' && cmdline[i - 1] != ' ') || memcmp(cmdline + i, RODZAJ, r) != 0)
            continue;
        return i + r + u <= n && memcmp(cmdline + i + r, URUCHAMIAJACY, u) == 0 &&
               (i + r + u == n || cmdline[i + r + u] == '\0' || cmdline[i + r + u] == ' ');
    }
    return n > 0; /* no command line: a process that is ending */
}

/* The longest name of a process' folder in /proc is 10 digits. */
static ssize_t czytaj(int proc, const char *pid, const char *plik, char *b, size_t n)
{
    char p[32];
    ssize_t r;
    int fd;
    snprintf(p, sizeof p, "%.10s/%s", pid, plik);
    fd = openat(proc, p, O_RDONLY | O_CLOEXEC);
    r = fd >= 0 ? read(fd, b, n - 1) : -1;
    if (fd >= 0)
        close(fd);
    b[r > 0 ? r : 0] = '\0';
    return r;
}

/* The parent of the process whose /proc/<pid>/stat is in b: "pid (name) state parent …", any byte in the name. */
static int rodzic(const char *b)
{
    const char *k = strrchr(b, ')');
    return k != NULL && strlen(k) > 4 ? atoi(k + 4) : -1;
}

pid_t od_nowa_szukaj(void)
{
    char b[4096], exe[512], p[32];
    pid_t jest = 0;
    DIR *d = opendir("/proc");
    struct dirent *e;
    while (d != NULL && jest == 0 && (e = readdir(d)) != NULL) {
        struct stat s;
        ssize_t n;
        if (!isdigit((unsigned char)e->d_name[0]) || strlen(e->d_name) > 10 || fstatat(dirfd(d), e->d_name, &s, 0) != 0 ||
            s.st_uid != SESJA_UZYTKOWNIK || czytaj(dirfd(d), e->d_name, "stat", b, sizeof b) <= 0 || rodzic(b) != 1)
            continue;
        snprintf(p, sizeof p, "%.10s/exe", e->d_name);
        n = readlinkat(dirfd(d), p, exe, sizeof exe - 1);
        if (n <= 0)
            continue;
        exe[n] = '\0';
        n = czytaj(dirfd(d), e->d_name, "cmdline", b, sizeof b);
        if (od_nowa_glowny(SESJA_DOM, exe, b, n > 0 ? (size_t)n : 0))
            jest = (pid_t)atoi(e->d_name);
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

void od_nowa_zakoncz(pid_t p)
{
    if (getpgid(p) == p)
        kill(-p, SIGKILL);
    kill(p, SIGKILL);
    waitpid(p, NULL, 0);
}
