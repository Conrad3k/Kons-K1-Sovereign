/* K1 Ustawienia — Sieć: a network card that does not answer, or no card at all (#123): what helps and the button
 * "Uruchom kartę ponownie" (SIEC_SZUKAJ to nadzorca on fd 4 — karta_ratunek.c there does the work and says how it goes
 * with the card's flags). Drawn by siec.c in place of the list of networks. Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_okno.h"
#include "k1_siec.h"
#include "k1_teraz.h"
#include "ustawienia.h"

#define SZUKAM_S 8.0 /* no card on the bus: "Szukam…" for so long after the click */
#define WIERSZ 20

static struct k1_przycisk p = { .w = 0, .h = 36, .styl = K1_PRZ_ZWYKLY };
static double prosba_t;

static int szukam(void)
{
    return prosba_t > 0 && k1_teraz() - prosba_t < SZUKAM_S;
}

static void wiersze(struct k1_obraz *o, const struct k1_motyw *m, const char *tytul, const char *const *t, int n)
{
    int32_t szer = apl.szer - TRESC_X - 24;
    k1_tekst(o, K1_CZ_TEKST, TRESC_X, SIEC_Y + 16, tytul, k1_kolor(m->tekst, 255), szer);
    for (int i = 0; i < n; i++)
        k1_tekst(o, K1_CZ_MALA, TRESC_X, SIEC_Y + 44 + i * WIERSZ, k1_t(t[i]), k1_kolor(m->tekst2, 255), szer);
}

static void przycisk(struct k1_obraz *o, const struct k1_motyw *m, const char *etykieta, int32_t y)
{
    p.etykieta = etykieta;
    p.x = TRESC_X, p.y = y;
    p.w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, etykieta) + 40;
    k1_przycisk(o, m, &p, K1_CZ_TEKST_MOCNA, 0, 1);
}

int siec_brak_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const char *karta, int flagi, int znana)
{
    static const char *const trwa[] = { TS("To może potrwać minutę. Wi-Fi włączy się samo.") };
    static const char *const pomoc[] = {
        TS("Zwykle tak zostawia ją Windows z włączonym „Szybkim uruchamianiem”. Co pomaga:"),
        TS("1. Wyłącz komputer (nie: uruchom ponownie) i odłącz zasilacz."),
        TS("2. Przytrzymaj przycisk zasilania 30 sekund, potem włącz K1."),
        TS("3. W Windowsie wyłącz „Szybkie uruchamianie”, żeby to nie wracało."),
    };
    static const char *const brak[] = {
        TS("Ten komputer nie ma karty sieciowej albo K1 jej nie widzi."),
        TS("Jeśli w Windowsie zmieniłeś kartę graficzną albo tryb zasilania: wyłącz komputer"),
        TS("(nie: uruchom ponownie), odłącz zasilacz i włącz K1 jeszcze raz."),
    };
    char t[96];
    p.w = 0;
    if (karta == NULL) {
        wiersze(o, m, szukam() ? T("Szukam karty sieciowej…") : T("Nie znaleziono karty sieciowej."), brak, 3);
        if (!szukam())
            przycisk(o, m, T("Szukaj ponownie"), SIEC_Y + 44 + 3 * WIERSZ + 4);
        return 1;
    }
    if (flagi & K1_SIEC_KF_RATUNEK) {
        snprintf(t, sizeof t, T("Uruchamiam kartę %s…"), karta);
        wiersze(o, m, t, trwa, 1);
        return 1;
    }
    if (!(flagi & K1_SIEC_KF_MILCZY) || (!znana && !(flagi & K1_SIEC_KF_STEROWNIK)))
        return 0; /* K1 has no driver for it: there is nothing to start again */
    snprintf(t, sizeof t, T("%s nie odpowiada."), karta);
    wiersze(o, m, t, pomoc, 4);
    przycisk(o, m, T("Uruchom kartę ponownie"), SIEC_Y + 44 + 4 * WIERSZ + 4);
    return 1;
}

int siec_brak_klik(int32_t x, int32_t y)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SIEC_SZUKAJ, 0, 0, 0, 0, 0, 0);
    if (p.w == 0 || k1_przycisk_pod(&p, 1, x, y) != 0)
        return 0;
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) == 0) {
        prosba_t = k1_teraz();
        k1_log(TAG, "sieć: prośba o ponowne uruchomienie karty");
    }
    k1_apl_odswiez(&apl);
    return 1;
}
