/* K1 — host test of the messages about files between the zones and Pliki: VMM ↔ nadzorca, nadzorca ↔ gui (0.11.0,
 * ADR 0052; k1_kom_pobrane.c), the button "Pliki" of a zone's window: ekran ↔ gui (0.28.5, ADR 0104; k1_kom_ekran.c) and
 * a file picked for a zone: gui ↔ skarbiec (k1_kom_skarb.c). Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "test_komunikat.h"

/* POBRANIE_WYNIK: a saved file says where it is, its number and its type (0.28.5); any other end says nothing more. */
static void wynik(void)
{
    const int32_t id = (int32_t)K1_DOK_PIERWSZY, o = K1_KIER_OD_NADZORCY;
    EXPECT(ok(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_MIEJSCE, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, -1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_MAKS + 1, 0, 0, 0), o));
    for (int gdzie = K1_POB_GDZIE_POBRANE; gdzie <= K1_POB_GDZIE_WYBRANE; gdzie++)
        EXPECT(ok(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_ZAPISANY, gdzie, id, K1_TYP_INNY), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_ZAPISANY, K1_POB_GDZIE_NIGDZIE, id, K1_TYP_INNY), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_ZAPISANY, K1_POB_GDZIE_WYBRANE + 1, id, K1_TYP_INNY), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_ZAPISANY, K1_POB_GDZIE_POBRANE, id - 1, K1_TYP_INNY), o)); /* a folder */
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_ZAPISANY, K1_POB_GDZIE_POBRANE, id, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_ZAPISANY, K1_POB_GDZIE_POBRANE, id, K1_TYPY_MAKS + 1), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_BLAD, K1_POB_GDZIE_POBRANE, id, K1_TYP_INNY), o));
    EXPECT(zle(K(K1_KOM_POBRANIE_WYNIK, 2, 5, K1_PS_W_BLAD, 0, 0, 0), K1_KIER_DO_NADZORCY));
}

