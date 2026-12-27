/* K1 Ustawienia — native application: the first settings (ADR 0008). The only client ekran
 * accepts settings changes from (role + UID checked by ekran), which keeps them in skarbiec;
 * the screen mode list comes from ekran (K1_KOM_TRYB). The battery state and
 * its history since boot come from the supervisor on fd 4 (one way, sender UID 0 checked; 0.5.5).
 * Sandbox: UID 202, seccomp (base + memfd_create, ftruncate), no paths. Sections: the table sekcje[].
 * Modules: ustawienia.h. Documentation: docs/komponenty/aplikacje.md. */
#include <linux/input-event-codes.h>
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_opis_klient.h"
#include "k1_log.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

struct k1_apl apl;
int sekcja;
static int hover_nav = -1, hover_seg = -1;

static const struct {
    const char *nazwa;
    enum k1_ikona ikona;
} sekcje[S_LICZBA] = {
    { TS("Wygląd"), K1_IK_WYGLAD },  { TS("Ekran"), K1_IK_EKRAN }, { TS("Bateria"), K1_IK_BATERIA }, { TS("Mysz"), K1_IK_MYSZ },
    { TS("Data i czas"), K1_IK_ZEGAR }, { TS("Hasło"), K1_IK_KLODKA }, { TS("Aplikacje"), K1_IK_FOLDER }, { TS("Miejsce"), K1_IK_DYSK },
    { TS("Sieć"), K1_IK_WIFI },      { TS("Przeglądarka"), K1_IK_PRZEGLADARKA }, { TS("Aktualizacje"), K1_IK_AKTUALIZACJE },
    { TS("Dźwięk"), K1_IK_GLOSNIK }, { TS("Informacje"), K1_IK_INFO },
    { "Bluetooth", K1_IK_BLUETOOTH }, /* k1: bez tłumaczenia — nazwa techniki */
    { TS("Powiadomienia"), K1_IK_DZWONEK },
};

/* The sections on the list, in the order of S_* (T2: the numbers stay), but Powiadomienia after Hasło (0.32.0) and
 * Bluetooth right after Sieć — only on a computer with an adapter (0.31.5); a row is a place on this list. Without a battery Bateria is called "Zasilanie" and has
 * the power plans only (#123). How many; their numbers in `l`. */
static int na_liscie(int *l)
{
    int n = 0;
    for (int s = 0; s < S_BLUETOOTH; s++) {
        l[n++] = s;
        if (s == S_HASLO)
            l[n++] = S_POWIADOMIENIA;
        if (s == S_SIEC && (bluetooth_jest() || sekcja == S_BLUETOOTH))
            l[n++] = S_BLUETOOTH;
    }
    return n;
}

/* A row's height with `n` of them: fourteen and fifteen fit the window when they stand closer. */
static int32_t nav_wiersz(int n)
{
    return n > 14 ? NAV_WIERSZ - 6 : n > 13 ? NAV_WIERSZ - 4 : NAV_WIERSZ;
}

static const char *sekcja_nazwa(int s)
{
    return s == S_BATERIA && bateria_brak() ? T("Zasilanie") : k1_t(sekcje[s].nazwa);
}

static enum k1_ikona sekcja_ikona(int s)
{
    return s == S_BATERIA && bateria_brak() ? K1_IK_ZASILANIE : sekcje[s].ikona;
}

/* The tests click a section by its row: the list when it changes ("sekcje na liście: 0 1 3 …"), the layout after the
 * first one (the battery's state is known by then, so the rows stay). */
static void loguj_liste(void)
{
    static int zalogowana = -1;
    int l[S_LICZBA], n = na_liscie(l), znak = 0;
    char buf[64];
    size_t d = 0;
    for (int i = 0; i < n; i++) {
        znak |= 1 << l[i];
        d += (size_t)snprintf(buf + d, sizeof buf - d, " %d", l[i]);
    }
    if (znak == zalogowana)
        return;
    k1_log(TAG, "sekcje na liście:%s", buf);
    if (zalogowana < 0) {
        int32_t tx, ty, tk;
        wyglad_uklad(&tx, &ty, &tk);
        k1_log(TAG, "układ: sekcje od 100,%d co %d; przyciski od %d,%d (szer. %d, wys. %d); tapety od %d,%d co %d",
               NAV_Y + 16, nav_wiersz(n), TRESC_X, seg_y(), SEG_W, SEG_H, tx, ty, tk);
    }
    zalogowana = znak;
}

