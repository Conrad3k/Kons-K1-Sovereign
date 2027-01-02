/* K1 gui — the welcome screen of a start from a K1 stick or its disc (0.28.0, #114, ADR 0101).
 *
 * The first start of a medium that is not the computer's disk (nadzorca says so: POWITANIE, the vault has no desktop
 * arrangement yet) shows this instead of the desktop: the language, the theme, then the Instalator or K1 from the medium.
 * It is drawn on the desktop layer (powitanie_rys.c); the bars are hidden, the icons are not drawn, the Start menu and
 * Alt+Tab do nothing; Ctrl+Alt+Del works as always. A choice is a setting at once: the user sees it, and the Instalator
 * takes both to the disk (they are in the stick's grubenv, nadzorca jezyk.c). "Otwórz Instalator" starts the Instalator —
 * its own process in its own cage — with its window exactly over the card (URUCHOM b, K1_POW_SRODEK); its end brings the
 * card back. The end of the welcome writes the arrangement: the next start of this medium is an ordinary one.
 * Windows of gui that would come meanwhile wait for the end (kontekst.c, ochrona.c). */
#include <poll.h>
#include <stdlib.h>

#include <linux/input-event-codes.h>

#include "gui.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_skala.h"
#include "k1_teraz.h"
#include "powitanie.h"
#include "pulpit_wew.h"

#define WEJSCIE_S 1.1
#define TRESC_S 0.28
#define ZMIANA_S 0.25
#define PASKI_S 0.32
#define KLATKA_MS 16
#define INSTALATOR_S 8.0 /* its window did not come: the card stays usable */

static int trwa, rusza;
static struct pw_widok w = { .hover = PW_NIC, .wejscie = 1, .tresc = 1, .zmiana = 1 };
static double t_wejscie = -1, t_tresc = -1, t_zmiana = -1, t_paski = -1, czekam_od;
static uint32_t *tapeta;
static uint32_t tapeta_w, tapeta_h;

int powitanie_trwa(void)
{
    return trwa;
}

int powitanie_z_plyty(void)
{
    return w.nosnik == K1_POWIT_PLYTA && !w.instaluje;
}

/* The first message on nadzorca's channel (it was sent before gui started). */
void powitanie_start(void)
{
    struct pollfd p = { FD_BATERIA, POLLIN, 0 };
    struct k1_komunikat m;
    if (poll(&p, 1, 1000) <= 0 || k1_odbierz_komunikat(FD_BATERIA, 0, K1_KIER_OD_NADZORCY, &m, NULL) != K1_ODB_JEST ||
        m.typ != K1_KOM_POWITANIE) {
        k1_log(TAG, "powitanie: nie wiadomo, z czego wystartował K1 — zwykły pulpit");
        return;
    }
    w.nosnik = m.a;
    w.instaluje = m.a == K1_POWIT_PENDRIVE || m.d;
    w.komputer.z_plyty = m.a == K1_POWIT_PLYTA && !m.d;
    if (m.a == K1_POWIT_NIE || !rozm_pierwszy_start)
        return;
    trwa = 1;
    w.trwale = m.b;
    w.na_dysku = m.c;
    w.krok = w.poprzedni = PW_KROK_JEZYK;
    w.wybor[PW_KROK_JEZYK] = k.ustawienia[K1_UST_JEZYK] == K1_JEZYK_ANGIELSKI;
    w.wybor[PW_KROK_MOTYW] = k.ustawienia[K1_UST_MOTYW] != 0;
    w.wybor[PW_KROK_SPOSOB] = w.instaluje && !m.c ? PW_INSTALUJ : PW_BEZ_INSTALACJI;
    w.wejscie = 0;
    t_wejscie = k1_teraz();
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_KOMPUTER, 0, 1, 0, 0, 0, 0)); /* the answer comes long before its step */
    k1_log(TAG, "ekran powitalny (%s, dane %s)%s", m.a == K1_POWIT_PENDRIVE ? "pendrive" : "płyta",
           m.b ? "zostają" : "tylko w pamięci", m.c ? "; K1 jest już na tym komputerze" : "");
}

void powitanie_ukryj_panele(void)
{
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_GORA, 0, 0, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_DOK, 0, 0, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_KLAWISZE_PULPITU, P_PULPIT, 1, 0, 0, 0, 0));
}