/* 0.11.0 step 2 (ADR 0052): a file from a zone into Pliki — VMM ↔ nadzorca, nadzorca ↔ gui (k1_kom_pobrane.c). */
void pobrane(void)
{
    const int32_t kaw = (int32_t)K1_DOK_KAWALEK, d = K1_KIER_DO_NADZORCY, o = K1_KIER_OD_NADZORCY;
    EXPECT(ok(K(K1_KOM_STREFA_PLIK, 1, 2101473, 0, 17, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK, 7, 0, 256, 127, 0, 0), d)); /* 1 TiB: told, too big for Pliki */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 7, 1, 256, 127, 0, 0), d)); /* over K1_PS_ROZMIAR_MAKS */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 0, 10, 0, 5, 0, 0), d));    /* number 0 */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, 0, 0, 0), d));    /* no name */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, K1_DOK_NAZWA, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, 5, 0, 1), d));    /* reserved */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 10, 0, 5, 0, 0), o));    /* from the VMM only */
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, kaw, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 4321, 2, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 4321, 2, 0, 0, 0), d)); /* a short piece that is not the last */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 0, 2, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, kaw + 1, 2, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KAWALEK, 1, 5, (int32_t)K1_DOK_KAWALKI_MAKS, 1, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_KONIEC, 3, K1_PS_W_BLAD, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_KONIEC, 3, K1_PS_W_ZAPISANY, 0, 0, 0, 0), d)); /* the VMM never says "saved" */
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_WYSLIJ, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_GOTOWE, K1_PS_W_ODMOWA, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_DALEJ, 1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_GOTOWE, K1_PS_W_MAKS + 1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, 4, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_PLIK_ODP, 3, K1_PLIK_WYSLIJ, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_POBRANIE, K1_STREFA_OGOLNA, 2, 300, 0, 13, K1_POB_ROD_PYTAJ), o));
    EXPECT(ok(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, K1_POB_ROD_OD_RAZU), o)); /* 0.28.5: at once, after a gesture */
    EXPECT(ok(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, K1_POB_ROD_ZMIANA), o));  /* a changed version of K1's file */
    EXPECT(zle(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, K1_POB_ROD_ZMIANA + 1), o));
    EXPECT(zle(K(K1_KOM_POBRANIE, 2, 2, 300, 0, 13, -1), o));
    EXPECT(zle(K(K1_KOM_POBRANIE, 0, 2, 300, 0, 13, 0), o)); /* no zone */
    EXPECT(zle(K(K1_KOM_POBRANIE, K1_STREFY_MAKS + 1, 2, 300, 0, 13, 0), o));
    EXPECT(zle(K(K1_KOM_POBRANIE, 2, 0, 300, 0, 13, 0), o));
    EXPECT(ok(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_ZAPISZ, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_ZOSTAW, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_ZAPISZ + 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_ZAPISZ, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POBRANIE_DECYZJA, 2, 5, K1_POB_ZAPISZ, 0, 0, 0), o));
    wynik();
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_PLIK, K1_KIER_DO_NADZORCY) &&
           k1_komunikat_z_deskryptorem(K1_KOM_STREFA_PLIK_KAWALEK, K1_KIER_DO_NADZORCY) &&
           k1_komunikat_z_deskryptorem(K1_KOM_POBRANIE, K1_KIER_OD_NADZORCY) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_STREFA_PLIK_ODP, K1_KIER_OD_NADZORCY));
    /* 0.11.0 step 3: a file to a zone and its changed version back */
    EXPECT(ok(K(K1_KOM_STREFA_PLIK, 1, 777, 0, 5, 3, 0), d));         /* d = K1's number of a file it sent */
    EXPECT(zle(K(K1_KOM_STREFA_PLIK, 1, 777, 0, 5, -1, 0), d));
    EXPECT(ok(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_OGOLNA, 1, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_DO_STREFY, K1_FOLDER_POBRANE, K1_STREFA_OGOLNA, 0, 0, 0, 0), K1_KIER_DO_SKARBCA)); /* a folder */
    EXPECT(zle(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, 0, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_OGOLNA, K1_PS_TRYB_UPUSC, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_OGOLNA, K1_PS_TRYB_MAKS + 1, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, K1_PS_TRYB_UPUSC, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, K1_PS_TRYB_ZAPISZ, 0, 0, 0), d)); /* 0.28.5 */
    EXPECT(zle(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, K1_PS_TRYB_ZAPISZ + 1, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_SKARB_DO_STREFY, K1_DOK_PIERWSZY, K1_STREFA_BANK, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, 1, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_DO_PLIK, 4, 0, 2, 9, 1, 0), o));        /* over 4 GiB */
    EXPECT(ok(K(K1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, K1_PS_TRYB_UPUSC, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_DO_PLIK, 4, 1000, 0, 9, K1_PS_TRYB_MAKS + 1, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_DO_KAWALEK, 4, kaw, 3, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_DO_KAWALEK, 4, 0, 3, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_DALEJ, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_GOTOWE, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_GOTOWE, 2, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_DO_ODP, 4, K1_PLIK_WYSLIJ, 0, 0, 0, 0), d));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_DO_PLIK, K1_KIER_OD_NADZORCY) &&
           k1_komunikat_z_deskryptorem(K1_KOM_SKARB_DO_STREFY, K1_KIER_DO_NADZORCY) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_DOK_DO_STREFY, K1_KIER_DO_SKARBCA) && k1_kom_dok_prosba(K1_KOM_DOK_DO_STREFY));
    /* DOK_NOWY: the origin of a zone (K1_POCH_STREFA_OD + its number) for a file — no other number past K1's own */
    EXPECT(ok(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_PLIK, 8, 100, K1_POCH_STREFA_OD + 2, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_PLIK, 8, 100, K1_POCH_STREFA_OD, 0), K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_PLIK, 8, 100, K1_POCH_STREFA_OD + K1_STREFY_MAKS + 1, 0),
               K1_KIER_DO_SKARBCA));
    EXPECT(zle(K(K1_KOM_DOK_NOWY, K1_FOLDER_POBRANE, K1_DOK_FOLDER, 8, 0, K1_POCH_STREFA_OD + 2, 0), K1_KIER_DO_SKARBCA));
    EXPECT(strcmp(k1_poch_nazwa(K1_POCH_STREFA_OD + K1_STREFA_OGOLNA), "z przeglądarki · Ogólna") == 0 &&
           strcmp(k1_poch_nazwa(K1_POCH_STREFA_OD + K1_STREFA_PROBNA), "ze strefy próbnej") == 0 &&
           k1_poch_dobre(K1_POCH_STREFA_OD + 1) && !k1_poch_dobre(K1_POCH_MAKS + 1) && !k1_poch_dobre(0));
}

