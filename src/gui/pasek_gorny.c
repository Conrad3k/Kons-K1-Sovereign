/* K1 gui — the top bar: the K1 mark and the name of the active application, the network (0.9.0 step 7), battery on
 * laptops (0.5.3, ADR 0014), sound, date and time; and the popovers under its icons ("okienka paska"). The network,
 * battery and session state come from nadzorca on fd 5 (one way, sender UID 0 checked by k1_odbierz_komunikat).
 *
 * 0.11.8 step 2 (owner's decision D3: A "Spokojny"): the bar across the screen darkens the wallpaper as before; the
 * network, the battery and the sound stand in one pill, each in its cell (one table: elementy — 0.11.8 step 3 gives the
 * battery a popover, 0.12 the sound a real one), the time stronger and the date lighter; a popover (one table: okienka)
 * stands under its icon, at most one is open. 0.18.0: the network too — its icon and popover in siec.c. */
#include <stdio.h>
#include <unistd.h>
#include <time.h>

#include "gui.h"
#include "k1_czas.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "powitanie.h"

static char zegar_data[32], zegar_czas[16];
static int hover_gora = -1, okienko_otwarte = -1; /* an element under the pointer, the popover open (OK_*): -1 none */

static void tekst_zegara(void)
{
    struct timespec t;
    struct k1_data d;
    clock_gettime(CLOCK_REALTIME, &t);
    k1_czas_lokalny((int64_t)t.tv_sec, &d);
    snprintf(zegar_data, sizeof zegar_data, "%s %d %s", k1_t(k1_dzien_skrot(d.dzien_tygodnia)), d.dzien,
             k1_t(k1_miesiac_skrot(d.miesiac)));
    if (k.ustawienia[K1_UST_SEKUNDY])
        snprintf(zegar_czas, sizeof zegar_czas, "%d:%02d:%02d", d.godzina, d.minuta, d.sekunda);
    else
        snprintf(zegar_czas, sizeof zegar_czas, "%d:%02d", d.godzina, d.minuta);
}


int bat_kanal = 1;
int zablokuj_mozna = -1;

/* "Zablokuj" only with a password */
static void sesja(int haslo)
{
    if (haslo != zablokuj_mozna)
        k1_log(TAG, "%s", haslo ? "hasło ustawione: Zablokuj dostępne" : "bez hasła: bez Zablokuj");
    zablokuj_mozna = haslo;
    menu.brudna = 1;
}

/* The messages of fd 5 that may bring a descriptor: 1 when `m` was one of them (handled). */
static int z_deskryptorem(const struct k1_komunikat *m, int fd)
{
    if (m->typ == K1_KOM_AKT_STAN || m->typ == K1_KOM_AKT_OPIS || m->typ == K1_KOM_AKT_ETAP)
        akt_komunikat(m, fd); /* 0.10.5 step 2b: a new version waits (aktualizacja.c) */
    else if (m->typ == K1_KOM_POBRANIE || m->typ == K1_KOM_POBRANIE_WYNIK)
        pobranie_komunikat(m, fd); /* 0.11.0 step 2: a file from a session of the browser (pobranie.c) */
    else if (m->typ == K1_KOM_OKNO_PLIKOW)
        prosba_komunikat(m, fd); /* 0.28.5: a program of a zone opens or saves a file (pliki_prosba.c) */
    else if (m->typ == K1_KOM_POWIADOMIENIE)
        powiad_komunikat(m, fd); /* 0.32.0: a program of a zone tells the user something (powiadomienia.c) */
    else if (m->typ == K1_KOM_DZWIEK_KANAL && fd >= 0)
        dzwiek_kanal_nowy(fd); /* 0.12.0 step 1: the channel to the sound service (dzwiek.c) */
    else if (m->typ == K1_KOM_BT_KANAL && fd >= 0)
        bluetooth_kanal_nowy(fd); /* 0.31.5: the channel to the Bluetooth service (bluetooth.c) */
    else
        return 0;
    return 1;
}

