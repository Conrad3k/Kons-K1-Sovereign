/* K1 — host test of the files from Pliki for the program of a session (0.28.5, ADR 0104; src/strefa/gosc/aplikacja_pliki.c)
 * on real pipes: a session opened for a file waits for its address and starts with it, not for ever (0.28.7); the browser's
 * go on to the compositor, some time after its first window; for a program of documents the addresses the agent makes go to the program as its arguments, many at once in one start, a line that
 * comes in two parts too; the program gets them only after its own window (two that start together: the session's own may
 * end); its argv[0] is the whole path. NEGATIVE: an address outside the folder of K1's files, a slash or "..", a control
 * character, a cut %XX, too long, an option of the program ("--…") — nothing started. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"
#include "k1_test_host.h"

#define PROGRAM "/usr/lib/libreoffice/program/soffice.bin"

static int starty, argumentow;
static char argumenty[20][1000];

/* --- what aplikacja_pliki.c takes from the rest of gosc --- */
void loguj(const char *fmt, ...)
{
    (void)fmt;
}

pid_t sesja_uruchom(const char *program, char *const argv[], char *const env[], uid_t uid, int fd3)
{
    (void)env;
    starty++;
    for (argumentow = 0; argumentow < 20 && argv[argumentow] != NULL; argumentow++)
        snprintf(argumenty[argumentow], sizeof argumenty[0], "%s", argv[argumentow]);
    EXPECT(strcmp(program, PROGRAM) == 0 && uid == SESJA_UZYTKOWNIK && fd3 == -1);
    return 1234;
}

/* --- the test --- */
static int rura[2];

static int daj(const char *t) /* how many starts of the program it made */
{
    int przed = starty;
    EXPECT(write(rura[1], t, strlen(t)) == (ssize_t)strlen(t));
    apl_pliki_czytaj(rura[0]);
    return starty - przed;
}

static void adresy(void)
{
    static const char *const zle[] = {
        "", "file:///home/k1/Z%20K1/", "file:///home/k1/umowa.odt", "file:///etc/passwd", "/home/k1/Z K1/umowa.odt",
        "file:///home/k1/Z%20K1/../.config/x", "file:///home/k1/Z%20K1/a/b.odt", "file:///home/k1/Z%20K1/a b.odt",
        "file:///home/k1/Z%20K1/a%2", "file:///home/k1/Z%20K1/a%zz", "file:///home/k1/Z%20K1/a\tb", "--headless",
        "--convert-to=pdf", "vnd.sun.star.script:x", " file:///home/k1/Z%20K1/a.odt" };
    char dlugi[1000] = "file:///home/k1/Z%20K1/";
    EXPECT(apl_pliki_adres("file:///home/k1/Z%20K1/umowa.odt"));
    EXPECT(apl_pliki_adres("file:///home/k1/From%20K1/za%C5%BC%C3%B3%C5%82%C4%87%20(2).docx") == 0); /* the agent writes %28 */
    EXPECT(apl_pliki_adres("file:///home/k1/From%20K1/za%C5%BC%C3%B3%C5%82%C4%87%20%282%29.docx"));
    for (size_t i = 0; i < sizeof zle / sizeof zle[0]; i++)
        EXPECT(apl_pliki_adres(zle[i]) == 0);
    memset(dlugi + strlen(dlugi), 'a', 940);
    EXPECT(apl_pliki_adres(dlugi) == 0);
}

static void pora(int przegladarka)
{
    EXPECT(apl_pliki_za_ms(-1, 0, 0) > 0);        /* its first start: until its window… */
    EXPECT(apl_pliki_za_ms(-1, 0, 60000) > 0);    /* …also a slow one */
    EXPECT(apl_pliki_za_ms(-1, 0, 1000000) == 0); /* never a window: tried all the same */
    EXPECT(apl_pliki_za_ms(-1, 1, 100) > 0 && apl_pliki_za_ms(-1, 1, 100) <= 60000); /* started again: by time */
    EXPECT(apl_pliki_za_ms(-1, 1, 60000) == 0);
    if (przegladarka) /* a window that has just come up takes no keys yet */
        EXPECT(apl_pliki_za_ms(0, 0, 10) > 0 && apl_pliki_za_ms(100, 0, 10) < apl_pliki_za_ms(0, 0, 10));
    else
        EXPECT(apl_pliki_za_ms(0, 0, 10) == 0);
    EXPECT(apl_pliki_za_ms(60000, 0, 60010) == 0);
}

