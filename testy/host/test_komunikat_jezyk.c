/* K1 — host test of the service protocol: the language (0.28.0, ADR 0100) — the setting K1_UST_JEZYK (Ustawienia and the
 * shell → ekran, ekran → everyone) and K1_KOM_JEZYK, the language and the theme between ekran and nadzorca (grubenv);
 * the welcome screen (ADR 0101): POWITANIE, KLAWISZE_PULPITU, the Instalator in its place (URUCHOM b, POWIERZCHNIA d);
 * its list of disks (ADR 0102: INST_LISTA e, INST_ZMIANA); K1_KOM_ZNAKI, the spare characters (ADR 0123); src/wspolne/k1_kom_ekran.c, k1_kom_nadzorca.c. Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "k1_jezyk.h"
#include "k1_posrednik.h"
#include "test_komunikat.h"

/* The spare characters: nadzorca → ekran → its clients, always with the file and with no field set. */
static void znaki(void)
{
    static const int dobre[] = { K1_KIER_STEROWANIE, K1_KIER_OD_EKRANU };
    for (size_t i = 0; i < sizeof dobre / sizeof dobre[0]; i++) {
        enum k1_kanal_kierunek kier = (enum k1_kanal_kierunek)dobre[i];
        EXPECT(ok(K(K1_KOM_ZNAKI, 0, 0, 0, 0, 0, 0), kier));
        EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_ZNAKI, kier));
        EXPECT(zle(K(K1_KOM_ZNAKI, 1, 0, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_ZNAKI, 0, 1, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_ZNAKI, 0, 0, 0, 0, 0, 1), kier));
    }
    EXPECT(zle(K(K1_KOM_ZNAKI, 0, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_ZNAKI, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_ZNAKI, K1_KIER_DO_EKRANU));
}