/* The zones' messages of fd 5: 1 when `m` was one of them (handled; okna.c). */
static int o_strefie(const struct k1_komunikat *m)
{
    if (m->typ == K1_KOM_STREFA_STAN)
        strefa_stan(m); /* 0.10.0: did not start */
    else if (m->typ == K1_KOM_STREFA_PROCESOR)
        strefa_procesor(m); /* 0.25.1: it draws with the processor */
    else if (m->typ == K1_KOM_STREFA_NAZWA || m->typ == K1_KOM_STREFY_STAN)
        strefy_sesje(m);
    else if (m->typ == K1_KOM_STREFA_POKAZ)
        pokaz_aplikacje(POZYCJA_STREFY((int)m->obiekt)); /* 0.28.8: a file goes to its program */
    else
        return m->typ == K1_KOM_STREFY_GRAFIKA; /* 0.10.9 step 6: the frame shows it (ekran) */
    return 1;
}

/* What opens a window or a popover: 1 when it was that. */
static int cos_otwiera(const struct k1_komunikat *m)
{
    switch (m->typ) {
    case K1_KOM_AB_NIEUDANA: /* 0.10.5 step 1: a new version did not start */
        wersja_nieudana(m);
        return 1;
    case K1_KOM_OCHRONA: /* 0.13.0 step 2: the TPM's windows */
        ochrona_stan(m);
        return 1;
    case K1_KOM_DZWIEK_USB:
        ochrona_dzwiek_usb(m);
        return 1;
    case K1_KOM_POKAZ_APL: /* an application got a file to open (ADR 0030) */
        pokaz_aplikacje(m->a);
        return 1;
    case K1_KOM_BATERIA_POMIAR: /* 0.11.8 step 3: the battery's popover */
        bateria_pomiar(m);
        return 1;
    default:
        return 0;
    }
}

void odbierz_od_nadzorcy(void)
{
    static int odrzucone;
    int i;
    for (i = 0; i < 16 && bat_kanal; i++) {
        struct k1_komunikat m;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_BATERIA, 0, K1_KIER_OD_NADZORCY, &m, &fd);
        if (w == K1_ODB_JEST && z_deskryptorem(&m, fd)) {
            if (fd >= 0)
                close(fd);
            continue;
        }
        if (fd >= 0)
            close(fd); /* no other message of this channel brings one */
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            bat_kanal = 0; /* closed or missing: stop watching it */
            return;
        }
        if (w == K1_ODB_JEST && m.typ == K1_KOM_SESJA) {
            sesja(m.a);
            ochrona_bez_hasla(m.b); /* 0.13.0 step 5 (D7: A) */
            continue;
        }
        if (w == K1_ODB_JEST && (m.typ == K1_KOM_KOMPUTER || m.typ == K1_KOM_ZASOBY_KARTY || m.typ == K1_KOM_ZASOBY_SPRZET)) {
            powitanie_komputer(&m); /* 0.29.0 (ADR 0111) */
            continue;
        }
        if (w == K1_ODB_JEST && m.typ == K1_KOM_SEN_STAN) { /* 0.29.0 (sen.c) */
            sen_stan(&m);
            continue;
        }
        if (w == K1_ODB_JEST && m.typ == K1_KOM_SIEC_STAN) { /* siec.c: the icon and its popover */
            siec_stan(&m);
            continue;
        }
        if (w == K1_ODB_JEST && m.typ == K1_KOM_SIEC_NAZWA) { /* 0.20.7: the Wi-Fi network's name for the popover */
            siec_nazwa(&m);
            continue;
        }
        if (w == K1_ODB_JEST && m.typ == K1_KOM_SKLEP_STAN) {
            sklep_stan(&m);
            continue;
        }
        if (w == K1_ODB_JEST && o_strefie(&m))
            continue;
        if (w == K1_ODB_JEST && m.typ == K1_KOM_STREFA_PRZYDZIAL) { /* 0.10.1 step 3 (pamiec.c) */
            pamiec_przydzial(&m);
            continue;
        }
        if (w == K1_ODB_JEST && m.typ == K1_KOM_MALO_PAMIECI) {
            pamiec_malo(&m);
            continue;
        }
        if (w == K1_ODB_JEST && cos_otwiera(&m))
            continue;
        if (w != K1_ODB_JEST || m.typ != K1_KOM_BATERIA) {
            if (odrzucone++ < 3)
                k1_log(TAG, "kanał baterii: odrzucono komunikat");
            continue;
        }
        bateria_komunikat(&m);
    }
}

/* ---- the bar: its elements and the popovers under them (0.11.8 step 2, T2) ---- */

