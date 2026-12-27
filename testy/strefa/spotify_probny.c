/* K1 — the program that plays Spotify in scripts/test-spotify.sh (0.32.6, ADR 0132): the test server packs it as
 * usr/share/spotify/spotify in a .deb; gosc/aplikacja.c in the zone unpacks it and runs it as Spotify. It tells the test
 * what it found by its exit code (the VMM logs it): 50 — not the arguments, the proxy or the language Spotify gets; 54 —
 * no PulseAudio; 55 — no session bus, without which Spotify's window never opens (gosc/szyna.c); 56 — not K1's settings.
 * Version 1 then ends (51). Version 2 first takes the whole session's disk, which K1 lets grow meanwhile (dysk_rosnie.c),
 * to its end (52; 53: the disk did not grow) — the next version has to fit on it all the same. Static, built like gosc. */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#ifndef WERSJA
#error "WERSJA (1 or 2) from the build"
#endif

static int rowne(const char *zmienna, const char *ma_byc)
{
    const char *s = getenv(zmienna);
    return s != NULL && strcmp(s, ma_byc) == 0;
}

static int polacz(const char *gniazdo)
{
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    strncpy(a.sun_path, gniazdo, sizeof a.sun_path - 1);
    if (fd >= 0 && connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/* The bus knows its user and takes a client (D-Bus: AUTH EXTERNAL with the uid as hexadecimal text: "1000") */
static int szyna_dziala(void)
{
    static const char z[] = "\0AUTH EXTERNAL 31303030\r\n";
    char b[4] = "";
    int fd = rowne("DBUS_SESSION_BUS_ADDRESS", "unix:path=/run/k1/szyna/gniazdo") ? polacz("/run/k1/szyna/gniazdo") : -1;
    int ok = fd >= 0 && write(fd, z, sizeof z - 1) == (ssize_t)sizeof z - 1 && read(fd, b, 3) == 3 && memcmp(b, "OK ", 3) == 0;
    if (fd >= 0)
        close(fd);
    return ok;
}

static int ustawienia_k1(void)
{
    char b[256];
    int fd = open("/home/k1/.config/spotify/prefs", O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
    if (fd >= 0)
        close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    return strstr(b, "ui.minimize_to_tray=false\n") != NULL;
}

#if WERSJA == 2
#define KAWALEK (16 << 20)
#define ZOSTAJE (8 << 20) /* less than K1 keeps free beside a new version (gosc/aplikacja_paczka.c: ZAPAS_MIB) */
#define CALY_MIB 3800     /* of the 4 GiB the disk may have */
#define CZEKAJ_S 300

/* 1: the disk is as big as it can be and full */
static int zajmij_dysk(void)
{
    const struct timespec t = { 1, 0 };
    off_t n;
    int fd = open("/home/k1/zajete", O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0 || (n = lseek(fd, 0, SEEK_END)) < 0)
        return 0;
    for (int i = 0; i < CZEKAJ_S; i++, nanosleep(&t, NULL)) {
        struct statvfs s;
        while (fallocate(fd, 0, n, KAWALEK) == 0)
            n += KAWALEK;
        if (errno != ENOSPC || fstatvfs(fd, &s) != 0)
            return 0;
        if (((unsigned long long)s.f_blocks * s.f_frsize >> 20) >= CALY_MIB)
            return ((unsigned long long)s.f_bavail * s.f_frsize) >= ZOSTAJE || ftruncate(fd, n - ZOSTAJE) == 0;
    }
    return 0;
}
#endif

int main(int argc, char **argv)
{
    int wayland = 0, jezyk = 0, fd;
    for (int i = 1; i < argc; i++) {
        wayland |= strcmp(argv[i], "--ozone-platform=wayland") == 0;
        jezyk |= strcmp(argv[i], "--lang=pl") == 0;
    }
    if (!wayland || !jezyk || !rowne("LANGUAGE", "pl") || !rowne("HTTPS_PROXY", "http://127.0.0.1:1081"))
        return 50;
    if ((fd = polacz("/run/k1/pulse/native")) < 0)
        return 54;
    close(fd);
    if (!szyna_dziala())
        return 55;
    if (!ustawienia_k1())
        return 56;
#if WERSJA == 2
    return zajmij_dysk() ? 52 : 53;
#else
    return 51;
#endif
}
