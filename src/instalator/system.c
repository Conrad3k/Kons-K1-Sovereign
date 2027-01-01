/* K1 instalator — the system onto a K1-EFI (0.33.6: out of main.c; ADR 0135).
 *  - zapisz_efi(): the whole partition, for an install (main.c, obok.c) and for an update of a K1-EFI with nothing whole in it. Only
 *    what the release holds is copied: the boot files and the system itself, not the empty rest of its slot. The system goes into
 *    both slots — when the disk loses a sector of one, GRUB starts the other (scripts/zbuduj-usb.sh) and K1 goes on;
 *  - aktualizuj(): an A/B update (0.7.0, ADR 0022): the boot files swapped for the stick's when they differ (start.c, ADR 0038),
 *    the stick's system into the slot the disk does not run, GRUB's environment says "try it once" (k1_nowy);
 *  - a grubenv that cannot be read beside slots that can (napraw_grubenv): only its 1024 bytes are written anew, with the newest
 *    whole system in them — before 0.33.6 the whole K1-EFI was written over. */
#include "system.h"

#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "k1_io.h"
#include "k1_klucz.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "monocypher.h"
#include "siec.h"
#include "start.h"
#include "urzadzenia.h"
#include "zrodlo.h"

#define TAG "K1-INSTALATOR"

/* The source's bytes [od, do_) to the same place of the K1-EFI at `cel`, when there are any. */
static void dodaj(struct zapis_zakres *z, int *n, uint64_t cel, uint64_t od, uint64_t do_)
{
    if (do_ > od)
        z[(*n)++] = (struct zapis_zakres){ .zr = od, .n = do_ - od, .cel = cel + od, .kopia = ZAPIS_BEZ_KOPII };
}

int zapisz_efi(const struct k1_uklad *zr, const struct k1_manifest *m, uint64_t cel_off, int od, int do_)
{
    static uint8_t env[K1_GRUBENV_BAJTY];
    struct k1_grubenv g = { .slot = 'a' }, stick;
    struct zapis_zakres z[ZAPIS_ZAKRESY];
    uint64_t a = zr->slot_off[0], b = zr->slot_off[1], s = zr->slot_bajty, lo = a < b ? a : b, hi = a < b ? b : a;
    int n = 0, r, i;
    dodaj(z, &n, cel_off, 0, lo); /* everything but the slots: the file system and the boot files */
    dodaj(z, &n, cel_off, lo + s, hi);
    dodaj(z, &n, cel_off, hi + s, zr->fat_bajty);
    z[n++] = (struct zapis_zakres){ .zr = a, .n = m->fat_bajty, .cel = cel_off + a, .kopia = cel_off + b,
                                    .skrot = m->skrot, .podpis_od = a, .podpis_n = m->fat_bajty };
    r = kopiuj(FD_ZRODLO, z, n, od, od + (do_ - 2 - od) * 2 / 3, do_ - 2);
    if (r != 0)
        return r;
    /* 0.28.0: the language and the theme of the stick's — the installed K1 starts in them */
    if (k1_czytaj_calosc(FD_ZRODLO, env, sizeof env, zr->grubenv_off) == 0 && k1_grubenv_czytaj(env, &stick) == 0) {
        g.jezyk = stick.jezyk;
        g.motyw = stick.motyw;
    }
    k1_grubenv_zbuduj(&g, env);
    r = zapisz_maly(env, sizeof env, cel_off + zr->grubenv_off, "zapis grubenv");
    for (i = 0; r == 0 && i < 2; i++) /* the manifests last: a slot names its system once it is whole */
        r = zapisz_maly(man_zrodla, sizeof man_zrodla, cel_off + zr->slot_off[i] + k1_slot_man_off(s), "zapis manifestów");
    if (r != 0)
        return r;
    if (pliki_startowe_zgodne(FD_CEL, cel_off, zr->fat_bajty) != 0) {
        k1_log(TAG, "sprawdzenie: pliki startowe na dysku niezgodne z manifestem");
        awaria(ZAPIS_CEL, cel_off, 0);
        return K1_INST_BLAD_SPRAWDZ;
    }
    etap(do_, K1_INST_ETAP_SPRAWDZANIE);
    return 0;
}

int system_do_slotu(int fd_zrodla, uint64_t zr_off, const struct k1_manifest *m, const uint8_t man[SYSTEM_MANIFESTY],
                    uint64_t slot, uint64_t slot_bajty, int od, int do_)
{
    const struct zapis_zakres z = { .zr = zr_off, .n = m->fat_bajty, .cel = slot, .kopia = ZAPIS_BEZ_KOPII,
                                    .skrot = m->skrot, .podpis_od = zr_off, .podpis_n = m->fat_bajty };
    uint64_t miejsce = slot + k1_slot_man_off(slot_bajty);
    int r = zapisz_maly(NULL, SYSTEM_MANIFESTY, miejsce, "zapis manifestów"); /* it names no system while it is written */
    if (r == 0)
        r = kopiuj(fd_zrodla, &z, 1, od, od + (do_ - od) / 2, do_);
    if (r == 0)
        r = zapisz_maly(man, SYSTEM_MANIFESTY, miejsce, "zapis manifestów");
    return r;
}

