/* Host test of k1_odbierz_komunikat (0.6.0): real socketpairs with SO_PASSCRED. Accepted: a valid
 * message from the expected UID, with a descriptor exactly when its type carries one. Rejected (and
 * descriptors closed): another UID, an invalid message, a descriptor where none belongs, a type with
 * a descriptor when the caller takes none, a short packet. 0.28.5: a message about K1's window of files has a descriptor
 * exactly when it has a name ("Otwórz" and "Anuluj" have none). */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_komunikat.h"
#include "k1_odbior.h"
#include "k1_test_host.h"

static int otwarte(int fd)
{
    return fcntl(fd, F_GETFD) >= 0;
}

/* K1's window of files, a zone's notification: each message without a name (a text) and with one of 5 bytes. */
static void okno_plikow(int od, int doo, uid_t ja)
{
    static const struct {
        struct k1_komunikat bez, z;
        enum k1_kanal_kierunek kier;
    } t[] = {
#define KOM(typ, ob, a, b, c, d, e) { K1_KOMUNIKAT_WERSJA, sizeof(struct k1_komunikat), typ, ob, a, b, c, d, e, 0 }
        { KOM(K1_KOM_DOK_WYBIERZ, 0, K1_TYP_TEKST, 0, 0, 0, 0), KOM(K1_KOM_DOK_WYBIERZ, 0, 0, 0, K1_STREFA_LIBREOFFICE, 5, 0),
          K1_KIER_DO_SKARBCA },
        { KOM(K1_KOM_DOK_WYBRANO, 0, 0, 0, 0, 0, 0), KOM(K1_KOM_DOK_WYBRANO, K1_FOLDER_DOKUMENTY, 5, 0, 0, 0, 0),
          K1_KIER_DO_SKARBCA },
        { KOM(K1_KOM_DOK_PROSBA, 0, K1_APL_NOTATKI, K1_TYP_TEKST, 0, 0, 0),
          KOM(K1_KOM_DOK_PROSBA, 0, 0, 0, 0, K1_STREFA_LIBREOFFICE, 5), K1_KIER_OD_SKARBCA },
        { KOM(K1_KOM_STREFA_OKNO, 1, K1_OKNO_OTWORZ, 0, 0, 0, 0), KOM(K1_KOM_STREFA_OKNO, 1, K1_OKNO_ZAPISZ, 5, 0, 0, 0),
          K1_KIER_DO_NADZORCY },
        { KOM(K1_KOM_OKNO_PLIKOW, 8, K1_OKNO_OTWORZ, 0, 0, 0, 0), KOM(K1_KOM_OKNO_PLIKOW, 8, K1_OKNO_ZAPISZ, 5, 0, 0, 0),
          K1_KIER_OD_NADZORCY },
        { KOM(K1_KOM_STREFA_OKNO_ODP, 1, K1_OKNO_ANULOWANE, 0, 0, 0, 0),
          KOM(K1_KOM_STREFA_OKNO_ODP, 1, K1_OKNO_MIEJSCE, 1, 5, 0, 0), K1_KIER_OD_NADZORCY },
        { KOM(K1_KOM_STREFA_POWIAD, 1, 0, 0, 0, 0, 0), KOM(K1_KOM_STREFA_POWIAD, 1, 5, 0, 0, 0, 0), K1_KIER_DO_NADZORCY },
        { KOM(K1_KOM_POWIADOMIENIE, 2, 1, 0, 0, 0, 0), KOM(K1_KOM_POWIADOMIENIE, 2, 1, 5, 0, 0, 0), K1_KIER_OD_NADZORCY },
#undef KOM
    };
    int plik = open("/dev/null", O_RDONLY), fd;
    struct k1_komunikat k;
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        k1_kanal_wyslij(doo, &t[i].bez, sizeof k, -1);
        EXPECT(k1_odbierz_komunikat(od, ja, t[i].kier, &k, &fd) == K1_ODB_JEST && k.typ == t[i].bez.typ && fd == -1);
        k1_kanal_wyslij(doo, &t[i].z, sizeof k, plik);
        EXPECT(k1_odbierz_komunikat(od, ja, t[i].kier, &k, &fd) == K1_ODB_JEST && k.typ == t[i].z.typ && otwarte(fd));
        close(fd);
        k1_kanal_wyslij(doo, &t[i].bez, sizeof k, plik);
        EXPECT(k1_odbierz_komunikat(od, ja, t[i].kier, &k, &fd) == K1_ODB_ODRZUCONY && fd == -1);
        k1_kanal_wyslij(doo, &t[i].z, sizeof k, -1);
        EXPECT(k1_odbierz_komunikat(od, ja, t[i].kier, &k, &fd) == K1_ODB_ODRZUCONY && fd == -1);
    }
    close(plik);
}

