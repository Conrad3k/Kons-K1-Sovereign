/* K1 — host test: the files on their way to the zones (src/nadzorca/strefy_do.c; 0.28.8). The queue alone, over real
 * channels to a VMM and to skarbiec that this test plays; the zones, their windows and the time are its variables:
 *   1. a file to a zone that runs: its window comes to the front, DO_PLIK, a piece on each DALEJ, GOTOWE; the next one waits
 *   2. a closed zone is opened, its file goes when its VMM is there
 *   3. a zone that never starts: files for the others go at once, its own is given up after a minute — before 0.28.8 it
 *      stopped every file of K1 until the next start
 *   4. a zone that is closing gets nothing: it opens again, and the file goes to the new machine
 *   5. a machine that ends by itself under a file: opened again for it, once; closed by the user: the file ends with it
 *   6. the same file to two zones, skarbiec that refuses, skarbiec that is gone: no file waits for ever
 *   7. a file of a USB stick (0.30.0, ADR 0116): its content comes from the stick's czytnik; the stick pulled out under it */
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "k1_memfd.h"
#include "k1_test_host.h"
#include "nadzorca.h"

#define Z1 K1_STREFA_OGOLNA
#define Z2 K1_STREFA_LIBREOFFICE

/* ---- what strefy_do.c finds around it ---- */
int strefa_kanal[K1_STREFY_MAKS + 1], bateria_kanal = -1;
int gui_kanal_uid = K1_UID_GUI;
static double teraz = 1000;
static int vmm[K1_STREFY_MAKS + 1], gui, skarb = -1;             /* the test's ends of the channels */
static int dziala[K1_STREFY_MAKS + 1], uruchomien[K1_STREFY_MAKS + 1], rusza = 1; /* rusza 0: a zone that does not start */
static int32_t zamykane;

int __wrap_clock_gettime(clockid_t z, struct timespec *t);
int __wrap_clock_gettime(clockid_t z, struct timespec *t)
{
    (void)z;
    t->tv_sec = (time_t)teraz, t->tv_nsec = 0;
    return 0;
}

int kanal_do_skarbca(int wlasciciel, int uid)
{
    int p[2];
    (void)uid;
    EXPECT(wlasciciel == K1_WL_DO_STREF && k1_kanal_utworz(p) == 0);
    skarb = p[1];
    return p[0];
}

enum k1_odbior_wynik k1_odbierz_komunikat(int g, uid_t uid, enum k1_kanal_kierunek kier, struct k1_komunikat *k, int *fd)
{
    struct k1_odebrane o; /* without the check of the sender: here everyone is this process (test_odbior has it) */
    (void)uid;
    enum k1_kanal_wynik w = k1_kanal_odbierz(g, &o);
    *fd = o.fd;
    if (w != K1_KANAL_KOMUNIKAT)
        return w == K1_KANAL_PUSTO ? K1_ODB_PUSTO : K1_ODB_KONIEC;
    return k1_komunikat_sprawdz(o.dane, o.dlugosc, kier, k) == 0 ? K1_ODB_JEST : K1_ODB_ODRZUCONY;
}

static void vmm_start(int z)
{
    int p[2];
    EXPECT(k1_kanal_utworz(p) == 0);
    strefa_kanal[z] = p[0], vmm[z] = p[1], dziala[z] = 1;
}

static void vmm_koniec(int z) /* the channel closes first, nadzorca reaps the process in a later turn of its loop */
{
    close(strefa_kanal[z]);
    close(vmm[z]);
    strefa_kanal[z] = vmm[z] = -1;
    strefa_do_koniec(z);
    dziala[z] = 0;
    zamykane &= ~(1 << (z - 1));
}

void strefa_uruchom(int nr, int tryb, int z_testu)
{
    EXPECT(tryb == 0 && z_testu == 0);
    uruchomien[nr]++;
    if (rusza && !dziala[nr])
        vmm_start(nr);
}