/* The session was opened for a file: its address becomes an argument of the program's first start. */
static void na_start(void)
{
    char *argv[APL_PLIKOW + 1] = { NULL };
    EXPECT(write(rura[1], "file:///etc/passwd\nfile:///home/k1/Z%20K1/a.pdf\nfile:///home/k1/Z%20K1/b.pdf\n", 77) == 77);
    EXPECT(apl_pliki_na_start(rura[0], argv) == 2 && argv[2] == NULL);
    EXPECT(strcmp(argv[0], "file:///home/k1/Z%20K1/a.pdf") == 0 && strcmp(argv[1], "file:///home/k1/Z%20K1/b.pdf") == 0);
    if (fork() == 0) { /* the agent: the file comes a while later */
        usleep(300000);
        _exit(write(rura[1], "file:///home/k1/Z%20K1/c.pdf\n", 29) != 29);
    }
    memset(argv, 0, sizeof argv);
    EXPECT(apl_pliki_na_start(rura[0], argv) == 1 && strcmp(argv[0], "file:///home/k1/Z%20K1/c.pdf") == 0);
    wait(NULL);
    memset(argv, 0, sizeof argv);
    EXPECT(apl_pliki_na_start(rura[0], argv) == 0 && argv[0] == NULL); /* it never came: the program starts without it */
    EXPECT(apl_pliki_na_start(-1, argv) == 0);
}

/* The browser: the addresses go on to the compositor as they came. */
static void do_kompozytora(void)
{
    char b[200] = "";
    int k = -1;
    EXPECT(daj("file:///home/k1/Z%20K1/a.pdf\n") == 0); /* no compositor: only said in the log */
    EXPECT(mkfifo(SESJA_OTWORZ, 0600) == 0 && (k = open(SESJA_OTWORZ, O_RDWR | O_NONBLOCK)) >= 0);
    EXPECT(daj("file:///home/k1/Z%20K1/a.pdf\nfile:///etc/passwd\nfile:///home/k1/Z%20K1/b.pdf\n") == 0);
    EXPECT(read(k, b, sizeof b - 1) == 58);
    EXPECT(strcmp(b, "file:///home/k1/Z%20K1/a.pdf\nfile:///home/k1/Z%20K1/b.pdf\n") == 0);
    close(k);
    unlink(SESJA_OTWORZ);
}

static void kolejka(void)
{
    char b[4000] = "";
    apl_pliki_program(PROGRAM, NULL);
    EXPECT(daj("file:///home/k1/Z%20K1/a.odt\n") == 1 && argumentow == 2);
    EXPECT(strcmp(argumenty[0], PROGRAM) == 0 && strcmp(argumenty[1], "file:///home/k1/Z%20K1/a.odt") == 0);
    EXPECT(daj("file:///home/k1/Z%20K1/b.od") == 0 && daj("t\nfile:///home/k1/Z%20K1/c.ods\n") == 1);
    EXPECT(argumentow == 3 && strcmp(argumenty[1], "file:///home/k1/Z%20K1/b.odt") == 0 &&
            strcmp(argumenty[2], "file:///home/k1/Z%20K1/c.ods") == 0);
    EXPECT(daj("--headless\n") == 0);
    EXPECT(daj("--headless\nfile:///home/k1/Z%20K1/a.odt\nfile:///etc/passwd\n") == 1 && argumentow == 2);
    for (int i = 0; i < 20; i++)
        snprintf(b + strlen(b), sizeof b - strlen(b), "file:///home/k1/Z%%20K1/%d.odt\n", i);
    EXPECT(daj(b) == 1 && argumentow == 17); /* 16 at once */
    memset(b, 'x', 1500);
    strcpy(b + 1500, "\n");
    EXPECT(daj(b) == 0); /* a line longer than any address, and the next one is good again */
    EXPECT(daj("file:///home/k1/Z%20K1/a.odt\n") == 1);
}

int main(void)
{
    EXPECT(pipe2(rura, O_NONBLOCK) == 0);
    adresy();
    pora(1);
    na_start();
    do_kompozytora();
    kolejka();
    pora(0);
    return K1_TEST_KONIEC("test_aplikacja_pliki");
}