void naglowek(struct k1_obraz *o, const struct k1_motyw *m, const char *tytul)
{
    k1_tekst(o, K1_CZ_TYTUL, TRESC_X, K1_OKNO_TYTUL + 40, tytul, k1_kolor(m->tekst, 255), 0);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (sekcja == S_EKRAN && kod == KEY_ESC && wartosc == 1 && ekran_zamknij()) /* 0.21.0 step 8: an open list */
        k1_apl_odswiez(&apl);
    else if (sekcja == S_BATERIA && kod == KEY_ESC && wartosc == 1 && bateria_zamknij())
        k1_apl_odswiez(&apl);
    else if (sekcja == S_APLIKACJE && kod == KEY_ESC && wartosc == 1 && aplikacje_zamknij())
        k1_apl_odswiez(&apl);
    else if (sekcja == S_AKTUALIZACJE && kod == KEY_ESC && wartosc == 1 && aktualizacje_zamknij())
        k1_apl_odswiez(&apl);
    else if (sekcja == S_BLUETOOTH && kod == KEY_ESC && wartosc == 1)
        (void)bluetooth_kod_zamknij(); /* 0.31.5: the question of a pairing — no */
    else if (sekcja == S_SIEC)
        wifi_haslo_klawisz(kod, wartosc, mody); /* 0.9.1 step 2: the password of a Wi-Fi network */
    else if (sekcja == S_PRZEGLADARKA)
        przegladarka_klawisz(kod, wartosc, mody); /* 0.10.0 step 5: a session's new name */
    else if (sekcja == S_DZWIEK)
        dzwiek_klawisz(kod, wartosc, mody); /* 0.12.3 step 4: the scene of Kons Spatial Audio */
}

/* 0.11.0 step 5: Ctrl+V — the clipboard's text into the field being typed in (never into the password of K1) */
static void wklej(const char *t, size_t n)
{
    if (sekcja == S_SIEC)
        wifi_haslo_wklej(t, n);
    else if (sekcja == S_PRZEGLADARKA)
        przegladarka_wklej(t, n);
}

static void nadzorca_dane(void)
{
    int l[S_LICZBA], n = na_liscie(l), brak_bylo = bateria_brak();
    if (bateria_odbierz() && (sekcja == S_BATERIA || sekcja == S_SIEC || sekcja == S_CZAS || sekcja == S_PRZEGLADARKA ||
                              sekcja == S_APLIKACJE)) /* 0.14.0 step 2b: the applications from the Sklep */
        k1_apl_odswiez(&apl);
    if (bateria_znana()) {
        loguj_liste();
        if (na_liscie(l) != n || bateria_brak() != brak_bylo)
            k1_apl_odswiez(&apl); /* the battery came or went: label/icon/view changed */
    }
}

static void skarbiec_dane(void)
{
    haslo_odbierz();
    k1_apl_odswiez(&apl); /* Hasło and Informacje show what skarbiec said */
}

static void lista_rysuj(struct k1_obraz *o, const struct k1_motyw *m) /* the sections, on the left */
{
    int l[S_LICZBA], n = na_liscie(l), r, i;
    const int32_t krok = nav_wiersz(n);
    for (r = 0; r < n; r++) {
        int32_t y = NAV_Y + r * krok;
        const char *nazwa;
        i = l[r];
        nazwa = sekcja_nazwa(i);
        if (i == sekcja)
            k1_zaokraglony(o, 8, (float)y, BOK - 16, (float)krok - 4, 8, k1_kolor(m->zaznaczenie, 255));
        else if (i == hover_nav)
            k1_zaokraglony(o, 8, (float)y, BOK - 16, (float)krok - 4, 8, k1_kolor(m->najechanie, 255));
        k1_ikona(o, sekcja_ikona(i), 18, (float)(y + (krok - 4 - 18) / 2), 18, k1_kolor(i == sekcja ? m->tekst : m->tekst2, 255));
        k1_tekst(o, i == sekcja ? K1_CZ_TEKST_MOCNA : K1_CZ_TEKST, 46, y + krok / 2 + 3, nazwa,
                 k1_kolor(i == sekcja ? m->tekst : m->tekst2, 255), 0);
        k1_el(K1_EL_ZAKLADKA, nazwa, 8, y, BOK - 16, krok - 4, i == sekcja ? K1_EL_WYBRANY : 0);
    }
}

