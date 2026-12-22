/* Host tests of a part of a window that scrolls (0.26.0, src/przybornik/k1_przewijane.c): the offset within the content —
 * the wheel in parts of a notch, both ends, content that got shorter; where the pointer is in the content; drawing
 * clipped to the part, nothing beside it while everything fits, the fades and the bar when it does not; the elements for
 * the screen's description at their place in the window. ASan/UBSan build. */
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_klient.h"
#include "k1_komunikat.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_opis.h"
#include "k1_opis_klient.h"
#include "k1_przewijane.h"
#include "k1_rysuj.h"
#include "k1_test_host.h"

#define SZER 200
#define WYS 160
#define TLO 0xff102030u
#define ZNAK 0xffffffffu

static uint32_t px[SZER * WYS];

static struct k1_obraz okno(void)
{
    for (size_t i = 0; i < SZER * WYS; i++)
        px[i] = TLO;
    return (struct k1_obraz){ px, SZER, WYS, SZER };
}

static void t_ruch(void)
{
    struct k1_przewijane p = { 0 };
    k1_przewijane_ustaw(&p, 20, 40, 100, 90, 80); /* everything fits: the wheel does nothing */
    EXPECT(k1_przewijane_maks(&p) == 0 && !k1_przewijane_ruch(&p, 5 * K1_PRZEWIN_ZABEK, 66) && p.przes == 0);
    k1_przewijane_ustaw(&p, 20, 40, 100, 90, 250);
    EXPECT(k1_przewijane_maks(&p) == 160);
    EXPECT(k1_przewijane_ruch(&p, K1_PRZEWIN_ZABEK, 66) && p.przes == 66);
    /* a touchpad: a notch in 120 parts moves as far as one notch, no part of a pixel lost */
    for (int i = 0; i < K1_PRZEWIN_ZABEK; i++)
        k1_przewijane_ruch(&p, 1, 66);
    EXPECT(p.przes == 132);
    EXPECT(k1_przewijane_ruch(&p, K1_PRZEWIN_MAKS, 66) && p.przes == 160);
    EXPECT(!k1_przewijane_ruch(&p, K1_PRZEWIN_ZABEK, 66) && p.przes == 160); /* the end: no redraw */
    k1_przewijane_ustaw(&p, 20, 40, 100, 90, 120); /* an application removed: the offset follows */
    EXPECT(p.przes == 30);
    EXPECT(k1_przewijane_ruch(&p, -K1_PRZEWIN_MAKS, 66) && p.przes == 0);
}

static void t_wskaznik(void)
{
    struct k1_przewijane p = { 0 };
    k1_przewijane_ustaw(&p, 20, 40, 100, 90, 250);
    k1_przewijane_ruch(&p, K1_PRZEWIN_ZABEK, 50);
    EXPECT(k1_przewijane_y(&p, 40) == 50 && k1_przewijane_y(&p, 129) == 139);
    EXPECT(k1_przewijane_y(&p, 39) == -1 && k1_przewijane_y(&p, 130) == -1); /* the title above, the line below */
}

/* The content — one white field over all of it and far beyond — drawn; how many pixels changed outside the part. */
static int poza(struct k1_przewijane *p, const struct k1_motyw *m, int *pasek)
{
    struct k1_obraz o = okno(), l = k1_przewijane_poczatek(&o, p);
    int n = 0;
    k1_prostokat(&l, 0, -p->przes - 50, SZER, p->tresc + 100, ZNAK);
    k1_przewijane_koniec(&o, m, p);
    *pasek = 0;
    for (int32_t y = 0; y < WYS; y++)
        for (int32_t x = 0; x < SZER; x++)
            if (y < p->y || y >= p->y + p->wys)
                n += px[y * SZER + x] != TLO;
            else if (x >= p->x + p->w)
                *pasek += px[y * SZER + x] != ZNAK;
    return n;
}

