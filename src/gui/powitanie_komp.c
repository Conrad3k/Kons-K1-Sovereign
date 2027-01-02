/* K1 gui — "Twój komputer", a step of the welcome screen (0.29.0, ADR 0111): what K1 sees in this computer and whether it
 * draws with fast graphics here, before the user decides about the installation. Pure, like powitanie_rys.c: messages of
 * nadzorca (komputer.c; checked by the receiver) → struct pw_komputer → pixels. The names of the cards are the tables of
 * Zasoby (modele.c), the processor's is its own.
 *
 * On top what matters most, in one sentence: a start from a disc K1 no longer sees (no browser then), one without UEFI (K1
 * installed here would not start, 0.33.8) or virtualization that is off (then no browser and no application from the Sklep
 * starts), else fast graphics — yes, no, not known yet. Under it the computer, a line for each part; little memory is said. */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_maszyna.h"
#include "modele.h"
#include "powitanie.h"

#define WERDYKT_H 68
#define WIERSZ_H 26
#define WARTOSC_X 150
#define PAMIEC_MALO_MIB 1600 /* a computer with 2 GB shows less: the firmware and the graphics card keep a part */

void pw_komputer_dane(struct pw_komputer *k, const struct k1_komunikat *m)
{
    if (m->typ == K1_KOM_ZASOBY_KARTY) {
        k->n_kart = m->e;
        if (!model_karty(k->karta[m->a], sizeof k->karta[0], (uint16_t)m->b, (uint16_t)m->c, (uint8_t)m->d))
            k->karta[m->a][0] = '\0';
    } else if (m->typ == K1_KOM_ZASOBY_SPRZET) {
        k->wifi = (m->e & K1_SPRZET_SIEC_WIFI) != 0;
        model_urzadzenia(k->siec, sizeof k->siec, (uint16_t)m->c, (uint16_t)m->d, m->e & K1_SPRZET_SIEC_USB);
    } else if (m->typ == K1_KOM_KOMPUTER) {
        k->znany = 1;
        k->pamiec_mib = m->a, k->bity = m->b, k->grafika = m->c, k->dyski = m->d, k->dysk_gb = m->e;
        if (k->procesor[0] == '\0')
            model_procesora(k->procesor, sizeof k->procesor);
    }
}

int pw_komputer_werdykt(const struct pw_komputer *k)
{
    return !k->znany                               ? PW_W_SPRAWDZAM
           : k->z_plyty                            ? PW_W_PLYTA
           : !(k->bity & K1_KOMP_UEFI)             ? PW_W_BEZ_UEFI
           : !(k->bity & K1_KOMP_WIRTUALIZACJA)    ? PW_W_WIRTUALIZACJA
           : k->grafika == K1_POSR_KARTA_SPRAWDZA  ? PW_W_SPRAWDZAM
           : k->grafika == K1_POSR_KARTA_UMIE      ? PW_W_TAK
                                                   : PW_W_NIE;
}

static void werdykt(struct k1_obraz *o, const struct k1_motyw *m, const struct pw_komputer *k, int32_t x, int32_t y, int32_t w)
{
    static const char *const teksty[][2] = {
        [PW_W_SPRAWDZAM] = { TS("Sprawdzam szybką grafikę…"), TS("To potrwa kilka sekund.") },
        [PW_W_TAK] = { TS("Szybka grafika: tak"), TS("Strony, filmy i gry rysuje karta graficzna.") },
        [PW_W_NIE] = { TS("Szybka grafika: nie"), TS("K1 działa tu normalnie, ale strony i filmy rysuje procesor. Będą wolniejsze.") },
        [PW_W_WIRTUALIZACJA] = { TS("Wirtualizacja jest wyłączona"),
                                 TS("Przeglądarka i aplikacje ze Sklepu się nie uruchomią. Włącz ją w BIOS-ie.") },
        [PW_W_PLYTA] = { TS("Ten start nie ma przeglądarki"),
                         TS("K1 nie widzi nośnika, z którego wystartował. Pomoże obraz na pendrive'a (plik „-usb.img.xz”).") },
        [PW_W_BEZ_UEFI] = { TS("K1 wystartował bez UEFI"),
                            TS("Zainstalowany na dysku się nie uruchomi. Włącz UEFI w ustawieniach komputera (BIOS).") },
    };
    int jaki = pw_komputer_werdykt(k), tak = jaki == PW_W_TAK;
    const char *opis = jaki == PW_W_WIRTUALIZACJA && k1_maszyna_wirtualna()
                           ? T("Przeglądarka i aplikacje nie ruszą. Włącz ją w ustawieniach maszyny.")
                       : jaki == PW_W_BEZ_UEFI && k1_maszyna_wirtualna()
                           ? T("Zainstalowany na dysku się nie uruchomi. Włącz EFI w ustawieniach maszyny.")
                           : k1_t(teksty[jaki][1]);
    float fx = (float)x, fy = (float)y;
    k1_zaokraglony(o, fx, fy, (float)w, WERDYKT_H, 14, k1_kolor(m->pole, 255));
    k1_obrys(o, fx, fy, (float)w, WERDYKT_H, 14, 1, k1_kolor(tak ? m->akcent : m->tekst, tak ? 255 : 26));
    k1_zaokraglony(o, fx + 12, fy + 12, 44, 44, 12, k1_kolor(tak ? m->akcent : m->tekst, tak ? 34 : 16));
    k1_ikona(o, jaki >= PW_W_WIRTUALIZACJA ? K1_IK_INFO : K1_IK_KARTA, fx + 22, fy + 22, 24,
             k1_kolor(tak ? m->akcent_tekst : m->tekst2, 255));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 72, y + 30, k1_t(teksty[jaki][0]), k1_kolor(m->tekst, 255), w - 88);
    k1_tekst(o, K1_CZ_MALA, x + 72, y + 50, opis, k1_kolor(m->tekst2, 255), w - 88);
}

