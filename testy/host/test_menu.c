/* Host tests of the menu under the right mouse button (0.8.2 step 5, src/przybornik/k1_menu.c): the rows of a file's
 * menu for every type and place, "Otwórz za pomocą" and "Wyślij do" with the programs of the zones (0.28.5), the message for a file nothing opens, the layout and
 * hit testing, drawing at the edges of an image, and wrapping text (0.10.7 step 3: k1_zawin, also Pliki's details).
 * ASan/UBSan build. */
#include <stdlib.h>
#include <string.h>

#include "k1_dokument.h"
#include "k1_menu.h"
#include "k1_test_host.h"
#include "k1_uslugi.h"

/* The row with action `a` (first), or -1. */
static int wiersz(const struct k1_menu *m, int a)
{
    for (int i = 0; i < m->n; i++)
        if (m->p[i].styl == K1_MS_WIERSZ && m->p[i].akcja == a)
            return i;
    return -1;
}

static int czynne(const struct k1_menu *m, int a)
{
    int i = wiersz(m, a);
    return i >= 0 && !m->p[i].wyszarzona;
}

/* The zones that take files (0.28.5): a K1 without anything from the Sklep, and with Discord and LibreOffice. */
#define Z(s) (1u << (K1_STREFA_##s - 1))
#define SESJE (Z(OGOLNA) | Z(BANK) | Z(PRYWATNA))
#define WSZYSTKIE (SESJE | Z(DISCORD) | Z(LIBREOFFICE))
#define PROGRAM(s) (K1_PROGRAM_STREFY + K1_STREFA_##s)

/* Every type in Pliki and on the desktop: what the menu offers follows K1_OTWIERANIE and K1_OTWIERANIE_STREF. */
static void typy(uint32_t strefy)
{
    struct k1_menu m;
    for (int typ = 1; typ <= K1_TYPY_MAKS; typ++) {
        int a[K1_PROGRAMOW_MAKS], ma = k1_dok_programy(typ, strefy, a) > 0;
        for (int gdzie = K1_MM_PLIKI; gdzie <= K1_MM_PULPIT; gdzie++) {
            k1_menu_pliku(&m, (enum k1_menu_miejsce)gdzie, 0, typ, strefy);
            EXPECT(wiersz(&m, K1_MA_OTWORZ) == 0 && m.p[0].mocna);
            EXPECT(czynne(&m, K1_MA_OTWORZ) == ma && czynne(&m, K1_MA_ZA_POMOCA)); /* 0.11.0: the sessions open any type */
            EXPECT(czynne(&m, K1_MA_WYSLIJ_DO) && m.p[wiersz(&m, K1_MA_WYSLIJ_DO)].podmenu);
            EXPECT(wiersz(&m, K1_MA_ZA_POMOCA) == 1 && m.p[1].podmenu);
            EXPECT(ma || strstr(m.p[0].podpowiedz, k1_dok_ze_sklepu(typ) != 0 ? "LibreOffice. Znajdziesz go w Sklepie"
                                                                             : "nie ma jeszcze aplikacji") != NULL);
            EXPECT(czynne(&m, K1_MA_NAZWA) && czynne(&m, K1_MA_USUN));
            EXPECT((wiersz(&m, K1_MA_POKAZ) >= 0) == (gdzie == K1_MM_PULPIT));
            EXPECT(wiersz(&m, K1_MA_PRZYWROC) < 0 && wiersz(&m, K1_MA_IMPORTUJ) < 0);
        }
    }
}

