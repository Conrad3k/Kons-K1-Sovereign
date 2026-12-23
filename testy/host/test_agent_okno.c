/* K1 — host test of the agent's part of K1's window of files (0.28.5, ADR 0105; src/strefa/agent/okno.c with the real
 * foldery.c and odbior.c): what a program asks on the socket goes to K1 as OKNO, K1's answer comes back as a path, "a" or
 * "g"; the file the program writes into its place is told with K1's number, every time; the places of files K1 has go at
 * the end of the session, what a broken session left is visible in "Z K1" again.
 * NEGATIVE: a request without a name, an unknown one, one with no port to K1, a second one meanwhile — the program's own
 * window; an answer to a request that is over — nothing; another file in the place — a new file, not a version. */
#include <fcntl.h>
#include <ftw.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "agent.h"
#include "k1_test_host.h"

int vs = 0; /* "connected" */
static struct k1_ps_ramka wyslana;
static char nazwa_wyslanej[256];
static int n_wyslanych;
static struct {
    char nazwa[256];
    uint32_t dotyczy;
} gotowe[80];
static int n_gotowych;
static char korzen[80], gniazdo[100];

/* --- the rest of the agent --- */
int ramka(const struct k1_ps_ramka *r)
{
    wyslana = *r;
    snprintf(nazwa_wyslanej, sizeof nazwa_wyslanej, "%.*s", (int)r->nl, r->nazwa);
    n_wyslanych++;
    return 0;
}

void rozlacz(void)
{
    vs = -1;
    okno_rozlacz();
}

void plik_znany(int kat, const char *nazwa)
{
    (void)kat, (void)nazwa;
}

void plik_gotowy(int kat, const char *nazwa, int przeniesiony, uint32_t dotyczy)
{
    (void)kat, (void)przeniesiony;
    if (n_gotowych < 80) {
        snprintf(gotowe[n_gotowych].nazwa, sizeof gotowe[0].nazwa, "%s", nazwa);
        gotowe[n_gotowych].dotyczy = dotyczy;
    }
    n_gotowych++;
}

uint64_t teraz_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

void loguj(const char *fmt, ...)
{
    (void)fmt;
}

/* --- the test --- */
static void pompuj(void) /* what waits on the sockets and in the folders, the quiet while included */
{
    for (int i = 0; i < 3; i++) {
        struct pollfd p[2];
        okno_pollfd(p);
        if (poll(p, 2, 10) > 0)
            okno_zdarzenia(p);
    }
    foldery_zaraz();
}

static int program(const char *co, size_t n) /* the module of GTK in a program */
{
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    snprintf(a.sun_path, sizeof a.sun_path, "%s", gniazdo);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0 || send(fd, co, n, MSG_NOSIGNAL) != (ssize_t)n)
        perror("connect");
    pompuj();
    return fd;
}

static const char *odp(int fd) /* the answer it has; "" — none yet, "-" — the socket closed */
{
    static char b[OKNO_SCIEZKA_MAKS];
    ssize_t n = recv(fd, b, sizeof b - 1, MSG_DONTWAIT);
    if (n == 0)
        return "-";
    b[n > 0 ? n : 0] = '\0';
    return b;
}

static const char *s(const char *w)
{
    static char b[4][600];
    static int i;
    i = (i + 1) % 4;
    snprintf(b[i], sizeof b[i], "%s/%s", korzen, w);
    return b[i];
}

static void zapisz(const char *sciezka, const char *tresc)
{
    int fd = open(sciezka, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0 || write(fd, tresc, strlen(tresc)) < 0)
        perror(sciezka);
    if (fd >= 0)
        close(fd);
}

static void od_k1(int typ, uint32_t nr, uint32_t wynik, const char *nazwa)
{
    struct k1_ps_ramka r = { .typ = (uint8_t)typ, .nr = nr, .wynik = wynik, .nl = (uint8_t)strlen(nazwa) };
    memcpy(r.nazwa, nazwa, strlen(nazwa));
    okno_ramka(&r);
}

