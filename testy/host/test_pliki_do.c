/* K1 — files from K1 to a zone (src/strefa/pliki_do.c): frame ordering on the files port, especially drag-and-drop
 * where STREFA_DO_PLIK (from nadzorca) can arrive before UPUSC_STREFA (from ekran). K1_PS_PLIK with tryb UPUSC must
 * never be emitted before its K1_PS_UPUSC frame, while normal Send/Open files are unaffected. */
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_pliki_strefy.h"
#include "k1_test_host.h"
#include "pliki.h"
#include "strefa.h"

struct maszyna mz;

static struct k1_ps_ramka ramki[32];
static unsigned n_ramek;
static int polaczony = 1;
static int pelny_bufor;
static unsigned n_odp;
static struct k1_komunikat odp[16];

void obudz(void) {}
void okno_plik(void) {} /* 0.28.5: pliki_okno.c */

void k1_log(const char *tag, const char *fmt, ...)
{
    (void)tag, (void)fmt;
}

int k1_kanal_wyslij(int gniazdo, const void *buf, size_t len, int fd_przekaz)
{
    (void)gniazdo, (void)fd_przekaz;
    if (len == sizeof odp[0] && n_odp < sizeof odp / sizeof odp[0])
        memcpy(&odp[n_odp++], buf, len);
    return 0;
}

int pliki_polaczony(void)
{
    return polaczony;
}

size_t pliki_wolne(void)
{
    return pelny_bufor ? 0 : K1_PS_RAMKA_MAKS + 512;
}

int pliki_dopisz(const struct k1_ps_ramka *r)
{
    if (!polaczony || pelny_bufor || n_ramek >= sizeof ramki / sizeof ramki[0])
        return -1;
    ramki[n_ramek++] = *r;
    return 0;
}

static void plik_od_nadzorcy(uint32_t nr, const char *nazwa, uint64_t rozmiar, int tryb)
{
    int fd = k1_memfd_z_danymi("k1-nazwa-test", nazwa, strlen(nazwa));
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_DO_PLIK, nr, k1_kom_niskie(rozmiar), k1_kom_wysokie(rozmiar),
                                              (int32_t)strlen(nazwa), tryb, 0);
    EXPECT(fd >= 0);
    pliki_do_plik(&k, fd);
    if (fd >= 0)
        close(fd);
}

static void zakoncz_plik(uint32_t nr)
{
    pliki_do_odebrany(nr, 0);
    pliki_do_obsluz();
}

static void wyczysc_zapis(void)
{
    n_ramek = 0;
    n_odp = 0;
    pelny_bufor = 0;
    polaczony = 1;
}

/* Core race: STREFA_DO_PLIK(UPUSC) arrives before UPUSC_STREFA — nothing goes out until UPUSC_STREFA arrives,
 * and then UPUSC strictly precedes PLIK. */
static void t_plik_przed_upuszczeniem(void)
{
    wyczysc_zapis();
    plik_od_nadzorcy(1, "notatka.txt", 0, K1_PS_TRYB_UPUSC);
    pliki_do_dalej();
    EXPECT(n_ramek == 0);

    pliki_do_upusc(120, 240, 1);
    pliki_do_dalej();
    EXPECT(n_ramek == 2);
    EXPECT(ramki[0].typ == K1_PS_UPUSC && ramki[0].nr == 1 && ramki[0].x == 120 && ramki[0].y == 240);
    EXPECT(ramki[1].typ == K1_PS_PLIK && ramki[1].nr == 1 && ramki[1].dodatek == K1_PS_TRYB_UPUSC);
    zakoncz_plik(1);
}