static void powitanie(void)
{
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_NIE, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_PLYTA, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_MAKS + 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, -1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_NIE, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 2, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 1, K1_POWIT_PENDRIVE, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    /* 0.28.5 (ADR 0106): a K1 on the computer's disk — only from a stick; back: "Użyj K1 z tego komputera" */
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 0, 1, 0, 0), K1_KIER_OD_NADZORCY));
    /* "Twój komputer" (0.29.0, ADR 0111): gui asks; the numbers of the computer */
    EXPECT(ok(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && ok(K(K1_KOM_KOMPUTER, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 2, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && zle(K(K1_KOM_KOMPUTER, 0, 1, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_KOMPUTER, 0, 7650, K1_KOMP_BITY, K1_POSR_KARTA_UMIE, 2, 1024), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_KOMPUTER, 0, K1_KOMP_MIB_MAKS + 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 1, K1_KOMP_BITY + 1, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_KOMPUTER, 0, 1, -1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 1, 0, K1_POSR_KARTA_MAKS + 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, 1, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, 0, 5), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, K1_KOMP_DYSKI_MAKS + 1, 5), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_KOMPUTER, 1, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU) && zle(K(K1_KOM_KOMPUTER, 0, 1, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 1, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 1, 2, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_PLYTA, 1, 1, 1, 0), K1_KIER_OD_NADZORCY)); /* 0.33.8: K1 on the disk, never used */
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PLYTA, 1, 2, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_NIE, 0, 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 1, 1, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_POWITANIE, 0, K1_POWIT_PLYTA, 0, 0, 1, 0), K1_KIER_OD_NADZORCY)); /* 0.33.6: the whole system on it */
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PLYTA, 0, 0, 2, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PLYTA, 0, 0, 1, 1), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_POWITANIE_DYSK, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE_DYSK, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE_DYSK, 1, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE_DYSK, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_POWITANIE, 0, K1_POWIT_PENDRIVE, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* the Instalator in the welcome screen: only it, only 0/1 */
    EXPECT(ok(K(K1_KOM_URUCHOM, 0, K1_APL_INSTALACJA, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_URUCHOM, 0, K1_APL_INSTALACJA, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM, 0, K1_APL_INSTALACJA, 2, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM, 0, K1_APL_INSTALACJA, 1, 1, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_URUCHOM, 0, K1_APL_ZEGAR, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_POWIERZCHNIA, 1, 640, 520, K1_POW_OKNO, K1_POW_SRODEK, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_POWIERZCHNIA, 1, 640, 520, K1_POW_OKNO, K1_POW_SRODEK + 1, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_POWIERZCHNIA, 1, 640, 520, K1_POW_PULPIT, K1_POW_SRODEK, 0), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_KLAWISZE_PULPITU, 5, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_KLAWISZE_PULPITU, 5, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_KLAWISZE_PULPITU, 5, 2, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_KLAWISZE_PULPITU, 0, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_KLAWISZE_PULPITU, 5, 1, 1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_KLAWISZE_PULPITU, 5, 1, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    /* the Instalator's list (ADR 0102): a RAID controller that may hide the disks, the disks changed */
    EXPECT(ok(K(K1_KOM_INST_LISTA, 0, 0, 1, 0, 0, 1), K1_KIER_OD_NADZORCY));  /* 0.28.0: no disk, a RAID controller */
    EXPECT(zle(K(K1_KOM_INST_LISTA, 0, 1, 1, 0, 0, 1), K1_KIER_OD_NADZORCY)); /* …only when there is no disk */
    EXPECT(ok(K(K1_KOM_INST_LISTA, 0, 1, 3, 0, 0, K1_INST_LISTA_BEZ_UEFI), K1_KIER_OD_NADZORCY)); /* 0.33.8 */
    EXPECT(ok(K(K1_KOM_INST_LISTA, 0, 0, 3, 0, 0, K1_INST_LISTA_BITY), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_INST_LISTA, 0, 1, 3, 0, 0, K1_INST_LISTA_BITY), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_INST_LISTA, 0, 0, 3, 0, 0, K1_INST_LISTA_BITY + 1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_INST_LISTA, 0, 0, 3, 0, 0, -1), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_INST_ZMIANA, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_INST_ZMIANA, 1, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_INST_ZMIANA, 0, 0, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_INST_ZMIANA, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
}

void jezyk(void)
{
    static const int kierunki[] = { K1_KIER_STEROWANIE, K1_KIER_DO_NADZORCY };
    for (int j = K1_JEZYK_POLSKI; j <= K1_JEZYK_MAKS; j++) {
        EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_JEZYK, j, 0, 0, 0), K1_KIER_DO_EKRANU));
        EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_JEZYK, j, 0, 0, 0), K1_KIER_OD_EKRANU));
    }
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JEZYK, K1_JEZYK_MAKS + 1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JEZYK, -1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_JEZYK, K1_JEZYK_MAKS + 1, 0, 0, 0), K1_KIER_OD_EKRANU));
    /* it is the last setting: the ones before it keep their numbers (saved vaults, older programs) */
    EXPECT(K1_UST_JEZYK == K1_UST_ODSWIEZANIE + 1 && K1_UST_MAKS >= K1_UST_JEZYK);
    /* both, on ekran's control channel only, both ways */
    for (size_t i = 0; i < sizeof kierunki / sizeof kierunki[0]; i++) {
        enum k1_kanal_kierunek kier = (enum k1_kanal_kierunek)kierunki[i];
        EXPECT(ok(K(K1_KOM_JEZYK, 0, K1_JEZYK_POLSKI, 0, 0, 0, 0), kier));
        EXPECT(ok(K(K1_KOM_JEZYK, 0, K1_JEZYK_ANGIELSKI, 1, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, K1_JEZYK_MAKS + 1, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, -1, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 2, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 1, 0, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 1, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 1), kier));
        EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_JEZYK, kier));
    }
    EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    znaki();
    powitanie();
}
