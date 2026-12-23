/* K1 gosc — files from Pliki for the program of a session (0.28.5, ADR 0104; the browser too since 0.28.7): "Otwórz w…"
 * in K1 puts the file into "Z K1" (the agent), and its address comes here on a FIFO.
 * - The session was opened for the file (" k1.otworz=1", the VMM): the program starts with it as its argument — the start
 *   waits for it at most NA_START_MS (a larger file goes the way below). Before 0.28.7 the address of the first file was
 *   typed into a browser that had no window yet, and was gone.
 * - A program of documents (aplikacja.h, DOKUMENTY) is started again with the file: LibreOffice's second process hands it
 *   to the first one and ends, so its windows stay in one program. Not before the first one has its window
 *   (apl_pliki_za_ms): of two that start together either may be the one that stays, and when the session's own ended
 *   (with 0), the whole session did.
 * - The browser (--no-remote, no D-Bus) takes no second process: the address goes on to the compositor, which types it
 *   into the address bar (kompozytor/otworz.c), once its window had time to get ready.
 * Only the addresses the agent makes are taken (the folder of K1's files, plain characters and %XX), as many as wait. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define ADRES_MAKS 900
#define OD_NOWA_MS 20000
#define BEZ_OKNA_MS 180000 /* no window for so long: tried all the same */
#define PRZEGLADARKA_MS 5000 /* the browser's first window: its address bar takes keys after this */
#define NA_START_MS 8000

static const char *const przedrostki[] = { "file:///home/k1/Z%20K1/", "file:///home/k1/From%20K1/" };
static const char *program;
static char *const *srodowisko;
static char linia[ADRES_MAKS + 2], adresy[APL_PLIKOW][ADRES_MAKS + 2];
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

/* od_okna_ms: since the program's first window, -1: none yet. The compositor says "okno" once in a session: a program
 * started again after it (its exit code 81) is given time instead. */
int apl_pliki_za_ms(int64_t od_okna_ms, int od_nowa, uint64_t dziala_ms)
{
    uint64_t czas = od_nowa ? OD_NOWA_MS : BEZ_OKNA_MS;
    if (od_okna_ms >= 0)
        return program != NULL || od_okna_ms >= PRZEGLADARKA_MS ? 0 : (int)(PRZEGLADARKA_MS - od_okna_ms);
    return dziala_ms >= czas ? 0 : (int)(czas - dziala_ms);
}

void apl_pliki_program(const char *program_, char *const env[])
{
    program = program_, srodowisko = env;
}

/* The addresses that wait on the FIFO into `adresy`: how many. */
static int zbierz(int fd)
{
    char b[4096];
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
        if (!apl_pliki_adres(linia) || ile == APL_PLIKOW)
            loguj("aplikacja: plik z K1 — prośba odrzucona");
        else
            memcpy(adresy[ile++], linia, sizeof linia);
    }
    return ile;
}

static int64_t teraz(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

int apl_pliki_na_start(int fd, char *argv[])
{
    int64_t do_kiedy = teraz() + NA_START_MS, zostalo;
    int ile = 0;
    if (fd < 0)
        return 0;
    while (ile == 0 && (zostalo = do_kiedy - teraz()) > 0) {
        struct pollfd f = { fd, POLLIN, 0 };
        if (poll(&f, 1, (int)zostalo) > 0)
            ile = zbierz(fd);
    }
    for (int i = 0; i < ile; i++)
        argv[i] = adresy[i];
    if (ile > 0)
        loguj("aplikacja: start z plikami z K1: %d", ile);
    else
        loguj("aplikacja: plik z K1 nie przyszedł w %d s — start bez niego", NA_START_MS / 1000);
    return ile;
}

/* To the compositor's FIFO, one line per file; it types them one after another. */
static void do_przegladarki(int ile)
{
    int fd = open(SESJA_OTWORZ, O_WRONLY | O_NONBLOCK | O_CLOEXEC), ok = fd >= 0;
    for (int i = 0; ok && i < ile; i++) {
        size_t n = strlen(adresy[i]);
        adresy[i][n] = '\n';
        ok = write(fd, adresy[i], n + 1) == (ssize_t)n + 1;
    }
    if (fd >= 0)
        close(fd);
    loguj(ok ? "aplikacja: pliki z K1 dla przeglądarki: %d" : "aplikacja: pliki z K1 (%d) — kompozytor ich nie przyjął", ile);
}

void apl_pliki_czytaj(int fd)
{
    char *argv[APL_PLIKOW + 2];
    int ile = zbierz(fd);
    if (ile == 0)
        return;
    if (program == NULL) {
        do_przegladarki(ile);
        return;
    }
    argv[0] = (char *)program; /* the whole path: argv0() in aplikacja.c */
    for (int i = 0; i < ile; i++)
        argv[i + 1] = adresy[i];
    argv[ile + 1] = NULL;
    sesja_uruchom(program, argv, srodowisko, SESJA_UZYTKOWNIK, -1);
    loguj("aplikacja: otwieram pliki z K1: %d", ile);
}