/* Multi-file drop: one UPUSC covers N dropped files, then the next drop requires its own UPUSC. */
static void t_wiele_plikow(void)
{
    wyczysc_zapis();
    plik_od_nadzorcy(2, "pierwszy.txt", 0, K1_PS_TRYB_UPUSC);
    pliki_do_dalej();
    EXPECT(n_ramek == 0);

    pliki_do_upusc(50, 60, 2);
    pliki_do_dalej();
    EXPECT(n_ramek == 2);
    EXPECT(ramki[0].typ == K1_PS_UPUSC && ramki[0].nr == 2);
    EXPECT(ramki[1].typ == K1_PS_PLIK && ramki[1].nr == 2);
    zakoncz_plik(2);

    plik_od_nadzorcy(3, "drugi.txt", 0, K1_PS_TRYB_UPUSC);
    pliki_do_dalej();
    EXPECT(n_ramek == 3);
    EXPECT(ramki[2].typ == K1_PS_PLIK && ramki[2].nr == 3 && ramki[2].dodatek == K1_PS_TRYB_UPUSC);
    zakoncz_plik(3);

    /* Third dropped file belongs to a new drop whose UPUSC has not arrived yet: must wait again. */
    plik_od_nadzorcy(4, "trzeci.txt", 0, K1_PS_TRYB_UPUSC);
    pliki_do_dalej();
    EXPECT(n_ramek == 3);

    pliki_do_upusc(70, 80, 1);
    pliki_do_dalej();
    EXPECT(n_ramek == 5);
    EXPECT(ramki[3].typ == K1_PS_UPUSC && ramki[3].nr == 1 && ramki[3].x == 70 && ramki[3].y == 80);
    EXPECT(ramki[4].typ == K1_PS_PLIK && ramki[4].nr == 4);
    zakoncz_plik(4);
}

/* Normal Send / Open files never wait for UPUSC; an UPUSC arriving mid-file waits until the file ends. */
static void t_zwykly_i_w_trakcie(void)
{
    wyczysc_zapis();
    plik_od_nadzorcy(5, "wyslany.txt", 0, K1_PS_TRYB_WYSLIJ);
    pliki_do_dalej();
    EXPECT(n_ramek == 1);
    EXPECT(ramki[0].typ == K1_PS_PLIK && ramki[0].nr == 5 && ramki[0].dodatek == K1_PS_TRYB_WYSLIJ);

    /* Drop arrives while file 5 is still waiting for ODEBRANY: UPUSC must wait until file 5 finishes. */
    pliki_do_upusc(33, 44, 1);
    pliki_do_dalej();
    EXPECT(n_ramek == 1);

    zakoncz_plik(5);
    pliki_do_dalej();
    EXPECT(n_ramek == 2);
    EXPECT(ramki[1].typ == K1_PS_UPUSC && ramki[1].nr == 1 && ramki[1].x == 33 && ramki[1].y == 44);

    plik_od_nadzorcy(6, "upuszczony.txt", 0, K1_PS_TRYB_UPUSC);
    pliki_do_dalej();
    EXPECT(n_ramek == 3);
    EXPECT(ramki[2].typ == K1_PS_PLIK && ramki[2].nr == 6);
    zakoncz_plik(6);
}

/* Disconnect clears pending drop allowance; full output buffer never lets PLIK overtake UPUSC. */
static void t_rozlaczenie_i_bufor(void)
{
    wyczysc_zapis();
    pliki_do_upusc(10, 20, 2);
    pliki_do_dalej();
    EXPECT(n_ramek == 1 && ramki[0].typ == K1_PS_UPUSC);

    pliki_do_rozlacz();
    plik_od_nadzorcy(7, "po_rozlaczeniu.txt", 0, K1_PS_TRYB_UPUSC);
    pliki_do_dalej();
    EXPECT(n_ramek == 1);

    pelny_bufor = 1;
    pliki_do_upusc(11, 22, 1);
    pliki_do_dalej();
    EXPECT(n_ramek == 1);

    pelny_bufor = 0;
    pliki_do_dalej();
    EXPECT(n_ramek == 3);
    EXPECT(ramki[1].typ == K1_PS_UPUSC && ramki[1].x == 11 && ramki[1].y == 22);
    EXPECT(ramki[2].typ == K1_PS_PLIK && ramki[2].nr == 7);
    zakoncz_plik(7);
}

int main(void)
{
    t_plik_przed_upuszczeniem();
    t_wiele_plikow();
    t_zwykly_i_w_trakcie();
    t_rozlaczenie_i_bufor();
    return K1_TEST_KONIEC("test_pliki_do");
}
