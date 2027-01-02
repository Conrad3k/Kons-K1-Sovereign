/* K1 — what the windows of the writing program say (0.10.5 step 1): Instalator (install on a disk) and Ustawienia →
 * Aktualizacje (update K1 on a disk) show the same progress and the same results — one table each, here. */
#ifndef K1_INST_TEKSTY_H
#define K1_INST_TEKSTY_H

#include "k1_jezyk.h"
#include "k1_komunikat.h"

/* INST_POSTEP b: what the writing program does now. */
static inline const char *k1_inst_etap_tekst(int etap)
{
    static const char *const etapy[K1_INST_ETAP_MAKS + 1] = {
        TS("Przygotowuję…"), TS("Czyszczę dysk…"), TS("Kopiuję system…"), TS("Sprawdzam zapis…"), TS("Zapisuję tablicę partycji…"),
        TS("Sprawdzam system do skopiowania…"),
    };
    return k1_t(etapy[etap >= 1 && etap <= K1_INST_ETAP_MAKS ? etap : 0]);
}

/* INST_WYNIK a < 0: why it did not work. */
static inline const char *k1_inst_blad_tekst(int blad)
{
    static const struct {
        int kod;
        const char *tekst;
    } bledy[] = {
        { K1_INST_BLAD_ZAJETY, TS("Dysk jest teraz używany przez system (jego dane są otwarte).") },
        { K1_INST_BLAD_MALY, TS("Dysk jest za mały (potrzeba co najmniej 4 GB).") },
        { K1_INST_BLAD_ZAPIS, TS("Zapis na dysk się nie udał. Dysk może być uszkodzony.") },
        { K1_INST_BLAD_SPRAWDZ, TS("Dysk zwrócił inne dane niż zapisane. Dysk może być uszkodzony.") },
        { K1_INST_BLAD_ZRODLO, TS("Nie znaleziono pendrive'a z K1 (uruchom K1 z pendrive'a albo podłącz go).") },
        { K1_INST_BLAD_PODPIS, TS("System na pendrivie nie jest podpisaną kopią K1 (albo jest uszkodzony). Nie zapisuję go.") },
        { K1_INST_BLAD_STARSZA, TS("Na pendrivie jest starsza wersja niż na dysku. Powrót do starszej wersji jest zablokowany.") },
        { K1_INST_BLAD_PRZERWANE, TS("Program zapisujący zakończył się bez wyniku.") },
        { K1_INST_BLAD_TRWA, TS("Trwa już zapis K1 na dysk w drugim oknie (Instalator albo Ustawienia). Poczekaj na koniec.") },
        { K1_INST_BLAD_SIEC, TS("Pobieranie przerwało się albo przyszło coś innego niż nowa wersja K1. Nic nie zmieniono.") },
        { K1_INST_BLAD_MIEJSCE, TS("Na tym dysku nie ma miejsca na pobraną wersję. Zaktualizuj K1 z pendrive'a.") },
        { K1_INST_BLAD_UKLAD, TS("Na dysku jest starszy układ K1 (mniej miejsca na system). Zainstaluj K1 od nowa z pendrive'a "
                              "(Instalator). Dane z tego dysku przepadną.") },
        { K1_INST_BLAD_TABLICA, TS("Tablica partycji tego dysku zmieniła się albo jest uszkodzona. Nic nie zapisano. "
                                "Uruchom ponownie komputer z pendrive'a i spróbuj jeszcze raz.") },
        { K1_INST_BLAD_ODCZYT, TS("Odczyt z pendrive'a z K1 się nie udał. Sprawdź pendrive albo użyj innego portu USB.") },
        { K1_INST_BLAD_PROBA, TS("Ten dysk nie przyjmuje zapisu. Niczego na nim nie zmieniono. Dysk może być uszkodzony, "
                               "zabezpieczony przed zapisem albo mniejszy, niż podaje.") },
        { K1_INST_BLAD_UEFI, TS("Ten start jest bez UEFI, a K1 z dysku uruchamia się tylko przez UEFI. Nic nie zapisano.") },
    };
    unsigned i;
    for (i = 0; i < sizeof bledy / sizeof bledy[0]; i++)
        if (bledy[i].kod == blad)
            return k1_t(bledy[i].tekst);
    return T("Dysk zniknął albo się zmienił. Sprawdź jeszcze raz.");
}

#endif
