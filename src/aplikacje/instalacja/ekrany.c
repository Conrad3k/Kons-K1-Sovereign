/* K1 Instalator (window) — what each screen shows: the list of disks (or what to do without a K1 stick),
 * the confirmation, the progress, the result, Secure Boot; for a disk with K1 the card "the update is in Ustawienia"
 * (0.10.5 step 1, D3). */
#include <stdio.h>
#include <string.h>

#include "k1_inst_teksty.h"
#include "k1_jezyk.h"
#include "k1_manifest.h"
#include "k1_maszyna.h"
#include "k1_opis_klient.h"
#include "instalacja.h"

/* "Dysk NVMe · 512 GB" (0.14.8 step 1: the sizes of the map's legend — "1 TB", not "1000 GB"). */
void opis_dysku(int i, char *buf, size_t n)
{
    static const char *const rodzaje[] = { "", TS("Dysk SATA"), TS("Dysk NVMe"), TS("Dysk wirtualny"), TS("Dysk") };
    char r[24];
    mapa_rozmiar(dyski[i].mib, r, sizeof r);
    snprintf(buf, n, "%s · %s", k1_t(rodzaje[dyski[i].rodzaj]), r);
}

static void rysuj_naglowek_listy(struct k1_obraz *o, const struct k1_motyw *m)
{
    if (zainstalowany()) { /* 0.7.2: K1 already runs from this computer's disk — not "install" */
        k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Kons K1 jest zainstalowany"), k1_kolor(m->tekst, 255), 0);
        k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 50, T("System i Twoje zaszyfrowane dane są na dysku tego komputera."),
                 k1_kolor(m->tekst2, 255), 0);
    } else {
        k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Zainstaluj Kons K1"), k1_kolor(m->tekst, 255), 0);
        if (zrodlo == ZRODLO_BEZ_UEFI) { /* no disk to choose */
            k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 50, T("Najpierw jedna zmiana w ustawieniach. Na dysku nic się nie zmieniło."),
                     k1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO);
            return;
        }
        /* 0.14.8 step 2 (ADR 0076): beside another system — in its free space */
        k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 50, T("Wybierz dysk. Na dysku z innym systemem K1 może zająć samo wolne miejsce,"),
                 k1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO);
        k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 68, T("a tamten system zostanie nietknięty (najmniej 16 GB wolnego miejsca)."),
                 k1_kolor(m->tekst3, 255), 0);
    }
}

/* The ISO started through a plain BIOS: what to switch on so that K1 from the disk starts (0.33.8; each list ends with NULL). */
static const char *const *kroki_bez_uefi(void)
{
    static const char *const maszyna[] = {
        TS("Ten start jest bez UEFI, a K1 z dysku uruchamia się tylko przez UEFI."),
        TS("1. Wyłącz maszynę wirtualną."),
        TS("2. W jej ustawieniach włącz EFI (VirtualBox: System → Płyta główna)."),
        TS("3. Daj jej co najmniej 2 GB pamięci, a z Przeglądarką 4 GB."),
        TS("4. Uruchom ją z tej samej płyty i otwórz Instalator jeszcze raz."),
        NULL,
    };
    static const char *const maszyna_z_k1[] = {
        TS("Ten start jest bez UEFI, a K1 z dysku uruchamia się tylko przez UEFI."),
        TS("1. Wyłącz maszynę wirtualną."),
        TS("2. W jej ustawieniach włącz EFI (VirtualBox: System → Płyta główna)."),
        TS("3. Wyjmij płytę i uruchom maszynę jeszcze raz: K1 wystartuje z dysku."),
        NULL,
    };
    static const char *const komputer[] = {
        TS("Ten start jest bez UEFI, a K1 z dysku uruchamia się tylko przez UEFI."),
        TS("1. Uruchom komputer ponownie i wejdź do jego ustawień (F1, F2 albo Del)."),
        TS("2. Włącz start przez UEFI, a wyłącz „Legacy” albo „CSM”."),
        TS("3. Uruchom K1 jeszcze raz z tego samego nośnika i otwórz Instalator."),
        NULL,
    };
    return !k1_maszyna_wirtualna() ? komputer : zainstalowany() ? maszyna_z_k1 : maszyna;
}

