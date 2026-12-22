/* K1 nadzorca — work that may stand in the kernel for long, in a child process. Part of nadzorca.
 *
 * Opening a sound card wakes its codec (0.1–0.2 s, a dead one: minutes), letting a driver go waits for its own attempts:
 * nadzorca, which starts every service and reads every channel, must not wait with them. The child holds only the
 * descriptor its work needs (as its fd 3): with copies of nadzorca's channels a service that ended would look alive to
 * the others for as long as the child stands. It does not log (its copy of the log would miss the report): it ends with
 * a number, and the module that started it says what happened when nadzorca collects it (main.c, sygnaly). */
#include "nadzorca.h"

pid_t dziecko(void (*praca)(const void *co, int fd), const void *co, int fd)
{
    pid_t pid = fork();
    if (pid != 0)
        return pid;
    if (fd >= 0 && fd != 3 && dup2(fd, 3) < 0)
        _exit(DZIECKO_BLAD);
    if (syscall(SYS_close_range, fd >= 0 ? 4u : 3u, ~0u, 0u) != 0)
        _exit(DZIECKO_BLAD);
    praca(co, fd >= 0 ? 3 : -1);
    _exit(0);
}