static void t_typy(void)
{
    struct k1_menu m;
    typy(0);
    typy(SESJE);
    typy(WSZYSTKIE);
    /* today: text — Notatki, pictures — Podgląd, PDF — the browser, .docx — LibreOffice once installed; ZIP — nothing */
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_TEKST, SESJE);
    EXPECT(czynne(&m, K1_MA_OTWORZ));
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_WEBP, SESJE);
    EXPECT(czynne(&m, K1_MA_OTWORZ));
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_PDF, SESJE);
    EXPECT(czynne(&m, K1_MA_OTWORZ));
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_DOCX, SESJE);
    EXPECT(!czynne(&m, K1_MA_OTWORZ));
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_DOCX, WSZYSTKIE);
    EXPECT(czynne(&m, K1_MA_OTWORZ));
    k1_menu_pliku(&m, K1_MM_PULPIT, 0, K1_TYP_ZIP, WSZYSTKIE);
    EXPECT(!czynne(&m, K1_MA_OTWORZ) && czynne(&m, K1_MA_ZA_POMOCA) && czynne(&m, K1_MA_POKAZ));
}

static void t_miejsca(void)
{
    struct k1_menu m;
    /* many selected (0.8.2 step 6): only what can be done to all of them */
    k1_menu_wielu(&m, K1_MM_PLIKI, 12);
    EXPECT(strcmp(m.p[0].tekst, "Zaznaczone: 12") == 0 && m.p[0].styl == K1_MS_TEKST && czynne(&m, K1_MA_USUN) &&
           wiersz(&m, K1_MA_OTWORZ) < 0 && wiersz(&m, K1_MA_NAZWA) < 0);
    k1_menu_wielu(&m, K1_MM_PLIKI, K1_MENU_OTWORZ_NARAZ);
    EXPECT(czynne(&m, K1_MA_OTWORZ) && czynne(&m, K1_MA_USUN));
    k1_menu_wielu(&m, K1_MM_KOSZ, 2);
    EXPECT(czynne(&m, K1_MA_PRZYWROC) && czynne(&m, K1_MA_NA_ZAWSZE) && wiersz(&m, K1_MA_USUN) < 0);
    k1_menu_wielu(&m, K1_MM_PENDRIVE, 3);
    EXPECT(czynne(&m, K1_MA_IMPORTUJ) && czynne(&m, K1_MA_OTWORZ) && m.n == 4);
    k1_menu_pliku(&m, K1_MM_PLIKI, 1, 0, SESJE); /* a folder: into it, no applications */
    EXPECT(czynne(&m, K1_MA_OTWORZ) && wiersz(&m, K1_MA_ZA_POMOCA) < 0 && czynne(&m, K1_MA_NAZWA) && czynne(&m, K1_MA_USUN));
    EXPECT(wiersz(&m, K1_MA_WYSLIJ_DO) < 0); /* a folder does not go to a session */
    k1_menu_pliku(&m, K1_MM_PULPIT, 1, 0, SESJE);
    EXPECT(wiersz(&m, K1_MA_POKAZ) >= 0 && wiersz(&m, K1_MA_ZA_POMOCA) < 0);
    k1_menu_pliku(&m, K1_MM_KOSZ, 0, K1_TYP_TEKST, SESJE); /* Kosz: back, or for good */
    EXPECT(m.n == 3 && czynne(&m, K1_MA_PRZYWROC) && czynne(&m, K1_MA_NA_ZAWSZE) && m.p[2].akcent);
    EXPECT(wiersz(&m, K1_MA_OTWORZ) < 0 && wiersz(&m, K1_MA_USUN) < 0 && wiersz(&m, K1_MA_NAZWA) < 0);
    k1_menu_pliku(&m, K1_MM_PENDRIVE, 0, K1_TYP_JPEG, SESJE); /* a stick: opened there (0.30.0), or taken over */
    EXPECT(czynne(&m, K1_MA_OTWORZ) && czynne(&m, K1_MA_ZA_POMOCA) && czynne(&m, K1_MA_WYSLIJ_DO) && czynne(&m, K1_MA_IMPORTUJ));
    EXPECT(wiersz(&m, K1_MA_NAZWA) < 0 && wiersz(&m, K1_MA_USUN) < 0);
    k1_menu_pliku(&m, K1_MM_PENDRIVE, 1, 0, SESJE);
    EXPECT(m.n == 1 && czynne(&m, K1_MA_OTWORZ));
}