/* The button "Pliki" in the middle of a zone window's bar (0.28.5): its click, its state, the user's last gesture there. */
static void przycisk(void)
{
    const int32_t od = K1_KIER_OD_EKRANU, d = K1_KIER_DO_EKRANU, pelno = K1_PS_CZEKA + K1_PS_ZOSTAWIONYCH;
    EXPECT(ok(K(K1_KOM_STREFA_PLIKI_KLIK, 0, 2, 960, 40, 0, 0), od));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_KLIK, 0, 0, 960, 40, 0, 0), od)); /* no zone */
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_KLIK, 0, K1_STREFY_MAKS + 1, 960, 40, 0, 0), od));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_KLIK, 0, 2, K1_POZ_MAKS + 1, 40, 0, 0), od));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_KLIK, 0, 2, 960, 40, 1, 0), od));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_KLIK, 0, 2, 960, 40, 0, 0), d)); /* nobody else clicks it */
    EXPECT(ok(K(K1_KOM_STREFA_PLIKI_STAN, 0, 2, pelno, 1, 1, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_STAN, 0, 2, pelno + 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_STAN, 0, 2, 0, 2, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_STAN, 0, 2, 0, 0, 2, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_STAN, 0, 2, 0, 0, 0, 1), d));
    EXPECT(zle(K(K1_KOM_STREFA_PLIKI_STAN, 1, 2, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_GEST, 0, 2, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_GEST, 0, 2, 5, 0, 0, 0), d)); /* the shell asks, it does not tell */
    EXPECT(ok(K(K1_KOM_STREFA_GEST, 0, 2, -1, 0, 0, 0), od));
    EXPECT(ok(K(K1_KOM_STREFA_GEST, 0, 2, K1_GEST_MAKS_S, 1, 0, 0), od));
    EXPECT(zle(K(K1_KOM_STREFA_GEST, 0, 2, K1_GEST_MAKS_S + 1, 0, 0, 0), od));
    EXPECT(zle(K(K1_KOM_STREFA_GEST, 0, 2, 0, 2, 0, 0), od));
    EXPECT(ok(K(K1_KOM_STREFA_UPUSC, 0, 7, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_UPUSC, 0, 7, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_UPUSC, 0, 7, 0, 0, 0, 0), od));
}

/* "Dodaj plik z Plików…": the file picker for a zone (0.28.5). */
static void wybor_dla_strefy(void)
{
    const int32_t d = K1_KIER_DO_SKARBCA, od = K1_KIER_OD_SKARBCA;
    EXPECT(ok(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, K1_STREFA_OGOLNA, 0, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, K1_STREFY_MAKS + 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, -1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 1, 0), d)); /* a name to save under: only for a zone, of any type */
    EXPECT(ok(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, K1_STREFA_OGOLNA, K1_DOK_NAZWA - 1, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, K1_STREFA_OGOLNA, K1_DOK_NAZWA, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBIERZ, 0, K1_TYP_PDF, 0, K1_STREFA_OGOLNA, 5, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBIERZ, 0, 0, 0, K1_STREFA_OGOLNA, 5, 1), d));
    EXPECT(ok(K(K1_KOM_DOK_PROSBA, 0, 0, 0, 0, K1_STREFA_OGOLNA, 5), od));
    EXPECT(zle(K(K1_KOM_DOK_PROSBA, 0, K1_APL_NOTATKI, 0, 0, 0, 5), od)); /* an application saves by itself */
    EXPECT(ok(K(K1_KOM_DOK_WYBRANO, K1_FOLDER_DOKUMENTY, 5, 0, 0, 0, 0), d) && ok(K(K1_KOM_DOK_WYBRANO, 100, 5, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_DOK_WYBRANO, 0, 5, 0, 0, 0, 0), d) && zle(K(K1_KOM_DOK_WYBRANO, 100, 5, 2, 0, 0, 0), d) &&
           zle(K(K1_KOM_DOK_WYBRANO, 100, 0, 1, 0, 0, 0), d) && zle(K(K1_KOM_DOK_WYBRANO, 100, K1_DOK_NAZWA, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_DOK_WYBRANY, 0, 1, 0, 0, 0, 0), od) && ok(K(K1_KOM_DOK_WYBRANY, 100, 0, 0, 0, 0, 0), od) &&
           zle(K(K1_KOM_DOK_WYBRANY, 100, 1, 0, 0, 0, 0), od) && zle(K(K1_KOM_DOK_WYBRANY, 0, 2, 0, 0, 0, 0), od));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_DOK_WYBIERZ, d) && k1_komunikat_z_deskryptorem(K1_KOM_DOK_WYBRANO, d) &&
           k1_komunikat_z_deskryptorem(K1_KOM_DOK_PROSBA, od));
    EXPECT(ok(K(K1_KOM_DOK_PROSBA, 0, K1_APL_NOTATKI, K1_TYP_TEKST, 0, 0, 0), od));
    EXPECT(ok(K(K1_KOM_DOK_PROSBA, 0, 0, 0, 0, K1_STREFA_OGOLNA, 0), od)); /* a zone's program asks */
    EXPECT(ok(K(K1_KOM_DOK_PROSBA, 0, 0, 0, 0, 0, 0), od)); /* 0.28.8: nobody waits any more — only all of it 0 */
    EXPECT(zle(K(K1_KOM_DOK_PROSBA, 0, 0, K1_TYP_TEKST, 0, 0, 0), od) && zle(K(K1_KOM_DOK_PROSBA, 0, 0, 0, 0, 0, 5), od));
    EXPECT(zle(K(K1_KOM_DOK_PROSBA, 0, K1_APL_NOTATKI, 0, 0, K1_STREFA_OGOLNA, 0), od)); /* two ask */
    EXPECT(ok(K(K1_KOM_DOK_WYNIK, K1_FOLDER_POBRANE, K1_KOM_DOK_NOWY, 0, (int32_t)K1_DOK_PIERWSZY, K1_TYP_PDF, 0), od));
    EXPECT(zle(K(K1_KOM_DOK_WYNIK, K1_FOLDER_POBRANE, K1_KOM_DOK_NOWY, 0, (int32_t)K1_DOK_PIERWSZY, K1_TYPY_MAKS + 1, 0), od));
    EXPECT(zle(K(K1_KOM_DOK_WYNIK, K1_FOLDER_POBRANE, K1_KOM_DOK_NAZWA, 0, 0, K1_TYP_PDF, 0), od)); /* a type of nothing new */
}

