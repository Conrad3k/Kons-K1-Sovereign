/* K1 Zasoby — native application: what the computer's resources do now. 0.24.0 (the owner's wish of 2026-12-18): a column
 * of badges — Procesor, Pamięć, Sieć, Karta graficzna and Bateria when there is one — each with only its percent; the
 * chosen badge says a line more and its panel beside the column has the details: the last minute's chart, the services
 * and sessions (system.c), the network (siec.c), the graphics card (karta.c), the battery (system.c). Before 0.24.0:
 * two tabs ("Procesor i pamięć", "Karta graficzna" — 0.10.10 step 2).
 *
 * The numbers come from the supervisor once a second on fd 4 (k1_komunikat ZASOBY_SYSTEM, ZASOBY_USLUGA, ZASOBY_KARTA,
 * ZASOBY_SIEC, ZASOBY_SPRZET, ZASOBY_KARTY, ZASOBY_KARTA_INNA, BATERIA_POMIAR, STREFA_PRZYDZIAL, STREFA_NAZWA — from the cgroup statistics, sysinfo and sysfs): the
 * application reads no files and cannot write to that channel (the supervisor shut its reading side). Every packet is
 * checked: sender UID 0 (SO_PASSCRED), no descriptors, every field (k1_komunikat_sprawdz).
 * Sandbox: UID 203, seccomp (base + memfd_create, ftruncate), Landlock without any path.
 * Documentation: docs/komponenty/aplikacje.md. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_okno.h"
#include "k1_opis_klient.h"
#include "k1_odbior.h"
#include "zasoby.h"

#define FD_NADZORCA 4

struct k1_apl apl;
static int wybrana, najechana = -1; /* the badges (plakietki.c) */
static unsigned long odrzucone;

/* A changing place (0.10.2 step 3, k1_opis.h K1_EL_ZMIENNE): the reference screenshots leave it out. */
void zmienna(int32_t x, int32_t y, int32_t w, int32_t h, const char *nazwa)
{
    k1_el(K1_EL_ZMIENNE, nazwa, x, y, w, h, 0);
}

static void rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    if (!plakietka_widoczna(wybrana)) /* the battery went away while chosen */
        wybrana = 0;
    rysuj_plakietki(o, m, wybrana, najechana);
    rysuj_panel(o, m, wybrana);
}

static int nasz_typ(uint16_t typ)
{
    return typ == K1_KOM_ZASOBY_SYSTEM || typ == K1_KOM_ZASOBY_USLUGA || typ == K1_KOM_BATERIA_POMIAR ||
           typ == K1_KOM_STREFA_PRZYDZIAL || typ == K1_KOM_STREFA_NAZWA || typ == K1_KOM_ZASOBY_KARTA ||
           typ == K1_KOM_ZASOBY_SIEC || typ == K1_KOM_ZASOBY_SPRZET || typ == K1_KOM_ZASOBY_KARTY ||
           typ == K1_KOM_ZASOBY_KARTA_INNA || typ == K1_KOM_ZASOBY_KARTA_STAN || typ == K1_KOM_STREFA_KARTA;
}

/* Everything the supervisor sent (its channel has data). */
static void odbierz(void)
{
    int zmiana = 0, i;
    for (i = 0; i < 64; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_OD_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC)
            k1_koniec(TAG, "nadzorca zamknął kanał");
        if (w == K1_ODB_JEST && (k.typ == K1_KOM_STREFY_STAN || k.typ == K1_KOM_STREFY_GRAFIKA))
            continue; /* after the names: nothing Zasoby shows */
        if (w != K1_ODB_JEST || !nasz_typ(k.typ)) {
            if (odrzucone++ < 3)
                k1_log(TAG, "odrzucono komunikat od nadzorcy");
            continue;
        }
        if (k.typ == K1_KOM_ZASOBY_KARTA) /* 0.10.10 step 2: with the laptop's draw on the battery */
            karta_dane(&k, bateria_laptop_mw());
        else if (k.typ == K1_KOM_ZASOBY_SIEC) /* 0.24.0 */
            siec_dane(&k);
        else if (k.typ == K1_KOM_ZASOBY_SPRZET) /* 0.24.1 */
            sprzet_dane(&k);
        else if (k.typ == K1_KOM_ZASOBY_KARTY) /* 0.24.2: every graphics card */
            karty_dane(&k);
        else if (k.typ == K1_KOM_ZASOBY_KARTA_INNA)
            karta_inna_dane(&k);
        else if (k.typ == K1_KOM_ZASOBY_KARTA_STAN)
            karta_stan_dane(&k);
        else if (k.typ == K1_KOM_STREFA_KARTA) /* 0.25.5: before ZASOBY_KARTA of the same second */
            karta_sesja_dane(&k);
        else
            system_dane(&k);
        zmiana = 1;
    }
    if (zmiana)
        k1_apl_odswiez(&apl);
}

/* The badge under the pointer, and its click. */
static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int s = rodzaj == K1_WSK_WYJSCIE ? -1 : plakietka_pod(x, y);
    if (s != najechana) {
        najechana = s;
        k1_apl_odswiez(&apl);
    }
    if (rodzaj != K1_WSK_PUSZCZENIE || przycisk != K1_PRZYCISK_LEWY || s < 0 || s == wybrana)
        return;
    wybrana = s;
    k1_log(TAG, "plakietka: %s", plakietka_nazwa(s));
    k1_apl_odswiez(&apl);
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = K1_APL_ZASOBY;
    /* the badges, the panel of the chosen one (512 px — as wide as the window's content before 0.24.0); the height: the
     * chart, a row per service running (at most 10 under the device title — the window fits a screen of 1024 × 640 below the top bar) */
    apl.szer = PANEL_X + PANEL_W + MARG;
    apl.wys = GORA + TYTUL_H + 26 + WYKRES_H + 20 + 24 + 10 * 22 + 30;
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.kanaly[0].fd = FD_NADZORCA;
    apl.kanaly[0].dane = odbierz;
    k1_apl_uruchom(&apl);
}
