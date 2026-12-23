/* K1 gosc — files from Pliki for a program of documents (0.28.5, ADR 0104; aplikacja.h, DOKUMENTY): "Otwórz w
 * LibreOffice" in K1 puts the file into "Z K1" (the agent), and its address comes here on a FIFO of its own — a program
 * of documents has no address bar the compositor could type into (kompozytor/otworz.c, the browser), but it takes files as
 * its arguments. The program is started again with the file: LibreOffice's second process hands it to the first one and
 * ends, so its windows stay in one program. Not before the first one has its window (apl_pliki_za_ms): of two that start
 * together either may be the one that stays, and when the session's own ended (with 0), the whole session did. Only the
 * addresses the agent makes are taken (the folder of K1's files, plain characters and %XX), as many as wait, one start for
 * all of them. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define ADRES_MAKS 900
#define NARAZ 16
#define OD_NOWA_MS 20000
#define BEZ_OKNA_MS 180000 /* no window for so long: tried all the same */

static const char *const przedrostki[] = { "file:///home/k1/Z%20K1/", "file:///home/k1/From%20K1/" };
static const char *program;
static char *const *srodowisko;
static char linia[ADRES_MAKS + 2];
static size_t dl;

static int hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
}

int apl_pliki_adres(const char *a)
{
    size_t n = strlen(a), p = 0;
    for (size_t i = 0; i < sizeof przedrostki / sizeof przedrostki[0]; i++)
        if (strncmp(a, przedrostki[i], strlen(przedrostki[i])) == 0)
            p = strlen(przedrostki[i]);
    if (p == 0 || n <= p || n > ADRES_MAKS)
        return 0;
    for (size_t i = p; i < n; i++) {
        char c = a[i];
        if (c == '%' && i + 2 < n && hex(a[i + 1]) && hex(a[i + 2]))
            i += 2;
        else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' ||
                   c == '_'))
            return 0;
    }
    return 1;
}

int apl_pliki_kolejka(void)
{
    int fd;
    unlink(SESJA_OTWORZ_PROGRAM);
    if (mkfifo(SESJA_OTWORZ_PROGRAM, 0620) != 0 || chown(SESJA_OTWORZ_PROGRAM, 0, SESJA_UZYTKOWNIK) != 0 ||
        chmod(SESJA_OTWORZ_PROGRAM, 0620) != 0 ||
        (fd = open(SESJA_OTWORZ_PROGRAM, O_RDWR | O_NONBLOCK | O_CLOEXEC)) < 0) { /* O_RDWR: no end of file */
        loguj("aplikacja: kolejka plików z K1: %s", strerror(errno));
        return -1;
    }
    return fd;
}

/* The compositor says "okno" once in a session: a program started again after it (its exit code 81) is given time instead. */
int apl_pliki_za_ms(int okno, int od_nowa, uint64_t dziala_ms)
{
    uint64_t czas = od_nowa ? OD_NOWA_MS : BEZ_OKNA_MS;
    return okno || dziala_ms >= czas ? 0 : (int)(czas - dziala_ms);
}

void apl_pliki_program(const char *program_, char *const env[])
{
    program = program_, srodowisko = env;
}

void apl_pliki_czytaj(int fd)
{
    static char adresy[NARAZ][ADRES_MAKS + 2];
    char b[4096], *argv[NARAZ + 2];
    int ile = 0;
    ssize_t n = read(fd, b, sizeof b);
    for (ssize_t i = 0; i < n; i++) {
        if (b[i] != '\n') {
            if (dl < sizeof linia - 1)
                linia[dl++] = b[i];
            continue;
        }
        linia[dl] = '\0';
        dl = 0;
        if (!apl_pliki_adres(linia) || ile == NARAZ)
            loguj("aplikacja: plik z K1 — prośba odrzucona");
        else
            memcpy(adresy[ile++], linia, sizeof linia);
    }
    if (ile == 0 || program == NULL)
        return;
    argv[0] = (char *)program; /* the whole path: argv0() in aplikacja.c */
    for (int i = 0; i < ile; i++)
        argv[i + 1] = adresy[i];
    argv[ile + 1] = NULL;
    sesja_uruchom(program, argv, srodowisko, SESJA_UZYTKOWNIK, -1);
    loguj("aplikacja: otwieram pliki z K1: %d", ile);
}