static void etap_startu(int procent)
{
    etap(K1_INST_PRZED_ZAPISEM + procent * 6 / 100, K1_INST_ETAP_KOPIA);
}

/* ADR 0038: the disk's boot files made the stick's, beside the old ones (start.c). 0 also when they stay as they
 * are (the same already, or a K1-EFI laid out otherwise: the update of the system goes on). */
static int wymien_pliki_startowe(const struct k1_uklad *zr, const struct k1_uklad *dysk)
{
    struct urzadzenie u_zr = { FD_ZRODLO, 0 }, u_cel = { FD_CEL, 0 };
    struct k1_fat32_we we_zr = { czytaj_urz, &u_zr, zr->fat_bajty };
    struct start_cel cel = { { czytaj_urz, &u_cel, dysk->fat_bajty }, pisz_urz, synchronizuj_urz };
    enum start_wynik r = START_INNY_UKLAD;
    if (zr->fat_bajty == dysk->fat_bajty && zr->grubenv_off == dysk->grubenv_off && zr->slot_off[0] == dysk->slot_off[0] &&
        zr->slot_off[1] == dysk->slot_off[1])
        r = start_wymien(&we_zr, &cel, bez, man_startu.skrot, etap_startu);
    switch (r) {
    case START_WYMIENIONE: k1_log(TAG, "pliki startowe: wymienione na wersję %s", man_startu.tekst); return 0;
    case START_AKTUALNE: k1_log(TAG, "pliki startowe na dysku aktualne"); return 0;
    case START_INNY_UKLAD:
    case START_BLAD_DYSK:
    case START_BLAD_MIEJSCE:
        k1_log(TAG, "pliki startowe: zostają stare (%s)", r == START_INNY_UKLAD ? "inny układ partycji K1-EFI"
                                                         : r == START_BLAD_DYSK ? "system plików K1-EFI na dysku nieczytelny"
                                                                                : "za mało miejsca obok starych");
        return 0;
    case START_BLAD_ZRODLO: return K1_INST_BLAD_ODCZYT;
    case START_BLAD_SPRAWDZ: k1_log(TAG, "pliki startowe: zapisane różnią się od manifestu — zostają stare"); return K1_INST_BLAD_SPRAWDZ;
    default: k1_log(TAG, "pliki startowe: zapis nieudany: %s", strerror(errno)); return K1_INST_BLAD_ZAPIS;
    }
}

/* Update of a K1-EFI with no whole system in it: the partition as an install writes it; the data partition is not ours. */
static int aktualizuj_calosc(const struct k1_uklad *zr, const struct k1_manifest *m)
{
    off_t cel = lseek(FD_CEL, 0, SEEK_END);
    uint64_t gdzie[3] = { 0, zr->slot_off[0] / ZAPIS_KAWALEK * ZAPIS_KAWALEK, zr->fat_bajty - ZAPIS_KAWALEK };
    int r;
    if (cel < 0 || zr->fat_bajty > (uint64_t)cel) {
        k1_log(TAG, "system (%llu MiB) nie mieści się w partycji K1-EFI (%lld MiB)", (unsigned long long)(zr->fat_bajty >> 20),
               (long long)cel >> 20);
        return K1_INST_BLAD_MALY;
    }
    k1_log(TAG, "aktualizacja: cała partycja K1-EFI (%llu MiB, układ A/B od nowa); dane nietknięte",
           (unsigned long long)(zr->fat_bajty >> 20));
    r = proba_dysku(gdzie, 3);
    if (r == 0)
        r = zapisz_efi(zr, m, 0, K1_INST_PRZED_ZAPISEM, 100);
    if (r == 0)
        k1_log(TAG, "gotowe: system zaktualizowany");
    return r;
}

/* A/B update: the boot files, then the stick's system into the slot `cel` of the disk that does not run, then grubenv:
 * try it once on the next start. */