/* Nothing to copy, or nowhere it would start from: no button, only what to do (each list ends with NULL). */
static void rysuj_bez_zrodla(struct k1_obraz *o, const struct k1_motyw *m)
{
    int i;
    static const char *const kroki_iso[] = {
        TS("K1 nie widzi nośnika, z którego wystartował, więc nie ma skąd skopiować systemu."),
        TS("1. Pobierz plik k1-…-usb.img.xz (Releases, obok .iso)."),
        TS("2. Nagraj go na pendrive (Rufus albo balenaEtcher)."),
        TS("3. Uruchom komputer z tego pendrive'a (F12) i otwórz Instalator."),
        NULL,
    };
    static const char *const kroki_dwa[] = {
        TS("Podłączone są dwa pendrive'y z Kons K1. Nie wiadomo, który skopiować."),
        TS("Odłącz ten, z którego komputer nie startował, i otwórz Instalator jeszcze raz."),
        NULL,
    };
    const char *const *t = zrodlo == ZRODLO_BEZ_UEFI ? kroki_bez_uefi() : zrodlo == 2 ? kroki_dwa : kroki_iso;
    if (zrodlo == 0 && zainstalowany()) { /* K1 runs from this disk: the card about Ustawienia (karta) */
        k1_tekst(o, K1_CZ_TEKST, LEWO, DYSKI_Y + KARTA_H + 32,
                 T("Instalacja od nowa: podłącz pendrive z Kons K1 i otwórz Instalator jeszcze raz."),
                 k1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO);
        return;
    }
    for (i = 0; t[i]; i++)
        k1_tekst(o, i == 0 ? K1_CZ_TEKST_MOCNA : K1_CZ_TEKST, LEWO, DYSKI_Y + 20 + i * 26 + (i > 0 ? 8 : 0), k1_t(t[i]),
                 k1_kolor(i == 0 ? m->tekst : m->tekst2, 255), apl.szer - 2 * LEWO);
}

/* The second line of a card: K1 on it, or — without a bar — what kind of disk it is (0.14.8 step 1). */
static const char *druga_linia(int i, char *buf, size_t n)
{
    if (dyski[i].k1) {
        char w[16] = "", z[40] = "";
        if (wersja_dysku(i) > 0)
            k1_wersja_tekst((uint32_t)wersja_dysku(i), w, sizeof w);
        if (dyski[i].ab_slot && dyski[i].ab_zapas > 0) {
            char t[16];
            k1_wersja_tekst((uint32_t)dyski[i].ab_zapas, t, sizeof t);
            snprintf(z, sizeof z, T(" (zapasowa: %s)"), t);
        }
        snprintf(buf, n, T("Jest na nim Kons K1%s%s%s%s"), w[0] ? " " : "", w, z,
                 dyski[i].zajety ? T(" z Twoimi danymi (używany teraz)") : "");
        return buf;
    }
    if (mapa_legenda(i, NULL) > 0)
        return NULL; /* the bar and the legend say it */
    switch (dyski[i].mapa) {
    case K1_MAPA_PUSTY:
        return T("Pusty dysk");
    case K1_MAPA_MBR:
        return T("Tablica partycji w starym formacie (MBR). Wszystko na nim zostanie usunięte");
    case K1_MAPA_USZKODZONA:
        return T("Tablica partycji jest uszkodzona. Wszystko na nim zostanie usunięte");
    default:
        return T("Wszystko, co jest na tym dysku, zostanie usunięte");
    }
}