int32_t strefy_zamykane(void) { return zamykane; }
int strefa_otwarta(int nr) { return dziala[nr]; }
uint32_t strefa_okno_wybrane(int strefa, int rodzaj) { (void)strefa, (void)rodzaj; return 0; }
void strefa_okno_miejsce(uint32_t nr, const struct powiazanie *p) { (void)nr, (void)p; }
void strefa_okno_koniec(int strefa) { (void)strefa; }
void strefa_powiad_koniec(int strefa) { (void)strefa; }
void strefy_okno_okresowe(void) { }
int pen_tresc[K1_PENDRIVE_MAKS + 1] = { [0 ... K1_PENDRIVE_MAKS] = -1 }; /* pendrive.c: the channel to a stick's czytnik */
static int czytnik = -1, jest_pendrive;                                    /* …the test's end of it */
int pendrive_kanal(int nr)
{
    int p[2];
    if (nr == 2 && jest_pendrive && pen_tresc[nr] < 0 && k1_kanal_utworz(p) == 0)
        pen_tresc[nr] = p[0], czytnik = p[1];
    return pen_tresc[nr];
}
void pendrive_koniec(int nr)
{
    jest_pendrive = 0;
    close(pen_tresc[nr]);
    pen_tresc[nr] = -1;
    strefa_do_bez_pendrive(nr);
}
void pobranie_wynik_skarbca(const struct k1_komunikat *k) { (void)k; }
void pobranie_skarb_koniec(void) { }

/* ---- the user, the VMM, skarbiec ---- */

static struct k1_komunikat przyszlo(int kanal, enum k1_kanal_kierunek kier) /* typ 0: nothing */
{
    struct k1_odebrane o;
    struct k1_komunikat k;
    memset(&k, 0, sizeof k);
    if (kanal < 0)
        return k;
    if (k1_kanal_odbierz(kanal, &o) == K1_KANAL_KOMUNIKAT)
        EXPECT(k1_komunikat_sprawdz(o.dane, o.dlugosc, kier, &k) == 0);
    if (o.fd >= 0)
        close(o.fd);
    return k;
}

static struct k1_komunikat u_vmm(int z)
{
    return przyszlo(vmm[z], K1_KIER_OD_NADZORCY);
}

static void daj(int z, uint32_t id, uint32_t bajtow, int tryb) /* the user gives zone z a file */
{
    struct k1_dok_wpis w = { .id = id, .rodzic = K1_FOLDER_DOKUMENTY, .generacja = 1, .rodzaj = K1_DOK_PLIK, .typ = K1_TYP_PDF,
                             .pochodzenie = K1_POCH_K1, .tworca = K1_PROFIL_PLIKI, .rozmiar = bajtow, .utworzono = 1,
                             .zmieniono = 1, .nazwa = "raport.pdf" };
    uint8_t b[K1_DOK_WPIS_BAJTY];
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_DO_STREFY, id, z, tryb, 0, 0, 0);
    int fd;
    k1_dok_wpis_zapisz(&w, b);
    fd = k1_memfd_z_danymi("t", b, sizeof b);
    strefa_do(&k, fd);
    close(fd);
}

static void odp(int z, uint32_t nr, int co)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_DO_ODP, nr, co, 0, 0, 0, 0);
    strefa_do_odp(z, &k);
}

static void tresc(uint32_t id, uint32_t kawalek, uint32_t bajtow) /* skarbiec's answer; bajtow 0: it refuses */
{
    uint8_t d[8] = { 0 };
    int fd = bajtow > 0 ? k1_memfd_z_danymi("t", d, sizeof d) : -1;
    struct k1_komunikat k = bajtow > 0 ? k1_komunikat_nowy(K1_KOM_DOK_TRESC, id, (int32_t)bajtow, (int32_t)kawalek, (int32_t)bajtow, 0, 0)
                                       : k1_komunikat_nowy(K1_KOM_DOK_WYNIK, id, K1_KOM_DOK_CZYTAJ, K1_DOK_BLAD_BRAK, 0, 0, 0);
    EXPECT(k1_kanal_wyslij(skarb, &k, sizeof k, fd) == 0);
    if (fd >= 0)
        close(fd);
    obsluz_do_skarb();
}

/* The whole way of the file whose turn it is in zone z: 1 when it came. */
static int caly(int z, uint32_t id, uint32_t bajtow)
{
    struct k1_komunikat k = u_vmm(z), c;
    uint32_t nr = k.obiekt;
    if (k.typ != K1_KOM_STREFA_DO_PLIK || k.a != (int32_t)bajtow)
        return 0;
    odp(z, nr, K1_PLIK_DALEJ);
    c = przyszlo(skarb, K1_KIER_DO_SKARBCA);
    if (c.typ != K1_KOM_DOK_CZYTAJ || c.obiekt != id)
        return 0;
    tresc(id, 0, bajtow);
    k = u_vmm(z);
    if (k.typ != K1_KOM_STREFA_DO_KAWALEK || k.obiekt != nr)
        return 0;
    odp(z, nr, K1_PLIK_GOTOWE);
    return 1;
}