static void t_rysowanie(void)
{
    const struct k1_motyw *m = k1_motyw(0);
    struct k1_przewijane p = { 0 };
    int pasek;
    k1_przewijane_ustaw(&p, 20, 40, 100, 90, 90); /* it fits exactly: the content as drawn, no fade, no bar */
    EXPECT(poza(&p, m, &pasek) == 0 && pasek == 0);
    EXPECT(px[40 * SZER + 60] == ZNAK && px[129 * SZER + 60] == ZNAK && p.tlo == TLO);
    k1_przewijane_ustaw(&p, 20, 40, 100, 90, 250);
    EXPECT(poza(&p, m, &pasek) == 0 && pasek > 0);
    EXPECT(px[40 * SZER + 60] == ZNAK && px[129 * SZER + 60] == TLO); /* more only below: only that edge fades */
    EXPECT(px[129 * SZER + 150] == ZNAK); /* what is beside the part never fades */
    k1_przewijane_ruch(&p, K1_PRZEWIN_MAKS, 66);
    EXPECT(poza(&p, m, &pasek) == 0 && px[40 * SZER + 60] == TLO && px[129 * SZER + 60] == ZNAK);
}

/* The elements ekran gets for a surface whose middle scrolls: at their place in the window, cut to the part, the ones
 * hardly visible left out. */
static void t_opis(void)
{
    struct k1_powierzchnia pow = { .id = 1, .szer = SZER, .wys = WYS, .szer_px = SZER, .wys_px = WYS };
    struct k1_opis_el el[K1_OPIS_MAKS];
    uint8_t buf[sizeof(struct k1_opis_naglowek) + 4 * sizeof(struct k1_opis_el)];
    struct k1_klient k = { 0 };
    struct k1_komunikat m;
    int g[2], fd = -1, jeden = 1;
    EXPECT(socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, g) == 0);
    EXPECT(setsockopt(g[1], SOL_SOCKET, SO_PASSCRED, &jeden, sizeof jeden) == 0);
    k.fd = g[0];
    k1_opis_ustaw(1);
    k1_el_od_nowa(&pow, "Sklep");
    k1_el_widok(40, 90);
    k1_el(K1_EL_PRZYCISK, "Cały", 10, 20, 50, 30, 0);
    k1_el(K1_EL_PRZYCISK, "Pół nad", 10, -10, 50, 30, 0);  /* 20 of its 30 px show */
    k1_el(K1_EL_PRZYCISK, "Prawie nic", 10, 80, 50, 30, 0); /* 10 of 30: a click would miss it */
    k1_el(K1_EL_PRZYCISK, "Pod spodem", 10, 200, 50, 30, 0);
    k1_el_widok(0, 0);
    k1_el(K1_EL_PRZYCISK, "Poza częścią", 10, 135, 50, 20, 0);
    k1_opis_wyslij(&k, &pow);
    EXPECT(k1_odbierz_komunikat(g[1], getuid(), K1_KIER_DO_EKRANU, &m, &fd) == K1_ODB_JEST && m.typ == K1_KOM_OPIS);
    EXPECT(m.a == 4 && k1_memfd_czytaj(fd, buf, sizeof buf) == 0);
    EXPECT(k1_opis_sprawdz(buf, sizeof buf, K1_OPIS_OD_KLIENTA, SZER, WYS, el) == 4);
    EXPECT(strcmp(el[1].nazwa, "Cały") == 0 && el[1].y == 60 && el[1].h == 30);
    EXPECT(strcmp(el[2].nazwa, "Pół nad") == 0 && el[2].y == 40 && el[2].h == 20);
    EXPECT(strcmp(el[3].nazwa, "Poza częścią") == 0 && el[3].y == 135 && el[3].h == 20);
    k1_opis_usun(&pow);
    close(fd), close(g[0]), close(g[1]);
}

int main(void)
{
    t_ruch();
    t_wskaznik();
    t_rysowanie();
    t_opis();
    return K1_TEST_KONIEC("test_przewijane");
}
