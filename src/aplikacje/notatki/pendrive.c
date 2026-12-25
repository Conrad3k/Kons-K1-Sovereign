/* K1 Notatki — a text file of a USB stick opened where it is (0.30.0, ADR 0116): nadzorca brings a channel to the stick's
 * czytnik (PLIK_PENDRIVE on fd 5), Notatki ask it for the file's entry and its content, once, as they ask skarbiec, and let
 * the stick go. The text is a note that is not saved anywhere yet: the first change makes it a new note in Dokumenty ›
 * Notatki, under the file's name — the stick is never written. Part of Notatki (notatki.h). */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "k1_uslugi.h"
#include "notatki.h"

static struct k1_dok_wpis pliki[K1_DOK_MAKS], plik; /* the file being read (id 0: none) */
static uint8_t lista[K1_DOK_LISTA_MAKS];
static uint8_t bajty[MAKS_TEKST];
static uint32_t czeka; /* its number, before its entry is here */

static void koniec(const char *co)
{
    if (apl.kanaly[KANAL_PENDRIVE].fd >= 0)
        close(apl.kanaly[KANAL_PENDRIVE].fd);
    apl.kanaly[KANAL_PENDRIVE].fd = -1;
    czeka = plik.id = 0;
    komunikat = co;
}

static void popros(int typ, uint32_t id, int32_t a)
{
    struct k1_komunikat m = k1_komunikat_nowy((enum k1_komunikat_typ)typ, id, a, 0, 0, 0, 0);
    if (k1_kanal_wyslij(apl.kanaly[KANAL_PENDRIVE].fd, &m, sizeof m, -1) != 0)
        koniec(T("Nie udało się odczytać pliku z pendrive'a."));
}

void pendrive_plik(uint32_t id, int fd)
{
    koniec(NULL); /* an earlier one still on its way */
    if (fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        close(fd);
        return;
    }
    apl.kanaly[KANAL_PENDRIVE].fd = fd;
    czeka = id;
    popros(K1_KOM_DOK_SPIS, 0, 0);
}

static void wpis_przyszedl(const struct k1_komunikat *k, int fd)
{
    uint32_t kosz;
    int n, i;
    if (k1_memfd_czytaj(fd, lista, (size_t)k->a) != 0 ||
        (n = k1_dok_lista_czytaj(lista, (size_t)k->a, pliki, K1_DOK_MAKS, &kosz)) < 0)
        n = 0;
    for (i = 0; i < n && pliki[i].id != czeka; i++)
        ;
    if (i == n || !k1_typ_tekstowy(pliki[i].typ)) {
        koniec(T("Notatki nie otworzą tego pliku."));
    } else if (pliki[i].rozmiar > MAKS_TEKST) {
        koniec(ZA_DUZY);
    } else {
        plik = pliki[i];
        if (plik.rozmiar > 0)
            popros(K1_KOM_DOK_CZYTAJ, plik.id, MAKS_TEKST);
        else
            koniec(T("Ten plik jest pusty."));
    }
}

static void tresc_przyszla(const struct k1_komunikat *k, int fd)
{
    struct notatka *n;
    if (zmiana > 0)
        zapisz();
    if (plik.id == 0 || k->obiekt != plik.id || (uint32_t)k->a > MAKS_TEKST)
        return;
    if (k1_memfd_czytaj(fd, bajty, (size_t)k->a) != 0) {
        koniec(T("Nie udało się odczytać pliku z pendrive'a."));
        return;
    }
    if ((n = dodaj_notatke()) == NULL) {
        koniec(T("Najwięcej 256 notatek. Usuń którąś, żeby dodać nową"));
        return;
    }
    if (tresc_ustaw(n, bajty, (size_t)k->a, (uint64_t)k->a) != 0) {
        wyjmij(n_nt - 1);
        koniec(ZA_DUZY);
        return;
    }
    n->wlasna = n->wczytana = n->z_pendrive = 1;
    n->zmieniono = (int64_t)k1_teraz(); /* on top, as a new note */
    memcpy(n->nazwa, plik.nazwa, sizeof n->nazwa);
    k1_log(TAG, "otwarto plik z pendrive'a (%u B)", n->dl);
    wybierz_indeks((int)(n - nt));
    uloz_liste();
    popraw_przewiniecie(1);
    koniec(T("Plik z pendrive'a. Zmiany zapiszą się jako nowa notatka."));
}

void pendrive_odbierz(void)
{
    for (int n = 0; n < 8 && apl.kanaly[KANAL_PENDRIVE].fd >= 0; n++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(apl.kanaly[KANAL_PENDRIVE].fd, K1_UID_CZYTNIK, K1_KIER_OD_SKARBCA, &k, &fd);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC || (w == K1_ODB_JEST && k.typ == K1_KOM_DOK_WYNIK))
            koniec(T("Nie udało się odczytać pliku z pendrive'a."));
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_DOK_LISTA && czeka != 0)
            wpis_przyszedl(&k, fd);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_DOK_TRESC)
            tresc_przyszla(&k, fd);
        if (fd >= 0)
            close(fd);
    }
    k1_apl_odswiez(&apl);
}