/* 0.30.0 (ADR 0116): a stick K1 writes on, and copies onto it from the menu of K1's own files. */
static void t_pendrive_zapis(void)
{
    struct k1_menu m;
    char opis[400];
    for (int folder = 0; folder <= 1; folder++) { /* no Kosz there: "Usuń na zawsze" */
        k1_menu_pliku(&m, K1_MM_PENDRIVE_ZAPIS, folder, folder ? 0 : K1_TYP_JPEG, SESJE);
        EXPECT(czynne(&m, K1_MA_NAZWA) && czynne(&m, K1_MA_NA_ZAWSZE) && wiersz(&m, K1_MA_USUN) < 0 &&
               (wiersz(&m, K1_MA_IMPORTUJ) >= 0) == !folder);
    }
    k1_menu_wielu(&m, K1_MM_PENDRIVE_ZAPIS, 20);
    EXPECT(czynne(&m, K1_MA_IMPORTUJ) && czynne(&m, K1_MA_NA_ZAWSZE) && wiersz(&m, K1_MA_OTWORZ) < 0);
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_JPEG, SESJE);
    k1_menu_na_pendrive(&m, 1, "KINGSTON");
    k1_menu_na_pendrive(&m, 3, "Łódź 2026");
    EXPECT(m.n == 8 && wiersz(&m, K1_MA_NA_PENDRIVE) == wiersz(&m, K1_MA_WYSLIJ_DO) + 1 && m.p[3].arg == 1 && m.p[4].arg == 3 &&
           m.p[5].styl == K1_MS_KRESKA && m.p[6].akcja == K1_MA_NAZWA && strcmp(m.p[3].tekst, "Kopiuj na „KINGSTON”") == 0);
    k1_menu_opis(&m, 0, 0, opis, sizeof opis); /* a label is the user's text: never in the log */
    EXPECT(strstr(opis, "KINGSTON") == NULL && strstr(opis, "Kopiuj na Pendrive 1 ") != NULL && strstr(opis, "Kopiuj na Pendrive 3 ") != NULL);
    k1_menu_wielu(&m, K1_MM_PLIKI, 20); /* only "Usuń" under the title: the copies come under the hairline */
    k1_menu_na_pendrive(&m, 1, "A");
    k1_menu_na_pendrive(&m, 2, "B");
    EXPECT(m.n == 5 && m.p[1].styl == K1_MS_KRESKA && m.p[2].arg == 1 && m.p[3].arg == 2 && m.p[4].akcja == K1_MA_USUN);
    while (m.n < K1_MENU_MAKS)
        k1_menu_dodaj(&m, "x", K1_MA_USUN, 0);
    k1_menu_na_pendrive(&m, 4, "C"); /* a full menu stays as it is */
    EXPECT(m.n == K1_MENU_MAKS && m.p[2].arg == 1 && m.p[4].akcja == K1_MA_USUN);
}