static int aktualizuj_slot(const struct k1_uklad *zr, const struct k1_manifest *mz, const struct k1_efi *dysk, int cel)
{
    static uint8_t env[K1_GRUBENV_BAJTY];
    const struct k1_uklad *u = &dysk->uklad;
    struct k1_grubenv nowe = dysk->env;
    int r;
    if (zr->slot_bajty != u->slot_bajty) { /* 0.10.9 step 4b: 128 MiB slots of an older K1 — nothing written */
        k1_log(TAG, "odmowa: na dysku miejsca A/B po %llu MiB, na pendrivie po %llu MiB — zainstaluj K1 od nowa",
               (unsigned long long)(u->slot_bajty >> 20), (unsigned long long)(zr->slot_bajty >> 20));
        return K1_INST_BLAD_UKLAD;
    }
    r = wymien_pliki_startowe(zr, u);
    if (r != 0)
        return r;
    k1_log(TAG, "aktualizacja A/B: system %s (%llu MiB) do miejsca %c; działający system i dane nietknięte", mz->tekst,
           (unsigned long long)(mz->fat_bajty >> 20), "ab"[cel]);
    r = system_do_slotu(FD_ZRODLO, zr->slot_off[0], mz, man_zrodla, u->slot_off[cel], u->slot_bajty, K1_INST_PRZED_ZAPISEM + 6, 96);
    if (r != 0)
        return r;
    nowe.nowy = "ab"[cel];
    nowe.proba = 0;
    if (nowe.slot != 'b')
        nowe.slot = 'a';
    k1_grubenv_zbuduj(&nowe, env);
    r = zapisz_maly(env, sizeof env, u->grubenv_off, "zapis grubenv");
    if (r != 0)
        return r;
    etap(100, K1_INST_ETAP_SPRAWDZANIE);
    k1_log(TAG, "gotowe: nowy system w miejscu %c — wystartuje na próbę przy następnym uruchomieniu", "ab"[cel]);
    return 0;
}

/* 1: slot `nr` of the disk holds a whole system K1 may start (its signature, the digest of every byte). */
static int slot_caly(const struct k1_efi *dysk, int nr)
{
    const struct k1_manifest *m = &dysk->slot[nr];
    uint64_t slot = dysk->uklad.slot_off[nr];
    uint8_t man[K1_MANIFEST_BAJTY], s[32];
    return m->wersja != 0 && k1_czytaj_calosc(FD_CEL, man, sizeof man, slot + k1_slot_man_off(dysk->uklad.slot_bajty)) == 0 &&
           siec_man_dobry(man, 1) && skrot_urz(FD_CEL, slot, m->fat_bajty, s, K1_INST_PRZED_ZAPISEM, K1_INST_PRZED_ZAPISEM) == 0 && crypto_verify32(s, m->skrot) == 0;
}

/* A grubenv that cannot be read: written anew, with the newest whole system confirmed; *dysk as the disk is now. 0 or -1: no
 * whole system there, or the write failed. */
static int napraw_grubenv(struct k1_efi *dysk)
{
    static uint8_t env[K1_GRUBENV_BAJTY];
    struct k1_grubenv g = { 0 };
    int nr = -1;
    for (int i = 0; i < 2; i++)
        if ((nr < 0 || dysk->slot[i].wersja > dysk->slot[nr].wersja) && slot_caly(dysk, i))
            nr = i;
    if (nr < 0) {
        k1_log(TAG, "grubenv na dysku nieczytelny, a w miejscach A i B nie ma całego systemu");
        return -1;
    }
    g.slot = "ab"[nr];
    k1_grubenv_zbuduj(&g, env);
    if (zapisz_maly(env, sizeof env, dysk->uklad.grubenv_off, "zapis grubenv") != 0)
        return -1;
    k1_log(TAG, "grubenv na dysku był nieczytelny — zapisany od nowa (miejsce %c, wersja %s)", g.slot, dysk->slot[nr].tekst);
    dysk->env = g;
    dysk->env_ok = 1;
    dysk->dziala = nr;
    return 0;
}

int aktualizuj(const struct k1_uklad *zr, const struct k1_manifest *m, int *nowy_slot)
{
    static struct k1_efi dysk;
    const struct k1_manifest *stara;
    off_t cel = lseek(FD_CEL, 0, SEEK_END);
    char w[16];
    int r;
    if (k1_efi_czytaj(FD_CEL, cel < 0 ? 0 : (uint64_t)cel, &dysk) != 0)
        memset(&dysk, 0, sizeof dysk);
    if (dysk.format == 2 && !dysk.env_ok)
        napraw_grubenv(&dysk);
    stara = k1_efi_dziala(&dysk);
    k1_wersja_tekst(stara->wersja, w, sizeof w);
    if (dysk.format != 2)
        k1_log(TAG, "na dysku: K1-EFI bez bloku układu (K1 starszy niż 0.7.0 albo uszkodzony)");
    else if (dysk.env_ok)
        k1_log(TAG, "na dysku: działa miejsce %c (wersja %s), zapis do miejsca %c", "ab"[dysk.dziala], w, "ab"[1 - dysk.dziala]);
    if (stara->wersja > m->wersja) {
        k1_log(TAG, "odmowa: na pendrivie starsza wersja niż na dysku");
        return K1_INST_BLAD_STARSZA;
    }
    if (dysk.format != 2 || !dysk.env_ok)
        return aktualizuj_calosc(zr, m);
    r = aktualizuj_slot(zr, m, &dysk, 1 - dysk.dziala);
    *nowy_slot = r == 0;
    return r;
}
