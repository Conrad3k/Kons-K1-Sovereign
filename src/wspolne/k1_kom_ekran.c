/* K1 — checking messages of ekran and its clients: windows, input, settings (ADR 0008; the split: k1_kom_wew.h). */
#include "k1_kom_wew.h"

#include "k1_czas.h"
#include "k1_dzwiek.h"
#include "k1_jezyk.h"
#include "k1_opis.h"
#include "k1_schowek.h"
#include "k1_skala_auto.h"
#include "k1_uslugi.h"

static int powierzchnia(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= K1_POW_MAKS;
}

/* 0.10.11 step 2 (ADR 0051): a zone's VMM → ekran — a buffer of the card for its window, and "show it" with the damage;
 * 0.11.0 step 1: its guest asks for full screen / left it */
static int od_strefy(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_PELNY_EKRAN)
        return powierzchnia(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    if (k->typ == K1_KOM_OKNO_ZMIANA) /* 0.30.0 */
        return powierzchnia(k->obiekt) && zera(k, 0);
    if (!powierzchnia(k->obiekt) || !w(k->a, 1, K1_STREFA_BUFORY))
        return 0;
    if (k->typ == K1_KOM_STREFA_OBRAZ)
        return w(k->b, 0, K1_POW_MAKS_BOK) && w(k->c, 0, K1_POW_MAKS_BOK) && w(k->d, 0, K1_POW_MAKS_BOK) &&
               w(k->e, 0, K1_POW_MAKS_BOK);
    return w(k->b, 1, K1_POW_MAKS_BOK) && w(k->c, 1, K1_POW_MAKS_BOK) && w(k->d, 4, K1_STREFA_KROK_MAKS) && k->d % 4 == 0 &&
           (int64_t)k->d >= 4 * (int64_t)k->b && w(k->e, 0, K1_STREFA_PRZES_MAKS) && k->e % 4 == 0;
}

/* A set of zones that take files (bit nr - 1). */
static int strefy_plikow(int32_t zbior)
{
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (!k1_strefa_z_plikami(nr) && (zbior >> (nr - 1) & 1))
            return 0;
    return w(zbior, 0, (int32_t)((1u << K1_STREFY_MAKS) - 1));
}

int k1_ustawienie_poprawne(int32_t klucz, int32_t wartosc)
{
    switch (klucz) {
    case K1_UST_MOTYW:
    case K1_UST_SEKUNDY:
        return w(wartosc, 0, 1);
    case K1_UST_MYSZ:
        return w(wartosc, 1, 3);
    case K1_UST_TAPETA:
        return w(wartosc, 0, K1_TAPETY - 1) || wartosc == K1_TAPETA_ZDJECIE;
    case K1_UST_ZDJECIE:
    case K1_UST_OPIS:
        return w(wartosc, 0, 1);
    case K1_UST_ROZDZIELCZOSC:
        return w(wartosc, 1, K1_TRYBY_MAKS);
    case K1_UST_SKALA: /* 0.21.0 (ADR 0089): 0 automatic */
        return wartosc == 0 || k1_skala_jest(wartosc);
    case K1_UST_SKALA_EKRANU:
        return k1_skala_jest(wartosc);
    case K1_UST_SKALA_AUTO: /* 0.21.0 step 8: a step of K1_SKALE, never below 100 % (k1_skala_auto) */
        return k1_skala_jest(wartosc) && wartosc >= 100;
    case K1_UST_JASNOSC: /* 0.23.0: 0 = no backlight */
        return wartosc == 0 || w(wartosc, K1_JASNOSC_MIN, 100);
    case K1_UST_ODSWIEZANIE: /* 0.25.12: 0 = the largest */
        return wartosc == 0 || w(wartosc, K1_ODSW_MIN, K1_HZ_MAKS);
    case K1_UST_JEZYK: /* 0.28.0 */
        return w(wartosc, 0, K1_JEZYK_MAKS);
    case K1_UST_PROGRAMY: /* 0.28.5 */
        return strefy_plikow(wartosc);
    case K1_UST_GLADZIK: /* 0.30.0 */
        return w(wartosc, 0, K1_GLADZIK_MASKA) && (wartosc & K1_GLADZIK_PREDKOSC) != 0;
    case K1_UST_POWIADOMIENIA: /* 0.32.0 */
        return w(wartosc, 0, K1_POWIAD_MASKA);
    case K1_UST_POWIAD_STREFY:
        return (wartosc & ~K1_STREFY_Z_POWIADOMIENIAMI) == 0;
    case K1_UST_STREFA_CZASU: /* 0.32.12 */
        return k1_strefa_czasu_jest(wartosc);
    default: /* the default program of a file type: one that opens it */
        return w(klucz, K1_UST_OTWIERANIE, K1_UST_OPIS - 1) && k1_dok_otwiera(wartosc, klucz - K1_UST_OTWIERANIE + 1);
    }
}

