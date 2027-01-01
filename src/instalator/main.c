/* K1 instalator — writes Kons K1 to the disk of this computer (ADR 0018). No window: the
 * Instalator application asks nadzorca, the owner confirms there, nadzorca starts this program with:
 *   fd 3  channel to nadzorca: INST_ZADANIE in (mode, sector size), INST_ETAP / INST_GOTOWE out
 *   fd 4  the source: the "K1-EFI" partition of the K1 stick we booted from (read only)
 *   fd 5  the target: the whole disk (install) or its "K1-EFI" partition (update — the data partition
 *         is never handed to us, so an update cannot touch the owner's data)
 * First the stick: its slot A (the system: slot manifest) and its boot files (the manifest of the boot files,
 * 0.9.0, ADR 0038) checked against the release's signed manifests before anything is written.
 * Install: the disk tried (0.33.6, ADR 0135: a few places written, read back, put back — a disk that takes no writes loses
 * nothing), the old tables wiped (first and last MiB) and the first MiB of the data partition (skarbiec formats it on first
 * start), the stick's K1-EFI copied (system.c: the boot files, its system into both slots, grubenv new), read back from the
 * disk and compared, the GPT last — an interrupted install leaves a disk without a partition table, never a half-working K1.
 * Every write goes through zapis.c: tried again when it fails, read back past the page cache.
 * Update (0.7.0, ADR 0022): system.c — the running system is never touched, and a new system that does not start leaves GRUB
 * on the old one.
 * 0.10.5 step 2 (ADR 0046): the modes for updates through the network (the announcement and the package from the
 * download zone, the waiting room, "Zainstaluj", "Wróć do poprzedniej wersji") — siec.c, siec_instaluj.c.
 * 0.14.8 step 1 (ADR 0072): the mode MAPA — the partition tables of the disks, which nadzorca opens read only (mapa.c).
 * 0.14.8 step 2 (ADR 0076): the modes OBOK (K1 into the free space beside another system, or anew into K1's own place on
 * such a disk) and USUN (K1 taken away from it) — fd 5 is then the write window, not the disk (obok.c).
 * Sandbox: UID 105, seccomp = base + pread64, pwrite64, fdatasync, getrandom; Landlock without paths;
 * the only devices it has are the two above. */
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/random.h>
#include <time.h>
#include <unistd.h>

#include "k1_gpt.h"
#include "raport.h"
#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_komunikat.h"
#include "k1_klucz.h"
#include "k1_log.h"
#include "k1_efi.h"
#include "k1_manifest.h"
#include "k1_odbior.h"
#include "k1_uklad.h"
#include "k1_uslugi.h"
#include "mapa.h"
#include "obok.h"
#include "siec.h"
#include "system.h"
#include "urzadzenia.h"
#include "zrodlo.h"

#define TAG "K1-INSTALATOR"
_Static_assert((int)ZAPIS_NIC == K1_INST_NOSNIK_NIC && (int)ZAPIS_ZRODLO == K1_INST_NOSNIK_ZRODLO &&
                   (int)ZAPIS_CEL == K1_INST_NOSNIK_DYSK,
               "INST_GOTOWE c is enum zapis_nosnik");
#define TABLICA "zapis tablicy partycji"

static int ostatni_procent = -1;

void etap(int procent, int nr)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_INST_ETAP, 0, procent, nr, 0, 0, 0);
    if (procent == ostatni_procent)
        return;
    ostatni_procent = procent;
    k1_kanal_wyslij(FD_KANAL, &k, sizeof k, -1);
}

static int nowy_slot; /* the result is a new slot to try (A/B update) */

static _Noreturn void koniec(int wynik)
{
    struct k1_komunikat k;
    int nosnik, mib, blad;
    awaria_daj(&nosnik, &mib, &blad); /* 0.33.6: where it failed — the window shows it */
    k = k1_komunikat_nowy(K1_KOM_INST_GOTOWE, 0, wynik, wynik == 0 ? nowy_slot : 0, wynik < 0 ? nosnik : 0,
                          wynik < 0 ? mib : 0, wynik < 0 ? blad : 0);
    k1_kanal_wyslij(FD_KANAL, &k, sizeof k, -1);
    _exit(wynik == 0 ? 0 : 1);
}

