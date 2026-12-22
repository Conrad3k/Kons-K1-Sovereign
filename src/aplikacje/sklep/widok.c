/* K1 Sklep — the look (the owner's D2: sketch B "Kafelki", 2026-11-29; 0.14.8: sketch A "dwa panele", the owner
 * 2026-12-03 after "nieintuicyjne"; 0.24.1: the owner 2026-12-19 "bardzo toporna" — a lighter look, the same layout of
 * two parts): on the left the title and the list of the applications — a row each (the icon in the application's colour,
 * the name, its state in a word; the chosen row raised, with the accent bar, as the badges of Zasoby), under it what the
 * Sklep knows of its catalog; on the right a card with the chosen application (karta.c). Over all, when asked:
 * "Usunąć …?" with the box "Usuń też dane aplikacji" (D3: A — off). The layout is in sklep.h: drawing and clicks take the
 * same rectangles (widok_pod). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_menu.h"
#include "k1_opis_klient.h"
#include "sklep.h"

#define PYT_W 340
#define PYT_H 204

int widok_kafelki(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (stany[z].znany && stany[z].stan != K1_SKLEP_BRAK)
            nr[n++] = z;
    return n;
}

/* The list of the applications in its part of the window, with the rows of now. */
static struct k1_przewijane *przewijana(int n)
{
    static struct k1_przewijane p;
    k1_przewijane_ustaw(&p, LEWA_X, LISTA_Y, LISTA_W, LISTA_WYS, n * (WIERSZ_H + WIERSZ_ODST) - WIERSZ_ODST);
    return &p;
}

int widok_przewin(int32_t x, int32_t y, int32_t d)
{
    int nr[K1_STREFY_MAKS + 1];
    struct k1_przewijane *p = przewijana(widok_kafelki(nr));
    return !pytanie && x < KARTA_X && k1_przewijane_y(p, y) >= 0 &&
           k1_przewijane_ruch(p, d, WIERSZ_H + WIERSZ_ODST);
}

/* The buttons now: of the question, or of the chosen application's card (always at AKCJA_Y); how many into p. */
static int przyciski(struct k1_przycisk *p, int *rodzaj)
{
    const struct sklep_stan *s = wybrana >= 1 && wybrana <= K1_STREFY_MAKS ? &stany[wybrana] : NULL;
    int n = 0;
    if (pytanie) {
        int32_t x = (apl.szer - PYT_W) / 2, y = (apl.wys - PYT_H) / 2;
        p[n] = (struct k1_przycisk){ x + PYT_W - 20 - 2 * 88 - 8, y + PYT_H - 52, 88, 32, T("Anuluj"), K1_PRZ_ZWYKLY };
        rodzaj[n++] = W_P_ANULUJ;
        p[n] = (struct k1_przycisk){ x + PYT_W - 20 - 88, y + PYT_H - 52, 88, 32, T("Usuń"), K1_PRZ_GLOWNY };
        rodzaj[n++] = W_P_USUN;
        return n;
    }
    if (s == NULL)
        return 0;
    if (s->stan == K1_SKLEP_DO_INSTALACJI) {
        p[n] = (struct k1_przycisk){ TX, AKCJA_Y, AKCJA_W, AKCJA_H, T("Zainstaluj"), K1_PRZ_GLOWNY };
        rodzaj[n++] = W_ZAINSTALUJ;
    } else if (s->stan == K1_SKLEP_ZAINSTALOWANA) {
        p[n] = (struct k1_przycisk){ TX, AKCJA_Y, AKCJA_W, AKCJA_H, T("Otwórz"), K1_PRZ_GLOWNY };
        rodzaj[n++] = W_OTWORZ;
        p[n] = (struct k1_przycisk){ TX + AKCJA_W + 8, AKCJA_Y, 96, AKCJA_H, T("Usuń"), K1_PRZ_ZWYKLY };
        rodzaj[n++] = W_USUN;
    }
    return n;
}

int widok_pod(int32_t x, int32_t y)
{
    struct k1_przycisk p[4];
    int rodzaj[4], n = przyciski(p, rodzaj), nr[K1_STREFY_MAKS + 1], k, i;
    i = k1_przycisk_pod(p, n, x, y);
    if (i >= 0)
        return rodzaj[i];
    if (pytanie) {
        int32_t px = (apl.szer - PYT_W) / 2 + 20, py = (apl.wys - PYT_H) / 2 + 104;
        return x >= px && x < px + PYT_W - 40 && y >= py && y < py + 40 ? W_P_DANE : -1;
    }
    k = widok_kafelki(nr);
    y = k1_przewijane_y(przewijana(k), y);
    if (y < 0 || x < LEWA_X || x >= LEWA_X + LISTA_W || y % (WIERSZ_H + WIERSZ_ODST) >= WIERSZ_H)
        return -1;
    i = y / (WIERSZ_H + WIERSZ_ODST);
    return i < k ? W_KAFELEK + i : -1;
}