static void rysuj_dyski(struct k1_obraz *o, const struct k1_motyw *m)
{
    char buf[200];
    const char *t;
    int32_t y, h;
    int i, r;
    for (i = 0; i < n_dyskow; i++) {
        y = dysk_y(i) - DYSKI_Y; /* in the part that scrolls */
        h = dysk_h(i);
        if (i == wybrany)
            k1_zaokraglony(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), (float)h, 10, k1_kolor(m->zaznaczenie, 255));
        else if (i == hover)
            k1_zaokraglony(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), (float)h, 10, k1_kolor(m->najechanie, 255));
        k1_obrys(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), (float)h, 10, i == wybrany ? 1.5f : 1.0f,
                 k1_kolor(i == wybrany ? m->akcent : m->tekst, i == wybrany ? 255 : 36));
        /* k1: opis ekranu */
        snprintf(buf, sizeof buf, "dysk %d", i + 1);
        k1_el(K1_EL_WIERSZ, buf, LEWO, y, apl.szer - 2 * LEWO, h, i == wybrany);
        k1_ikona(o, K1_IK_DYSK, LEWO + 16, (float)y + 18, 24, k1_kolor(m->tekst, 255));
        opis_dysku(i, buf, sizeof buf);
        k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO + 56, y + 26, buf, k1_kolor(m->tekst, 255), 0);
        if ((t = druga_linia(i, buf, sizeof buf)) != NULL)
            k1_tekst(o, K1_CZ_MALA, LEWO + 56, y + 45, t, k1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO - 72);
        mapa_rysuj(o, m, i, y);
        r = ocena_dysku(i, buf, sizeof buf);
        if (buf[0]) /* 0.28.0 (ADR 0102): what K1 can do here */
            k1_tekst(o, K1_CZ_MALA_MOCNA, LEWO + 56, y + h - 16, buf,
                     k1_kolor(r == OCENA_OBOK || r == OCENA_PARTYCJA ? m->tekst : m->akcent_tekst, 255), apl.szer - 2 * LEWO - 72);
    }
}

/* No disk to install on (0.28.0: and why, when a controller in RAID mode may hide it). */
static void rysuj_brak_dysku(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const raid_t[] = {
        TS("Kontroler dysków działa w trybie RAID (Intel RST albo VMD) i ukrywa dysk przed K1."),
        TS("W ustawieniach komputera (BIOS) przełącz go na AHCI i uruchom K1 jeszcze raz."),
        TS("Jest tam Windows? Najpierw przygotuj go do zmiany, bo może się nie uruchomić."),
    };
    k1_tekst(o, K1_CZ_TEKST, LEWO, DYSKI_Y + 20, T("Nie znaleziono dysku wewnętrznego."), k1_kolor(m->tekst, 255), 0);
    for (int i = 0; raid && i < 3; i++)
        k1_tekst(o, K1_CZ_MALA, LEWO, DYSKI_Y + 50 + i * 20, k1_t(raid_t[i]), k1_kolor(i == 2 ? m->akcent_tekst : m->tekst2, 255),
                 apl.szer - 2 * LEWO);
}

/* 0.10.5 step 1 (D3, sketch 4): the update of K1 on a disk is in Ustawienia → Aktualizacje — a card with the link. */
static void karta(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t y = karta_y();
    if (y == KARTY_NIE_MA)
        return;
    if (zrodlo == 1)
        y -= DYSKI_Y; /* under the disks, in the part that scrolls */
    k1_zaokraglony(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), KARTA_H, 10, k1_kolor(m->pole, 255));
    k1_ikona(o, K1_IK_AKTUALIZACJE, LEWO + 16, (float)y + 16, 20, k1_kolor(m->akcent_tekst, 255));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO + 48, y + 31, T("Aktualizacja jest teraz w Ustawieniach."), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, LEWO + 48, y + 52, T("Tam zaktualizujesz K1 na dysku z pendrive'a z nowszą wersją."),
             k1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO - 64);
    k1_tekst(o, K1_CZ_MALA_MOCNA, LEWO + 48, y + 74, AKT_LINK, k1_kolor(hover == 13 ? m->akcent : m->akcent_tekst, 255), 0);
    k1_el(K1_EL_PRZYCISK, AKT_LINK, LEWO + 48, y + 56, k1_tekst_szer(K1_CZ_MALA_MOCNA, AKT_LINK), 28, 0);
}

