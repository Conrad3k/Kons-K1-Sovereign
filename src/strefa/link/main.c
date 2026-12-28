/* K1 otworz-link — the program for links in the zone of an application (0.32.7, ADR 0133): the application's libraries start
 * it with an address (strefy/linki/: GLib's way; as xdg-open: Chromium's), it hands the address to gosc on its FIFO and
 * ends. gosc checks the address and opens it in the browser (gosc/linki.c). A zone without that browser has no FIFO: the
 * program ends with an error and the link opens nothing, as before. Runs inside the machine, static with musl. */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "linki.h"

int main(int argc, char **argv)
{
    char b[LINKI_ADRES_MAKS + 1];
    size_t n = argc == 2 ? strlen(argv[1]) : 0;
    int fd;
    if (n == 0 || n > LINKI_ADRES_MAKS || memchr(argv[1], '\n', n) != NULL)
        return 1;
    memcpy(b, argv[1], n);
    b[n++] = '\n';
    fd = open(LINKI_KOLEJKA, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    return fd >= 0 && write(fd, b, n) == (ssize_t)n ? 0 : 1;
}
