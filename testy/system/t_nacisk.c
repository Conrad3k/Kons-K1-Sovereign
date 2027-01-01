/* K1 in-system test — programs that wait for memory (PSI, ADR 0137). Whether the kernel really tells nadzorca: a child of this
 * program in its own cgroup with a low memory.high — the kernel makes it sleep each time it takes more, and counts that as
 * waiting for memory for the whole computer. Nothing else gets short of memory. That nadzorca heard it, scripts/test-m1.sh
 * reads in the log ("programy czekają na pamięć"). */
#include "k1_test.h"

#define CGROUP "/rdzen/jadro/sys/fs/cgroup"
#define GRUPA CGROUP "/test-nacisk"
#define BIERZE ((size_t)24 << 20)

static int zapisz(const char *plik, const char *tekst)
{
    int fd = open(plik, O_WRONLY | O_CLOEXEC), w = fd >= 0 && write(fd, tekst, strlen(tekst)) == (ssize_t)strlen(tekst);
    if (fd >= 0)
        close(fd);
    return w;
}

/* µs in which some program of the computer waited for memory, since the start; -1: the kernel does not count. */
static long long czekanie_us(void)
{
    char b[512];
    const char *p;
    if (read_file(CGROUP "/memory.pressure", b, sizeof b) != 0 || (p = strstr(b, "total=")) == NULL)
        return -1;
    return strtoll(p + 6, NULL, 10);
}

static int bierz(const void *arg)
{
    size_t i;
    volatile unsigned char *p;
    (void)arg;
    if (!zapisz(GRUPA "/cgroup.procs", "0"))
        return 2;
    p = mmap(NULL, BIERZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
        return 3;
    alarm(5); /* the kernel may hold it much longer: enough was counted */
    for (i = 0; i < BIERZE; i += 4096)
        p[i] = 1;
    return 0;
}

void t_nacisk(void)
{
    long long bylo = czekanie_us(), jest;
    int grupa = mkdir(GRUPA, 0755) == 0 && zapisz(GRUPA "/memory.high", "1048576"), kod = -1, i;
    if (grupa)
        kod = in_child(bierz, NULL);
    jest = czekanie_us();
    for (i = 0; i < 50 && rmdir(GRUPA) != 0 && errno == EBUSY; i++) /* the child's memory goes back first */
        msleep(100);
    check(grupa && bylo >= 0 && jest - bylo > 300000, "jądro liczy, jak długo programy czekają na pamięć (PSI, ADR 0137)",
          "grupa %d, program %d, czekał %lld ms", grupa, kod, (jest - bylo) / 1000);
}