/* 0.11.0 step 4: what is dragged (PRZECIAGANIE, UPUSZCZANIE_CO: a..e) */
static int przeciagane(const struct k1_komunikat *k)
{
    return powierzchnia(k->obiekt) && w(k->a, 1, K1_PZ_MAKS) && w(k->b, 1, K1_DOK_MAKS) && w(k->c, 0, k->b) &&
           (k->d == 0 || wpis((uint32_t)k->d)) && w(k->e, 0, K1_DOK_ID_MAKS);
}

/* 0.12.0: sound on the screen — the pill of the volume (step 2; without a card, c = BRAK, a and b are 0), the speaker
 * on a session's bar (step 3: from the shell) and its click (to the shell) */
static int dzwiek(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    if (k->obiekt != 0)
        return 0;
    if (k->typ == K1_KOM_STREFA_WYCISZ) /* b: 0 its speaker, 1 its microphone (0.13.5 step 2) */
        return kier == K1_KIER_OD_EKRANU && w(k->a, 1, K1_STREFY_MAKS) && w(k->b, 0, 1) && zera(k, 2);
    if (kier != K1_KIER_DO_EKRANU)
        return 0;
    if (k->typ == K1_KOM_STREFA_DZWIEK) /* d, e: it hears the microphone, its microphone muted (0.13.5 step 2) */
        return w(k->a, 1, K1_STREFY_MAKS) && w(k->b, 0, 1) && w(k->c, 0, 1) && w(k->d, 0, 1) && w(k->e, 0, 1);
    return w(k->a, 0, K1_DZW_GLOSNOSC_MAKS) && w(k->b, 0, 1) && w(k->c, K1_DZW_WYJSCIE_BRAK, K1_DZW_WYJSCIE_GRA_MAKS) &&
           (k->c != K1_DZW_WYJSCIE_BRAK || (k->a == 0 && k->b == 0)) && zera(k, 3);
}

/* 0.28.5 (ADR 0104): the button "Pliki" on a zone window's bar */
static int pliki_strefy(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    if (k->obiekt != 0 || !w(k->a, 1, K1_STREFY_MAKS))
        return 0;
    switch (k->typ) {
    case K1_KOM_STREFA_PLIKI_KLIK:
        return kier == K1_KIER_OD_EKRANU && w(k->b, -K1_POZ_MAKS, K1_POZ_MAKS) && w(k->c, -K1_POZ_MAKS, K1_POZ_MAKS) &&
               zera(k, 3);
    case K1_KOM_STREFA_PLIKI_STAN:
        return kier == K1_KIER_DO_EKRANU && w(k->b, 0, K1_PS_CZEKA + K1_PS_ZOSTAWIONYCH) && w(k->c, 0, 1) &&
               w(k->d, 0, 1) && k->e == 0;
    case K1_KOM_STREFA_GEST:
        return kier == K1_KIER_OD_EKRANU ? w(k->b, -1, K1_GEST_MAKS_S) && w(k->c, 0, 1) && zera(k, 3)
                                         : kier == K1_KIER_DO_EKRANU && zera(k, 1);
    default: /* STREFA_UPUSC */
        return kier == K1_KIER_DO_EKRANU && zera(k, 1);
    }
}

/* POWIERZCHNIA: a window, the desktop or a panel */
static int nowa_powierzchnia(const struct k1_komunikat *k)
{
    if (!powierzchnia(k->obiekt) || !w(k->a, 1, K1_POW_MAKS_BOK) || !w(k->b, 1, K1_POW_MAKS_BOK))
        return 0;
    if (k->c == K1_POW_OKNO) /* e: 1 replaces the window surface obiekt (0.10.5 step 4) */
        return w(k->e, 0, 1) && w(k->d, 0, k->e == 0 ? K1_POW_SRODEK : 0);
    if (k->c == K1_POW_PULPIT)
        return k->d == 0 && k->e == 0;
    return (k->c == K1_POW_PANEL || k->c == K1_POW_ZABEZPIECZENIA) && w(k->d, K1_POZ_MIN, K1_POZ_MAKS) &&
           w(k->e, K1_POZ_MIN, K1_POZ_MAKS);
}

