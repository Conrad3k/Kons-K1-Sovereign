/* K1 — in-system test: an application of the Sklep whose program comes from its maker (0.14.0 step 3, ADR 0070; 0.32.6,
 * ADR 0132: Spotify too): the scenario of scripts/test-discord.sh and test-spotify.sh. The script adds the disks
 * "k1-test-sklep" (nadzorca's test of the Sklep: the test server, short waits) and "k1-test-<obraz>" (this scenario), an
 * empty K1-DANE and the test server, which plays the Sklep (a catalog with the application's layer) and its maker (the
 * newest package). This program installs the application from the Sklep and starts it again and again in the guest's mode
 * TRYB_APLIKACJA (gosc/aplikacja.c asks the test server); the script decides what the server answers each time and reads
 * what the guest's starting program and the program in the package said. 0.14.0 step 4: then the screen's description (the
 * disk "k1-test-opis") — the script checks the application's card in Ustawienia → Aplikacje. */
#include "k1_test.h"

#define INSTALACJA_S 1500
#define KATALOG_S 1800

static void instaluj(const char *obraz, int32_t strefa)
{
    int r = -2;
    for (int i = 0; i < KATALOG_S / 3 && r == -2; i++) { /* -2: the catalog not confirmed yet (its waiting) */
        r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, strefa, 0, K1_STREFA_INSTALUJ, 0, 0), NULL, INSTALACJA_S);
        if (r == -2)
            msleep(3000);
    }
    czekaj_strefa(0, 120);
    k1_log(TAG, "%s: instalacja: %s", obraz, r == 0 ? "zainstalowana" : "nieudana");
}

/* The application in the test mode, until its VMM ends; `n` — which start (the script's answers follow it) */
static void uruchom(const char *obraz, int32_t strefa, int n)
{
    int i, r;
    k1_log(TAG, "%s: start %d", obraz, n);
    r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, strefa, K1_STREFA_TRYB_APLIKACJA, 0, 0, 0), NULL, 10);
    for (i = 0; i < 100 && r == 0 && find_process("strefa") <= 0; i++)
        msleep(50);
    czekaj_strefa(0, 1200);
    k1_log(TAG, "%s: start %d skończony", obraz, n);
}

int t_paczka_scenariusz(const char *obraz, int32_t strefa, int starty)
{
    int i;
    for (i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    for (i = 0; i < 1200 && !jest_adres(); i++)
        msleep(100);
    k1_log(TAG, "%s: test paczki producenta, sieć %s", obraz, jest_adres() ? "jest" : "BRAK");
    instaluj(obraz, strefa);
    for (i = 1; i <= starty; i++)
        uruchom(obraz, strefa, i);
    k1_log(TAG, "%s: koniec scenariusza", obraz);
    return t_opis_scenariusz(); /* 0.14.0 step 4: the screen's description — the script clicks Ustawienia by names */
}