/* "512 GB", "1 TB", "2 dyski, największy 1,8 TB" */
static void dysk(const struct pw_komputer *k, char *b, size_t n)
{
    char ile[32], d[24];
    if (k->dysk_gb < 1000) {
        snprintf(ile, sizeof ile, "%d GB", (int)k->dysk_gb);
    } else {
        long dz = (k->dysk_gb + 50) / 100; /* tenths of a TB: "1 TB", "1,8 TB" */
        if (dz % 10 == 0)
            snprintf(d, sizeof d, "%ld", dz / 10);
        else
            k1_dziesietne(d, sizeof d, dz);
        snprintf(ile, sizeof ile, "%s TB", d);
    }
    if (k->dyski == 0)
        snprintf(b, n, "%s", T("K1 nie widzi żadnego dysku"));
    else if (k->dyski == 1)
        snprintf(b, n, "%s", ile);
    else
        snprintf(b, n, T("%d %s, największy %s"), (int)k->dyski,
                 k1_odmiana(k->dyski, T("dysk"), T("dyski"), T("dysków")), ile);
}

static void wiersz(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t *y, int32_t w, const char *co, const char *t)
{
    k1_tekst(o, K1_CZ_TEKST, x + 12, *y + 18, co, k1_kolor(m->tekst2, 255), WARTOSC_X - 16);
    k1_tekst(o, K1_CZ_TEKST, x + WARTOSC_X, *y + 18, t, k1_kolor(m->tekst, 255), w - WARTOSC_X - 8);
    *y += WIERSZ_H;
}

void pw_komputer_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct pw_komputer *k, int32_t x, int32_t y, int32_t w)
{
    char b[128];
    int sb = (k->bity & K1_KOMP_SECURE_BOOT) != 0, tpm = (k->bity & K1_KOMP_TPM) != 0;
    werdykt(o, m, k, x, y, w);
    if (!k->znany)
        return;
    y += WERDYKT_H + 12;
    wiersz(o, m, x, &y, w, T("Procesor"), k->procesor[0] ? k->procesor : T("Nieznany"));
    k1_pamiec_tekst(b, sizeof b, k->pamiec_mib);
    if (k->pamiec_mib < PAMIEC_MALO_MIB)
        snprintf(b + strlen(b), sizeof b - strlen(b), " · %s", T("za mało, K1 potrzebuje co najmniej 2 GB"));
    wiersz(o, m, x, &y, w, T("Pamięć"), b);
    if (k->n_kart == 0)
        wiersz(o, m, x, &y, w, T("Karta graficzna"), T("Nieznana"));
    for (int i = 0; i < k->n_kart && i < PW_KARTY; i++)
        wiersz(o, m, x, &y, w, i == 0 ? T("Karta graficzna") : T("Druga karta"), k->karta[i][0] ? k->karta[i] : T("Nieznana"));
    dysk(k, b, sizeof b);
    wiersz(o, m, x, &y, w, T("Dysk"), b);
    snprintf(b, sizeof b, k->wifi ? "Wi-Fi · %s" : "%s", k->siec);
    wiersz(o, m, x, &y, w, T("Sieć"), k->siec[0] ? b : T("brak karty, którą K1 zna"));
    snprintf(b, sizeof b, "%s · %s", sb ? T("Secure Boot włączony") : T("Secure Boot wyłączony"), tpm ? "TPM 2.0" : T("bez TPM 2.0"));
    wiersz(o, m, x, &y, w, T("Ochrona"), b);
}