static void rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const motywy[] = { TS("Jasny"), TS("Ciemny") };
    static const char *const tak_nie[] = { TS("Bez sekund"), TS("Z sekundami") };
    char zegar[96];

    k1_prostokat(o, BOK, K1_OKNO_TYTUL, 1, apl.wys - K1_OKNO_TYTUL - 12, k1_kolor(m->tekst, 20));
    lista_rysuj(o, m);
    switch (sekcja) {
    case S_WYGLAD:
        naglowek(o, m, T("Wygląd"));
        k1_segment(o, m, TRESC_X, seg_y(), SEG_W, SEG_H, motywy, 2, apl.k.ustawienia[K1_UST_MOTYW], hover_seg);
        wyglad_karty(o, m);
        break;
    case S_EKRAN:
        naglowek(o, m, T("Ekran"));
        ekran_rysuj(o, m);
        break;
    case S_BATERIA:
        bateria_rysuj(o, m);
        break;
    case S_MYSZ:
        mysz_rysuj(o, m);
        break;
    case S_CZAS:
        naglowek(o, m, T("Data i czas"));
        k1_segment(o, m, TRESC_X, seg_y(), SEG_W + 40, SEG_H, tak_nie, 2, apl.k.ustawienia[K1_UST_SEKUNDY], hover_seg);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, seg_y() + 64, T("Strefa czasowa: Polska (czas letni ustawia się sam)"),
                 k1_kolor(m->tekst3, 255), 0);
        siec_zegar_tekst(zegar, sizeof zegar);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, seg_y() + 86, zegar, k1_kolor(m->tekst3, 255), 0);
        zmienne("Zegar", seg_y() + 70, 24);
        break;
    case S_HASLO:
        haslo_rysuj(o, m);
        break;
    case S_APLIKACJE:
        aplikacje_rysuj(o, m);
        break;
    case S_MIEJSCE:
        miejsce_rysuj(o, m);
        break;
    case S_SIEC:
        siec_rysuj(o, m);
        break;
    case S_PRZEGLADARKA:
        przegladarka_rysuj(o, m);
        break;
    case S_AKTUALIZACJE:
        aktualizacje_rysuj(o, m);
        break;
    case S_DZWIEK:
        dzwiek_rysuj(o, m);
        break;
    case S_BLUETOOTH:
        bluetooth_rysuj(o, m);
        break;
    case S_POWIADOMIENIA:
        powiad_rysuj(o, m);
        break;
    default:
        informacje_rysuj(o, m);
        break;
    }
}

void ustawienia_pokaz(int s)
{
    if (s != sekcja) {
        wifi_zamknij(); /* a typed Wi-Fi password is wiped */
        przegladarka_zamknij();
        sklep_ust_zamknij();
        aplikacje_zamknij();
        aplikacje_od_gory();
        aktualizacje_zamknij();
        bateria_zamknij();
        (void)bluetooth_kod_zamknij();
    }
    bluetooth_pokazany(s == S_BLUETOOTH);
    if (s != S_DZWIEK)
        dzwiek_ukryty(); /* 0.13.5: the microphone's test stops */
    sekcja = s;
    if (sekcja == S_INFO || sekcja == S_HASLO)
        haslo_info();
    if (sekcja == S_MIEJSCE)
        miejsce_info();
    if (sekcja == S_SIEC)
        siec_pokazana();
    if (sekcja == S_HASLO)
        haslo_loguj();
    if (sekcja == S_AKTUALIZACJE)
        aktualizacje_pokazane();
    if (sekcja == S_DZWIEK)
        dzwiek_pokazany();
    k1_apl_odswiez(&apl);
    if (sekcja == S_EKRAN)
        ekran_loguj();
    if (sekcja == S_BATERIA)
        bateria_loguj();
    if (sekcja == S_APLIKACJE)
        aplikacje_loguj();
    if (sekcja == S_PRZEGLADARKA)
        przegladarka_loguj();
}

