/* K1 — host test: a zone's notification through its VMM and nadzorca (0.32.0, ADR 0128: src/strefa/pliki_powiad.c,
 * src/nadzorca/strefy_powiad.c) over real channels; the guest and gui are this test:
 *   1. a text of the guest comes to gui with the zone's number; the click and the end come back to the guest
 *   2. a bad text breaks the port in the VMM; told straight to nadzorca (a hostile VMM) it does not come to gui
 *   3. a zone without the permission, one that says too many, no gui: the guest hears "closed", gui nothing
 *   4. taken back: gui hears only of a number it has; an answer about a number of a zone that ended goes nowhere */
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_powiad.h"
#include "k1_test_host.h"
#include "k1_pliki_strefy.h"
#include "nadzorca.h"

#define Z K1_STREFA_OGOLNA

/* strefa/pliki.h, polaczenia.h — their names meet nadzorca's, so by hand */
#define FD_VMM 7 /* FD_NADZORCA of the VMM */
int powiad_ramka(const struct k1_ps_ramka *r);
void powiad_odp(const struct k1_komunikat *k);
void powiad_do_goscia(void);
void powiad_obsluz(void);
int pliki_polaczony(void);
size_t pliki_wolne(void);
int pliki_dopisz(const struct k1_ps_ramka *r);

int strefa_kanal[K1_STREFY_MAKS + 1], bateria_kanal = -1;
static int gui = -1;
static double teraz = 1000;
static struct k1_ps_ramka ramki[64];
static int n_ramek, wolne = 4096;

int __wrap_clock_gettime(clockid_t z, struct timespec *t);
int __wrap_clock_gettime(clockid_t z, struct timespec *t)
{
    (void)z;
    t->tv_sec = (time_t)teraz, t->tv_nsec = 0;
    return 0;
}

/* pliki.c, the guest's side of the port */
int pliki_polaczony(void) { return 1; }
size_t pliki_wolne(void) { return (size_t)wolne; }
int pliki_dopisz(const struct k1_ps_ramka *r)
{
    EXPECT(r->typ == K1_PS_POWIAD_ODP && n_ramek < 64);
    ramki[n_ramek++] = *r;
    return 0;
}

static int odbierz(int g, enum k1_kanal_kierunek kier, struct k1_komunikat *k, int *fd)
{
    struct k1_odebrane o;
    enum k1_kanal_wynik w = k1_kanal_odbierz(g, &o);
    *fd = o.fd;
    return w == K1_KANAL_KOMUNIKAT && k1_komunikat_sprawdz(o.dane, o.dlugosc, kier, k) == 0;
}

/* What the main loops do: the VMM's to nadzorca, nadzorca's to the VMM, the VMM's to the guest. */
static void obrot(void)
{
    struct k1_komunikat k;
    int fd;
    powiad_obsluz();
    while (odbierz(strefa_kanal[Z], K1_KIER_DO_NADZORCY, &k, &fd)) {
        EXPECT(k.typ == K1_KOM_STREFA_POWIAD && (fd >= 0) == (k.a > 0));
        strefa_powiad(Z, &k, fd);
        if (fd >= 0)
            close(fd);
    }
    while (odbierz(FD_VMM, K1_KIER_OD_NADZORCY, &k, &fd))
        powiad_odp(&k);
    powiad_do_goscia();
}

static int powiedz(uint32_t nr, const char *tytul, const char *tresc)
{
    static uint8_t b[K1_POWIAD_MAKS];
    struct k1_powiad p = { { 0 }, { 0 } };
    strcpy(p.tytul, tytul), strcpy(p.tresc, tresc);
    struct k1_ps_ramka r = { .typ = K1_PS_POWIAD, .nr = nr, .dane = b, .dl = (uint32_t)k1_powiad_zapisz(&p, b, sizeof b) };
    return powiad_ramka(&r);
}

