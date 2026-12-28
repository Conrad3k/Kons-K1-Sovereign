/* K1 — host test of the zone's machine-id (0.32.10; src/strefa/gosc/id_maszyny.c): a persistent session keeps its random
 * id across starts, separate disks get separate ids, clearing the disk yields a new id, an ephemeral session gets a new
 * id every time without touching the disk; NEGATIVE: invalid/corrupt/all-zero/symlink disk files are rejected and
 * replaced without following the symlink, unwritable disk path still writes the runtime file, unwritable target fails. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "gosc.h"
#include "k1_test_host.h"

void loguj(const char *fmt, ...)
{
    (void)fmt;
}

static char kat[256];

static const char *s(const char *nazwa)
{
    static char b[4][400];
    static int i;
    i = (i + 1) % 4;
    snprintf(b[i], sizeof b[i], "%s/%s", kat, nazwa);
    return b[i];
}

static int czytaj_id(const char *sciezka, char out[34], mode_t *tryb)
{
    struct stat st;
    int fd = open(sciezka, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    ssize_t n;
    if (fd < 0)
        return -1;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        return -1;
    }
    n = read(fd, out, 34);
    close(fd);
    if (n != 33)
        return -1;
    out[33] = '\0';
    if (tryb != NULL)
        *tryb = st.st_mode & 0777;
    return 0;
}

static int dobre_hex(const char *id)
{
    int niezero = 0;
    if (id[32] != '\n')
        return 0;
    for (int i = 0; i < 32; i++) {
        char c = id[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return 0;
        niezero |= c != '0';
    }
    return niezero;
}

static void zapisz_surowe(const char *sciezka, const char *dane, size_t n)
{
    int fd = open(sciezka, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    EXPECT(fd >= 0);
    if (fd >= 0) {
        EXPECT(write(fd, dane, n) == (ssize_t)n);
        close(fd);
    }
}

static void test_trwaly_i_jednorazowy(void)
{
    char a1[34], a2[34], dysk_a[34], b1[34], a3[34], j1[34], j2[34];
    mode_t m1 = 0, m2 = 0;
    /* Persistent session A: created on start 1, restored unchanged on start 2 */
    EXPECT(id_maszyny_ustaw(s("dysk-a"), s("run")) == 0);
    EXPECT(czytaj_id(s("run"), a1, &m1) == 0 && dobre_hex(a1) && m1 == 0444);
    EXPECT(czytaj_id(s("dysk-a"), dysk_a, &m2) == 0 && strcmp(a1, dysk_a) == 0 && m2 == 0600);
    EXPECT(unlink(s("run")) == 0);
    EXPECT(id_maszyny_ustaw(s("dysk-a"), s("run")) == 1);
    EXPECT(czytaj_id(s("run"), a2, &m1) == 0 && strcmp(a1, a2) == 0 && m1 == 0444);
    /* Separate persistent zone B gets its own different id */
    EXPECT(id_maszyny_ustaw(s("dysk-b"), s("run")) == 0);
    EXPECT(czytaj_id(s("run"), b1, NULL) == 0 && dobre_hex(b1) && strcmp(a1, b1) != 0);
    /* Clearing zone A's disk yields a fresh different id */
    EXPECT(unlink(s("dysk-a")) == 0);
    EXPECT(id_maszyny_ustaw(s("dysk-a"), s("run")) == 0);
    EXPECT(czytaj_id(s("run"), a3, NULL) == 0 && dobre_hex(a3) && strcmp(a1, a3) != 0);
    /* Ephemeral session (NULL disk): fresh id every time, no disk file touched */
    EXPECT(id_maszyny_ustaw(NULL, s("run")) == 0);
    EXPECT(czytaj_id(s("run"), j1, &m1) == 0 && dobre_hex(j1) && m1 == 0444);
    EXPECT(id_maszyny_ustaw(NULL, s("run")) == 0);
    EXPECT(czytaj_id(s("run"), j2, &m1) == 0 && dobre_hex(j2) && strcmp(j1, j2) != 0 && m1 == 0444);
    unlink(s("dysk-a"));
    unlink(s("dysk-b"));
    unlink(s("run"));
}

static void test_negatywne(void)
{
    static const struct {
        const char *dane;
        size_t n;
    } zle[] = {
        { "", 0 },
        { "0123456789abcdef0123456789abcde\n", 32 },
        { "0123456789abcdef0123456789abcdef0\n", 34 },
        { "0123456789abcdef0123456789abcdefx", 33 },
        { "0123456789ABCDEF0123456789abcdef\n", 33 },
        { "0123456789abcdef0123456789abcdeg\n", 33 },
        { "0123456789abcdef\000123456789abcdef\n", 33 },
        { "00000000000000000000000000000000\n", 33 },
    };
    static const char obcy[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n";
    char id[34], zapis[34], cel_linku[34];
    for (size_t i = 0; i < sizeof zle / sizeof zle[0]; i++) {
        zapisz_surowe(s("zly"), zle[i].dane, zle[i].n);
        EXPECT(id_maszyny_ustaw(s("zly"), s("run")) == 0);
        EXPECT(czytaj_id(s("run"), id, NULL) == 0 && dobre_hex(id));
        EXPECT(czytaj_id(s("zly"), zapis, NULL) == 0 && strcmp(id, zapis) == 0);
    }
    /* NEGATIVE: symlink at disk path is rejected (O_NOFOLLOW) and replaced without modifying target */
    zapisz_surowe(s("obcy"), obcy, 33);
    unlink(s("zly"));
    EXPECT(symlink(s("obcy"), s("zly")) == 0);
    EXPECT(id_maszyny_ustaw(s("zly"), s("run")) == 0);
    EXPECT(czytaj_id(s("run"), id, NULL) == 0 && dobre_hex(id) && strcmp(id, obcy) != 0);
    EXPECT(czytaj_id(s("zly"), zapis, NULL) == 0 && strcmp(id, zapis) == 0);
    EXPECT(czytaj_id(s("obcy"), cel_linku, NULL) == 0 && strcmp(cel_linku, obcy) == 0);
    /* NEGATIVE: directory at disk path or missing disk dir — still writes a valid runtime id */
    unlink(s("zly"));
    EXPECT(mkdir(s("zly"), 0700) == 0);
    EXPECT(id_maszyny_ustaw(s("zly"), s("run")) == 0);
    EXPECT(czytaj_id(s("run"), id, NULL) == 0 && dobre_hex(id));
    EXPECT(rmdir(s("zly")) == 0);
    EXPECT(id_maszyny_ustaw(s("brak/id"), s("run")) == 0);
    EXPECT(czytaj_id(s("run"), id, NULL) == 0 && dobre_hex(id));
    /* NEGATIVE: unwritable target directory fails cleanly */
    EXPECT(id_maszyny_ustaw(NULL, s("brak/run")) == -1);
    unlink(s("obcy"));
    unlink(s("run"));
}

int main(void)
{
    char szablon[] = "/tmp/k1-id-maszyny-XXXXXX";
    EXPECT(mkdtemp(szablon) != NULL);
    snprintf(kat, sizeof kat, "%s", szablon);
    test_trwaly_i_jednorazowy();
    test_negatywne();
    EXPECT(rmdir(kat) == 0);
    return K1_TEST_KONIEC("test_id_maszyny");
}