static void dziala_i_nie_rusza(void)
{
    struct k1_komunikat k;
    vmm_start(Z1);
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    k = przyszlo(gui, K1_KIER_OD_NADZORCY);
    EXPECT(k.typ == K1_KOM_STREFA_POKAZ && k.obiekt == Z1 && uruchomien[Z1] == 0);
    daj(Z1, 101, 6000, 0); /* "Wyślij do…": the copy only, its window stays where it is */
    EXPECT(przyszlo(gui, K1_KIER_OD_NADZORCY).typ == 0 && strefa_do_czeka(Z1));
    EXPECT(caly(Z1, 100, 5000));
    EXPECT(caly(Z1, 101, 6000) && u_vmm(Z1).typ == 0 && !strefa_do_czeka(Z1));
    vmm_koniec(Z1);
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ); /* closed: opened for it (its VMM is there at once here) */
    EXPECT(uruchomien[Z1] == 1 && caly(Z1, 100, 5000));
    /* Z2 does not start (its image is missing, no memory): Z1 goes on, also with the file asked for later */
    rusza = 0;
    daj(Z2, 102, 700, K1_PS_TRYB_OTWORZ);
    daj(Z1, 103, 800, K1_PS_TRYB_OTWORZ);
    EXPECT(uruchomien[Z2] == 1 && caly(Z1, 103, 800));
    strefy_do_okresowe();
    teraz += 59;
    strefy_do_okresowe();
    EXPECT(strefa_do_czeka(Z2));
    teraz += 2;
    strefy_do_okresowe();
    EXPECT(!strefa_do_czeka(Z2) && uruchomien[Z2] == 1);
    daj(Z2, 102, 700, K1_PS_TRYB_OTWORZ); /* the user closed another session and it starts now ("Mało pamięci" opens it) */
    strefy_do_okresowe();
    teraz += 40;
    rusza = 1;
    strefa_uruchom(Z2, 0, 0);
    strefy_do_okresowe();
    EXPECT(caly(Z2, 102, 700));
}

static void zamykana_i_padla(void)
{
    struct k1_komunikat k;
    int ile = uruchomien[Z1];
    zamykane = 1 << (Z1 - 1); /* its window is gone, the machine still ends */
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    strefy_do_okresowe();
    EXPECT(u_vmm(Z1).typ == 0 && uruchomien[Z1] == ile + 1); /* asked for: it opens when the old one ended (strefy_zamyk.c) */
    vmm_koniec(Z1);
    vmm_start(Z1);
    strefy_do_okresowe();
    EXPECT(caly(Z1, 100, 5000));
    /* it ends by itself with the file on its way: opened again for it, once */
    ile = uruchomien[Z1];
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    EXPECT(u_vmm(Z1).typ == K1_KOM_STREFA_DO_PLIK);
    vmm_koniec(Z1);
    strefy_do_okresowe();
    EXPECT(uruchomien[Z1] == ile + 1);
    k = u_vmm(Z1);
    EXPECT(k.typ == K1_KOM_STREFA_DO_PLIK && k.d == K1_PS_TRYB_OTWORZ);
    vmm_koniec(Z1);
    strefy_do_okresowe();
    EXPECT(uruchomien[Z1] == ile + 1 && !strefa_do_czeka(Z1));
    /* the user closed it with the file on its way: nothing opens by itself */
    vmm_start(Z1);
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    EXPECT(u_vmm(Z1).typ == K1_KOM_STREFA_DO_PLIK);
    zamykane = 1 << (Z1 - 1);
    vmm_koniec(Z1);
    strefy_do_okresowe();
    EXPECT(uruchomien[Z1] == ile + 1 && !strefa_do_czeka(Z1));
}