static void rysuj_liste(struct k1_obraz *o, const struct k1_motyw *m)
{
    rysuj_naglowek_listy(o, m);
    if (zrodlo != 1) {
        rysuj_bez_zrodla(o, m);
        karta(o, m);
    } else if (n_dyskow == 0) {
        rysuj_brak_dysku(o, m);
    } else {
        struct k1_obraz l = k1_przewijane_poczatek(o, lista());
        rysuj_dyski(&l, m);
        karta(&l, m);
        k1_przewijane_koniec(o, m, lista());
    }
    /* Also without a system to copy — K1 started from the disk it was installed on is where Secure Boot is turned
     * on, and that K1 lists no disk to install to */
    if (sb >= 0)
        k1_tekst(o, K1_CZ_TEKST, LEWO, przyciski_y() + 23, SB_LINK, k1_kolor(hover == 12 ? m->akcent : m->akcent_tekst, 255),
                 0);
}

/* K1 anew in its own place, or K1 away (0.14.8 step 2): only K1 goes — the others stay. The y below it. */
static int32_t potwierdz_k1(struct k1_obraz *o, const struct k1_motyw *m, const char *d)
{
    char buf[300], s[24];
    int32_t od = 0, mib = 0, w = apl.szer - 2 * LEWO;
    miejsce_dysku(wybrany, &od, &mib);
    mapa_rozmiar(mib, s, sizeof s);
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, cel == CEL_USUN ? T("Usunąć K1 z tego dysku?") : T("Na pewno?"), k1_kolor(m->tekst, 255), 0);
    if (cel == CEL_USUN)
        snprintf(buf, sizeof buf, T("Partycje K1 znikną, a ich miejsce (%s) wróci jako wolne."), s);
    else
        snprintf(buf, sizeof buf, T("K1 zostanie zainstalowany od nowa w swoim miejscu (%s)."), s);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 58, d, k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 84, buf, k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 108, T("Windows i inne partycje zostają nietknięte."), k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 140, T("Twoje pliki w K1, hasło i sesje przeglądarki znikną."),
             k1_kolor(m->akcent_tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 164, T("Tego nie da się cofnąć."), k1_kolor(m->akcent_tekst, 255), w);
    return GORA + 204;
}

/* 0.16.0 (ADR 0081): K1 in a partition made for it — that partition goes, the others stay. The y below it. */
static int32_t potwierdz_partycje(struct k1_obraz *o, const struct k1_motyw *m, const char *d)
{
    const struct dysk *dy = &dyski[wybrany];
    char buf[200], s[24];
    int32_t w = apl.szer - 2 * LEWO;
    int obok = partycja >= 0 && ((partycja > 0 && dy->czesci[partycja - 1].rodzaj == K1_CZ_WOLNE) ||
                                 (partycja + 1 < dy->n_czesci && dy->czesci[partycja + 1].rodzaj == K1_CZ_WOLNE));
    mapa_rozmiar(partycja >= 0 ? dy->czesci[partycja].mib : 0, s, sizeof s);
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Na pewno?"), k1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, T("K1 zajmie partycję %s%s."), s, obok ? T(" i wolne miejsce obok niej") : "");
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 58, d, k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 84, buf, k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 108, T("Windows i inne partycje zostają nietknięte."), k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 140, T("Wszystkie pliki z tej partycji znikną."), k1_kolor(m->akcent_tekst, 255), w);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 164, T("Tego nie da się cofnąć. Ważne pliki skopiuj najpierw gdzie indziej."),
             k1_kolor(m->akcent_tekst, 255), w);
    return GORA + 204;
}