/* What a double click opens a type with: the one chosen, else the first that can be offered now. */
static void t_czym_otworzyc(void)
{
    /* Pliki was "none chosen" (0.8.0–0.8.2) */
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_TEKST, K1_APL_NOTATKI, SESJE) == K1_APL_NOTATKI);
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_TEKST, K1_APL_PLIKI, SESJE) == K1_APL_NOTATKI);
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_JPEG, K1_APL_PLIKI, SESJE) == K1_APL_PODGLAD);
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_JPEG, K1_APL_NOTATKI, SESJE) == K1_APL_PODGLAD); /* Notatki opens no pictures */
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_ZIP, K1_APL_PLIKI, WSZYSTKIE) == 0 && k1_dok_czym_otworzyc(K1_TYP_INNY, 0, WSZYSTKIE) == 0);
    EXPECT(k1_dok_czym_otworzyc(0, K1_APL_NOTATKI, SESJE) == 0 &&
           k1_dok_czym_otworzyc(K1_TYPY_MAKS + 1, K1_APL_PLIKI, SESJE) == 0);
    /* 0.28.5 (ADR 0104): the programs of the zones — a chosen one that is not installed any more falls back */
    EXPECT(k1_dok_domyslna(K1_TYP_PDF) == PROGRAM(OGOLNA) && k1_dok_domyslna(K1_TYP_XLSX) == PROGRAM(LIBREOFFICE) &&
           k1_dok_domyslna(K1_TYP_TEKST) == K1_APL_NOTATKI && k1_dok_domyslna(K1_TYP_ARCHIWUM) == K1_APL_PLIKI);
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_PDF, K1_APL_PLIKI, SESJE) == PROGRAM(OGOLNA));
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_PDF, PROGRAM(BANK), SESJE) == PROGRAM(BANK));
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_ODT, PROGRAM(LIBREOFFICE), SESJE) == 0);
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_ODT, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE));
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_TEKST, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE));
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_TEKST, PROGRAM(LIBREOFFICE), SESJE) == K1_APL_NOTATKI);
    EXPECT(k1_dok_ze_sklepu(K1_TYP_ODT) == K1_STREFA_LIBREOFFICE && k1_dok_ze_sklepu(K1_TYP_ZIP) == 0);
    /* 0.28.7: LibreOffice opens what it reads, after the program that shows it best */
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_PDF, K1_APL_PLIKI, WSZYSTKIE) == PROGRAM(OGOLNA) &&
           k1_dok_czym_otworzyc(K1_TYP_PDF, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE) &&
           k1_dok_czym_otworzyc(K1_TYP_PDF, PROGRAM(LIBREOFFICE), SESJE) == PROGRAM(OGOLNA)); /* chosen, not installed yet */
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_PNG, K1_APL_PLIKI, WSZYSTKIE) == K1_APL_PODGLAD &&
           k1_dok_czym_otworzyc(K1_TYP_PNG, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE));
    EXPECT(k1_dok_czym_otworzyc(K1_TYP_CSV, K1_APL_PLIKI, WSZYSTKIE) == PROGRAM(LIBREOFFICE) &&
           k1_dok_czym_otworzyc(K1_TYP_CSV, K1_APL_PLIKI, SESJE) == K1_APL_NOTATKI &&
           k1_dok_czym_otworzyc(K1_TYP_HTML, K1_APL_PLIKI, SESJE) == PROGRAM(OGOLNA));
    /* a number is one program: an application, or a zone that opens the type */
    EXPECT(k1_program_strefy(PROGRAM(DISCORD)) == K1_STREFA_DISCORD && k1_program_strefy(K1_APL_NOTATKI) == 0 &&
           k1_program_strefy(K1_PROGRAM_STREFY) == 0 && k1_program_strefy(K1_PROGRAM_STREFY + K1_STREFY_MAKS + 1) == 0);
    EXPECT(!k1_dok_otwiera(PROGRAM(DISCORD), K1_TYP_PNG) && !k1_dok_otwiera(PROGRAM(LIBREOFFICE), K1_TYP_MP3) &&
           !k1_dok_otwiera(PROGRAM(OGOLNA), K1_TYP_TIFF));
}

/* The names of the programs as the user sees them. */
static void t_nazwy(void)
{
    char t[64];
    EXPECT(strcmp(k1_program_nazwa(K1_APL_NOTATKI, t, sizeof t), "Notatki") == 0);
    EXPECT(strcmp(k1_program_nazwa(PROGRAM(LIBREOFFICE), t, sizeof t), "LibreOffice") == 0);
    EXPECT(strcmp(k1_program_nazwa(PROGRAM(BANK), t, sizeof t), "Przeglądarka · Bank") == 0);
}