#define KOMORKA SIEC_KOMORKA /* the cell of an icon in the pill (the network's, siec.c, is one) */
#define PIG_Y 4    /* the pill: 24 px high, 4 px from the bar's top */
#define PIG_H 24

static int32_t szer_dzwieku(void)
{
    return KOMORKA;
}

/* The popover "Dźwięk": dzwiek.c (0.12.0 step 1). Higher than the surface at the start (0.12.3 step 4: the row "Kons
 * Spatial Audio"): the surface grows when it opens (dopasuj_powierzchnie), as for the list "Grają teraz". */
_Static_assert(DZWIEK_OKIENKO_SZER <= OKIENKO_PASKA_SZER, "okienko paska w powierzchni");
_Static_assert(MIKROFON_OKIENKO_SZER <= OKIENKO_PASKA_SZER, "okienko mikrofonu w powierzchni");
_Static_assert(SIEC_OKIENKO_SZER <= OKIENKO_PASKA_SZER && SIEC_OKIENKO_WYS <= OKIENKO_PASKA_WYS,
               "okienko sieci w powierzchni");
_Static_assert(BLUETOOTH_OKIENKO_SZER <= OKIENKO_PASKA_SZER, "okienko Bluetooth w powierzchni");
_Static_assert(JASNOSC_OKIENKO_SZER <= OKIENKO_PASKA_SZER && JASNOSC_OKIENKO_WYS <= OKIENKO_PASKA_WYS,
               "okienko jasności w powierzchni");

/* The popovers of the bar: one surface (P_OKIENKO_PASKA) the size of the largest, under the icon that opens it. */
enum { OK_DZWIEK = 0, OK_BATERIA, OK_MIKROFON, OK_SIEC, OK_JASNOSC, OK_BLUETOOTH, OK_POWIADOMIENIA, OK_N };
/* k1: opis ekranu */
static const struct {
    const char *nazwa;
    int32_t szer, wys;
    void (*rysuj)(struct k1_obraz *o, const struct k1_motyw *m);
    void (*otwarcie)(int tak);                         /* told when it opens and closes; NULL: nothing to tell */
    void (*wskaznik)(const struct k1_komunikat *m);    /* the pointer over it (surface coordinates); NULL: nothing */
} okienka[OK_N] = {
    [OK_DZWIEK] = { "Dźwięk", DZWIEK_OKIENKO_SZER, DZWIEK_OKIENKO_WYS, dzwiek_okienko, dzwiek_okienko_otwarte,
                    dzwiek_okienko_wskaznik }, /* 0.12.0 step 1 (D2: B) */
    [OK_BATERIA] = { "Bateria", BATERIA_OKIENKO_SZER, BATERIA_OKIENKO_WYS, bateria_okienko, bateria_okienko_otwarte,
                     bateria_okienko_wskaznik }, /* 0.11.8 step 3 (D4: A) */
    [OK_MIKROFON] = { "Mikrofon", MIKROFON_OKIENKO_SZER, 0, mikrofon_okienko, mikrofon_okienko_otwarte,
                      mikrofon_okienko_wskaznik }, /* 0.13.5 step 1 (D2: A): its height — mikrofon_okienko_wys */
    [OK_SIEC] = { "Sieć", SIEC_OKIENKO_SZER, SIEC_OKIENKO_WYS, siec_okienko, siec_okienko_otwarte,
                  siec_okienko_wskaznik }, /* 0.18.0: the network's popover, the battery's shape */
    [OK_JASNOSC] = { "Jasność", JASNOSC_OKIENKO_SZER, JASNOSC_OKIENKO_WYS, jasnosc_okienko, jasnosc_okienko_otwarte,
                     jasnosc_okienko_wskaznik }, /* 0.23.0: the screen's brightness */
    [OK_BLUETOOTH] = { "Bluetooth", BLUETOOTH_OKIENKO_SZER, 0, bluetooth_okienko, bluetooth_okienko_otwarte,
                       bluetooth_okienko_wskaznik }, /* 0.31.5: its height — bluetooth_okienko_wys */
    [OK_POWIADOMIENIA] = { "Powiadomienia", DZWONEK_OKIENKO_SZER, 0, dzwonek_okienko, dzwonek_okienko_otwarte,
                           dzwonek_okienko_wskaznik }, /* 0.32.0: its height — dzwonek_okienko_wys */
};
_Static_assert(BATERIA_OKIENKO_SZER <= OKIENKO_PASKA_SZER && BATERIA_OKIENKO_WYS <= OKIENKO_PASKA_WYS,
               "okienko baterii w powierzchni");