static uint64_t rozmiar(int fd)
{
    off_t r = lseek(fd, 0, SEEK_END);
    return r < 0 ? 0 : (uint64_t)r;
}

/* The job from nadzorca: within 10 s, from UID 0, valid. */
static int zadanie(int *tryb, int *sektor, int *test)
{
    struct pollfd p = { FD_KANAL, POLLIN, 0 };
    struct k1_komunikat k;
    if (poll(&p, 1, 10000) <= 0 || k1_odbierz_komunikat(FD_KANAL, 0, K1_KIER_STEROWANIE, &k, NULL) != K1_ODB_JEST ||
        k.typ != K1_KOM_INST_ZADANIE)
        return -1;
    *tryb = k.a;
    *sektor = k.b;
    *test = k.c; /* K1_INST_RAPORT: the report's bytes */
    return 0;
}

static int instaluj(int sektor, const struct k1_uklad *zr, const struct k1_manifest *m)
{
    static uint8_t mbr[4096], glowny[4096], zapasowy[4096], wpisy[K1_GPT_WPISY_BAJTY];
    struct k1_gpt_uklad u;
    uint8_t losowe[48];
    uint64_t dysk = rozmiar(FD_CEL), efi_bajty, gdzie[4];
    int r;

    if (k1_gpt_uklad(dysk, (uint32_t)sektor, &u) != 0) {
        k1_log(TAG, "dysk za mały (%llu MiB)", (unsigned long long)(dysk >> 20));
        return K1_INST_BLAD_MALY;
    }
    efi_bajty = (u.efi_do - u.efi_od + 1) * u.sektor;
    if (zr->fat_bajty > efi_bajty) {
        k1_log(TAG, "system do skopiowania ma nieoczekiwany rozmiar (%llu B)", (unsigned long long)zr->fat_bajty);
        return K1_INST_BLAD_ZRODLO;
    }
    if (getrandom(losowe, sizeof losowe, 0) != (ssize_t)sizeof losowe)
        return K1_INST_BLAD_ZAPIS;
    k1_log(TAG, "instalacja: dysk %llu MiB (sektor %d B), system %llu MiB, dane %llu MiB", (unsigned long long)(dysk >> 20),
           sektor, (unsigned long long)(zr->fat_bajty >> 20),
           (unsigned long long)((u.dane_do - u.dane_od + 1) * u.sektor >> 20));

    /* 1. a disk that does not take writes is found out while everything on it is still there; then the old tables away: an
     * interrupted install must not leave the old system half there */
    etap(K1_INST_PRZED_ZAPISEM, K1_INST_ETAP_CZYSZCZENIE);
    gdzie[0] = u.efi_od * u.sektor;
    gdzie[1] = gdzie[0] + zr->slot_off[0] / K1_GPT_MIB * K1_GPT_MIB;
    gdzie[2] = u.dane_od * u.sektor;
    gdzie[3] = (dysk - K1_GPT_MIB) / K1_GPT_MIB * K1_GPT_MIB;
    if ((r = proba_dysku(gdzie, 4)) != 0)
        return r;
    etap(K1_INST_PRZED_ZAPISEM + 1, K1_INST_ETAP_CZYSZCZENIE);
    if ((r = zapisz_maly(NULL, K1_GPT_MIB, 0, "czyszczenie dysku")) != 0 ||
        (r = zapisz_maly(NULL, K1_GPT_MIB, dysk - K1_GPT_MIB, "czyszczenie dysku")) != 0 ||
        (r = zapisz_maly(NULL, K1_GPT_MIB, gdzie[2], "czyszczenie dysku")) != 0)
        return r;
    /* 2. + 3. the system, read back and compared, the boot files checked */
    r = zapisz_efi(zr, m, gdzie[0], K1_INST_PRZED_ZAPISEM + 1, 95);
    if (r != 0)
        return r;
    /* 4. the partition table, last */
    etap(96, K1_INST_ETAP_PARTYCJE);
    k1_gpt_zbuduj(&u, losowe, mbr, glowny, zapasowy, wpisy);
    if ((r = zapisz_maly(wpisy, sizeof wpisy, (u.sektory - 1 - u.wpisy_sektory) * u.sektor, TABLICA)) != 0 ||
        (r = zapisz_maly(zapasowy, u.sektor, (u.sektory - 1) * u.sektor, TABLICA)) != 0 ||
        (r = zapisz_maly(wpisy, sizeof wpisy, 2ull * u.sektor, TABLICA)) != 0 ||
        (r = zapisz_maly(glowny, u.sektor, u.sektor, TABLICA)) != 0 || (r = zapisz_maly(mbr, u.sektor, 0, TABLICA)) != 0)
        return r;
    etap(100, K1_INST_ETAP_PARTYCJE);
    k1_log(TAG, "gotowe: K1 zainstalowany (K1-EFI i K1-DANE)");
    return 0;
}