static void t_za_pomoca(void)
{
    struct k1_menu m;
    int a[2] = { K1_APL_PODGLAD, K1_APL_NOTATKI };
    k1_menu_za_pomoca(&m, K1_TYP_TEKST, K1_APL_PLIKI, SESJE, 0); /* Notatki, a hairline, the three sessions (0.11.0 step 3) */
    EXPECT(m.n == 5 && m.p[0].akcja == K1_MA_APLIKACJA && m.p[0].arg == K1_APL_NOTATKI && m.p[0].zaznaczona);
    EXPECT(strcmp(m.p[0].tekst, "Notatki") == 0 && wiersz(&m, K1_MA_ZAWSZE) < 0 && m.p[1].styl == K1_MS_KRESKA);
    EXPECT(m.p[2].akcja == K1_MA_W_SESJI && m.p[2].arg == K1_STREFA_OGOLNA && strcmp(m.p[2].tekst, "Przeglądarka · Ogólna") == 0);
    EXPECT(m.p[3].arg == K1_STREFA_BANK && m.p[4].arg == K1_STREFA_PRYWATNA && czynne(&m, K1_MA_W_SESJI));
    k1_menu_za_pomoca(&m, K1_TYP_PNG, K1_APL_PODGLAD, SESJE, 0);
    EXPECT(m.n == 5 && m.p[0].arg == K1_APL_PODGLAD && strcmp(m.p[0].tekst, "Podgląd") == 0);
    /* 0.28.5: LibreOffice installed — a second program for text, "Zawsze otwieraj", then the sessions; all fit the menu */
    k1_menu_za_pomoca(&m, K1_TYP_TEKST, PROGRAM(LIBREOFFICE), WSZYSTKIE, 0);
    EXPECT(m.n == 8 && m.p[1].arg == PROGRAM(LIBREOFFICE) && m.p[1].zaznaczona && !m.p[0].zaznaczona &&
           m.p[3].akcja == K1_MA_ZAWSZE && m.p[4].styl == K1_MS_KRESKA && m.p[7].arg == K1_STREFA_PRYWATNA);
    EXPECT(k1_menu_wys(&m) <= K1_MENU_WYS_MAKS);
    k1_menu_za_pomoca(&m, K1_TYP_PDF, K1_APL_PLIKI, WSZYSTKIE, 0); /* the sessions are its programs: not listed again */
    EXPECT(m.n == 6 && m.p[0].akcja == K1_MA_APLIKACJA && m.p[0].arg == PROGRAM(OGOLNA) && m.p[0].zaznaczona &&
           m.p[3].arg == PROGRAM(LIBREOFFICE) && m.p[5].akcja == K1_MA_ZAWSZE && wiersz(&m, K1_MA_W_SESJI) < 0);
    k1_menu_za_pomoca(&m, K1_TYP_ZIP, K1_APL_PLIKI, WSZYSTKIE, 0); /* nothing opens it: the sessions of the browser only */
    EXPECT(m.n == 3 && m.p[0].akcja == K1_MA_W_SESJI);
    k1_menu_podmenu(&m, K1_MA_WYSLIJ_DO, K1_TYP_PDF, K1_APL_PLIKI, SESJE, 0); /* "Wyślij do": not the test zone */
    EXPECT(m.n == 3 && m.p[0].akcja == K1_MA_DO_SESJI && m.p[0].arg == K1_STREFA_OGOLNA && wiersz(&m, K1_MA_APLIKACJA) < 0);
    k1_menu_podmenu(&m, K1_MA_WYSLIJ_DO, K1_TYP_ZIP, K1_APL_PLIKI, WSZYSTKIE, 0); /* and the installed applications */
    EXPECT(m.n == 5 && m.p[3].arg == K1_STREFA_DISCORD && strcmp(m.p[3].tekst, "Discord") == 0 &&
           m.p[4].arg == K1_STREFA_LIBREOFFICE && strcmp(m.p[4].tekst, "LibreOffice") == 0);
    for (int i = 0; i < m.n; i++)
        EXPECT(m.p[i].arg != K1_STREFA_PROBNA && m.p[i].arg != K1_STREFA_POBIERANIE);
    for (int t = 1; t <= K1_TYPY_MAKS; t++) { /* never Pliki itself */
        k1_menu_za_pomoca(&m, t, K1_APL_PLIKI, WSZYSTKIE, 0);
        for (int i = 0; i < m.n; i++)
            EXPECT(m.p[i].akcja != K1_MA_APLIKACJA || m.p[i].arg != K1_APL_PLIKI);
    }
    /* two programs: both, the one used now marked, then "Zawsze otwieraj tą aplikacją" */
    k1_menu_programow(&m, a, 2, K1_APL_NOTATKI, 1);
    EXPECT(m.n == 4 && !m.p[0].zaznaczona && m.p[1].zaznaczona && m.p[2].styl == K1_MS_KRESKA);
    EXPECT(m.p[3].akcja == K1_MA_ZAWSZE && m.p[3].zaznaczona && czynne(&m, K1_MA_ZAWSZE));
    k1_menu_programow(&m, a, 2, K1_APL_PODGLAD, 0);
    EXPECT(m.p[0].zaznaczona && !m.p[3].zaznaczona);
}

