/* K1 Sklep — the card of the chosen application (0.24.1, the owner 2026-12-19: the window was "bardzo toporna"): on a
 * raised card its icon, name and line from the Start menu; the button ALWAYS in the same place under them (Zainstaluj —
 * muted while it cannot be installed, the download's bar, Otwórz and Usuń; the buttons themselves: widok.c) and one line
 * why or what next (what went wrong instead); three facts side by side (the size, the memory at start, what it keeps after
 * closing); its whole description, wrapped; what it may use — each word of K1_ZGODY with a tick — and what never. With no
 * application: what the Sklep is for. Part of Sklep (sklep.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_manifest.h"
#include "k1_opis_klient.h"
#include "sklep.h"

#define FAKT_H 48

static void tlo_karty(struct k1_obraz *o, const struct k1_motyw *m)
{
    k1_zaokraglony(o, KARTA_X, KARTA_Y, (float)KARTA_W, (float)KARTA_H, 14, k1_kolor(m->pole, 255));
    k1_obrys(o, KARTA_X, KARTA_Y, (float)KARTA_W, (float)KARTA_H, 14, 1, k1_kolor(m->linia, 255));
}

/* The line under the button: why it cannot be installed now, what comes at the first start, where it is. */
static const char *pod_przyciskiem(const struct sklep_stan *s, const struct sklep_wersje *v, const struct k1_strefa_opis *z,
                                   char *t, size_t n)
{
    if (s->blad)
        return s->blad == K1_SKLEP_BL_MIEJSCE ? T("Za mało miejsca na dysku. Zwolnij miejsce i spróbuj znowu.")
               : s->blad == K1_SKLEP_BL_OBRAZ ? T("Obraz był uszkodzony, więc K1 go usunął. Zainstaluj ją znowu.")
                                              : T("Pobieranie nie udało się. Spróbuj znowu.");
    switch (s->stan) {
    case K1_SKLEP_DO_INSTALACJI:
        if (z->paczka_mib == 0)
            return "";
        snprintf(t, n, T("Przy pierwszym otwarciu pobierze jeszcze ok. %u MB."), z->paczka_mib);
        return t;
    case K1_SKLEP_INNA_BAZA: return T("Potrzebna nowsza wersja K1. Zaktualizuj K1 w Ustawieniach → Aktualizacje.");
    case K1_SKLEP_POBIERA: return T("Możesz zamknąć to okno, pobieranie trwa dalej.");
    case K1_SKLEP_ZAINSTALOWANA:
        if (v->zainstalowana != 0 && v->w_katalogu > v->zainstalowana) { /* 0.25.0: its update downloads by itself */
            char w[16];
            k1_wersja_tekst(v->w_katalogu, w, sizeof w);
            snprintf(t, n, T("Wersja %s pobiera się sama w tle."), w);
            return t;
        }
        return T("Jest też w menu Start i na pasku.");
    default: return "";
    }
}

/* What can be done now — always at AKCJA_Y: the muted "Zainstaluj", the download's bar, "Usuwam…" — and the line under
 * it; the y under all. */
static int32_t akcja(struct k1_obraz *o, const struct k1_motyw *m, const struct sklep_stan *s, const struct k1_strefa_opis *z)
{
    char t[128];
    const char *pod;
    if (s->stan == K1_SKLEP_INNA_BAZA) {
        struct k1_przycisk p = { TX, AKCJA_Y, AKCJA_W, AKCJA_H, T("Zainstaluj"), K1_PRZ_GLOWNY };
        k1_przycisk(o, m, &p, K1_CZ_MALA_MOCNA, 0, 0);
    } else if (s->stan == K1_SKLEP_POBIERA) {
        k1_zaokraglony(o, TX, AKCJA_Y + 14, 200, 8, 4, k1_kolor(m->zaznaczenie, 255));
        k1_zaokraglony(o, TX, AKCJA_Y + 14, 200.0f * (float)s->d / 100.0f, 8, 4, k1_kolor(m->akcent, 255));
        snprintf(t, sizeof t, T("Pobieram… %d %%"), (int)s->d);
        k1_tekst(o, K1_CZ_MALA_MOCNA, TX + 216, AKCJA_Y + 23, t, k1_kolor(m->tekst2, 255), 0);
        k1_el(K1_EL_ZMIENNE, "Postęp pobierania", TX, AKCJA_Y, TW, AKCJA_H, 0);
    } else if (s->stan == K1_SKLEP_USUWA) {
        k1_tekst(o, K1_CZ_MALA_MOCNA, TX, AKCJA_Y + 23, T("Usuwam…"), k1_kolor(m->tekst2, 255), 0);
    }
    pod = pod_przyciskiem(s, &wersje[wybrana], z, t, sizeof t);
    if (!pod[0])
        return AKCJA_Y + AKCJA_H;
    return zawiniety(o, K1_CZ_MALA, TX, AKCJA_Y + AKCJA_H + 22, TW, pod,
                     k1_kolor(s->blad ? m->akcent_tekst : m->tekst3, 255)) - LINIA + 6;
}