static void miejsce_i_zapis(void)
{
    char oczek[700], sciezka[700];
    int p = program("zPraca.odt", 10), p2;
    EXPECT(n_wyslanych == 1 && wyslana.typ == K1_PS_OKNO && wyslana.dodatek == K1_OKNO_ZAPISZ && wyslana.nr == 1);
    EXPECT(strcmp(nazwa_wyslanej, "Praca.odt") == 0 && odp(p)[0] == '\0');
    p2 = program("o", 1); /* a second window meanwhile: its own */
    EXPECT(strcmp(odp(p2), "g") == 0 && n_wyslanych == 1);
    close(p2);
    od_k1(K1_PS_OKNO_KONIEC, 9, K1_OKNO_ANULOWANE, ""); /* not this request */
    EXPECT(odp(p)[0] == '\0');
    od_k1(K1_PS_MIEJSCE, 41, 0, "Praca zaliczeniowa.odt");
    snprintf(oczek, sizeof oczek, "p%s/Z K1/.k1-m41/Praca zaliczeniowa.odt", korzen);
    snprintf(sciezka, sizeof sciezka, "%s", odp(p) + 0);
    EXPECT(strcmp(sciezka, oczek) == 0);
    EXPECT(strcmp(odp(p), "-") == 0);
    close(p);
    od_k1(K1_PS_MIEJSCE, 42, 0, "nikt.odt"); /* nobody waits: no place */
    EXPECT(access(s("Z K1/.k1-m42"), F_OK) != 0);

    zapisz(sciezka + 1, "pierwszy zapis");
    pompuj();
    EXPECT(n_gotowych == 1 && gotowe[0].dotyczy == 41 && strcmp(gotowe[0].nazwa, "Praca zaliczeniowa.odt") == 0);
    zapisz(s("Z K1/.k1-m41/lu1.tmp"), "drugi zapis"); /* as LibreOffice: beside, and renamed over it */
    rename(s("Z K1/.k1-m41/lu1.tmp"), sciezka + 1);
    zapisz(s("Z K1/.k1-m41/.~lock.Praca zaliczeniowa.odt#"), "x");
    pompuj();
    EXPECT(n_gotowych == 2 && gotowe[1].dotyczy == 41);
    zapisz(s("Z K1/.k1-m41/zupełnie inny.odt"), "x"); /* NEGATIVE: a new file, not a version of 41 */
    zapisz(s("Z K1/.k1-m41/Praca zaliczeniowa"), "x");
    pompuj();
    EXPECT(n_gotowych == 4 && gotowe[2].dotyczy == 0 && gotowe[3].dotyczy == 0);
}

static void odpowiedzi(void)
{
    int p = program("zRaport", 7);
    od_k1(K1_PS_MIEJSCE, 50, 0, "Raport"); /* the program adds an ending of its own */
    close(p);
    zapisz(s("Z K1/.k1-m50/Raport.docx"), "docx");
    n_gotowych = 0;
    pompuj();
    EXPECT(n_gotowych == 1 && gotowe[0].dotyczy == 50);

    p = program("o", 1);
    EXPECT(wyslana.dodatek == K1_OKNO_OTWORZ && wyslana.nl == 0);
    od_k1(K1_PS_OKNO_KONIEC, wyslana.nr, K1_OKNO_ANULOWANE, "");
    EXPECT(strcmp(odp(p), "a") == 0);
    close(p);
    p = program("o", 1);
    od_k1(K1_PS_OKNO_KONIEC, wyslana.nr, K1_OKNO_ODMOWA, "");
    EXPECT(strcmp(odp(p), "g") == 0);
    close(p);
}