/* 0.11.0 steps 4, 5 (ADR 0052, T6, T8): between windows — dragging, the clipboard */
static int miedzy_oknami(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_SCHOWEK_USTAW:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 1, (int32_t)K1_SCHOWEK_MAKS) && zera(k, 1);
    case K1_KOM_SCHOWEK_DAJ:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && zera(k, 0);
    case K1_KOM_SCHOWEK:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 1, (int32_t)K1_SCHOWEK_MAKS) &&
               w(k->b, 0, K1_STREFY_MAKS) && zera(k, 2);
    case K1_KOM_PRZECIAGANIE:
        return kier == K1_KIER_DO_EKRANU && przeciagane(k);
    case K1_KOM_PRZECIAGANIE_APL:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, (1 << K1_APL_MAKS) - 1) && zera(k, 1);
    case K1_KOM_UPUSZCZANIE_CO:
        return kier == K1_KIER_OD_EKRANU && przeciagane(k);
    case K1_KOM_PRZECIAGANIE_CEL:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) &&
               ((k->a == 0 && k->b == 0) || (k->a == K1_PC_FOLDER && w(k->b, 1, K1_DOK_ID_MAKS)) ||
                (k->a == K1_PC_KOSZ && k->b == 0)) && zera(k, 2);
    case K1_KOM_UPUSZCZANIE:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, -K1_POZ_MAKS, K1_POZ_MAKS) &&
               w(k->b, -K1_POZ_MAKS, K1_POZ_MAKS) && w(k->c, K1_UP_RUCH, K1_UP_UPUSC) && w(k->d, 0, K1_MOD_MASKA) && k->e == 0;
    case K1_KOM_PRZECIAGANIE_GDZIE:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    case K1_KOM_PRZECIAGANIE_KONIEC:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) &&
               ((k->a == K1_PC_FOLDER && w(k->b, 1, K1_DOK_ID_MAKS)) || (k->a == K1_PC_KOSZ && k->b == 0) ||
                (k->a == K1_PC_STREFA && w(k->b, 1, K1_STREFY_MAKS)) || (k->a == K1_PC_APLIKACJA && w(k->b, 1, K1_APL_MAKS))) && w(k->c, 0, K1_MOD_MASKA) && zera(k, 3);
    case K1_KOM_UPUSC_STREFA:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, (int32_t)K1_PS_POZ_MAKS) &&
               w(k->b, 0, (int32_t)K1_PS_POZ_MAKS) && w(k->c, 1, K1_PRZ_DO_STREFY_MAKS) && zera(k, 3);
    default:
        return 0;
    }
}

/* USTAW: what ekran says of itself (a photo kept, a test client, the scale in force and the automatic one, no
 * backlight) nobody sets. */
static int ustaw(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    return kier == K1_KIER_DO_EKRANU && k->obiekt == 0 && k->a != K1_UST_ZDJECIE && k->a != K1_UST_OPIS &&
           k->a != K1_UST_SKALA_EKRANU && k->a != K1_UST_SKALA_AUTO && (k->a != K1_UST_JASNOSC || k->b != 0) &&
           k1_ustawienie_poprawne(k->a, k->b) && zera(k, 2);
}

/* What ekran tells of itself: a setting, a mode of the card, a refresh rate of the mode in force. */
static int o_ekranie(const struct k1_komunikat *k)
{
    switch (k->typ) {
    case K1_KOM_USTAWIENIE:
        return k->obiekt == 0 && k1_ustawienie_poprawne(k->a, k->b) && zera(k, 2);
    case K1_KOM_TRYB:
        return k->obiekt >= 1 && k->obiekt <= K1_TRYBY_MAKS && w(k->a, K1_TRYB_MIN_SZER, K1_POW_MAKS_BOK) &&
               w(k->b, K1_TRYB_MIN_WYS, K1_POW_MAKS_BOK) && w(k->c, 0, 1000) && w(k->d, 0, 1) && k->e == 0;
    case K1_KOM_ODSWIEZANIE:
        return w(k->b, 1, K1_ODSW_MAKS) && k->obiekt >= 1 && k->obiekt <= (uint32_t)k->b &&
               w(k->a, K1_ODSW_MIN, K1_HZ_MAKS) && zera(k, 2);
    default:
        return 0;
    }
}