void ustawienia_miejsce(int miejsce)
{
    if (miejsce == K1_UST_MIEJSCE_KOREKTOR || miejsce == K1_UST_MIEJSCE_PRZESTRZEN) /* 0.12.3: rows of gui's popover */
        dzwiek_miejsce(miejsce);
    else if (miejsce == K1_UST_MIEJSCE_BATERIA) /* 0.11.8 step 3: "Ustawienia baterii" in gui */
        ustawienia_pokaz(S_BATERIA);
    else if (miejsce == K1_UST_MIEJSCE_AKTUALIZACJE) /* 0.10.5 step 1: the Instalator's link, gui's failed try */
        ustawienia_pokaz(S_AKTUALIZACJE);
    else if (miejsce == K1_UST_MIEJSCE_SIEC) /* 0.18.0: "Ustawienia sieci" in gui */
        ustawienia_pokaz(S_SIEC);
    else if (miejsce == K1_UST_MIEJSCE_BLUETOOTH) /* 0.31.5: "Ustawienia Bluetooth" in gui */
        ustawienia_pokaz(S_BLUETOOTH);
}

static int segmenty(int32_t *w)
{
    *w = sekcja == S_CZAS ? SEG_W + 40 : SEG_W;
    return sekcja == S_WYGLAD || sekcja == S_CZAS ? 2 : 0;
}

/* 0.21.0 step 8: the wheel scrolls an open list of Ekran or Bateria */
static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    static int32_t reszta;
    int wiersze = k1_przewin_wiersze(&reszta, dy);
    (void)dx;
    if (sekcja == S_APLIKACJE && (sklep_ust_przewin(x, y, dy) || aplikacje_przesun(x, y, dy))) /* cards, kinds of files */
        k1_apl_odswiez(&apl);
    if (bluetooth_przewin(x, y, dy))
        k1_apl_odswiez(&apl);
    if (wiersze != 0 && (ekran_przewin(x, y, wiersze) || bateria_przewin(x, y, wiersze) || aplikacje_przewin(x, y, wiersze)))
        k1_apl_odswiez(&apl);
}

