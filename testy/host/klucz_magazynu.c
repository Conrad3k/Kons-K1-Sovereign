/* K1 — a tool of scripts/test-sen.sh: the master key of a vault (an image of a K1-DANE partition) opened with its password,
 * as 64 hexadecimal digits. The test looks for it in the memory of a sleeping machine (ADR 0121). Never in an image of K1. */
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>

#include "magazyn.h"

static struct k1_magazyn m;

int main(int argc, char **argv)
{
    struct k1_mag_dysk d;
    struct stat s;
    int fd, r;
    if (argc != 3 || (fd = open(argv[1], O_RDWR | O_CLOEXEC)) < 0 || fstat(fd, &s) != 0) {
        fprintf(stderr, "klucz_magazynu OBRAZ HASŁO\n");
        return 2;
    }
    k1_mag_dysk_fd(&d, fd, (uint64_t)s.st_size);
    if ((r = k1_mag_otworz(&m, &d, argv[2])) != K1_MAG_OK) {
        fprintf(stderr, "klucz_magazynu: %s\n", k1_mag_opis(r));
        return 1;
    }
    for (int i = 0; i < 32; i++)
        printf("%02x", m.klucz[i]);
    printf("\n");
    return 0;
}