/* Three facts side by side, each on a soft field: its name small, the value under it; the y under them. */
static int32_t fakty(struct k1_obraz *o, const struct k1_motyw *m, const struct sklep_stan *s,
                     const struct k1_strefa_opis *z, int32_t y)
{
    char rozmiar[32], pamiec[32];
    const char *nazwy[3] = { T("Rozmiar"), T("Pamięć na start"), T("Po zamknięciu") };
    const char *wartosci[3] = { rozmiar, pamiec, z->trwalosc != K1_STALA ? T("Zapomina wszystko")
                                : z->zgody & K1_ZGODA_INTERNET ? T("Pamięta logowanie") : T("Pamięta ustawienia") };
    int32_t w = (TW - 16) / 3;
    if (s->mib > 0)
        snprintf(rozmiar, sizeof rozmiar, "%d MB", (int)s->mib);
    else
        snprintf(rozmiar, sizeof rozmiar, "–");
    snprintf(pamiec, sizeof pamiec, "%u MB", z->pamiec_mib);
    for (int i = 0; i < 3; i++) {
        int32_t x = TX + i * (w + 8);
        k1_zaokraglony(o, (float)x, (float)y, (float)w, FAKT_H, 10, k1_kolor(m->tlo, 255));
        k1_tekst(o, K1_CZ_MALA, x + 12, y + 19, nazwy[i], k1_kolor(m->tekst3, 255), w - 20);
        k1_tekst(o, K1_CZ_MALA_MOCNA, x + 12, y + 38, wartosci[i], k1_kolor(m->tekst, 255), w - 20);
    }
    k1_el(K1_EL_ZMIENNE, "Rozmiar aplikacji", TX, y, w, FAKT_H, 0); /* the catalog's numbers change with its versions */
    return y + FAKT_H;
}

/* A tick (tak) or a cross, 12 px, its top left at (x, y). */
static void znak(struct k1_obraz *o, int32_t x, int32_t y, int tak, uint32_t kolor)
{
    float fx = (float)x, fy = (float)y;
    if (tak) {
        k1_kreska(o, fx + 1, fy + 6, fx + 4.5f, fy + 9.5f, 1.8f, kolor);
        k1_kreska(o, fx + 4.5f, fy + 9.5f, fx + 11, fy + 2, 1.8f, kolor);
    } else {
        k1_kreska(o, fx + 2, fy + 2, fx + 10, fy + 10, 1.6f, kolor);
        k1_kreska(o, fx + 10, fy + 2, fx + 2, fy + 10, 1.6f, kolor);
    }
}

/* A column of the permissions: its heading, then a row per word with a tick or a cross; the baseline after it. */
static int32_t kolumna(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, const char *naglowek,
                       const char **slowa, int n, int tak)
{
    k1_tekst(o, K1_CZ_MALA_MOCNA, x, y, naglowek, k1_kolor(m->tekst, 255), w);
    for (int i = 0; i < n; i++) {
        y += LINIA;
        znak(o, x, y - 10, tak, k1_kolor(tak ? m->akcent_tekst : m->tekst3, 255));
        k1_tekst(o, K1_CZ_MALA, x + 20, y, k1_t(slowa[i]), k1_kolor(m->tekst2, 255), w - 20);
    }
    return y;
}