/* An application's icon: its sign on a circle in its colour (r: the diameter), as in the Start menu and on the bar. */
void ikona(struct k1_obraz *o, int nr, int32_t x, int32_t y, int32_t r)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    k1_ikona_w_kole(o, (enum k1_ikona)z->ikona, (float)x, (float)y, (float)r, k1_kolor(z->kolor, 255));
}

/* The state of an application in a few words (in its row). */
static const char *slowo_stanu(const struct sklep_stan *s, char *t, size_t n)
{
    switch (s->stan) {
    case K1_SKLEP_DO_INSTALACJI: return T("Do pobrania");
    case K1_SKLEP_INNA_BAZA: return T("Czeka na nowszy K1");
    case K1_SKLEP_POBIERA: snprintf(t, n, T("Pobieram… %d %%"), (int)s->d); return t;
    case K1_SKLEP_ZAINSTALOWANA: return T("Zainstalowana");
    case K1_SKLEP_USUWA: return T("Usuwam…");
    default: return "";
    }
}

static void lista(struct k1_obraz *okno, const struct k1_motyw *m)
{
    int nr[K1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    struct k1_przewijane *p = przewijana(n);
    struct k1_obraz l = k1_przewijane_poczatek(okno, p), *o = &l;
    char t[32];
    for (int i = 0; i < n; i++) {
        int32_t x = LEWA_X, y = i * (WIERSZ_H + WIERSZ_ODST) - p->przes;
        if (y + WIERSZ_H <= 0 || y >= p->wys)
            continue;
        const struct sklep_stan *s = &stany[nr[i]];
        const char *nazwa = k1_t(k1_strefa(nr[i])->tytul);
        if (nr[i] == wybrana) {
            k1_zaokraglony(o, (float)x, (float)y, LISTA_W, WIERSZ_H, 10, k1_kolor(m->pole, 255));
            k1_obrys(o, (float)x, (float)y, LISTA_W, WIERSZ_H, 10, 1, k1_kolor(m->linia, 255));
            k1_zaokraglony(o, (float)x + 6, (float)y + 16, 3, WIERSZ_H - 32, 1.5f, k1_kolor(m->akcent, 255));
        } else if (najechany == W_KAFELEK + i) {
            k1_zaokraglony(o, (float)x, (float)y, LISTA_W, WIERSZ_H, 10, k1_kolor(m->najechanie, 255));
        }
        ikona(o, nr[i], x + 18, y + 12, 36);
        k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 66, y + 27, nazwa, k1_kolor(m->tekst, 255), LISTA_W - 78);
        k1_tekst(o, K1_CZ_MALA, x + 66, y + 46, slowo_stanu(s, t, sizeof t),
                 k1_kolor(s->stan == K1_SKLEP_ZAINSTALOWANA ? m->akcent_tekst : m->tekst3, 255), LISTA_W - 78);
        if (s->stan == K1_SKLEP_POBIERA)
            k1_el(K1_EL_ZMIENNE, "Postęp na liście", x + 66, y + 32, LISTA_W - 78, 20, 0);
        k1_el(K1_EL_KAFELEK, nazwa, x, y, LISTA_W, WIERSZ_H, nr[i] == wybrana ? K1_EL_WYBRANY : 0);
    }
    k1_przewijane_koniec(okno, m, p);
}

/* What the catalog's state says, at the bottom of the list (or nothing). */
static const char *o_katalogu(void)
{
    if (!siec && katalog != K1_SKLEP_KAT_DOBRY)
        return T("Brak internetu") /* the owner 2026-12-02: just this */;
    return katalog == K1_SKLEP_KAT_SPRAWDZA ? T("Sprawdzam Sklep…")
           : katalog == K1_SKLEP_KAT_STARY  ? T("Spis Sklepu jest za stary.")
           : katalog == K1_SKLEP_KAT_BLAD   ? T("Nie udało się sprawdzić Sklepu.")
                                            : "";
}

static void stopka(struct k1_obraz *o, const struct k1_motyw *m)
{
    const char *t = o_katalogu();
    int32_t x = LEWA_X + 4, y = apl.wys - 24;
    if (!t[0])
        return;
    if (!siec) {
        k1_ikona(o, K1_IK_SIEC_BEZ_KABLA, (float)x, (float)y - 13, 16, k1_kolor(m->tekst3, 255));
        x += 24;
    }
    k1_tekst(o, K1_CZ_MALA, x, y, t, k1_kolor(m->tekst3, 255), LEWA_X + LISTA_W - x);
}