/* gui has the message: this number, this title (NULL: taken back). */
static int gui_ma(uint32_t nr, const char *tytul)
{
    struct k1_komunikat k;
    struct k1_powiad p;
    uint8_t b[K1_POWIAD_MAKS];
    int fd, dobrze = odbierz(gui, K1_KIER_OD_NADZORCY, &k, &fd) && k.typ == K1_KOM_POWIADOMIENIE && k.obiekt == Z && k.a == (int32_t)nr;
    if (dobrze && tytul != NULL)
        dobrze = fd >= 0 && k1_memfd_czytaj(fd, b, (size_t)k.b) == 0 && k1_powiad_czytaj(b, (size_t)k.b, &p) == 0 &&
                 strcmp(p.tytul, tytul) == 0;
    else if (dobrze)
        dobrze = fd < 0 && k.b == 0;
    if (fd >= 0)
        close(fd);
    return dobrze;
}

static int gui_nic(void)
{
    struct k1_komunikat k;
    int fd;
    return !odbierz(gui, K1_KIER_OD_NADZORCY, &k, &fd);
}

static void od_gui(uint32_t nr, int co)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_POWIADOMIENIE_ODP, Z, (int32_t)nr, co, 0, 0, 0);
    strefa_powiad_odp(&k);
}

static int gosc_ma(uint32_t nr, uint32_t wynik)
{
    int dobrze = n_ramek > 0 && ramki[0].nr == nr && ramki[0].wynik == wynik;
    if (n_ramek > 0)
        memmove(&ramki[0], &ramki[1], (size_t)--n_ramek * sizeof ramki[0]);
    return dobrze;
}

static void droga(void)
{
    EXPECT(powiedz(1, "Nowa wiadomość", "Hej!") == 0 && powiedz(2, "Druga", "") == 0);
    obrot();
    EXPECT(gui_ma(1, "Nowa wiadomość") && gui_ma(2, "Druga") && gui_nic() && n_ramek == 0);
    od_gui(1, K1_POWIAD_KLIK), od_gui(2, K1_POWIAD_ZAMKNIETE);
    od_gui(1, K1_POWIAD_KLIK), od_gui(77, K1_POWIAD_KLIK); /* once, and only of a number that is there */
    obrot();
    EXPECT(gosc_ma(1, K1_POWIAD_KLIK) && gosc_ma(2, K1_POWIAD_ZAMKNIETE) && n_ramek == 0);
}

static void zly_tekst(void)
{
    static const uint8_t zly[] = "tytu\x1b[31m\0a";
    struct k1_ps_ramka r = { .typ = K1_PS_POWIAD, .nr = 3, .dane = zly, .dl = sizeof zly - 1 };
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POWIAD, 3, sizeof zly - 1, 0, 0, 0, 0);
    int fd = k1_memfd_z_danymi("t", zly, sizeof zly - 1);
    EXPECT(powiad_ramka(&r) == -1);
    r.dl = 0;
    EXPECT(powiad_ramka(&r) == -1);
    teraz += 100;
    strefa_powiad(Z, &k, fd); /* a VMM that lies */
    k.a += 1;                 /* and one that lies about the length */
    strefa_powiad(Z, &k, fd);
    strefa_powiad(Z, &k, -1);
    close(fd);
    obrot();
    EXPECT(gui_nic() && gosc_ma(3, K1_POWIAD_ZAMKNIETE) && gosc_ma(3, K1_POWIAD_ZAMKNIETE) && gosc_ma(3, K1_POWIAD_ZAMKNIETE));
}