/* A file picked to open comes as every file from K1 (odbior.c), its path to the program. */
static void otwarty(void)
{
    char oczek[700];
    struct k1_ps_ramka r = { .typ = K1_PS_PLIK, .nr = 60, .rozmiar = 4, .dodatek = K1_PS_TRYB_OKNO, .nl = 9 };
    struct k1_ps_ramka d = { .typ = K1_PS_BAJTY, .nr = 60, .dl = 4, .dane = (const uint8_t *)"dane" };
    int p = program("o", 1);
    memcpy(r.nazwa, "umowa.odt", 9);
    odbior_ramka(&r);
    EXPECT(odp(p)[0] == '\0');
    odbior_ramka(&d);
    snprintf(oczek, sizeof oczek, "p%s/Z K1/umowa.odt", korzen);
    EXPECT(strcmp(odp(p), oczek) == 0 && access(oczek + 1, F_OK) == 0);
    EXPECT(odbior_dotyczy("umowa.odt", 1) == 60);
    close(p);
    r.nr = d.nr = 61;
    odbior_ramka(&r), odbior_ramka(&d); /* nobody asked any more; the same file again: the copy it has (0.28.7) */
    EXPECT(access(s("Z K1/umowa (2).odt"), F_OK) != 0 && odbior_dotyczy("umowa.odt", 1) == 61);
    r.nr = d.nr = 62;
    d.dane = (const uint8_t *)"inne";
    odbior_ramka(&r), odbior_ramka(&d); /* another file of that name */
    EXPECT(access(s("Z K1/umowa (2).odt"), F_OK) == 0 && odbior_dotyczy("umowa (2).odt", 1) == 62);
    r.nr = d.nr = 63;
    odbior_ramka(&r), odbior_ramka(&d);
    EXPECT(access(s("Z K1/umowa (3).odt"), F_OK) != 0 && odbior_dotyczy("umowa (2).odt", 1) == 63);
    zapisz(s("Z K1/umowa.odt"), "zmie"); /* the program changed its copy: the original comes beside it */
    r.nr = d.nr = 64;
    d.dane = (const uint8_t *)"dane";
    odbior_ramka(&r), odbior_ramka(&d);
    EXPECT(access(s("Z K1/umowa (3).odt"), F_OK) == 0 && odbior_dotyczy("umowa.odt", 1) == 61);
}

static void zle_prosby(void)
{
    char dluga[400];
    int n = n_wyslanych, p = program("z", 1);
    EXPECT(strcmp(odp(p), "g") == 0); /* no name */
    close(p);
    p = program("x", 1);
    EXPECT(strcmp(odp(p), "g") == 0);
    close(p);
    memset(dluga, 'a', sizeof dluga);
    dluga[0] = 'z';
    p = program(dluga, sizeof dluga); /* longer than a name: cut to one */
    EXPECT(n_wyslanych == n + 1 && wyslana.nl == K1_PS_NAZWA_MAKS);
    close(p); /* the program gave up: K1's answer finds nobody */
    pompuj();
    od_k1(K1_PS_MIEJSCE, 70, 0, "aaa");
    EXPECT(access(s("Z K1/.k1-m70"), F_OK) != 0);
    p = program("o", 1);
    od_k1(K1_PS_MIEJSCE, 71, 0, "../poza"); /* K1 never says this: no folder, the own window */
    EXPECT(strcmp(odp(p), "g") == 0);
    close(p);
    p = program("o", 1);
    rozlacz(); /* the port went while K1's window was open */
    EXPECT(strcmp(odp(p), "g") == 0);
    close(p);
    n = n_wyslanych;
    p = program("o", 1);
    EXPECT(strcmp(odp(p), "g") == 0 && n_wyslanych == n);
    close(p);
    vs = 0;
}