/* Wrapped text (never cut, 0.14.8: the owner saw the description cut) from baseline `y`; the baseline after it. */
struct zawijany {
    struct k1_obraz *o;
    enum k1_cz cz;
    int32_t x, y, w;
    uint32_t kolor;
    int srodkiem; /* each line centred in w */
};

static void linia_tekstu(const char *t, int nr, void *k)
{
    const struct zawijany *z = k;
    int32_t x = z->srodkiem ? z->x + (z->w - k1_tekst_szer(z->cz, t)) / 2 : z->x;
    k1_tekst(z->o, z->cz, x, z->y + nr * LINIA, t, z->kolor, z->w);
}

int32_t zawiniety(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor)
{
    struct zawijany z = { o, cz, x, y, w, kolor, 0 };
    return y + k1_zawin(t, w, cz, linia_tekstu, &z) * LINIA;
}

int32_t zawiniety_srodkiem(struct k1_obraz *o, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor)
{
    struct zawijany z = { o, K1_CZ_MALA, x, y, w, kolor, 1 };
    return y + k1_zawin(t, w, K1_CZ_MALA, linia_tekstu, &z) * LINIA;
}

static void okienko_pytania(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t x = (apl.szer - PYT_W) / 2, y = (apl.wys - PYT_H) / 2;
    char t[96];
    k1_zaokraglony(o, 1, K1_OKNO_TYTUL, (float)apl.szer - 2, (float)(apl.wys - K1_OKNO_TYTUL) - 1, 0, k1_kolor(0x000000, 64));
    k1_cien(o, (float)x, (float)y, PYT_W, PYT_H, 12, 4, 16, 60);
    k1_zaokraglony(o, (float)x, (float)y, PYT_W, PYT_H, 12, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)x, (float)y, PYT_W, PYT_H, 12, 1, k1_kolor(m->linia, 255));
    snprintf(t, sizeof t, T("Usunąć aplikację %s?"), k1_t(k1_strefa(wybrana)->tytul));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 20, y + 34, t, k1_kolor(m->tekst, 255), PYT_W - 40);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 62, T("Zniknie z menu Start i z paska."), k1_kolor(m->tekst2, 255), 0);
    snprintf(t, sizeof t, T("Zwolni się ok. %d MB."), (int)stany[wybrana].mib);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 82, t, k1_kolor(m->tekst2, 255), 0);
    if (z_danymi)
        k1_zaokraglony(o, (float)x + 20, (float)y + 110, 16, 16, 4, k1_kolor(m->akcent, 255));
    k1_obrys(o, (float)x + 20, (float)y + 110, 16, 16, 4, 1, k1_kolor(z_danymi ? m->akcent : m->tekst3, 255));
    if (z_danymi)
        k1_kreska(o, (float)x + 24, (float)y + 118, (float)x + 27, (float)y + 121, 1.6f, k1_kolor(m->na_akcencie, 255)),
            k1_kreska(o, (float)x + 27, (float)y + 121, (float)x + 32, (float)y + 114, 1.6f, k1_kolor(m->na_akcencie, 255));
    k1_tekst(o, K1_CZ_MALA, x + 46, y + 123, T("Usuń też dane aplikacji"), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, x + 46, y + 142, T("(logowanie i ustawienia)"), k1_kolor(m->tekst3, 255), 0);
    k1_el(K1_EL_PRZYCISK, "Usuń też dane aplikacji", x + 20, y + 104, PYT_W - 40, 40, z_danymi ? K1_EL_WYBRANY : 0);
}

void widok_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct k1_przycisk p[4];
    int rodzaj[4], n;
    k1_tekst(o, K1_CZ_TYTUL, LEWA_X + 4, KARTA_Y + 26, T("Sklep"), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, LEWA_X + 4, KARTA_Y + 46, T("Każda aplikacja w swojej strefie"), k1_kolor(m->tekst3, 255),
             LISTA_W - 4);
    lista(o, m);
    stopka(o, m);
    if (wybrana >= 1 && wybrana <= K1_STREFY_MAKS && stany[wybrana].znany && stany[wybrana].stan != K1_SKLEP_BRAK)
        karta_rysuj(o, m);
    else
        pusta_karta(o, m);
    if (pytanie)
        okienko_pytania(o, m);
    n = przyciski(p, rodzaj);
    for (int i = 0; i < n; i++)
        k1_przycisk(o, m, &p[i], K1_CZ_MALA_MOCNA, najechany == rodzaj[i], 1);
}