/* 0.14.8 step 1 (D2): what disappears — the map's groups (Windows with BitLocker…), else the words as before. */
static void rysuj_potwierdz(struct k1_obraz *o, const struct k1_motyw *m)
{
    char buf[200], d[120];
    int32_t y;
    opis_dysku(wybrany, d, sizeof d);
    if (cel == CEL_USUN || cel == CEL_W_MIEJSCU_K1) {
        y = potwierdz_k1(o, m, d);
    } else if (cel == CEL_W_PARTYCJI) {
        y = potwierdz_partycje(o, m, d);
    } else if (mapa_legenda(wybrany, NULL) > 0 && (!dyski[wybrany].zajety || inne_systemy(wybrany))) {
        k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Na pewno?"), k1_kolor(m->tekst, 255), 0);
        snprintf(buf, sizeof buf, T("%s. Zniknie wszystko, co na nim jest:"), d);
        k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 58, buf, k1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
        y = mapa_co_zniknie(o, m, wybrany, GORA + 78) + 8;
        k1_tekst(o, K1_CZ_TEKST, LEWO, y, T("Tego nie da się cofnąć. Ważne pliki skopiuj najpierw na inny nośnik."),
                 k1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
        y += 36;
    } else { /* 0.10.10 step 1: K1 with the data in use on it — they go too */
        k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Na pewno?"), k1_kolor(m->tekst, 255), 0);
        k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 58, d, k1_kolor(m->tekst, 255), 0);
        k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 84,
                 dyski[wybrany].zajety ? T("Wszystko na tym dysku zostanie usunięte: Kons K1, Twoje pliki,")
                                       : T("Wszystko na tym dysku zostanie usunięte: pliki, inne systemy,"),
                 k1_kolor(m->akcent_tekst, 255), 0);
        k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 104,
                 dyski[wybrany].zajety ? T("hasło i sesje przeglądarki. Tego nie da się cofnąć.") : T("partycje. Tego nie da się cofnąć."),
                 k1_kolor(m->akcent_tekst, 255), 0);
        y = GORA + 144;
    }
    k1_tekst(o, K1_CZ_MALA, LEWO, y, T("Wpisz USUŃ, aby potwierdzić"), k1_kolor(m->tekst2, 255), 0);
    y += 8;
    k1_zaokraglony(o, LEWO, (float)y, POLE_W, POLE_H, 8, k1_kolor(m->pole, 255));
    k1_obrys(o, LEWO, (float)y, POLE_W, POLE_H, 8, 1.5f, k1_kolor(m->akcent, 255));
    k1_el(K1_EL_POLE, "Wpisz USUŃ", LEWO, y, POLE_W, POLE_H, 0);
    memcpy(buf, pole, pole_dl);
    buf[pole_dl] = '\0';
    k1_tekst(o, K1_CZ_TEKST, LEWO + 14, y + 25, buf, k1_kolor(m->tekst, 255), POLE_W - 28);
    k1_prostokat(o, LEWO + 14 + k1_tekst_szer(K1_CZ_TEKST, buf), y + 10, 2, 19, k1_kolor(m->akcent, 255));
}

static void rysuj_postep(struct k1_obraz *o, const struct k1_motyw *m)
{
    char buf[32];
    int32_t w = apl.szer - 2 * LEWO;
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, cel == CEL_USUN ? T("Usuwam K1") : T("Instaluję"), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 90, k1_inst_etap_tekst(etap), k1_kolor(m->tekst2, 255), 0);
    snprintf(buf, sizeof buf, "%d%%", procent);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, apl.szer - LEWO - k1_tekst_szer(K1_CZ_TEKST_MOCNA, buf), GORA + 90, buf,
             k1_kolor(m->tekst, 255), 0);
    k1_zaokraglony(o, LEWO, GORA + 104, (float)w, 8, 4, k1_kolor(m->tekst, 24));
    if (procent > 0)
        k1_zaokraglony(o, LEWO, GORA + 104, (float)(w * procent / 100 < 8 ? 8 : w * procent / 100), 8, 4,
                       k1_kolor(m->akcent, 255));
    k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 140, z_plyty ? T("Nie wyłączaj komputera ani nie wyjmuj płyty.") : T("Nie wyłączaj komputera ani nie wyjmuj pendrive'a."),
             k1_kolor(m->tekst3, 255), 0);
    rysuj_milczenie(o, m, GORA + 168);
}

