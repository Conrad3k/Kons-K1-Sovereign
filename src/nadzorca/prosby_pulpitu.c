/* K1 nadzorca — what the desktop (gui) asks for on its channel: an application, power off, sleep, "Zablokuj", the
 * answers of gui's windows (the password screen: haslo_ekran.c). Part of nadzorca (see main.c). */
#include "nadzorca.h"

void wylacz(int restart)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_WYLACZANIE, 0, restart ? 1 : 0, 0, 0, 0, 0);
    k1_log(TAG, "%s na prośbę pulpitu", restart ? "ponowne uruchamianie" : "wyłączanie");
    /* 0.10.7 step 6 (T7): the screen "Wyłączanie" at once, over every window, until the end */
    if (sterowanie < 0 || k1_kanal_wyslij(sterowanie, &k, sizeof k, -1) != 0)
        k1_log(TAG, "ekran wyłączania: ekran nie przyjął prośby");
    else
        k1_log(TAG, "ekran wyłączania: prośba wysłana do ekranu");
    strefy_przed_wylaczeniem(restart); /* wylacz_teraz once the zones closed and the screen was shown (strefy_zamyk.c) */
}

void wylacz_teraz(int restart)
{
    kill(1, restart ? SIGINT : SIGTERM); /* init: SIGTERM = power off, SIGINT = restart */
}

void obsluz_gui(void)
{
    int i;
    for (i = 0; i < 16 && gui_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(gui_kanal, K1_UID_GUI, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(gui_kanal);
            gui_kanal = -1;
            return;
        }
        /* start an application, power off, sleep, "Zablokuj" … */
        if (w != K1_ODB_JEST ||
            (k.typ != K1_KOM_URUCHOM && k.typ != K1_KOM_WYLACZ && k.typ != K1_KOM_URUCHOM_STREFE &&
             k.typ != K1_KOM_STREFA_FOKUS && k.typ != K1_KOM_OTWORZ_AKTUALIZACJE && k.typ != K1_KOM_POBRANIE_DECYZJA &&
             k.typ != K1_KOM_OKNO_PLIKOW_ODP && k.typ != K1_KOM_POWIADOMIENIE_ODP && k.typ != K1_KOM_POWITANIE_DYSK && k.typ != K1_KOM_KOMPUTER &&
             k.typ != K1_KOM_BATERIA_OKIENKO && k.typ != K1_KOM_POKAZ_USTAWIENIA && /* 0.11.8, 0.12.3: popovers */
             (k.typ != K1_KOM_OCHRONA || (k.a != K1_OCHR_MOJE_DANE && k.a != K1_OCHR_USB_ZGODA)) && /* 0.13.0 steps 2, 5 */
             (k.typ != K1_KOM_AKT_PROSBA || k.a != K1_AKT_P_ZAINSTALUJ)) || /* 0.10.5 step 2b: the window's button */
            (k.typ == K1_KOM_URUCHOM_STREFE && (k.b != 0 || k.c != 0))) { /* a test guest, an image: the test only */
            k1_log(TAG, "odrzucono prośbę od pulpitu");
            continue;
        }
        if (k.typ == K1_KOM_OCHRONA && k.a == K1_OCHR_USB_ZGODA) { /* 0.13.0 step 5: "Pozwól" / "Nie pozwalaj" */
            wejscia_zgoda(k.b, k.c);
        } else if (k.typ == K1_KOM_OCHRONA) {
            tpm_moje_dane();
        } else if (k.typ == K1_KOM_BATERIA_OKIENKO) {
            bateria_okienko_prosba(k.a);
        } else if (k.typ == K1_KOM_POKAZ_USTAWIENIA) {
            ustawienia_miejsce_prosba(k.a);
        } else if (k.typ == K1_KOM_POBRANIE_DECYZJA) { /* 0.11.0 step 2: the user's answer in the window (strefy_pliki.c) */
            pobranie_decyzja(&k);
        } else if (k.typ == K1_KOM_OKNO_PLIKOW_ODP) { /* 0.28.5: no file for a zone's program (strefy_okno.c) */
            strefa_okno_odp(&k);
        } else if (k.typ == K1_KOM_POWIADOMIENIE_ODP) { /* 0.32.0: a notification clicked or closed (strefy_powiad.c) */
            strefa_powiad_odp(&k);
        } else if (k.typ == K1_KOM_POWITANIE_DYSK) { /* 0.28.5: "Użyj K1 z tego komputera" */
            powitanie_dysk();
        } else if (k.typ == K1_KOM_KOMPUTER) { /* 0.29.0: "Twój komputer" of the welcome screen */
            komputer_prosba(k.a);
        } else if (k.typ == K1_KOM_OTWORZ_AKTUALIZACJE) { /* 0.10.5 step 1: from the window of a failed try */
            otworz_aktualizacje();
        } else if (k.typ == K1_KOM_AKT_PROSBA) { /* 0.10.5 step 2b: "Zainstaluj" in the window of a waiting version */
            akt_prosba(k.a);
        } else if (k.typ == K1_KOM_STREFA_FOKUS) { /* 0.10.1 step 3: the rozdzielacz's order */
            strefa_fokus(k.a);
        } else if (k.typ == K1_KOM_URUCHOM_STREFE) {
            strefa_uruchom(k.a, 0, 0);
        } else if (k.typ == K1_KOM_URUCHOM) {
            if (k.a == K1_APL_INSTALACJA)
                powitanie_instalator(k.b);
            uruchom_aplikacje(k.a);
            if (k.a == K1_APL_PLIKI && (k.b != 0 || k.c != 0) && plik_kanal[K1_APL_PLIKI] >= 0) { /* a file, a folder or Kosz */
                struct k1_komunikat p = k1_komunikat_nowy(K1_KOM_PLIKI_POKAZ, 0, k.b, k.c, 0, 0, 0);
                k1_kanal_wyslij(plik_kanal[K1_APL_PLIKI], &p, sizeof p, -1);
            }
        } else if (k.a == 3) {
            sen_prosba("menu Start");
        } else if ((k.a == 2 || k.a == 4) && !blokada_mozliwa()) {
            k1_log(TAG, "%s odrzucone: magazyn danych bez hasła", k.a == 2 ? "zablokowanie" : "wylogowanie");
        } else if (k.a == 2) { /* 0.30.0 (ADR 0114): the windows wait under the password screen, as after sleep */
            k1_log(TAG, "zablokowanie na prośbę pulpitu: okna zostają");
            blokada_zaloz();
        } else if (k.a == 4) {
            k1_log(TAG, "wylogowanie na prośbę pulpitu: zamykam aplikacje i magazyn danych");
            zamknij_sesje();
            return; /* our channel to gui closes with it */
        } else {
            wylacz(k.a);
        }
    }
}