/* "Zawsze otwieraj": the type and the others of its family the program opens. */
static void t_zawsze(void)
{
    struct k1_komunikat u[K1_TYPY_MAKS];
    int n = k1_menu_zawsze(K1_TYP_PDF, PROGRAM(BANK), u);
    EXPECT(n == 1 && u[0].typ == K1_KOM_USTAW && u[0].a == K1_UST_OTWIERANIE + K1_TYP_PDF - 1 && u[0].b == PROGRAM(BANK));
    n = k1_menu_zawsze(K1_TYP_DOCX, PROGRAM(LIBREOFFICE), u);
    EXPECT(n == 5); /* ODT, DOCX, DOC, RTF, the other documents — not text, not the sheets */
    for (int i = 0; i < n; i++)
        EXPECT(k1_ustawienie_poprawne(u[i].a, u[i].b) && k1_typ_rodzina(u[i].a - K1_UST_OTWIERANIE + 1) == k1_typ_rodzina(K1_TYP_DOCX));
    n = k1_menu_zawsze(K1_TYP_PNG, PROGRAM(LIBREOFFICE), u);
    EXPECT(n == 5); /* 0.28.7: the pictures, every one of them */
    EXPECT(k1_menu_zawsze(K1_TYP_MP3, PROGRAM(LIBREOFFICE), u) == 0);
}

static void t_bez_aplikacji(void)
{
    struct k1_menu m, n;
    k1_menu_bez_aplikacji(&m, K1_TYP_ODT, 1); /* 0.28.5: the program waits in the Sklep */
    EXPECT(strcmp(m.p[1].tekst, "Ten plik otwiera LibreOffice. Znajdziesz go w Sklepie.") == 0 && czynne(&m, K1_MA_POKAZ));
    k1_menu_bez_aplikacji(&m, K1_TYP_INNY, 1);
    EXPECT(m.p[0].styl == K1_MS_TEKST && strcmp(m.p[0].tekst, "Plik") == 0);
    EXPECT(strcmp(m.p[1].tekst, K1_MENU_BEZ_APLIKACJI) == 0); /* whole, not cut by the row's buffer */
    EXPECT(czynne(&m, K1_MA_POKAZ) && k1_menu_pod(&m, 40, k1_menu_y(&m, 0) + 10) < 0);
    k1_menu_bez_aplikacji(&n, K1_TYP_ZIP, 0);
    EXPECT(n.n == 2 && wiersz(&n, K1_MA_POKAZ) < 0);
    /* the sentence takes several lines: the panel is higher than with a row of text */
    EXPECT(k1_menu_y(&m, 2) - k1_menu_y(&m, 1) >= 3 * K1_MENU_LINIA);
    EXPECT(k1_menu_wys(&m) <= K1_MENU_WYS_MAKS);
}