int main(void)
{
    int p[2], fd, plik;
    uid_t ja = getuid();
    struct k1_komunikat k, bat = k1_komunikat_nowy(K1_KOM_BATERIA, 0, 1, 73, K1_BAT_LADOWANIE, 1, 0);
    struct k1_komunikat dane = k1_komunikat_nowy(K1_KOM_SKARB_DANE, 2, 5, 0, 0, 0, 0);

    EXPECT(k1_kanal_utworz(p) == 0);
    fcntl(p[0], F_SETFL, O_NONBLOCK);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_NADZORCY, &k, NULL) == K1_ODB_PUSTO);
    /* valid */
    k1_kanal_wyslij(p[1], &bat, sizeof bat, -1);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_NADZORCY, &k, NULL) == K1_ODB_JEST && k.typ == K1_KOM_BATERIA && k.b == 73);
    /* another UID expected */
    k1_kanal_wyslij(p[1], &bat, sizeof bat, -1);
    EXPECT(k1_odbierz_komunikat(p[0], ja + 1, K1_KIER_OD_NADZORCY, &k, NULL) == K1_ODB_ODRZUCONY && k.typ == 0);
    /* wrong direction */
    k1_kanal_wyslij(p[1], &bat, sizeof bat, -1);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_DO_NADZORCY, &k, NULL) == K1_ODB_ODRZUCONY);
    /* a descriptor where none belongs: rejected, closed on our side */
    plik = open("/dev/null", O_RDONLY);
    k1_kanal_wyslij(p[1], &bat, sizeof bat, plik);
    close(plik);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_NADZORCY, &k, &fd) == K1_ODB_ODRZUCONY && fd == -1);
    /* a type with a descriptor: only when the caller takes descriptors */
    plik = open("/dev/null", O_RDONLY);
    k1_kanal_wyslij(p[1], &dane, sizeof dane, plik);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_SKARBCA, &k, NULL) == K1_ODB_ODRZUCONY);
    k1_kanal_wyslij(p[1], &dane, sizeof dane, plik);
    close(plik);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_SKARBCA, &k, &fd) == K1_ODB_JEST && fd >= 0 && otwarte(fd));
    if (fd >= 0)
        close(fd);
    /* ... and it must have one */
    k1_kanal_wyslij(p[1], &dane, sizeof dane, -1);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_SKARBCA, &k, &fd) == K1_ODB_ODRZUCONY && fd == -1);
    /* short packet */
    k1_kanal_wyslij(p[1], &bat, 31, -1);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_NADZORCY, &k, NULL) == K1_ODB_ODRZUCONY);
    /* ekran control & client descriptor rules: single source of truth (k1_komunikat_z_deskryptorem) */
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_KLIENT, K1_KIER_STEROWANIE));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_WYLACZANIE, K1_KIER_STEROWANIE) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_SKARB_STAN, K1_KIER_STEROWANIE));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_POWIERZCHNIA, K1_KIER_DO_EKRANU) &&
           k1_komunikat_z_deskryptorem(K1_KOM_TAPETA_ZDJECIE, K1_KIER_DO_EKRANU) &&
           k1_komunikat_z_deskryptorem(K1_KOM_STREFA_BUFOR, K1_KIER_DO_EKRANU) &&
           k1_komunikat_z_deskryptorem(K1_KOM_SCHOWEK_USTAW, K1_KIER_DO_EKRANU) &&
           k1_komunikat_z_deskryptorem(K1_KOM_OPIS, K1_KIER_DO_EKRANU));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_OPIS_PYTANIE, K1_KIER_DO_EKRANU) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_USTAW, K1_KIER_DO_EKRANU));
    {
        struct k1_komunikat wyl = k1_komunikat_nowy(K1_KOM_WYLACZANIE, 0, 0, 0, 0, 0, 0);
        struct k1_komunikat kl = k1_komunikat_nowy(K1_KOM_KLIENT, 0, K1_ROLA_APLIKACJA, K1_APL_ZEGAR, 200, 0, 0);
        k1_kanal_wyslij(p[1], &wyl, sizeof wyl, -1);
        EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_STEROWANIE, &k, &fd) == K1_ODB_JEST && k.typ == K1_KOM_WYLACZANIE && fd == -1);
        plik = open("/dev/null", O_RDONLY);
        k1_kanal_wyslij(p[1], &kl, sizeof kl, plik);
        close(plik);
        EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_STEROWANIE, &k, &fd) == K1_ODB_JEST && k.typ == K1_KOM_KLIENT && fd >= 0);
        if (fd >= 0)
            close(fd);
    }
    okno_plikow(p[0], p[1], ja);
    /* the other end closed */
    close(p[1]);
    EXPECT(k1_odbierz_komunikat(p[0], ja, K1_KIER_OD_NADZORCY, &k, NULL) == K1_ODB_KONIEC);
    close(p[0]);
    return K1_TEST_KONIEC("test_odbior");
}
