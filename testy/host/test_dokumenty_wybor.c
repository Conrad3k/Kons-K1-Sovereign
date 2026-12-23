/* K1 — host test of the user's files: the file picker for a program in a zone, and one whose asker is gone (dostep.c,
 * ADR 0104, 0105) (test_dokumenty.h). */
#define K1_TEST_CZESC
#include "test_dokumenty.h"

/* "Zapisz jako" of a program in a zone (ADR 0105): the picker (kw) is open; the shell asks for a place, the user picks a
 * folder and a name — nadzorca hears it; the name of a file there needs the user's "Zastąp". */
static void test_zapis_strefy(int *kn, int *kw, uint32_t plik)
{
    const int32_t z = K1_STREFA_OGOLNA;
    const struct k1_dok_wpis *w = dok_wpis(plik);
    uint32_t folder = w->rodzic;
    char nazwa[K1_DOK_NAZWA] = { 0 };
    struct k1_odebrane od;
    struct k1_komunikat k;
    int fd, n = k1_memfd_z_danymi("t", "Raport.odt", 10), zla = k1_memfd_z_danymi("t", "a/b", 3);
    int tam = k1_memfd_z_danymi("t", w->nazwa, strlen(w->nazwa));
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 3, 0), dup(zla), &fd);
    EXPECT(k.typ == K1_KOM_DOK_WYNIK && k.b == K1_DOK_BLAD_NAZWA); /* not a name of K1 */
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 10, 0), dup(n), &fd);
    EXPECT(k.typ == 0);
    EXPECT(k1_kanal_odbierz(kw[0], &od) == K1_KANAL_KOMUNIKAT &&
           k1_komunikat_sprawdz(od.dane, od.dlugosc, K1_KIER_OD_SKARBCA, &k) == 0 && k.typ == K1_KOM_DOK_PROSBA && k.d == z &&
           k.e == 10 && od.fd >= 0 && k1_memfd_czytaj(od.fd, nazwa, 10) == 0 && strcmp(nazwa, "Raport.odt") == 0);
    close(od.fd);
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, plik, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == K1_DOK_BLAD_BRAK); /* a file to open: not what was asked */
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, plik, 10, 0, 0, 0, 0), dup(n), &fd);
    EXPECT(k.b == K1_DOK_BLAD_MIEJSCE); /* not a folder */
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, folder, (int32_t)strlen(w->nazwa), 0, 0, 0, 0), dup(tam), &fd);
    EXPECT(k.b == K1_DOK_BLAD_ZAJETA && do_nadz.typ == 0); /* "Zastąpić?" first */
    EXPECT(!dostep_folder(K1_WL_DO_STREF, K1_FOLDER_WIDEO));
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, K1_FOLDER_WIDEO, 10, 0, 0, 0, 0), dup(n), &fd);
    EXPECT(k.b == 0 && do_nadz.typ == K1_KOM_SKARB_ZAPIS_STREFY && do_nadz.obiekt == K1_FOLDER_WIDEO && do_nadz.a == z &&
           do_nadz.b == 10 && dostep_folder(K1_WL_DO_STREF, K1_FOLDER_WIDEO));
    k = odbierz(kn);
    EXPECT(k.typ == K1_KOM_DOK_WYBRANY && k.obiekt == 0 && k.a == 1);
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 10, 0), dup(n), &fd);
    k = odbierz(kw);
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, folder, (int32_t)strlen(w->nazwa), 1, 0, 0, 0), dup(tam), &fd);
    EXPECT(k.b == 0 && do_nadz.typ == K1_KOM_SKARB_DO_STREFY && do_nadz.obiekt == plik && do_nadz.b == K1_PS_TRYB_ZAPISZ);
    k = odbierz(kn);
    EXPECT(k.typ == K1_KOM_DOK_WYBRANY && k.a == 1);
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 10, 0), dup(n), &fd);
    k = odbierz(kw);
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, 0, 0, 0, 0, 0, 0), -1, &fd);
    k = odbierz(kn);
    EXPECT(k.typ == K1_KOM_DOK_WYBRANY && k.obiekt == 0 && k.a == 0); /* cancelled */
    close(n);
    close(zla);
    close(tam);
}