/* A program of a zone opens or saves a file: K1's window for it (0.28.5, ADR 0105; k1_kom_pobrane.c). */
static void okno_programu(void)
{
    const int32_t d = K1_KIER_DO_NADZORCY, o = K1_KIER_OD_NADZORCY;
    EXPECT(ok(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_OTWORZ, 0, 0, 0, 0), d) && ok(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_ZAPISZ, 9, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_OTWORZ, 9, 0, 0, 0), d)); /* a file to open has no name yet */
    EXPECT(zle(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_ZAPISZ, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_ZAPISZ, K1_DOK_NAZWA, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO, 1, 0, 0, 0, 0, 0), d) && zle(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_ZAPISZ + 1, 9, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO, 0, K1_OKNO_OTWORZ, 0, 0, 0, 0), d) && zle(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_OTWORZ, 0, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO, 1, K1_OKNO_OTWORZ, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_OKNO_PLIKOW, K1_STREFY_MAKS, K1_OKNO_ZAPISZ, 9, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_OKNO_PLIKOW, K1_STREFY_MAKS + 1, K1_OKNO_ZAPISZ, 9, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_OKNO_PLIKOW, 2, K1_OKNO_ZAPISZ, 9, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_POKAZ, K1_STREFY_MAKS, 0, 0, 0, 0, 0), o) && zle(K(K1_KOM_STREFA_POKAZ, 2, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_POKAZ, 0, 0, 0, 0, 0, 0), o) && zle(K(K1_KOM_STREFA_POKAZ, K1_STREFY_MAKS + 1, 0, 0, 0, 0, 0), o) &&
           zle(K(K1_KOM_STREFA_POKAZ, 2, 1, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_OKNO_PLIKOW_ODP, 2, K1_OKNO_ODMOWA, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_OKNO_PLIKOW_ODP, 2, K1_OKNO_MIEJSCE, 0, 0, 0, 0), d)); /* the place comes from skarbiec */
    EXPECT(zle(K(K1_KOM_OKNO_PLIKOW_ODP, 0, K1_OKNO_ODMOWA, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_STREFA_OKNO_ODP, 3, K1_OKNO_ANULOWANE, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_OKNO_ODP, 3, K1_OKNO_MIEJSCE, 12, 9, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO_ODP, 3, K1_OKNO_MIEJSCE, 0, 9, 0, 0), o) && zle(K(K1_KOM_STREFA_OKNO_ODP, 3, K1_OKNO_MIEJSCE, 12, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_OKNO_ODP, 3, K1_OKNO_ODMOWA, 12, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_SKARB_ZAPIS_STREFY, K1_FOLDER_DOKUMENTY, 2, 9, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_SKARB_ZAPIS_STREFY, 0, 2, 9, 0, 0, 0), d) && zle(K(K1_KOM_SKARB_ZAPIS_STREFY, 1, 0, 9, 0, 0, 0), d) &&
           zle(K(K1_KOM_SKARB_ZAPIS_STREFY, 1, 2, 0, 0, 0, 0), d) && zle(K(K1_KOM_SKARB_ZAPIS_STREFY, 1, 2, 9, 0, 0, 0), o));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_OKNO, d) && k1_komunikat_z_deskryptorem(K1_KOM_SKARB_ZAPIS_STREFY, d) &&
           k1_komunikat_z_deskryptorem(K1_KOM_STREFA_OKNO_ODP, o) && k1_komunikat_z_deskryptorem(K1_KOM_OKNO_PLIKOW, o) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_OKNO_PLIKOW_ODP, d));
}

void pliki_stref(void)
{
    przycisk();
    wybor_dla_strefy();
    okno_programu();
}
