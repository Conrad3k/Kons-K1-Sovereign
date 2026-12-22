/* K1 gosc — the disk of a zone that remembers (0.10.0 step 5, ADR 0042 T11): the virtio-blk disk "k1-strefa-dane" (/dev/vdb) of
 * the VMM, an ext4 made at K1's build (the zone needs no mkfs). A zone that forgets has the disk too, with 0 sectors:
 * nothing to mount, its data stays in memory. A journal: a machine that ended without unmounting (K1 switched off, a
 * crash) is repaired by the kernel at the next mount. In the test zone (gosc's own mode) a counter of starts on it shows
 * that it remembers (test-strefa reads it in the log). Paths are the zone image's, never K1's. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <linux/fs.h>

#include "gosc.h"

int dysk_montuj(const char *gdzie, int wykonywalny)
{
    uint64_t bajty = 0;
    char dysk[32] = "";
    int fd = dysk_o_id("k1-strefa-dane", dysk, sizeof dysk) ? open(dysk, O_RDONLY | O_CLOEXEC) : -1;
    if (fd < 0 || ioctl(fd, (int)BLKGETSIZE64, &bajty) != 0)
        bajty = 0;
    if (fd >= 0)
        close(fd);
    if (bajty == 0) {
        loguj("dysk: brak — sesja zapomina po zamknięciu");
        return -1;
    }
    /* 0.14.0 step 3: an application from the Sklep runs what it installs in its home (Discord installs itself into
     * ~/.config/discord) — its disk without noexec; the browser and the test zone keep noexec */
    if (mount(dysk, gdzie, "ext4", MS_NOSUID | MS_NODEV | (wykonywalny ? 0 : MS_NOEXEC) | MS_NOATIME, "errors=remount-ro") != 0) {
        loguj("dysk: montowanie nieudane (%s) — dane tylko w pamięci", strerror(errno));
        return -1;
    }
    loguj("dysk: %llu MiB, zamontowany", (unsigned long long)(bajty >> 20));
    return 0;
}

void dysk_odmontuj(const char *gdzie)
{
    sync();
    for (int i = 0; i < 20 && umount2(gdzie, 0) != 0; i++) /* the processes killed just before may still hold it */
        usleep(100 * 1000);
}

int dysk_licznik(const char *gdzie)
{
    char sciezka[64], b[16] = { 0 };
    int n = 0, fd;
    snprintf(sciezka, sizeof sciezka, "%s/licznik", gdzie);
    fd = open(sciezka, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0)
        return -1;
    if (read(fd, b, sizeof b - 1) > 0)
        n = atoi(b);
    n++;
    snprintf(b, sizeof b, "%d\n", n);
    if (pwrite(fd, b, strlen(b), 0) != (ssize_t)strlen(b) || fsync(fd) != 0)
        n = -1;
    close(fd);
    loguj("dysk: uruchomienie %d", n);
    return n;
}

/* The free space of the file system told to the VMM (DISCARD): bytes, or -1. Only blocks of a committed transaction count
 * as free (ext4: the journal's callback gives them back), so what the VMM deletes no crash can need again. */
static long long zwolnij_wolne(const char *gdzie)
{
    struct fstrim_range z = { .start = 0, .len = UINT64_MAX, .minlen = 0 };
    int fd = open(gdzie, O_RDONLY | O_DIRECTORY | O_CLOEXEC), r;
    if (fd < 0)
        return -1;
    r = ioctl(fd, (int)FITRIM, &z);
    close(fd);
    return r == 0 ? (long long)z.len : -1;
}

/* The test zone: 8 MiB written and deleted — the pieces go back to skarbiec (test-strefa reads it in the VMM's log). */
void dysk_proba_zwalniania(const char *gdzie)
{
    static char b[1 << 20];
    char sciezka[64];
    long long bajty;
    int fd, i;
    snprintf(sciezka, sizeof sciezka, "%s/duzy", gdzie);
    fd = open(sciezka, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    memset(b, 0x5a, sizeof b);
    for (i = 0; fd >= 0 && i < 8 && write(fd, b, sizeof b) == (ssize_t)sizeof b; i++)
        ;
    if (fd >= 0) {
        i = fsync(fd) == 0 ? i : 0;
        close(fd);
    }
    unlink(sciezka);
    sync();
    bajty = zwolnij_wolne(gdzie);
    loguj("dysk: zapisane i usunięte %d MiB, wolne miejsce oddane: %s", i, bajty > 0 ? "tak" : "nie");
}

/* A session: a process of its own gives the free space back (R87) — DYSK_ZWALNIAJ_S after the start, when the program is
 * up and the disk quiet, then every hour. It ends with the session (sesja_koniec kills everything first). */
void dysk_zwalniaj(const char *gdzie)
{
    pid_t p = fork();
    if (p != 0) {
        if (p < 0)
            loguj("dysk: zwalnianie miejsca: fork: %s", strerror(errno));
        return;
    }
    (void)syscall(SYS_close_range, 3u, ~0u, 0u); /* nothing of the session but the log */
    setpriority(PRIO_PROCESS, 0, 19);
    for (unsigned s = DYSK_ZWALNIAJ_S;; s = 3600) {
        long long bajty;
        sleep(s);
        bajty = zwolnij_wolne(gdzie);
        loguj("dysk: wolne miejsce oddane: %lld MiB", bajty >= 0 ? bajty >> 20 : -1);
        if (bajty < 0)
            _exit(0);
    }
}

void dysk_zamkniecie(const char *gdzie)
{
    char sciezka[64];
    int fd, ok;
    snprintf(sciezka, sizeof sciezka, "%s/zamkniecie", gdzie);
    fd = open(sciezka, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    ok = fd >= 0 && write(fd, "tak\n", 4) == 4 && fsync(fd) == 0;
    if (fd >= 0)
        close(fd);
    loguj("dysk: zamknięcie zapisane: %s", ok ? "tak" : "nie");
}