static void uprawnienia(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    static const char *nigdy[] = { TS("plików, których jej nie dasz"), TS("kamery"), TS("ekranu i innych okien") };
    static const char *nic[] = { TS("niczego poza swoim oknem") };
    const char *zgody[8];
    int n = k1_zgody_slowa(wybrana, zgody, 7);
    int32_t kol = (TW - 24) / 2;
    if (n > 0)
        kolumna(o, m, TX, y, kol, T("Może używać"), zgody, n, 1);
    else
        kolumna(o, m, TX, y, kol, T("Może używać"), nic, 1, 0);
    kolumna(o, m, TX + kol + 24, y, kol, T("Nigdy nie dostanie"), nigdy, 3, 0);
}

/* "wersja 1.0.2 · open source" beside the name (0.25.0, ADR 0094: each application has its own version) — the installed
 * one, else the one in the catalog; while nadzorca has not said (no catalog) — only the word about the code (0.32.2):
 * from Debian's packages (its "main": free software only) — open; the maker's own package — only when Debian has not got
 * the program and nobody but the maker may give it out (ADR 0070) — closed. */
static void wersja(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y)
{
    const struct sklep_wersje *v = &wersje[wybrana];
    uint32_t w = v->zainstalowana ? v->zainstalowana : v->w_katalogu;
    const char *kod = k1_strefa(wybrana)->paczka_mib ? T("zamknięty kod") : T("open source");
    char t[80], liczba[16], nr[32];
    if (x >= TX + TW)
        return;
    k1_wersja_tekst(w, liczba, sizeof liczba);
    snprintf(nr, sizeof nr, T("wersja %s"), liczba);
    snprintf(t, sizeof t, "%s%s%s", w ? nr : "", w ? " · " : "", kod);
    k1_tekst(o, K1_CZ_MALA, x, y, t, k1_kolor(m->tekst3, 255), TX + TW - x);
    k1_el(K1_EL_ZMIENNE, "Wersja aplikacji", x, y - 16, TX + TW - x, 20, 0);
}

void karta_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    const struct k1_strefa_opis *z = k1_strefa(wybrana);
    const struct sklep_stan *s = &stany[wybrana];
    int32_t y;
    tlo_karty(o, m);
    ikona(o, wybrana, TX, KARTA_Y + 20, 60);
    k1_tekst(o, K1_CZ_TYTUL, TX + 76, KARTA_Y + 50, k1_t(z->tytul), k1_kolor(m->tekst, 255), TW - 76);
    wersja(o, m, TX + 76 + k1_tekst_szer(K1_CZ_TYTUL, k1_t(z->tytul)) + 10, KARTA_Y + 50);
    k1_tekst(o, K1_CZ_MALA, TX + 76, KARTA_Y + 72, k1_t(z->menu), k1_kolor(m->tekst3, 255), TW - 76);
    y = akcja(o, m, s, z);
    y = fakty(o, m, s, z, y + 16);
    y = zawiniety(o, K1_CZ_MALA, TX, y + 28, TW, k1_t(z->opis), k1_kolor(m->tekst2, 255));
    uprawnienia(o, m, y + 12);
}

/* No application to show — the Sklep has none yet (no catalog: no network, or the first check still to come). */
void pusta_karta(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t sx = KARTA_X + KARTA_W / 2, y = KARTA_Y + KARTA_H / 2 - 92;
    tlo_karty(o, m);
    k1_kolo(o, (float)sx, (float)y + 36, 36, k1_kolor(m->tlo, 255));
    k1_ikona(o, K1_IK_SKLEP, (float)sx - 16, (float)y + 20, 32, k1_kolor(m->tekst3, 255));
    y += 112;
    k1_tekst(o, K1_CZ_TYTUL, sx - k1_tekst_szer(K1_CZ_TYTUL, T("Aplikacje do zainstalowania")) / 2, y,
             T("Aplikacje do zainstalowania"), k1_kolor(m->tekst, 255), 0);
    y = zawiniety_srodkiem(o, TX + 24, y + 30, TW - 48, T("Pojawią się tutaj, gdy K1 sprawdzi Sklep (potrzebny internet)."),
                           k1_kolor(m->tekst2, 255));
    zawiniety_srodkiem(o, TX + 24, y + 4, TW - 48, T("Każda aplikacja ma dostęp tylko do tego, co pokazuje Sklep."),
                       k1_kolor(m->tekst3, 255));
}