static void rysuj_gotowe(struct k1_obraz *o, const struct k1_motyw *m)
{
    const char *start;
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Gotowe"), k1_kolor(m->tekst, 255), 0);
    if (cel == CEL_USUN) { /* 0.14.8 step 2: K1 away — the room is free again */
        k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 64, T("Kons K1 został usunięty z dysku. Jego miejsce jest wolne."),
                 k1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
        k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 96,
                 T("W Windowsie dołączysz je do partycji: Zarządzanie dyskami → Rozszerz wolumin."),
                 k1_kolor(m->tekst3, 255), apl.szer - 2 * LEWO);
        return;
    }
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 64, T("Kons K1 jest na dysku tego komputera."), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 88, z_plyty ? T("Wyłącz komputer, wyjmij płytę i włącz go ponownie.")
                                                     : T("Wyłącz komputer, wyjmij pendrive i włącz go ponownie."),
             k1_kolor(m->tekst, 255), 0);
    /* 0.14.8 step 1 (ADR 0072): the boot entry "Kons K1" — or, when the firmware took none, its boot menu; step 2: beside
     * another system first only with the switch D1 */
    if (wpis != K1_WPIS_ZAPISANY)
        start = T("Wybierz K1 z menu startowego komputera (F12, Esc albo F8 przy starcie).");
    else if (cel == CEL_CALY || (cel == CEL_OBOK && domyslnie))
        start = T("Komputer uruchomi Kons K1 sam: K1 jest pierwszy na jego liście startu.");
    else
        start = T("Komputer uruchomi się jak dotąd. K1 wybierzesz z menu startowego (F12, Esc albo F8).");
    k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 120, start, k1_kolor(wpis == K1_WPIS_ZAPISANY ? m->tekst3 : m->akcent_tekst, 255),
             apl.szer - 2 * LEWO);
}