static void odmowy(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POWIAD, 4, 3, 0, 0, 0, 0);
    int fd = k1_memfd_z_danymi("t", "a\0b", 3), n = 0, zostawione = bateria_kanal;
    teraz += 100;
    strefa_powiad(K1_STREFA_LIBREOFFICE, &k, fd); /* its row does not have it */
    close(fd);
    EXPECT(gui_nic());
    for (uint32_t i = 10; i < 30; i++) { /* a burst: eight, then one in two seconds */
        powiedz(i, "x", "");
        obrot();
    }
    while (!gui_nic())
        n++;
    EXPECT(n == 8 && n_ramek == 12 && ramki[0].nr == 18 && ramki[0].wynik == K1_POWIAD_ZAMKNIETE);
    n_ramek = 0;
    teraz += 4;
    for (uint32_t i = 30; i < 33; i++)
        powiedz(i, "x", "");
    obrot();
    EXPECT(gui_ma(30, "x") && gui_ma(31, "x") && gui_nic() && gosc_ma(32, K1_POWIAD_ZAMKNIETE));
    teraz += 100;
    for (uint32_t i = 40; i < 50; i++) /* more at once than the VMM keeps: the rest ends there */
        powiedz(i, "x", "");
    obrot();
    EXPECT(gosc_ma(48, K1_POWIAD_ZAMKNIETE) && gosc_ma(49, K1_POWIAD_ZAMKNIETE) && n_ramek == 0);
    while (!gui_nic())
        ;
    teraz += 100;
    bateria_kanal = -1;
    powiedz(50, "x", "");
    obrot();
    bateria_kanal = zostawione;
    EXPECT(gosc_ma(50, K1_POWIAD_ZAMKNIETE) && gui_nic());
}

static void wycofane(void)
{
    struct k1_ps_ramka r = { .typ = K1_PS_POWIAD_KONIEC, .nr = 60 };
    teraz += 100;
    powiedz(60, "x", "");
    EXPECT(powiad_ramka(&r) == 0);
    r.nr = 61; /* never said */
    EXPECT(powiad_ramka(&r) == 0);
    obrot();
    EXPECT(gui_ma(60, "x") && gui_ma(60, NULL) && gui_nic() && n_ramek == 0);
    powiedz(62, "x", "");
    obrot();
    EXPECT(gui_ma(62, "x"));
    wolne = 8; /* the guest does not read: the answer waits */
    od_gui(62, K1_POWIAD_KLIK);
    obrot();
    EXPECT(n_ramek == 0);
    wolne = 4096;
    obrot();
    EXPECT(gosc_ma(62, K1_POWIAD_KLIK));
    powiedz(63, "x", "");
    obrot();
    EXPECT(gui_ma(63, "x"));
    strefa_powiad_koniec(Z);
    od_gui(63, K1_POWIAD_KLIK);
    obrot();
    EXPECT(n_ramek == 0);
}

static int wpisy;
static void policz(const char *linia, size_t dl)
{
    (void)linia, (void)dl;
    wpisy++;
}

/* A hostile zone that says a thousand: one line in nadzorca's log, one more at the zone's end. */
static void zalew(void)
{
    struct k1_komunikat o, k = k1_komunikat_nowy(K1_KOM_STREFA_POWIAD, 70, 3, 0, 0, 0, 0);
    int fd;
    k1_log_kopia = policz;
    strefa_powiad_koniec(Z);
    wpisy = 0;
    for (int i = 0; i < 1000; i++) {
        strefa_powiad(Z, &k, -1); /* no text at all */
        while (odbierz(FD_VMM, K1_KIER_OD_NADZORCY, &o, &fd))
            EXPECT(o.typ == K1_KOM_STREFA_POWIAD_ODP && o.a == K1_POWIAD_ZAMKNIETE && fd < 0);
    }
    EXPECT(wpisy == 1 && gui_nic());
    strefa_powiad_koniec(Z);
    EXPECT(wpisy == 2);
    k1_log_kopia = NULL;
}

int main(void)
{
    int p[2], v[2];
    for (int i = 0; i <= K1_STREFY_MAKS; i++)
        strefa_kanal[i] = -1;
    EXPECT(k1_kanal_utworz(p) == 0 && k1_kanal_utworz(v) == 0);
    gui = dup2(p[1], 20), bateria_kanal = dup2(p[0], 21);
    strefa_kanal[Z] = dup2(v[0], 22);
    EXPECT(gui == 20 && bateria_kanal == 21 && strefa_kanal[Z] == 22 && dup2(v[1], FD_VMM) == FD_VMM);
    droga();
    zly_tekst();
    odmowy();
    wycofane();
    zalew();
    return K1_TEST_KONIEC("test_strefa_powiad");
}