/* An open list of a section takes the pointer: a click chooses or closes (1 = taken). */
static int nakladka(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    static const struct {
        int (*otwarta)(void), (*najechanie)(int32_t, int32_t), (*klik)(int32_t, int32_t);
    } listy[] = { { ekran_otwarta, ekran_najechanie, ekran_klik }, { bateria_otwarta, bateria_najechanie, bateria_klik },
                  { aktualizacje_otwarta, aktualizacje_najechanie, aktualizacje_klik },
                  { aplikacje_otwarta, aplikacje_najechanie, aplikacje_klik },
                  { bluetooth_kod_otwarte, bluetooth_kod_najechanie, bluetooth_kod_klik } };
    for (size_t i = 0; i < sizeof listy / sizeof listy[0]; i++) {
        if (!listy[i].otwarta())
            continue;
        if (listy[i].najechanie(rodzaj == K1_WSK_WYJSCIE ? -1 : x, y))
            k1_apl_odswiez(&apl);
        if (rodzaj == K1_WSK_PUSZCZENIE && przycisk == K1_PRZYCISK_LEWY)
            listy[i].klik(x, y);
        return 1;
    }
    return 0;
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int32_t w;
    int n = segmenty(&w), nav = -1, seg;
    int l[S_LICZBA], nl = na_liscie(l);
    if (nakladka(rodzaj, x, y, przycisk))
        return;
    if (rodzaj != K1_WSK_WYJSCIE && x >= 8 && x < BOK - 8 && y >= NAV_Y && y < NAV_Y + nl * nav_wiersz(nl))
        nav = l[(y - NAV_Y) / nav_wiersz(nl)];
    seg = rodzaj == K1_WSK_WYJSCIE ? -1 : k1_segment_trafienie(TRESC_X, seg_y(), w, SEG_H, n, x, y);
    if (sekcja == S_DZWIEK && dzwiek_wskaznik(rodzaj, nav < 0 ? x : -1, y, przycisk))
        k1_apl_odswiez(&apl);
    if (sekcja == S_EKRAN && ekran_wskaznik(rodzaj, nav < 0 ? x : -1, y, przycisk))
        k1_apl_odswiez(&apl);
    if (sekcja == S_APLIKACJE && aplikacje_najechanie(rodzaj == K1_WSK_WYJSCIE ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_MIEJSCE && miejsce_najechanie(rodzaj == K1_WSK_WYJSCIE ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_PRZEGLADARKA && przegladarka_najechanie(rodzaj == K1_WSK_WYJSCIE ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_AKTUALIZACJE && aktualizacje_najechanie(rodzaj == K1_WSK_WYJSCIE ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_INFO && informacje_najechanie(rodzaj == K1_WSK_WYJSCIE ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_BLUETOOTH && bluetooth_najechanie(rodzaj == K1_WSK_WYJSCIE || nav >= 0 ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_MYSZ && mysz_najechanie(rodzaj == K1_WSK_WYJSCIE || nav >= 0 ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (sekcja == S_POWIADOMIENIA && powiad_najechanie(rodzaj == K1_WSK_WYJSCIE || nav >= 0 ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (wyglad_najechanie(rodzaj == K1_WSK_WYJSCIE || nav >= 0 ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (ekran_najechanie(rodzaj == K1_WSK_WYJSCIE || nav >= 0 ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (bateria_najechanie(rodzaj == K1_WSK_WYJSCIE || nav >= 0 ? -1 : x, y))
        k1_apl_odswiez(&apl);
    if (nav != hover_nav || seg != hover_seg) {
        hover_nav = nav;
        hover_seg = seg;
        k1_apl_odswiez(&apl);
    }
    if (rodzaj != K1_WSK_PUSZCZENIE || przycisk != K1_PRZYCISK_LEWY)
        return;
    if (sekcja == S_APLIKACJE && nav < 0 && aplikacje_klik(x, y))
        return;
    if (sekcja == S_MIEJSCE && nav < 0 && miejsce_klik(x, y))
        return;
    if (sekcja == S_SIEC && nav < 0 && siec_klik(x, y))
        return;
    if (sekcja == S_PRZEGLADARKA && nav < 0 && przegladarka_klik(x, y))
        return;
    if (sekcja == S_AKTUALIZACJE && nav < 0 && aktualizacje_klik(x, y))
        return;
    if (sekcja == S_INFO && nav < 0 && informacje_klik(x, y))
        return;
    if (sekcja == S_EKRAN && nav < 0 && ekran_klik(x, y))
        return;
    if (sekcja == S_BATERIA && nav < 0 && bateria_klik(x, y))
        return;
    if (sekcja == S_MYSZ && nav < 0 && mysz_klik(x, y))
        return;
    if (sekcja == S_BLUETOOTH && nav < 0 && bluetooth_klik(x, y))
        return;
    if (sekcja == S_POWIADOMIENIA && nav < 0 && powiad_klik(x, y))
        return;
    if (nav >= 0) {
        ustawienia_pokaz(nav);
    } else if (wyglad_klik(x, y)) {
        return;
    } else if (seg >= 0) {
        int klucz = sekcja == S_WYGLAD ? K1_UST_MOTYW : K1_UST_SEKUNDY;
        k1_log(TAG, "zmiana ustawienia %d → %d", klucz, seg);
        k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, klucz, seg, 0, 0, 0));
    }
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = K1_APL_USTAWIENIA;
    apl.szer = 720;
    apl.wys = 520; /* 0.10.5 step 1 (D2): twelve sections (Aktualizacje); 0.12.0 step 2: thirteen (Dźwięk) fit too */
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.wklej = wklej;
    apl.zegar = miejsce_zegar;
    apl.kanaly[0].fd = FD_NADZORCA; /* battery state and history */
    apl.kanaly[0].dane = nadzorca_dane;
    apl.kanaly[1].fd = haslo_start(); /* the password */
    apl.kanaly[1].dane = skarbiec_dane;
    apl.kanaly[2].fd = aktualizacje_start(); /* 0.10.5 step 1: the updates */
    apl.kanaly[2].dane = aktualizacje_dane;
    apl.kanaly[3].fd = -1; /* 0.12.0 step 2: the sound service (its channel comes later from nadzorca) */
    apl.kanaly[3].dane = dzwiek_dane;
    apl.kanaly[4].fd = -1; /* 0.31.5: the Bluetooth service, the same way */
    apl.kanaly[4].dane = bluetooth_dane;
    wyglad_start();
    k1_apl_uruchom(&apl);
}
