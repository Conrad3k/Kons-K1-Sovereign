/* Host test: the start of a program with a window (k1_klient_start, 0.28.5). ekran greets it with the screen's size and
 * then sends the settings one by one: however slowly they come, the program starts only with all of them — in the user's
 * language and theme — and what ekran sends after them waits for the program's own loop. ASan/UBSan build. */
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "k1_czas.h"
#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_klient.h"
#include "k1_komunikat.h"
#include "k1_test_host.h"

static void wyslij(int fd, struct k1_komunikat m)
{
    if (k1_kanal_wyslij(fd, &m, sizeof m, -1) != 0)
        _exit(3);
}

static int32_t wartosc(int klucz)
{
    switch (klucz) {
    case K1_UST_MOTYW:
        return 1;
    case K1_UST_MYSZ:
        return 3;
    case K1_UST_JEZYK:
        return K1_JEZYK_ANGIELSKI;
    case K1_UST_GLADZIK:
        return K1_GLADZIK_DOMYSLNY;
    case K1_UST_STREFA_CZASU: /* the last key: the program waits for it */
        return 6;
    case K1_UST_SKALA_EKRANU:
    case K1_UST_SKALA_AUTO:
        return 100;
    default:
        return 0; /* a file type's 0 is refused by the client: a setting that does not come stops nothing */
    }
}

/* ekran: the size, then the settings with a pause after each `co`-th, then a window. */
static void ekran(int fd, int co)
{
    wyslij(fd, k1_komunikat_nowy(K1_KOM_WITAJ, 0, 1280, 800, K1_ROLA_POWLOKA, 0, 60));
    for (int i = 1; i <= K1_UST_MAKS; i++) {
        if (co > 0 && i % co == 0)
            poll(NULL, 0, 15); /* longer than one wait of the client */
        wyslij(fd, k1_komunikat_nowy(K1_KOM_USTAWIENIE, 0, i, wartosc(i), 0, 0, 0));
    }
    wyslij(fd, k1_komunikat_nowy(K1_KOM_OKNO, 7, K1_APL_ZEGAR, K1_OKNO_NOWE, 0, 0, 0));
    _exit(0);
}

static void t_start(int co)
{
    struct k1_klient k;
    struct k1_komunikat m;
    int p[2], stan = -1;
    pid_t pid;
    k1_jezyk_ustaw(K1_JEZYK_POLSKI);
    k1_strefa_czasu_ustaw(0);
    EXPECT(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, p) == 0);
    if ((pid = fork()) == 0) {
        close(p[0]);
        ekran(p[1], co);
    }
    close(p[1]);
    if (p[0] != K1_FD_EKRAN) {
        dup2(p[0], K1_FD_EKRAN);
        close(p[0]);
    }
    k1_klient_start(&k, "K1-TEST");
    EXPECT(k.szer_ekranu == 1280 && k.wys_ekranu == 800);
    EXPECT(k.ustawienia[K1_UST_MOTYW] == 1 && k.ustawienia[K1_UST_MYSZ] == 3);
    EXPECT(k.ustawienia[K1_UST_JEZYK] == K1_JEZYK_ANGIELSKI && k1_jezyk() == K1_JEZYK_ANGIELSKI);
    EXPECT(k.ustawienia[K1_UST_STREFA_CZASU] == 6 && k1_strefa_czasu() == 6);
    EXPECT(waitpid(pid, &stan, 0) == pid && stan == 0);
    EXPECT(k1_odbierz(&k, NULL, 0, &m) && m.typ == K1_KOM_OKNO && m.obiekt == 7); /* not lost at the start */
    close(K1_FD_EKRAN);
}

int main(void)
{
    t_start(0); /* everything at once */
    t_start(8);
    t_start(K1_UST_MAKS); /* only the last one is late */
    return K1_TEST_KONIEC("test_klient_start");
}
