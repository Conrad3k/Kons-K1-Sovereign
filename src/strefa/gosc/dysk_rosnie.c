/* K1 gosc — the disk of a session that remembers grows by itself (0.32.4, the report #191, ADR 0131). The disk K1 shows
 * is K1_STREFA_DYSK_KAWALKI pieces big, the file system on it starts at 2 GiB (K1's empty disk) and takes the next GiB
 * only when little is free: K1 keeps the pieces that were written, so an unused GiB costs nothing. An application that
 * installs itself needs room for its whole next version beside the one it runs — without it Discord says "Update failed"
 * for ever. Never smaller again: ext4 cannot shrink while it is used, and what is deleted goes back to K1 anyway
 * (dysk_pilnuj). A K1 that knows only 2 GiB cannot mount a disk that grew — so only a disk short of room does. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <linux/ext4.h>
#include <linux/fs.h>

#include "gosc.h"

#ifdef __GLIBC__ /* the host test: ioctl takes unsigned long there, int in musl */
#define ZADANIE(x) (x)
#else
#define ZADANIE(x) ((int)(x))
#endif
#define GIB_MIB 1024u
#define PROBA_MIB 4

unsigned dysk_docelowy(uint64_t urzadzenie, uint64_t jest, uint64_t wolne, unsigned zapas)
{
    uint64_t teraz = (jest + GIB_MIB - 1) / GIB_MIB, n = teraz; /* statvfs leaves out ext4's own blocks: 2000 of 2048 */
    while (wolne < zapas && (n + 1) * GIB_MIB <= urzadzenie)
        n++, wolne += GIB_MIB;
    return n > teraz ? (unsigned)n : 0;
}

/* The size of the device under the file system, MiB; 0: none. */
static uint64_t urzadzenie_mib(void)
{
    char dysk[32];
    uint64_t b = 0;
    int fd = dysk_o_id("k1-strefa-dane", dysk, sizeof dysk) ? open(dysk, O_RDONLY | O_CLOEXEC) : -1;
    if (fd < 0 || ioctl(fd, ZADANIE(BLKGETSIZE64), &b) != 0)
        b = 0;
    if (fd >= 0)
        close(fd);
    return b >> 20;
}

int dysk_wolne(const char *gdzie, uint64_t *caly, uint64_t *wolne)
{
    struct statvfs s;
    if (statvfs(gdzie, &s) != 0)
        return -1;
    *caly = (uint64_t)s.f_blocks * s.f_frsize >> 20;
    *wolne = (uint64_t)s.f_bavail * s.f_frsize >> 20;
    return 0;
}

int dysk_powieksz(const char *gdzie, unsigned zapas)
{
    uint64_t caly, wolne, bloki;
    unsigned gib;
    int fd, r;
    if (dysk_wolne(gdzie, &caly, &wolne) != 0)
        return -1;
    if (wolne >= zapas || (gib = dysk_docelowy(urzadzenie_mib(), caly, wolne, zapas)) == 0)
        return 0;
    bloki = ((uint64_t)gib << 30) / 4096; /* the blocks of K1's empty disk (zbuduj-obraz.sh) */
    fd = open(gdzie, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    r = fd >= 0 ? ioctl(fd, ZADANIE(EXT4_IOC_RESIZE_FS), &bloki) : -1;
    if (r != 0)
        loguj("dysk: powiększenie do %u GiB nieudane: %s", gib, strerror(errno));
    if (fd >= 0)
        close(fd);
    if (r != 0 || dysk_wolne(gdzie, &caly, &wolne) != 0)
        return -1;
    loguj("dysk: mało miejsca — powiększony do %u GiB, wolne %llu MiB", gib, (unsigned long long)wolne);
    return 1;
}

static int plik_proby(const char *p, int zapisz)
{
    static uint8_t b[1 << 20], w[1 << 20];
    int ok = 1, fd = open(p, (zapisz ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY) | O_CLOEXEC, 0600);
    for (int i = 0; fd >= 0 && ok && i < PROBA_MIB; i++) {
        memset(w, 0x31 + i, sizeof w);
        ok = zapisz ? write(fd, w, sizeof w) == (ssize_t)sizeof w
                    : read(fd, b, sizeof b) == (ssize_t)sizeof b && memcmp(b, w, sizeof b) == 0;
    }
    if (zapisz && ok && fd >= 0)
        ok = fsync(fd) == 0;
    if (fd >= 0)
        close(fd);
    return fd >= 0 && ok;
}

/* The test zone: the first run fills the whole disk, lets it grow and writes a file, which can only lie behind the old
 * end; the second one reads it back (test-strefa). */
void dysk_proba_rosniecia(const char *gdzie)
{
    char nowy[64], zajete[64];
    uint64_t caly = 0, wolne = 0;
    int fd, r, ok;
    snprintf(nowy, sizeof nowy, "%s/nowy", gdzie);
    snprintf(zajete, sizeof zajete, "%s/zajete", gdzie);
    if (access(nowy, F_OK) == 0) {
        (void)dysk_wolne(gdzie, &caly, &wolne);
        loguj("dysk: próba rośnięcia: plik zza dawnego końca czytany: %s, dysk %llu MiB", plik_proby(nowy, 0) ? "tak" : "nie",
              (unsigned long long)caly);
        return;
    }
    fd = open(zajete, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    for (off_t od = 0, ile = 1 << 30; fd >= 0 && ile >= 4096;) /* what is free, to the last block */
        if (fallocate(fd, 0, od, ile) == 0)
            od += ile;
        else
            ile /= 2;
    (void)dysk_wolne(gdzie, &caly, &wolne);
    loguj("dysk: próba rośnięcia: dysk pełny, wolne %llu MiB", (unsigned long long)wolne);
    r = dysk_powieksz(gdzie, DYSK_ZAPAS);
    ok = plik_proby(nowy, 1);
    if (fd >= 0)
        close(fd);
    unlink(zajete);
    loguj("dysk: próba rośnięcia: powiększony: %s, plik %d MiB zapisany: %s", r == 1 ? "tak" : "nie", PROBA_MIB, ok ? "tak" : "nie");
}