/* The centre of every row to click hits that row, in every menu (the rows below a hairline, too). */
static void t_trafienie(void)
{
    struct k1_menu m;
    int a[2] = { K1_APL_PODGLAD, K1_APL_NOTATKI };
    for (int gdzie = K1_MM_PLIKI; gdzie <= K1_MM_PENDRIVE_ZAPIS; gdzie++)
        for (int folder = 0; folder <= 1; folder++)
            for (int typ = folder ? 0 : 1; typ <= (folder ? 0 : K1_TYPY_MAKS); typ++) {
                int czynnych = 0;
                k1_menu_pliku(&m, (enum k1_menu_miejsce)gdzie, folder, typ, SESJE);
                for (int i = 0; i < m.n; i++) {
                    int czynny = m.p[i].styl == K1_MS_WIERSZ && !m.p[i].wyszarzona;
                    int32_t y = k1_menu_y(&m, i) + (m.p[i].styl == K1_MS_WIERSZ ? K1_MENU_WIERSZ / 2 - 2 : 4); /* as k1_menu_opis */
                    czynnych += czynny;
                    EXPECT(k1_menu_pod(&m, m.szer / 2, y) == (czynny ? i : -1));
                }
                EXPECT(czynnych >= 1);
            }
    k1_menu_programow(&m, a, 2, K1_APL_PODGLAD, 0); /* "Zawsze otwieraj" below its hairline */
    EXPECT(k1_menu_pod(&m, 40, k1_menu_y(&m, 3) + K1_MENU_WIERSZ / 2 - 2) == 3);
    k1_menu_bez_aplikacji(&m, K1_TYP_ZIP, 1); /* "Pokaż w Plikach" below the text and its hairline */
    EXPECT(k1_menu_pod(&m, 40, k1_menu_y(&m, 3) + K1_MENU_WIERSZ / 2 - 2) == 3);
    EXPECT(k1_menu_pod(&m, 40, k1_menu_y(&m, 1) + 30) == -1);
}

static void t_uklad(void)
{
    struct k1_menu m, p;
    int32_t x, y, px, py;
    char opis[400];
    k1_menu_pliku(&m, K1_MM_PULPIT, 0, K1_TYP_TEKST, SESJE);
    EXPECT(k1_menu_wys(&m) == 6 + 6 * K1_MENU_WIERSZ + K1_MENU_KRESKA + 6 && k1_menu_wys(&m) <= K1_MENU_WYS_MAKS); /* + Wyślij do */
    /* rows: the one under a point; not the hairline */
    EXPECT(k1_menu_pod(&m, 50, k1_menu_y(&m, 0) + 2) == 0 && k1_menu_pod(&m, 50, k1_menu_y(&m, 2) + 10) == 2);
    EXPECT(k1_menu_pod(&m, 50, k1_menu_y(&m, 4) + 2) == -1 && k1_menu_pod(&m, 2, k1_menu_y(&m, 0) + 2) == -1);
    EXPECT(k1_menu_pod(&m, K1_MENU_SZER - 3, k1_menu_y(&m, 0) + 2) == -1 && k1_menu_pod(&m, 50, -5) == -1);
    k1_menu_opis(&m, 100, 200, opis, sizeof opis);
    EXPECT(strncmp(opis, "Otwórz 216,", 12) == 0 && strstr(opis, "; Usuń 216,") != NULL && strstr(opis, "Pokaż w Plikach") != NULL);
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_ZIP, SESJE); /* muted rows are not clicked and not logged */
    EXPECT(k1_menu_pod(&m, 50, k1_menu_y(&m, 0) + 2) == -1 && k1_menu_pod(&m, 50, k1_menu_y(&m, 1) + 2) == 1);
    k1_menu_opis(&m, 0, 0, opis, sizeof opis);
    EXPECT(strncmp(opis, "Otwórz za pomocą ", 18) == 0 && strstr(opis, "Otwórz ") == opis && strstr(opis, "Wyślij do ") != NULL);
    k1_menu_opis(&m, 0, 0, opis, 8); /* too small: cut at a whole row (here none) */
    EXPECT(opis[0] == '\0');
    /* at the pointer; to the left of it / above it near the edges */
    k1_menu_polozenie(&m, 300, 100, 920, 560, &x, &y);
    EXPECT(x == 300 && y == 100);
    k1_menu_polozenie(&m, 900, 550, 920, 560, &x, &y);
    EXPECT(x == 900 - K1_MENU_SZER && y == 550 - k1_menu_wys(&m));
    k1_menu_polozenie(&m, 5, 5, 100, 100, &x, &y); /* an area smaller than the menu: never above or left of it */
    EXPECT(x >= 8 - K1_MENU_SZER && y >= 8);
    /* the submenu beside the row, on the left when the right has no room */
    k1_menu_pliku(&m, K1_MM_PLIKI, 0, K1_TYP_TEKST, SESJE);
    k1_menu_za_pomoca(&p, K1_TYP_TEKST, 0, SESJE, 0);
    k1_menu_podmenu_polozenie(&m, 1, &p, 300, 100, 1280, 800, &px, &py);
    EXPECT(px == 300 + K1_MENU_SZER - 4 && py == 100 + k1_menu_y(&m, 1) - 6);
    k1_menu_podmenu_polozenie(&m, 1, &p, 1280 - K1_MENU_SZER - 8, 100, 1280, 800, &px, &py);
    EXPECT(px + K1_MENU_SZER_POD <= 1280 - K1_MENU_SZER - 8 + 4);
    k1_menu_podmenu_polozenie(&m, 1, &p, 300, 790, 1280, 800, &px, &py);
    EXPECT(py + k1_menu_wys(&p) <= 800 - 8);
}