static int32_t powierzchnia_wys = OKIENKO_PASKA_WYS; /* the surface now: it grows for a longer popover ... */
static int32_t powierzchnia_szer = OKIENKO_PASKA_SZER; /* ... and is wider for the bell's only */

/* The popover's height now: the sound's grows with the list "Grają teraz" (0.12.0 step 3), the microphone's with who
 * hears it (0.13.5), Bluetooth's with the paired devices (0.31.5), the bell's with its list (0.32.0). */
static int32_t wys_okienka(int nr)
{
    return nr == OK_DZWIEK ? dzwiek_okienko_wys() : nr == OK_MIKROFON ? mikrofon_okienko_wys() :
           nr == OK_BLUETOOTH ? bluetooth_okienko_wys() : nr == OK_POWIADOMIENIA ? dzwonek_okienko_wys() : okienka[nr].wys;
}

void okienko_paska_utworz(void)
{
    k1_pow_utworz(&k, &okienko_paska, P_OKIENKO_PASKA, powierzchnia_szer + 2 * MARG, powierzchnia_wys + 2 * MARG,
                  K1_POW_PANEL, 0, 0);
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_OKIENKO_PASKA, 0, 0, 0, 0, 0));
}

/* The surface as large as the popover: made anew (hidden) when the popover would not fit — never smaller than at the
 * start, so the popovers look as they did (their reference screenshots). */
static void dopasuj_powierzchnie(int32_t szer, int32_t wys)
{
    szer = szer > OKIENKO_PASKA_SZER ? szer : OKIENKO_PASKA_SZER;
    if (szer == powierzchnia_szer && wys <= powierzchnia_wys)
        return;
    powierzchnia_szer = szer;
    powierzchnia_wys = wys > OKIENKO_PASKA_WYS ? wys : OKIENKO_PASKA_WYS;
    k1_pow_usun(&k, &okienko_paska);
    okienko_paska_utworz();
}

/* The elements at the right of the bar, left to right, in one pill — 0.13.5 (D2: A): the microphone's sign first, in a
 * pill of its own left of it, only while anything hears the microphone. */
enum { EL_MIKROFON = 0, EL_SIEC, EL_BLUETOOTH, EL_BATERIA, EL_JASNOSC, EL_DZWIEK, EL_DZWONEK, EL_N };
/* k1: opis ekranu */
static const struct {
    const char *nazwa;     /* in the screen's description */
    int okienko;           /* the popover it opens (OK_*); -1: none — then no hover either (nothing to promise) */
    int32_t (*szer)(void); /* its cell now; 0: not shown */
    void (*rysuj)(struct k1_obraz *o, int32_t x, uint32_t krem);
} elementy[EL_N] = {
    [EL_MIKROFON] = { "Mikrofon", OK_MIKROFON, mikrofon_szer, mikrofon_na_pasku },
    [EL_SIEC] = { "Sieć", OK_SIEC, siec_szer, siec_na_pasku }, /* 0.18.0: its popover (siec.c) */
    [EL_BLUETOOTH] = { "Bluetooth", OK_BLUETOOTH, bluetooth_szer, bluetooth_na_pasku }, /* 0.31.5: only with an adapter */
    [EL_BATERIA] = { "Bateria", OK_BATERIA, bateria_szer, bateria_na_pasku }, /* 0.11.8 step 3: its popover */
    [EL_JASNOSC] = { "Jasność", OK_JASNOSC, jasnosc_szer, jasnosc_na_pasku }, /* 0.23.0: only with a backlight */
    [EL_DZWIEK] = { "Dźwięk", OK_DZWIEK, szer_dzwieku, dzwiek_na_pasku },
    [EL_DZWONEK] = { "Powiadomienia", OK_POWIADOMIENIA, dzwonek_szer, dzwonek_na_pasku }, /* 0.32.0 (dzwonek.c) */
};
static int32_t el_x[EL_N], el_w[EL_N];
static void pokaz_okienko(int nr);
static int32_t okienko_x;

