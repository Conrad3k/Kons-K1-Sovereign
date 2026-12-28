/* K1 gosc — the zone's machine-id (GLib, D-Bus, Spotify's encrypted credentials: /etc/machine-id -> /run/machine-id).
 * A session that remembers (dysk != 0) keeps its own random id on its disk (/home/.k1-machine-id, root-only, outside the
 * user's home), so apps like Spotify can decrypt their saved login on the next start; each zone has its own disk and
 * therefore its own id, and clearing session data yields a new one. A session that forgets (dysk == 0) always gets a new
 * random id and touches no disk. Never logged (invariant 8). Host test: test_id_maszyny. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

#include "gosc.h"

#define ID_DLUGOSC 33 /* 32 lowercase hex digits + '\n' */

/* 1: b[0..n-1] is 32 lowercase hex digits (not all zeros) followed by '\n'. */
static int dobre_id(const char *b, ssize_t n)
{
    int niezero = 0;
    if (n != ID_DLUGOSC || b[ID_DLUGOSC - 1] != '\n')
        return 0;
    for (int i = 0; i < ID_DLUGOSC - 1; i++) {
        char c = b[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return 0;
        niezero |= c != '0';
    }
    return niezero;
}

static int wczytaj(const char *sciezka, char out[ID_DLUGOSC])
{
    struct stat st;
    char b[ID_DLUGOSC + 1];
    ssize_t n;
    int fd = open(sciezka, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return 0;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != ID_DLUGOSC) {
        close(fd);
        return 0;
    }
    n = read(fd, b, sizeof b);
    close(fd);
    if (!dobre_id(b, n))
        return 0;
    memcpy(out, b, ID_DLUGOSC);
    return 1;
}

static int losuj(char out[ID_DLUGOSC])
{
    unsigned char b[16];
    size_t mam = 0;
    int niezero = 0;
    while (mam < sizeof b) {
        ssize_t r = getrandom(b + mam, sizeof b - mam, 0);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        mam += (size_t)r;
    }
    for (size_t i = 0; i < sizeof b; i++)
        niezero |= b[i] != 0;
    if (!niezero)
        b[0] = 1;
    for (size_t i = 0; i < sizeof b; i++) {
        out[2 * i] = "0123456789abcdef"[b[i] >> 4];
        out[2 * i + 1] = "0123456789abcdef"[b[i] & 15];
    }
    out[ID_DLUGOSC - 1] = '\n';
    return 0;
}

static int zapisz(const char *sciezka, const char *id, mode_t tryb, int synchronizuj)
{
    char nowy[300];
    ssize_t w;
    int fd, ok, err;
    int dl = snprintf(nowy, sizeof nowy, "%s.nowy", sciezka);
    if (dl < 0 || (size_t)dl >= sizeof nowy) {
        errno = ENAMETOOLONG;
        return -1;
    }
    unlink(nowy);
    fd = open(nowy, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, tryb);
    if (fd < 0)
        return -1;
    w = write(fd, id, ID_DLUGOSC);
    if (w >= 0 && w != ID_DLUGOSC)
        errno = EIO;
    ok = w == ID_DLUGOSC && fchmod(fd, tryb) == 0 && (!synchronizuj || fsync(fd) == 0);
    err = ok ? 0 : errno;
    if (close(fd) != 0 && ok)
        ok = 0, err = errno;
    if (!ok || rename(nowy, sciezka) != 0) {
        if (ok)
            err = errno;
        unlink(nowy);
        errno = err;
        return -1;
    }
    return 0;
}

int id_maszyny_ustaw(const char *dysk_plik, const char *cel)
{
    char id[ID_DLUGOSC];
    int zapisany = 0;
    if (dysk_plik != NULL && wczytaj(dysk_plik, id)) {
        if (zapisz(cel, id, 0444, 0) != 0) {
            loguj("machine-id: %s", strerror(errno));
            return -1;
        }
        loguj("machine-id: wczytany z dysku sesji");
        return 1;
    }
    if (losuj(id) != 0) {
        loguj("machine-id: brak losowości");
        return -1;
    }
    if (dysk_plik != NULL) {
        zapisany = zapisz(dysk_plik, id, 0600, 1) == 0;
        if (!zapisany)
            loguj("machine-id: zapis na dysk nieudany (%s)", strerror(errno));
    }
    if (zapisz(cel, id, 0444, 0) != 0) {
        loguj("machine-id: %s", strerror(errno));
        return -1;
    }
    if (dysk_plik == NULL)
        loguj("machine-id: nowy (sesja bez dysku)");
    else if (zapisany)
        loguj("machine-id: nowy, zapisany na dysku sesji");
    return 0;
}

void sesja_id_maszyny(int dysk)
{
    id_maszyny_ustaw(dysk ? "/home/.k1-machine-id" : NULL, "/run/machine-id");
}