/* The part of the screen the animation changes: the card with its shadow, at the start the sign above it too. */
static void odrysuj(void)
{
    struct prost r = { (k.szer_ekranu - PW_KARTA_W) / 2 - PW_CIEN, (k.wys_ekranu - PW_KARTA_H) / 2 - PW_CIEN,
                       PW_KARTA_W + 2 * PW_CIEN, PW_KARTA_H + 2 * PW_CIEN };
    pulpit_brud(r);
}

/* The tests click by this line (and by the screen's description). */
static void loguj(void)
{
    /* k1: napis do logu */
    static const char *const kroki[] = { "język", "motyw", "komputer", "sposób", "koniec" };
    struct k1_przycisk p[2];
    int32_t x[2], y, kw, kh;
    if (w.krok > PW_KROK_KONIEC)
        return;
    pw_przyciski(k.szer_ekranu, k.wys_ekranu, &w, p);
    pw_karta(k.szer_ekranu, k.wys_ekranu, 0, &x[0], &y, &kw, &kh);
    pw_karta(k.szer_ekranu, k.wys_ekranu, 1, &x[1], &y, &kw, &kh);
    k1_log(TAG, "powitanie: %s (wybrane %d); karta 1 %d,%d, karta 2 %d,%d; dalej %d,%d; wstecz %d,%d", kroki[w.krok],
           pw_z_kartami(w.krok) ? w.wybor[w.krok] + 1 : 0, x[0] + kw / 2, y + kh / 2, x[1] + kw / 2, y + kh / 2,
           p[0].x + p[0].w / 2, p[0].y + p[0].h / 2, p[1].x + p[1].w / 2, p[1].y + p[1].h / 2);
}

static void idz(int krok, int kierunek)
{
    w.poprzedni = w.krok <= PW_KROK_KONIEC ? w.krok : krok;
    w.krok = krok;
    w.kierunek = kierunek;
    w.hover = PW_NIC;
    w.tresc = 0;
    t_tresc = k1_teraz();
    czekam_od = 0;
    odrysuj();
    loguj();
}

static void ustaw(int klucz, int wartosc)
{
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_USTAW, 0, klucz, wartosc, 0, 0, 0));
}

static void wybierz(int i)
{
    if (!pw_z_kartami(w.krok) || i == w.wybor[w.krok] || !pw_dostepna(&w, i))
        return;
    w.wybor[w.krok] = i;
    if (w.krok == PW_KROK_JEZYK) {
        ustaw(K1_UST_JEZYK, i ? K1_JEZYK_ANGIELSKI : K1_JEZYK_POLSKI); /* the texts change when it is in force */
    } else if (w.krok == PW_KROK_MOTYW) {
        ustaw(K1_UST_MOTYW, i);
        w.zmiana = 0;
        t_zmiana = k1_teraz();
    }
    odrysuj();
    loguj();
}

/* The desktop comes: the bars slide in, the icons, what waited. */
static void zakoncz(void)
{
    trwa = 0;
    t_paski = k1_teraz();
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_KOMPUTER, 0, 0, 0, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_KLAWISZE_PULPITU, P_PULPIT, 0, 0, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_DOK, dok_x, k.wys_ekranu, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_GORA, 0, -K1_PASEK_GORNY, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_GORA, 1, 0, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_DOK, 1, 0, 0, 0, 0));
    pulpit_wszystko();
    pulpit_loguj();
    rozm_zapisz_teraz();
    free(tapeta);
    tapeta = NULL;
    w.tapeta = NULL;
    k1_log(TAG, "ekran powitalny zakończony — pulpit");
}

static void paski(double t)
{
    float s = t_paski < 0 ? 1.0f : (float)((t - t_paski) / PASKI_S), r;
    if (t_paski < 0)
        return;
    s = s > 1.0f ? 1.0f : s;
    r = (1.0f - s) * (1.0f - s) * (1.0f - s);
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_DOK, dok_x, dok_y + (int32_t)(r * (float)(k.wys_ekranu - dok_y)), 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_GORA, 0, -(int32_t)(r * (float)K1_PASEK_GORNY), 0, 0, 0));
    if (s < 1.0f)
        return;
    t_paski = -1;
    ochrona_po_powitaniu();
    kontekst_po_powitaniu();
}