/* Where each element stands now — right to left from the date, 12 px before it; the pill's left edge (the microphone's
 * sign 8 px left of it). */
static int32_t uloz_elementy(void)
{
    int32_t x = k.szer_ekranu - 16 - k1_tekst_szer(K1_CZ_MALA_MOCNA, zegar_czas) - 8 -
                k1_tekst_szer(K1_CZ_MALA, zegar_data) - 12 - 2;
    for (int i = EL_N - 1; i > EL_MIKROFON; i--) {
        el_w[i] = elementy[i].szer();
        x -= el_w[i];
        el_x[i] = x;
    }
    el_w[EL_MIKROFON] = elementy[EL_MIKROFON].szer();
    el_x[EL_MIKROFON] = x - 2 - 8 - el_w[EL_MIKROFON];
    return x - 2;
}

int32_t dzwiek_srodek(void)
{
    tekst_zegara();
    uloz_elementy();
    return el_x[EL_DZWIEK] + el_w[EL_DZWIEK] / 2;
}

void rysuj_gora(void)
{
    struct k1_obraz *o = k1_pow_rysuj(&gora);
    const uint32_t krem = k1_kolor(K1_KREM, 255);
    int apl = aktywna_aplikacja();
    int32_t x, pig;
    if (o == NULL)
        return;
    tekst_zegara();
    k1_el_od_nowa(&gora, "Pasek górny"); /* 0.10.2 step 3: the screen's description for the tests */
    k1_wyczysc(o, k1_kolor(K1_NOC, 150));
    k1_rysuj_znak(o, 24, 16, 16);
    k1_tekst(o, K1_CZ_MALA_MOCNA, 40, 21, apl ? k1_t(aplikacje[apl].nazwa) : "Kons K1", krem, 300);
    x = k.szer_ekranu - 16 - k1_tekst_szer(K1_CZ_MALA_MOCNA, zegar_czas);
    k1_tekst(o, K1_CZ_MALA_MOCNA, x, 21, zegar_czas, krem, 0);
    x -= 8 + k1_tekst_szer(K1_CZ_MALA, zegar_data);
    k1_tekst(o, K1_CZ_MALA, x, 21, zegar_data, k1_kolor(K1_KREM, 190), 0);
    pig = uloz_elementy();
    for (int i = 0; i < EL_N; i++)
        if (el_w[i] == 0 && elementy[i].okienko >= 0 && elementy[i].okienko == okienko_otwarte)
            pokaz_okienko(-1); /* its icon is gone (a battery taken out): so is its popover */
    k1_zaokraglony(o, (float)pig, PIG_Y, (float)(el_x[EL_N - 1] + el_w[EL_N - 1] + 2 - pig), PIG_H, PIG_H / 2.0f,
                   k1_kolor(K1_KREM, 26));
    for (int i = 0; i < EL_N; i++) {
        int ok = elementy[i].okienko;
        if (el_w[i] == 0)
            continue;
        if (ok >= 0 && (hover_gora == i || okienko_otwarte == ok) && i != EL_MIKROFON) /* its pill is its own */
            k1_zaokraglony(o, (float)el_x[i], PIG_Y, (float)el_w[i], PIG_H, PIG_H / 2.0f, k1_kolor(K1_KREM, 40));
        elementy[i].rysuj(o, el_x[i], krem);
    }
    /* the network, the battery and the clock change by themselves (and move with the clock's width): a changing place */
    k1_el(K1_EL_ZMIENNE, "Stan i zegar", pig - 8, 0, k.szer_ekranu - pig + 8, gora.wys, 0);
    for (int i = 0; i < EL_N; i++)
        if (el_w[i] > 0)
            k1_el(elementy[i].okienko >= 0 ? K1_EL_PRZYCISK : K1_EL_IKONA, elementy[i].nazwa, el_x[i], PIG_Y, el_w[i],
                  PIG_H, elementy[i].okienko >= 0 && okienko_otwarte == elementy[i].okienko ? K1_EL_WYBRANY : 0);
    k1_pow_zatwierdz(&k, &gora);
}

void rysuj_okienko_paska(void)
{
    struct k1_obraz *o = k1_pow_rysuj(&okienko_paska);
    if (o == NULL)
        return;
    k1_el_od_nowa(&okienko_paska, "Okienko paska");
    k1_wyczysc(o, 0);
    if (okienko_otwarte >= 0) {
        tlo_panelu(o, (float)okienka[okienko_otwarte].szer, (float)wys_okienka(okienko_otwarte));
        okienka[okienko_otwarte].rysuj(o, motyw());
    }
    k1_pow_zatwierdz(&k, &okienko_paska);
}