int main(void)
{
    struct k1_efi zr;
    struct k1_manifest ma;
    int tryb, sektor, test, r;

    k1_klatka_w_usludze(TAG);
    if (zadanie(&tryb, &sektor, &test) != 0) {
        k1_log(TAG, "brak poprawnego zadania od nadzorcy");
        return 1;
    }
    urz_sektor((uint32_t)sektor);
    if (tryb == K1_INST_RAPORT) { /* 0.13.0 step 3 (ADR 0058): the rescue mode's report onto a USB stick — raport.c */
        struct timespec t;
        clock_gettime(CLOCK_REALTIME, &t);
        r = raport_zadanie(FD_ZRODLO, FD_CEL, (uint32_t)test, raport_czas_fat((int64_t)t.tv_sec), &nowy_slot);
        k1_log(TAG, "raport: %s", r == 0 ? "zapisany" : "nie zapisany");
        koniec(r);
    }
    if (tryb == K1_INST_MAPA) /* 0.14.8 step 1 (ADR 0072): the map of the disks, read only — mapa.c */
        koniec(mapa_zadanie(test));
    if (tryb == K1_INST_USUN) /* 0.14.8 step 2 (ADR 0076): K1 away from a disk shared with another system — obok.c */
        koniec(obok_usun(sektor));
    if (tryb >= K1_INST_SIEC_STAN && tryb <= K1_INST_SIEC_SKLEP) { /* 0.10.5 step 2 (ADR 0046): the network — siec.c */
        r = siec_zadanie(tryb, test, &nowy_slot);
        koniec(r);
    }
    /* the source: a K1-EFI of format 2, its slot A (the system and the boot files) checked */
    if (k1_efi_czytaj(FD_ZRODLO, rozmiar(FD_ZRODLO), &zr) != 0) {
        k1_log(TAG, "źródło bez bloku układu — pendrive z K1 starszym niż 0.7.0");
        koniec(K1_INST_BLAD_PODPIS);
    }
    r = sprawdz_zrodlo(&zr.uklad, &ma);
    if (r != 0)
        koniec(r);
    k1_log(TAG, "źródło: wersja %s, %s, pliki startowe zgodne z manifestem", ma.tekst,
           K1_KLUCZ_JEST ? "podpis K1 poprawny"
                         : (ma.flagi & K1_MANIFEST_PODPISANY ? "podpisana (ten system nie ma klucza — wersja deweloperska)"
                                                             : "bez podpisu (wersja deweloperska)"));
    if (tryb == K1_INST_INSTALUJ)
        koniec(instaluj(sektor, &zr.uklad, &ma));
    if (tryb == K1_INST_OBOK) /* 0.14.8 step 2: beside another system, `test` = where its free space begins (MiB) */
        koniec(obok_instaluj(sektor, (uint64_t)test, &zr.uklad, &ma));
    r = aktualizuj(&zr.uklad, &ma, &nowy_slot);
    koniec(r);
}