static void rysuj_sb(struct k1_obraz *o, const struct k1_motyw *m)
{
    char buf[200];
    int32_t y;
    int i;
    static const char *const kroki[] = {
        TS("1. Kliknij „Przygotuj klucz K1” i uruchom komputer ponownie (bez pendrive'a)."),
        TS("2. Pojawi się niebieski ekran MokManagera. W ciągu 10 sekund naciśnij dowolny klawisz."),
        TS("3. Wybierz Enroll MOK → Continue → Yes, wpisz hasło: kons → Reboot."),
        TS("4. Przy starcie F1 (BIOS) → Security → Secure Boot → Enabled, zapisz (F10)."),
    };
    const char *stan_sb = sb == K1_SB_WL ? T("włączony") : sb == K1_SB_WYL ? T("wyłączony") : T("nieznany (start bez UEFI)");
    const char *stan_k = sbk == K1_SBK_JEST    ? T("wpisany")
                         : sbk == K1_SBK_CZEKA ? T("czeka na potwierdzenie przy następnym starcie")
                                               : T("nie wpisany");
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, "Secure Boot", k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 50, T("Komputer uruchomi tylko system podpisany kluczem, który zna. Podmieniony"),
             k1_kolor(m->tekst2, 255), 0);
    k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 68, T("albo uszkodzony K1 się nie uruchomi."), k1_kolor(m->tekst2, 255), 0);
    snprintf(buf, sizeof buf, "Secure Boot: %s", stan_sb);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO, GORA + 104, buf, k1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, T("Klucz K1: %s"), stan_k);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO, GORA + 128, buf, k1_kolor(m->tekst, 255), 0);
    y = GORA + 164;
    if (!sb_prawdziwy) {
        k1_tekst(o, K1_CZ_TEKST, LEWO, y, T("To wersja deweloperska (bez klucza wydania). Jej klucza nie wpisujemy."),
                 k1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
        k1_tekst(o, K1_CZ_MALA, LEWO, y + 24, T("Dodaj sekret K1_KLUCZ_PODPISU (docs/INSTRUKCJA.md), potem"),
                 k1_kolor(m->tekst2, 255), 0);
        k1_tekst(o, K1_CZ_MALA, LEWO, y + 42, T("zainstaluj podpisaną wersję i wróć tutaj."), k1_kolor(m->tekst2, 255), 0);
    } else if (sbk == K1_SBK_JEST && sb == K1_SB_WL) {
        k1_tekst(o, K1_CZ_TEKST, LEWO, y, T("Wszystko gotowe: Secure Boot chroni ten komputer."), k1_kolor(m->tekst, 255), 0);
    } else if (sbk == K1_SBK_JEST) {
        k1_tekst(o, K1_CZ_TEKST, LEWO, y, T("Klucz jest wpisany. Zostało włączenie Secure Boot:"), k1_kolor(m->tekst, 255), 0);
        k1_tekst(o, K1_CZ_TEKST, LEWO, y + 24, k1_t(kroki[3]), k1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
    } else if (sb == K1_SB_NIEZNANY) {
        k1_tekst(o, K1_CZ_TEKST, LEWO, y, T("Ten start nie ma zmiennych UEFI. Uruchom K1 z dysku albo pendrive'a"),
                 k1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
        k1_tekst(o, K1_CZ_TEKST, LEWO, y + 22, T("w trybie UEFI."), k1_kolor(m->tekst, 255), 0);
    } else {
        for (i = 0; i < 4; i++)
            k1_tekst(o, K1_CZ_MALA, LEWO, y + i * 22, k1_t(kroki[i]),
                     k1_kolor(sbk == K1_SBK_CZEKA && i == 0 ? m->tekst3 : m->tekst, 255), apl.szer - 2 * LEWO);
        if (sb_wynik == K1_SBP_BLAD)
            k1_tekst(o, K1_CZ_MALA_MOCNA, LEWO, y + 96, T("Nie udało się zapisać klucza w pamięci UEFI."),
                     k1_kolor(m->akcent_tekst, 255), 0);
        else if (sbk == K1_SBK_CZEKA && sb_wynik != K1_SBP_GOTOWE) { /* prepared before an earlier start (0.8.5) */
            k1_tekst(o, K1_CZ_MALA_MOCNA, LEWO, y + 96, T("MokManager się nie pojawił? Uruchom ponownie z dysku, bez pendrive'a,"),
                     k1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
            k1_tekst(o, K1_CZ_MALA_MOCNA, LEWO, y + 114, T("i na niebieskim ekranie naciśnij klawisz w ciągu 10 sekund."),
                     k1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
        }
    }
}

void rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct k1_przycisk p[2];
    switch (stan) {
    case S_SZUKAM:
        k1_tekst(o, K1_CZ_TEKST, LEWO, GORA + 20, T("Szukam dysków…"), k1_kolor(m->tekst2, 255), 0);
        break;
    case S_LISTA:
        rysuj_liste(o, m);
        break;
    case S_POTWIERDZ:
        rysuj_potwierdz(o, m);
        break;
    case S_POSTEP:
        rysuj_postep(o, m);
        break;
    case S_GOTOWE:
        rysuj_gotowe(o, m);
        break;
    case S_SB:
        rysuj_sb(o, m);
        break;
    case S_GDZIE:
        rysuj_gdzie(o, m);
        break;
    case S_OBOK:
        rysuj_obok(o, m);
        break;
    case S_BLAD:
        rysuj_blad(o, m);
        break;
    default:
        break;
    }
    przyciski(p);
    if (p[0].etykieta != NULL)
        k1_przycisk(o, m, &p[0], K1_CZ_TEKST_MOCNA, hover == 10, !(stan == S_LISTA && wybrany < 0) && !(stan == S_GDZIE && opcja < 0));
    if (p[1].etykieta != NULL) /* 0.14.8 step 1: the wiping button is the second one, active after "USUŃ" */
        k1_przycisk(o, m, &p[1], K1_CZ_TEKST_MOCNA, hover == 11, !(stan == S_POTWIERDZ && !potwierdzone()) && !(stan == S_BLAD && !awaria_raport_mozna()));
}