static void dalej(void)
{
    if (w.krok == PW_KROK_KONIEC) {
        zakoncz();
    } else if (w.krok == PW_KROK_SPOSOB && w.wybor[PW_KROK_SPOSOB] == PW_INSTALUJ) {
        if (czekam_od > 0)
            return; /* it is on its way */
        czekam_od = k1_teraz();
        k1_log(TAG, "powitanie: otwieram Instalator");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_URUCHOM, 0, K1_APL_INSTALACJA, 1, 0, 0, 0));
    } else if (w.krok == PW_KROK_SPOSOB && w.na_dysku) { /* nadzorca closes this session: the disk's vault (ADR 0106),
                                                          * or starts the computer again (the disc) */
        if (czekam_od > 0)
            return;
        czekam_od = k1_teraz();
        k1_log(TAG, "powitanie: otwieram K1 z tego komputera");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_POWITANIE_DYSK, 0, 0, 0, 0, 0, 0));
    } else if (w.krok < PW_KROK_KONIEC) {
        idz(w.krok + 1, 1);
    }
}

static void wstecz(void)
{
    if (w.krok > PW_KROK_JEZYK && w.krok <= PW_KROK_KONIEC)
        idz(w.krok - 1, -1);
}

void powitanie_okno(int stan)
{
    if (!trwa)
        return;
    if (stan == K1_OKNO_ZAMKNIETE && w.krok == PW_KROK_INSTALATOR) {
        idz(PW_KROK_SPOSOB, -1);
    } else if (stan != K1_OKNO_ZAMKNIETE && w.krok != PW_KROK_INSTALATOR) {
        w.krok = PW_KROK_INSTALATOR; /* its window stands over the card: the card goes */
        czekam_od = 0;
        odrysuj();
    }
}

void powitanie_ustawienie(int klucz)
{
    if (!trwa || (klucz != K1_UST_JEZYK && klucz != K1_UST_MOTYW))
        return;
    if (klucz == K1_UST_JEZYK) {
        w.wybor[PW_KROK_JEZYK] = k.ustawienia[K1_UST_JEZYK] == K1_JEZYK_ANGIELSKI;
        w.kierunek = 0;
        w.tresc = 0;
        t_tresc = k1_teraz();
        w.poprzedni = w.krok;
        if (w.wejscie >= 1.0f) /* before that the card takes no clicks */
            loguj(); /* the buttons are as wide as their words */
    } else {
        w.wybor[PW_KROK_MOTYW] = k.ustawienia[K1_UST_MOTYW] != 0;
    }
}

void powitanie_komputer(const struct k1_komunikat *m)
{
    int bylo = pw_komputer_werdykt(&w.komputer);
    if (!trwa)
        return;
    pw_komputer_dane(&w.komputer, m);
    if (m->typ != K1_KOM_KOMPUTER)
        return; /* KOMPUTER closes the set */
    if (pw_komputer_werdykt(&w.komputer) != bylo) /* numbers only: no name of anything */
        k1_log(TAG, "powitanie: ten komputer: werdykt %d, szybka grafika %d, karty %d, pamięć %d MiB, dyski %d",
               pw_komputer_werdykt(&w.komputer), (int)m->c, w.komputer.n_kart, (int)m->a, (int)m->d);
    if (w.krok == PW_KROK_KOMPUTER)
        odrysuj();
}

static float ulamek(double *od, double t, double s)
{
    float u = *od < 0 ? 1.0f : (float)((t - *od) / s);
    if (u >= 1.0f)
        *od = -1;
    return u >= 1.0f ? 1.0f : u < 0.0f ? 0.0f : u;
}

void powitanie_okresowe(double t)
{
    int w_ruchu;
    paski(t);
    if (!trwa)
        return;
    if (czekam_od > 0 && t - czekam_od > INSTALATOR_S) {
        k1_log(TAG, "powitanie: %s", w.wybor[PW_KROK_SPOSOB] == PW_INSTALUJ ? "okno Instalatora nie przyszło"
                                                                         : "K1 z dysku się nie otwiera");
        czekam_od = 0;
    }
    w_ruchu = t_wejscie >= 0 || t_tresc >= 0 || t_zmiana >= 0;
    if (!w_ruchu)
        return;
    if (w.wejscie < 1.0f && (w.wejscie = ulamek(&t_wejscie, t, WEJSCIE_S)) >= 1.0f)
        loguj();
    w.tresc = ulamek(&t_tresc, t, TRESC_S);
    w.zmiana = ulamek(&t_zmiana, t, ZMIANA_S);
    rusza = t_wejscie >= 0 || t_tresc >= 0 || t_zmiana >= 0;
    odrysuj(); /* the last frame too: everything in its place */
}

int powitanie_czas_ms(double t)
{
    (void)t;
    return t_paski >= 0 || (trwa && rusza) ? KLATKA_MS : czekam_od > 0 ? 1000 : -1;
}