static void t_rysowanie(void)
{
    struct k1_obraz o = { calloc(300 * 200, 4), 300, 200, 300 };
    struct k1_menu m, p;
    int i, rysowane = 0;
    EXPECT(o.px != NULL);
    if (o.px == NULL)
        return;
    k1_menu_pliku(&m, K1_MM_PULPIT, 0, K1_TYP_PDF, SESJE);
    k1_menu_bez_aplikacji(&p, K1_TYP_PDF, 1);
    for (int ciemny = 0; ciemny <= 1; ciemny++) { /* partly outside the image on every side: clipped, no ASan error */
        k1_menu_rysuj(&o, k1_motyw(ciemny), &m, -100, -50, 0);
        k1_menu_rysuj(&o, k1_motyw(ciemny), &m, 200, 120, 4);
        k1_menu_rysuj(&o, k1_motyw(ciemny), &p, 10, 10, -1);
    }
    for (i = 0; i < 300 * 200; i++)
        rysowane += o.px[i] != 0;
    EXPECT(rysowane > 300 * 200 / 4);
    free(o.px);
}

/* Every line k1_zawin gives fits the width; what it gives, joined again, is the text (without the spaces it broke at). */
struct linie {
    char razem[256];
    int za_szeroka;
};

static void linia_testu(const char *t, int nr, void *k)
{
    struct linie *l = k;
    (void)nr;
    l->za_szeroka |= k1_tekst_szer(K1_CZ_MALA, t) > 100;
    strncat(l->razem, t, sizeof l->razem - strlen(l->razem) - 1);
}

static void t_zawijanie(void)
{
    struct linie l = { "", 0 };
    EXPECT(k1_zawin("Folder", 100, K1_CZ_MALA, NULL, NULL) == 1);
    EXPECT(k1_zawin("", 100, K1_CZ_MALA, NULL, NULL) == 0);
    EXPECT(k1_zawin("raz dwa trzy cztery pięć sześć siedem", 100, K1_CZ_MALA, NULL, NULL) >= 3);
    /* one word much longer than the line, Polish letters in it: broken between characters, never cut */
    const char *dlugie = "Sprawozdanie_końcowe_źdźbło_żółć_2026_wersja_ostateczna.txt";
    int n = k1_zawin(dlugie, 100, K1_CZ_MALA, linia_testu, &l);
    EXPECT(n >= 3);
    EXPECT(!l.za_szeroka);
    EXPECT(strcmp(l.razem, dlugie) == 0);
    l = (struct linie){ "", 0 };
    EXPECT(k1_zawin("Usunięcie na zawsze za 30 dni", 100, K1_CZ_MALA, linia_testu, &l) == 2 && !l.za_szeroka);
}

int main(void)
{
    t_zawijanie();
    t_typy();
    t_miejsca();
    t_pendrive_zapis();
    t_czym_otworzyc();
    t_nazwy();
    t_za_pomoca();
    t_zawsze();
    t_bez_aplikacji();
    t_trafienie();
    t_uklad();
    t_rysowanie();
    return K1_TEST_KONIEC("test_menu");
}