/* Popover `nr` (OK_*) under the icon of its element, or none (-1): at most one is open. */
static void pokaz_okienko(int nr)
{
    int32_t x = 0, y = K1_PASEK_GORNY + 4;
    if (nr == okienko_otwarte)
        return;
    if (okienko_otwarte >= 0 && okienka[okienko_otwarte].otwarcie != NULL)
        okienka[okienko_otwarte].otwarcie(0);
    okienko_otwarte = nr;
    gora.brudna = 1;
    if (nr >= 0 && okienka[nr].otwarcie != NULL)
        okienka[nr].otwarcie(1);
    pigulki_zaslon(nr >= 0);
    if (nr < 0) {
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_OKIENKO_PASKA, 0, 0, 0, 0, 0));
        return;
    }
    tekst_zegara();
    uloz_elementy();
    for (int i = 0; i < EL_N; i++)
        if (elementy[i].okienko == nr)
            x = el_x[i] + el_w[i] / 2 - okienka[nr].szer / 2;
    x = x + okienka[nr].szer > k.szer_ekranu - 8 ? k.szer_ekranu - 8 - okienka[nr].szer : x;
    x = x < 8 ? 8 : x;
    dopasuj_powierzchnie(okienka[nr].szer, wys_okienka(nr));
    rysuj_okienko_paska(); /* drawn before it shows: never the previous popover for a moment */
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_OKIENKO_PASKA, x - MARG, y - MARG, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_OKIENKO_PASKA, 1, 0, 0, 0, 0));
    k1_log(TAG, "okienko paska: %s w %d,%d (%dx%d)", okienka[nr].nazwa, x, y, okienka[nr].szer, wys_okienka(nr));
    okienko_x = x;
}

void okienko_paska_zamknij(void)
{
    pokaz_okienko(-1);
}

void okienko_mikrofonu_zamknij(void)
{
    if (okienko_otwarte == OK_MIKROFON)
        pokaz_okienko(-1);
}

void wskaznik_okienka_paska(const struct k1_komunikat *m)
{
    if (okienko_otwarte >= 0 && okienka[okienko_otwarte].wskaznik != NULL)
        okienka[okienko_otwarte].wskaznik(m);
}

void wskaznik_gora(const struct k1_komunikat *m)
{
    int nowy = -1;
    for (int i = 0; i < EL_N && m->c != K1_WSK_WYJSCIE; i++)
        if (elementy[i].okienko >= 0 && el_w[i] > 0 && m->a >= el_x[i] && m->a < el_x[i] + el_w[i])
            nowy = i;
    if (nowy != hover_gora) {
        hover_gora = nowy;
        gora.brudna = 1;
    }
    if (m->c == K1_WSK_WCISNIECIE && m->d == K1_PRZYCISK_LEWY) {
        pokaz_menu(0);
        if (nowy < 0)
            pokaz_okienko(-1); /* a click on the bar beside the icons closes the popover */
    }
    if (m->c == K1_WSK_PUSZCZENIE && m->d == K1_PRZYCISK_LEWY && nowy >= 0) /* a second click closes it */
        pokaz_okienko(okienko_otwarte == elementy[nowy].okienko ? -1 : elementy[nowy].okienko);
}

/* 0.12.0 step 3: the sound's popover changed its height while open (a session started or stopped playing): a larger
 * surface if needed, shown again where it was. */
void okienko_paska_wysokosc(void)
{
    int32_t stara = powierzchnia_wys;
    if (okienko_otwarte < 0 || okienka[okienko_otwarte].wys == wys_okienka(okienko_otwarte))
        return;
    dopasuj_powierzchnie(okienka[okienko_otwarte].szer, wys_okienka(okienko_otwarte));
    rysuj_okienko_paska();
    if (powierzchnia_wys != stara) {
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_OKIENKO_PASKA, okienko_x - MARG, K1_PASEK_GORNY + 4 - MARG, 0,
                                        0, 0));
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_OKIENKO_PASKA, 1, 0, 0, 0, 0));
    }
}