/* The wallpaper in small for the cards of the theme, made when they come first (and at another scale). */
static void podglad_tapety(void)
{
    uint32_t pw, ph;
    int wariant = k.ustawienia[K1_UST_TAPETA] < K1_TAPETY ? k.ustawienia[K1_UST_TAPETA] : 0;
    pw_podglad_rozmiar(&pw, &ph);
    if (tapeta != NULL && pw == tapeta_w && ph == tapeta_h)
        return;
    free(tapeta);
    tapeta = pw_podglad_tapety(wariant);
    tapeta_w = pw;
    tapeta_h = ph;
    w.tapeta = tapeta;
}

/* k1: opis ekranu */
static void elementy(void)
{
    static const char *const karty[][2] = { { "Polski", "English" }, { "Jasny", "Ciemny" }, { "", "" },
                                            { "Zainstaluj K1", "Używaj z pendrive'a" } }; /* k1: opis ekranu */
    static const char *const na_k1[] = { "Zainstaluj od nowa", "Użyj K1 z tego komputera" }; /* k1: opis ekranu */
    struct k1_przycisk p[2];
    int32_t x, y, kw, kh;
    k1_el_od_nowa(&pulpit, "Powitanie");
    if (w.krok > PW_KROK_KONIEC || w.wejscie < 1.0f)
        return;
    for (int i = 0; i < 2 && pw_z_kartami(w.krok); i++) {
        pw_karta(k.szer_ekranu, k.wys_ekranu, i, &x, &y, &kw, &kh);
        k1_el(K1_EL_KAFELEK, w.krok == PW_KROK_SPOSOB && w.na_dysku ? na_k1[i] : karty[w.krok][i], x, y, kw, kh,
              w.wybor[w.krok] == i ? K1_EL_WYBRANY : 0);
    }
    if (w.krok == PW_KROK_KOMPUTER) { /* what the computer is differs between the computers of the tests */
        static const char *const nazwy[] = { "Sprawdzam", "Szybka grafika", "Bez szybkiej grafiki", "Bez wirtualizacji",
                                             "Bez przeglądarki", "Bez UEFI" };
        pw_karta(k.szer_ekranu, k.wys_ekranu, 0, &x, &y, &kw, &kh); /* k1: opis ekranu */
        k1_el(K1_EL_ZMIENNE, nazwy[pw_komputer_werdykt(&w.komputer)], x, y, 2 * kw + 16, 264, 0);
    }
    pw_przyciski(k.szer_ekranu, k.wys_ekranu, &w, p);
    k1_el(K1_EL_PRZYCISK, "Dalej", p[0].x, p[0].y, p[0].w, p[0].h, 0);
    if (p[1].w > 0)
        k1_el(K1_EL_PRZYCISK, "Wstecz", p[1].x, p[1].y, p[1].w, p[1].h, 0);
}

void powitanie_rysuj(struct k1_obraz *o, int32_t ox, int32_t oy)
{
    if (w.krok == PW_KROK_MOTYW)
        podglad_tapety();
    pw_rysuj(o, ox, oy, k.szer_ekranu, k.wys_ekranu, &w);
    elementy(); /* after the buttons: drawn into a part of the layer, they gave their places in it */
}

void powitanie_wskaznik(const struct k1_komunikat *m)
{
    int p = m->c == K1_WSK_WYJSCIE ? PW_NIC : pw_pod(k.szer_ekranu, k.wys_ekranu, &w, m->a, m->b);
    if (p != w.hover) {
        w.hover = p;
        odrysuj();
    }
    if (m->c != K1_WSK_PUSZCZENIE || m->d != K1_PRZYCISK_LEWY)
        return;
    if (p == PW_DALEJ)
        dalej();
    else if (p == PW_WSTECZ)
        wstecz();
    else if (p >= 0)
        wybierz(p);
}

void powitanie_klawisz(const struct k1_komunikat *m)
{
    int i = pw_z_kartami(w.krok) ? w.wybor[w.krok] : 0;
    if (m->b != 1 || w.krok > PW_KROK_KONIEC || w.wejscie < 1.0f)
        return;
    if (m->a == KEY_LEFT || m->a == KEY_UP)
        wybierz(0);
    else if (m->a == KEY_RIGHT || m->a == KEY_DOWN)
        wybierz(1);
    else if (m->a == KEY_TAB)
        wybierz(!i);
    else if (m->a == KEY_ENTER || m->a == KEY_KPENTER)
        dalej();
    else if (m->a == KEY_ESC || m->a == KEY_BACKSPACE)
        wstecz();
}