/* 0.30.0 (ADR 0115): the fingers on a touchpad — a pinch over a window, three fingers for the shell */
static int gladzik(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_GEST)
        return k->obiekt == 0 && w(k->a, K1_GEST_GORA, K1_GEST_PRAWO) && zera(k, 1);
    return powierzchnia(k->obiekt) && w(k->a, -K1_POZ_MAKS, K1_POZ_MAKS) && w(k->b, -K1_POZ_MAKS, K1_POZ_MAKS) &&
           w(k->c, K1_SZCZYP_START, K1_SZCZYP_KONIEC) && w(k->d, K1_SZCZYP_MIN, K1_SZCZYP_MAKS) &&
           (k->c != K1_SZCZYP_START || k->d == K1_SZCZYP_JEDEN) && k->e == 0;
}

/* a × b: the picture of a zone's window */
static int rozmiar_okna(const struct k1_komunikat *k)
{
    return w(k->a, K1_OKNO_MIN_SZER, K1_POW_MAKS_BOK) && w(k->b, K1_OKNO_MIN_WYS, K1_POW_MAKS_BOK);
}

/* Messages of ekran and its clients (ADR 0008); 0 also for a type of another group. */
int k1_kom_sprawdz_ekran(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_POWIERZCHNIA:
        return kier == K1_KIER_DO_EKRANU && nowa_powierzchnia(k);
    case K1_KOM_ZATWIERDZ:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, 1) && w(k->b, 0, K1_POW_MAKS_BOK) &&
               w(k->c, 0, K1_POW_MAKS_BOK) && w(k->d, 0, K1_POW_MAKS_BOK) && w(k->e, 0, K1_POW_MAKS_BOK);
    case K1_KOM_POKAZ: case K1_KOM_KLAWISZE_PULPITU: /* 0.28.0 */
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    case K1_KOM_STREFA_BUFOR: case K1_KOM_STREFA_OBRAZ: case K1_KOM_PELNY_EKRAN: /* 0.10.11 step 2, 0.11.0 step 1 */
    case K1_KOM_OKNO_ZMIANA:
        return kier == K1_KIER_DO_EKRANU && od_strefy(k);
    case K1_KOM_PRZESUN:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, K1_POZ_MIN, K1_POZ_MAKS) &&
               w(k->b, K1_POZ_MIN, K1_POZ_MAKS) && zera(k, 2);
    case K1_KOM_PRZECIAGNIJ: case K1_KOM_MINIMALIZUJ: case K1_KOM_USUN:
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && zera(k, 0);
    case K1_KOM_AKTYWUJ_OKNO: case K1_KOM_MINIMALIZUJ_OKNO: case K1_KOM_ZAMKNIJ_OKNO:
        return kier == K1_KIER_DO_EKRANU && k->obiekt != 0 && zera(k, 0);
    case K1_KOM_USTAW:
        return ustaw(k, kier);
    case K1_KOM_OPIS: /* 0.10.2 step 2 (ADR 0045) */
        return kier == K1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, K1_OPIS_MAKS) && zera(k, 1);
    case K1_KOM_OPIS_PYTANIE:
        return kier == K1_KIER_DO_EKRANU && k->obiekt == 0 && zera(k, 0);
    case K1_KOM_GLOSNOSC_POKAZ: case K1_KOM_STREFA_DZWIEK: case K1_KOM_STREFA_WYCISZ: /* 0.12.0 steps 2, 3 */
        return dzwiek(k, kier);
    case K1_KOM_STREFA_PLIKI_KLIK: case K1_KOM_STREFA_PLIKI_STAN: case K1_KOM_STREFA_GEST: case K1_KOM_STREFA_UPUSC:
        return pliki_strefy(k, kier);
    case K1_KOM_OPIS_EKRANU:
        return kier == K1_KIER_OD_EKRANU && k->obiekt == 0 && w(k->a, 0, K1_OPIS_EKRAN_MAKS) &&
               w(k->b, 1, K1_POW_MAKS_BOK) && w(k->c, 1, K1_POW_MAKS_BOK) && zera(k, 3);
    case K1_KOM_TAPETA_ZDJECIE:
        return kier == K1_KIER_DO_EKRANU && k->obiekt == 0 && w(k->a, 1, K1_DEK_MAKS_W) && w(k->b, 1, K1_DEK_MAKS_H) &&
               zera(k, 2);
    case K1_KOM_PRZECIAGANIE: case K1_KOM_UPUSZCZANIE_CO: case K1_KOM_PRZECIAGANIE_CEL: case K1_KOM_UPUSZCZANIE:
    case K1_KOM_PRZECIAGANIE_APL: case K1_KOM_PRZECIAGANIE_GDZIE: case K1_KOM_PRZECIAGANIE_KONIEC: case K1_KOM_UPUSC_STREFA:
    case K1_KOM_SCHOWEK_USTAW: case K1_KOM_SCHOWEK_DAJ: case K1_KOM_SCHOWEK:
        return miedzy_oknami(k, kier);
    case K1_KOM_WITAJ:
        return kier == K1_KIER_OD_EKRANU && k->obiekt == 0 && w(k->a, 1, K1_POZ_MAKS) && w(k->b, 1, K1_POZ_MAKS) &&
               w(k->c, 1, K1_ROLA_MAKS) && w(k->d, 0, K1_KLIENT_NR_MAKS) && w(k->e, 0, K1_HZ_MAKS);
    case K1_KOM_WSKAZNIK:
        return kier == K1_KIER_OD_EKRANU && k->obiekt <= K1_POW_MAKS && w(k->a, -K1_POZ_MAKS, K1_POZ_MAKS) &&
               w(k->b, -K1_POZ_MAKS, K1_POZ_MAKS) && w(k->c, K1_WSK_RUCH, K1_WSK_WYJSCIE) &&
               w(k->d, K1_PRZYCISK_BRAK, K1_PRZYCISK_SRODKOWY) && w(k->e, 0, K1_MOD_MASKA);
    case K1_KOM_PRZEWIN:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, -K1_POZ_MAKS, K1_POZ_MAKS) &&
               w(k->b, -K1_POZ_MAKS, K1_POZ_MAKS) && w(k->c, -K1_PRZEWIN_MAKS, K1_PRZEWIN_MAKS) &&
               w(k->d, -K1_PRZEWIN_MAKS, K1_PRZEWIN_MAKS) && (k->c != 0 || k->d != 0) &&
               w(k->e, K1_PRZEWIN_KOLKO, K1_PRZEWIN_TOUCHPAD);
    case K1_KOM_KLAWISZ:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 1, K1_KLAWISZ_MAKS) && w(k->b, 0, 2) &&
               w(k->c, 0, K1_MOD_MASKA) && zera(k, 3);
    case K1_KOM_FOKUS: case K1_KOM_WIDOCZNOSC:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) &&
               w(k->a, 0, k->typ == K1_KOM_FOKUS ? 1 : K1_ZASLONIETE) && zera(k, 1);
    case K1_KOM_ROZMIAR:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && rozmiar_okna(k) &&
               w(k->c, K1_ROZMIAR_ZWYKLY, K1_ROZMIAR_PELNY) && zera(k, 3);
    case K1_KOM_OKNO_SESJI: /* 0.30.0: a size, or none */
        return kier == K1_KIER_OD_EKRANU && k->obiekt == 0 && (rozmiar_okna(k) || (k->a == 0 && k->b == 0)) && zera(k, 2);
    case K1_KOM_SZCZYPANIE: case K1_KOM_GEST: /* 0.30.0 */
        return kier == K1_KIER_OD_EKRANU && gladzik(k);
    case K1_KOM_ZNAKI: /* 0.31.0 (ADR 0123) */
        return (kier == K1_KIER_STEROWANIE || kier == K1_KIER_OD_EKRANU) && k->obiekt == 0 && zera(k, 0);
    case K1_KOM_RAMKA: case K1_KOM_ZAMKNIJ:
        return kier == K1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && zera(k, 0);
    case K1_KOM_OKNO:
        return kier == K1_KIER_OD_EKRANU && k->obiekt != 0 && w(k->b, 1, K1_OKNO_STAN_MAKS) &&
               ((w(k->a, 1, K1_APL_MAKS) && k->c == 0) || (k->a == 0 && w(k->c, 1, K1_STREFY_MAKS))) && zera(k, 3);
    case K1_KOM_USTAWIENIE: case K1_KOM_TRYB: case K1_KOM_ODSWIEZANIE:
        return kier == K1_KIER_OD_EKRANU && o_ekranie(k);
    default:
        return 0;
    }
}