/* 0.28.5 (ADR 0104): "Dodaj plik z Plików…" on a zone's window — the shell asks for that zone; the picker hears which one,
 * and the file picked there may go to a zone, no other file. */
void test_wybor_strefy(int *kn, uint32_t obcy, uint32_t drugi)
{
    const int32_t z = K1_STREFA_OGOLNA;
    struct k1_komunikat k;
    int kw[2], fd;
    EXPECT(k1_kanal_utworz(kw) == 0);
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kn, K1_PROFIL_NOTATKI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 0, 0), -1, &fd);
    EXPECT(k.b == K1_DOK_BLAD_PRAWA && do_nadz.typ == 0); /* an application does not ask for a zone */
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == K1_KOM_DOK_WYNIK && k.b != 0 && do_nadz.typ == 0); /* the shell — only for a zone */
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_DO_STREFY, obcy, z, K1_PS_TRYB_OTWORZ, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == K1_KOM_DOK_WYNIK && k.b != 0); /* not picked, not on the desktop */
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 0, 0), -1, &fd);
    EXPECT(k.typ == 0 && do_nadz.typ == K1_KOM_SKARB_URUCHOM && do_nadz.a == K1_APL_WYBOR);
    dostep_nowy_klient(kw[1], K1_PROFIL_WYBOR);
    k = odbierz(kw);
    EXPECT(k.typ == K1_KOM_DOK_PROSBA && k.a == 0 && k.b == 0 && k.c == 0 && k.d == z);
    k = na(kw, K1_PROFIL_WYBOR, k1_komunikat_nowy(K1_KOM_DOK_WYBRANO, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0);
    k = odbierz(kn);
    EXPECT(k.typ == K1_KOM_DOK_WYBRANY && k.obiekt == obcy);
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_DO_STREFY, obcy, z, K1_PS_TRYB_OTWORZ, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == K1_KOM_DOK_WYNIK && k.b == 0 && do_nadz.typ == K1_KOM_SKARB_DO_STREFY && do_nadz.obiekt == obcy && do_nadz.a == z);
    k = na(kn, K1_PROFIL_GUI, k1_komunikat_nowy(K1_KOM_DOK_DO_STREFY, drugi, z, K1_PS_TRYB_OTWORZ, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == K1_KOM_DOK_WYNIK && k.b != 0);
    test_zapis_strefy(kn, kw, drugi);
    dostep_koniec_klienta(kw[1], K1_PROFIL_WYBOR, 1);
    dostep_koniec_klienta(kn[1], K1_PROFIL_GUI, 1);
    close(kw[0]);
    close(kw[1]);
}

/* 0.28.8: the one that asked fell (the shell, a program) before the picker came: the picker hears that nobody waits — before,
 * it opened and refused every file. The next request is a new one. */
void test_wybor_bez_pytajacego(void)
{
    struct k1_komunikat k;
    int kw[2], kn[2], fd;
    EXPECT(k1_kanal_utworz(kw) == 0 && k1_kanal_utworz(kn) == 0);
    k = na(kn, K1_PROFIL_NOTATKI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, K1_TYP_PNG, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0);
    dostep_koniec_klienta(kn[1], K1_PROFIL_NOTATKI, 0);
    dostep_nowy_klient(kw[1], K1_PROFIL_WYBOR);
    k = odbierz(kw);
    EXPECT(k.typ == K1_KOM_DOK_PROSBA && k.a == 0 && k.d == 0 && odbierz(kw).typ == 0);
    dostep_koniec_klienta(kw[1], K1_PROFIL_WYBOR, 1);
    k = na(kn, K1_PROFIL_NOTATKI, k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, K1_TYP_PNG, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0);
    dostep_nowy_klient(kw[1], K1_PROFIL_WYBOR);
    EXPECT(odbierz(kw).b == K1_TYP_PNG && odbierz(kw).typ == 0);
    dostep_koniec_klienta(kn[1], K1_PROFIL_NOTATKI, 0);
    dostep_koniec_klienta(kw[1], K1_PROFIL_WYBOR, 1);
    close(kw[0]);
    close(kw[1]);
    close(kn[0]);
    close(kn[1]);
}