static void dwie_strefy_i_skarbiec(void)
{
    uint32_t a, b;
    vmm_start(Z1);
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    daj(Z2, 100, 5000, K1_PS_TRYB_OTWORZ);
    a = u_vmm(Z1).obiekt, b = u_vmm(Z2).obiekt;
    EXPECT(a != 0 && b != 0 && a != b);
    odp(Z1, a, K1_PLIK_DALEJ);
    odp(Z2, b, K1_PLIK_DALEJ);
    EXPECT(przyszlo(skarb, K1_KIER_DO_SKARBCA).typ == K1_KOM_DOK_CZYTAJ && przyszlo(skarb, K1_KIER_DO_SKARBCA).typ == K1_KOM_DOK_CZYTAJ);
    tresc(100, 0, 5000);
    tresc(100, 0, 5000);
    EXPECT(u_vmm(Z1).typ == K1_KOM_STREFA_DO_KAWALEK && u_vmm(Z2).typ == K1_KOM_STREFA_DO_KAWALEK);
    odp(Z1, b, K1_PLIK_GOTOWE); /* NEGATIVE: the number of another zone's file */
    EXPECT(strefa_do_czeka(Z1) && strefa_do_czeka(Z2));
    odp(Z1, a, K1_PLIK_GOTOWE);
    odp(Z2, b, K1_PLIK_GOTOWE);
    EXPECT(!strefa_do_czeka(Z1) && !strefa_do_czeka(Z2));
    /* deleted meanwhile; then skarbiec ends: the next file goes all the same */
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    odp(Z1, u_vmm(Z1).obiekt, K1_PLIK_DALEJ);
    EXPECT(przyszlo(skarb, K1_KIER_DO_SKARBCA).typ == K1_KOM_DOK_CZYTAJ);
    tresc(100, 0, 0);
    EXPECT(!strefa_do_czeka(Z1));
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    odp(Z1, u_vmm(Z1).obiekt, K1_PLIK_DALEJ);
    close(skarb);
    obsluz_do_skarb();
    EXPECT(!strefa_do_czeka(Z1) && do_skarb == -1);
    daj(Z1, 100, 5000, K1_PS_TRYB_OTWORZ);
    EXPECT(caly(Z1, 100, 5000));
}

static void z_pendrive(void)
{
    const struct k1_dok_wpis w = { .id = 107, .rodzic = K1_FOLDER_POBRANE, .generacja = 1, .rodzaj = K1_DOK_PLIK, .typ = K1_TYP_PDF,
                                   .pochodzenie = K1_POCH_PENDRIVE, .tworca = K1_PROFIL_PLIKI, .rozmiar = 8, .nazwa = "umowa.pdf" };
    const uint8_t d[8] = { 0 };
    struct k1_komunikat k;
    int fd;
    strefa_do_z_pendrive(Z1, 2, K1_PS_TRYB_WYSLIJ, &w); /* NEGATIVE: no such stick */
    EXPECT(!strefa_do_czeka(Z1) && u_vmm(Z1).typ == 0);
    jest_pendrive = 1;
    strefa_do_z_pendrive(Z1, 2, K1_PS_TRYB_WYSLIJ, &w);
    k = u_vmm(Z1);
    EXPECT(k.typ == K1_KOM_STREFA_DO_PLIK && k.a == 8);
    odp(Z1, k.obiekt, K1_PLIK_DALEJ);
    k = przyszlo(czytnik, K1_KIER_DO_SKARBCA);
    EXPECT(k.typ == K1_KOM_DOK_CZYTAJ && k.obiekt == 107 && przyszlo(skarb, K1_KIER_DO_SKARBCA).typ == 0); /* the stick is asked, never skarbiec */
    EXPECT((fd = k1_memfd_z_danymi("t", d, sizeof d)) >= 0);
    k = k1_komunikat_nowy(K1_KOM_DOK_TRESC, 107, 8, 0, 8, 0, 0);
    EXPECT(k1_kanal_wyslij(czytnik, &k, sizeof k, fd) == 0);
    close(fd);
    obsluz_pen_tresc();
    k = u_vmm(Z1);
    EXPECT(k.typ == K1_KOM_STREFA_DO_KAWALEK && k.a == 8);
    odp(Z1, k.obiekt, K1_PLIK_GOTOWE);
    strefy_do_okresowe();
    EXPECT(!strefa_do_czeka(Z1) && pen_tresc[2] == -1); /* no file waits for it: the czytnik is let go */
    /* pulled out while its file is on the way: only this file ends, one of skarbiec goes on */
    strefa_do_z_pendrive(Z1, 2, K1_PS_TRYB_WYSLIJ, &w);
    odp(Z1, u_vmm(Z1).obiekt, K1_PLIK_DALEJ);
    daj(Z1, 100, 5000, 0);
    close(czytnik);
    obsluz_pen_tresc();
    strefy_do_okresowe();
    EXPECT(pen_tresc[2] == -1 && caly(Z1, 100, 5000) && !strefa_do_czeka(Z1));
}

int main(void)
{
    int p[2];
    for (int i = 0; i <= K1_STREFY_MAKS; i++)
        strefa_kanal[i] = vmm[i] = -1;
    EXPECT(k1_kanal_utworz(p) == 0);
    bateria_kanal = p[0], gui = p[1];
    dziala_i_nie_rusza();
    zamykana_i_padla();
    dwie_strefy_i_skarbiec();
    z_pendrive();
    return K1_TEST_KONIEC("test_strefy_do");
}