static void duzo_miejsc(void)
{
    char b[64], n[32];
    n_gotowych = 0;
    for (uint32_t i = 100; i < 100 + AGENT_MIEJSC + 1; i++) {
        int p = program("zx", 2);
        snprintf(n, sizeof n, "p%u.txt", i);
        od_k1(K1_PS_MIEJSCE, i, 0, n);
        close(p);
    }
    foldery_czytaj();
    for (uint32_t i = 100; i < 100 + AGENT_MIEJSC + 1; i++) {
        snprintf(b, sizeof b, "Z K1/.k1-m%u/p%u.txt", i, i);
        zapisz(s(b), "x");
        pompuj();
    }
    EXPECT(n_gotowych == AGENT_MIEJSC && gotowe[0].dotyczy == 101); /* the oldest place is watched no more */
}

static int usun(const char *w, const struct stat *st, int typ, struct FTW *f)
{
    (void)st, (void)typ, (void)f;
    return remove(w);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    struct sockaddr_un a = { .sun_family = AF_UNIX };
    int g = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    snprintf(korzen, sizeof korzen, "%s/k1-okno-XXXXXX", tmp != NULL && strlen(tmp) < 60 ? tmp : "/tmp");
    if (mkdtemp(korzen) == NULL)
        return 1;
    snprintf(gniazdo, sizeof gniazdo, "%s/g", korzen);
    snprintf(a.sun_path, sizeof a.sun_path, "%s", gniazdo);
    mkdir(s("Pobrane"), 0755), mkdir(s("Z K1"), 0755);
    /* what a session that broke left in a place: a file the user should see, a lock, a page's pictures */
    mkdir(s("Z K1/.k1-m7"), 0700), mkdir(s("Z K1/.k1-m7/strona_pliki"), 0700);
    zapisz(s("Z K1/.k1-m7/zostal.odt"), "x"), zapisz(s("Z K1/.k1-m7/.~lock.zostal.odt#"), "x");
    zapisz(s("Z K1/.k1-m7/strona_pliki/a.png"), "x"), zapisz(s("Z K1/zostal.odt"), "starszy");
    if (bind(g, (struct sockaddr *)&a, sizeof a) != 0 || listen(g, 4) != 0)
        return 1;
    EXPECT(odbior_start(s("Z K1"), s("fifo"), NULL) == 0);
    { /* the paths live as long as the agent (argv) */
        static char pob[600], zk[600];
        snprintf(pob, sizeof pob, "%s", s("Pobrane")), snprintf(zk, sizeof zk, "%s", s("Z K1"));
        odbior_start(zk, "/nie/ma", NULL);
        okno_start(zk, g);
        EXPECT(foldery_start(pob, zk) == 0);
    }
    EXPECT(access(s("Z K1/zostal (2).odt"), F_OK) == 0 && access(s("Z K1/strona_pliki/a.png"), F_OK) == 0);
    EXPECT(access(s("Z K1/.k1-m7"), F_OK) != 0);

    miejsce_i_zapis();
    odpowiedzi();
    otwarty();
    zle_prosby();

    /* the end of the session: a place whose file K1 has goes, one whose file K1 has not stays */
    okno_zapisany(41, 1);
    okno_zapisany(50, 1), okno_zapisany(50, 0);
    okno_zapisany(999, 1);
    okno_sprzatnij();
    EXPECT(access(s("Z K1/.k1-m41"), F_OK) != 0 && access(s("Z K1/.k1-m50/Raport.docx"), F_OK) == 0);
    EXPECT(access(s("Z K1/umowa.odt"), F_OK) == 0);
    duzo_miejsc();
    odbior_zapisany(63, 0); /* its last change is not in K1 */
    odbior_sprzatnij();     /* the end of every session: the copies K1 has go */
    EXPECT(access(s("Z K1/umowa.odt"), F_OK) != 0 && access(s("Z K1/umowa (3).odt"), F_OK) != 0);
    EXPECT(access(s("Z K1/umowa (2).odt"), F_OK) == 0);
    EXPECT(access(s("Z K1/zostal (2).odt"), F_OK) == 0); /* not a copy K1 gave in this session */
    nftw(korzen, usun, 16, FTW_DEPTH | FTW_PHYS);
    return K1_TEST_KONIEC("test_agent_okno");
}
