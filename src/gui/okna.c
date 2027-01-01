/* K1 gui — the windows of the applications (the list ekran sends: K1_KOM_OKNO) and what a click on an
 * application does: start it (nadzorca, URUCHOM), or show / minimise its window (ekran). */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_maszyna.h"
#include "k1_przeciaganie.h"
#include "k1_teraz.h"
#include "powitanie.h"

static struct okno okna[32];
static double uruchamiane[POZYCJE_MAKS + 1]; /* when it was started (k1_teraz); 0 = not starting */
static unsigned uzycia;                     /* counts the windows becoming active (struct okno: uzyte) */

#define N_OKIEN (sizeof okna / sizeof okna[0])

int strefa_pozycji(int apl)
{
    int n = apl - K1_APL_MAKS;
    n = n > K1_STREFY_MAKS ? n - K1_STREFY_MAKS : n;
    return apl > K1_APL_MAKS && apl <= POZYCJE_MAKS && n >= 1 && n <= K1_STREFY_MAKS ? n : 0;
}

int menu_strefy(int apl)
{
    return apl > POZYCJA_MENU_STREFY(0) && apl <= POZYCJE_MAKS && aplikacje[apl].strefa_w_menu &&
           sklep_w_menu(strefa_pozycji(apl)); /* 0.14.0 step 2a: an application from the Sklep — while installed */
}

int jedno_okno(int apl)
{
    return menu_strefy(apl) && !nazwa_sesji(strefa_pozycji(apl))[0];
}

uint32_t klucz_pozycji(int apl)
{
    return apl >= 1 && apl <= K1_APL_MAKS ? (uint32_t)apl : menu_strefy(apl) ? ROZM_STREFA + (uint32_t)strefa_pozycji(apl) : 0;
}

int pozycja_klucza(uint32_t klucz)
{
    return rozm_aplikacja(klucz) ? (int)klucz : rozm_strefa(klucz) ? POZYCJA_MENU_STREFY(rozm_strefa(klucz)) : 0;
}

struct okno *okno_aplikacji(int apl)
{
    size_t i;
    for (i = 0; i < N_OKIEN; i++)
        if (okna[i].id != 0 && okna[i].apl == apl)
            return &okna[i];
    return NULL;
}

const struct okno *okno_pozycji(int apl)
{
    const struct okno *w = NULL;
    if (jedno_okno(apl)) /* an application from the Sklep: its line stands for its one window */
        return okno_aplikacji(POZYCJA_STREFY(strefa_pozycji(apl)));
    if (!menu_strefy(apl))
        return okno_aplikacji(apl);
    for (size_t i = 0; i < N_OKIEN; i++) { /* a session with the image of this line: the active one wins */
        int z = strefa_pozycji(okna[i].apl);
        if (okna[i].id != 0 && okna[i].apl > K1_APL_MAKS && z != 0 &&
            strcmp(k1_strefa(z)->obraz, k1_strefa(strefa_pozycji(apl))->obraz) == 0 && nazwa_sesji(z)[0] &&
            (w == NULL || okna[i].stan == K1_OKNO_AKTYWNE))
            w = &okna[i];
    }
    return w;
}

int okna_ostatnio_uzyte(struct okno *wy, int maks)
{
    struct okno t[N_OKIEN];
    int n = 0;
    for (size_t i = 0; i < N_OKIEN; i++) { /* insertion by `uzyte`, the newest first */
        int j = n++;
        if (okna[i].id == 0) {
            n--;
            continue;
        }
        for (; j > 0 && t[j - 1].uzyte < okna[i].uzyte; j--)
            t[j] = t[j - 1];
        t[j] = okna[i];
    }
    n = n < maks ? n : maks;
    memcpy(wy, t, (size_t)n * sizeof *wy);
    return n;
}

int aktywna_aplikacja(void)
{
    size_t i;
    for (i = 0; i < N_OKIEN; i++)
        if (okna[i].id != 0 && okna[i].stan == K1_OKNO_AKTYWNE)
            return okna[i].apl;
    return 0;
}

void zmiana_okna(const struct k1_komunikat *m)
{
    size_t i, wolny = N_OKIEN;
    for (i = 0; i < N_OKIEN && okna[i].id != m->obiekt; i++)
        if (okna[i].id == 0 && wolny == N_OKIEN)
            wolny = i;
    if (i < N_OKIEN) {
        if (m->b == K1_OKNO_ZAMKNIETE) {
            okna[i].id = 0;
            if (strefa_pozycji(okna[i].apl) != 0) {
                okno_pliki_koniec(strefa_pozycji(okna[i].apl));
                powiad_koniec_sesji(strefa_pozycji(okna[i].apl));
            }
        } else if ((okna[i].stan = m->b) == K1_OKNO_AKTYWNE)
            okna[i].uzyte = ++uzycia; /* the order of Alt+Tab (przelacznik.c) */
    } else if (m->b != K1_OKNO_ZAMKNIETE && wolny < N_OKIEN) {
        int apl = m->a != 0 ? m->a : POZYCJA_STREFY(m->c); /* a zone's window: a=0, c=its number (0.10.0) */
        okna[wolny].id = m->obiekt;
        okna[wolny].apl = apl;
        okna[wolny].stan = m->b;
        okna[wolny].uzyte = ++uzycia;
        uruchamiane[apl] = 0;
        if (strefa_pozycji(apl) != 0) /* what the zone saved while it was closing is not of this window */
            okno_pliki_koniec(strefa_pozycji(apl));
    }
    pamiec_fokus(); /* 0.10.1 step 3: the focused zone to nadzorca, when it changed */
}

void do_nadzorcy(struct k1_komunikat m)
{
    if (k1_kanal_wyslij(FD_NADZORCA, &m, sizeof m, -1) != 0)
        k1_log(TAG, "kanał do nadzorcy: %s", strerror(errno));
}

/* Starts `apl` unless it is already starting (0 = not: k1_teraz() counts from boot, a fast computer is under 5 s
 * here); 1 if it was asked for. */
static int uruchom(int apl)
{
    if (uruchamiane[apl] > 0 && k1_teraz() - uruchamiane[apl] < 5.0)
        return 0;
    uruchamiane[apl] = k1_teraz();
    k1_log(TAG, "uruchamiam: %s", aplikacje[apl].nazwa);
    if (apl > K1_APL_MAKS) /* a zone (0.10.0) */
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, apl - K1_APL_MAKS, 0, 0, 0, 0));
    else
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_URUCHOM, 0, apl, 0, 0, 0, 0));
    return 1;
}

void aplikacja(int apl)
{
    struct okno *w;
    apl = jedno_okno(apl) ? POZYCJA_STREFY(strefa_pozycji(apl)) : apl; /* clicked like an application of K1 */
    w = okno_aplikacji(apl);
    pokaz_menu(0);
    if (menu_strefy(apl)) /* Przeglądarka pinned: which session (0.10.5 step 6, D12) */
        sesje_wybierz(apl);
    else if (w == NULL)
        uruchom(apl);
    else if (w->stan == K1_OKNO_AKTYWNE)
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_MINIMALIZUJ_OKNO, w->id, 0, 0, 0, 0, 0));
    else
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_AKTYWUJ_OKNO, w->id, 0, 0, 0, 0, 0));
}

void otworz_aplikacje(int apl)
{
    struct okno *w;
    apl = jedno_okno(apl) ? POZYCJA_STREFY(strefa_pozycji(apl)) : apl;
    w = okno_aplikacji(apl);
    pokaz_menu(0);
    if (menu_strefy(apl)) /* Przeglądarka from the desktop or a menu: which session */
        sesje_wybierz(apl);
    else if (w == NULL)
        uruchom(apl);
    else if (w->stan != K1_OKNO_AKTYWNE)
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_AKTYWUJ_OKNO, w->id, 0, 0, 0, 0, 0));
}

void otworz_pliki(uint32_t wpis, int co)
{
    struct okno *w = okno_aplikacji(K1_APL_PLIKI);
    pokaz_menu(0);
    /* always asked: nadzorca starts Pliki if needed and tells it the place either way */
    uruchamiane[K1_APL_PLIKI] = k1_teraz();
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_URUCHOM, 0, K1_APL_PLIKI, (int32_t)wpis, co, 0, 0));
    if (w != NULL && w->stan != K1_OKNO_AKTYWNE)
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_AKTYWUJ_OKNO, w->id, 0, 0, 0, 0, 0));
}

void pokaz_aplikacje(int apl)
{
    struct okno *w = okno_aplikacji(apl);
    if (w != NULL && w->stan != K1_OKNO_AKTYWNE)
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_AKTYWUJ_OKNO, w->id, 0, 0, 0, 0, 0));
}

void zamknij_aplikacje(int apl)
{
    struct okno *w;
    apl = jedno_okno(apl) ? POZYCJA_STREFY(strefa_pozycji(apl)) : apl;
    w = okno_aplikacji(apl);
    if (w == NULL)
        return;
    k1_log(TAG, "zamykam okno: %s", aplikacje[apl].nazwa);
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_ZAMKNIJ_OKNO, w->id, 0, 0, 0, 0, 0));
}

static char sesje[K1_STREFY_MAKS + 1][K1_STREFA_NAZWA_MAKS + 1];
static int32_t pamietaja; /* STREFY_STAN a: bit nr-1 — zone nr remembers */
static int32_t zamykane;  /* STREFY_STAN e: bit nr-1 — zone nr is closing in the background (0.10.2 step 1) */

void strefy_sesje(const struct k1_komunikat *m)
{
    const int32_t p[5] = { m->a, m->b, m->c, m->d, m->e }; /* checked: k1_strefa_nazwa_dobra */
    if (m->typ == K1_KOM_STREFY_STAN) {
        pamietaja = m->a;
        zamykane = m->e;
    }
    if (m->typ != K1_KOM_STREFA_NAZWA)
        return;
    memcpy(sesje[m->obiekt], p, K1_STREFA_NAZWA_MAKS);
    sesje[m->obiekt][K1_STREFA_NAZWA_MAKS] = '\0';
}

const char *nazwa_sesji(int nr)
{
    if (nr < 1 || nr > K1_STREFY_MAKS)
        return "";
    return k1_t_nazwa(sesje[nr], k1_strefa(nr)->sesja);
}

int sesja_zamyka_sie(int nr)
{
    return nr >= 1 && nr <= K1_STREFY_MAKS && ((zamykane >> (nr - 1)) & 1);
}

int sesja_pamieta(int nr)
{
    return nr >= 1 && nr <= K1_STREFY_MAKS && ((pamietaja >> (nr - 1)) & 1);
}

const char *nazwa_pozycji(int apl, char *buf, size_t n)
{
    const char *s = apl > K1_APL_MAKS && !menu_strefy(apl) ? nazwa_sesji(strefa_pozycji(apl)) : "";
    snprintf(buf, n, "%s%s%s", k1_t(aplikacje[apl].nazwa), s[0] ? " · " : "", s);
    return buf;
}

static void rozumiem(int odpowiedz)
{
    (void)odpowiedz;
}

/* nadzorca (fd 5, 0.10.0): zone m->a did not start — or (step 3, S26) ended without the user closing it — why, in the
 * window of a refusal (the one of Pliki and the desktop) */
void strefa_stan(const struct k1_komunikat *m)
{
    static const char *const powody[K1_STREFA_STAN_MAKS + 1] = {
        [K1_STREFA_BEZ_WIRTUALIZACJI] = TS("Ten komputer ma wyłączoną wirtualizację. Włącz ją raz w BIOS-ie: przy starcie "
                                        "F1 (ThinkPad) albo F2 (IdeaPad) → „Intel Virtualization Technology”: Enabled."),
        [K1_STREFA_ZA_MALO_PAMIECI] = TS("Za mało wolnej pamięci. Zamknij inną strefę albo aplikację."),
        [K1_STREFA_BRAK_OBRAZU] = TS("Brak obrazu tej strefy albo jest uszkodzony. Zaktualizuj K1 (Ustawienia → "
                                  "Aktualizacje) albo uruchom go z pendrive'a. Twoje dane zostają."),
        [K1_STREFA_KONIEC_PAMIEC] = TS("Strony zajęły całą pamięć strefy. Otwórz ją ponownie; zamykaj karty, których "
                                    "nie używasz."),
        [K1_STREFA_KONIEC_PAMIEC_K1] = TS("Komputerowi zabrakło pamięci, więc K1 ją zatrzymał. Zamknij inne okna i otwórz "
                                       "ją ponownie."),
        [K1_STREFA_KONIEC_AWARIA] = TS("Program w strefie uległ awarii. Otwórz ją ponownie. Reszta K1 działa normalnie."),
        [K1_STREFA_KONIEC_BLAD] = TS("Strefa zatrzymała się z powodu błędu. Otwórz ją ponownie. Reszta K1 działa "
                                  "normalnie."),
        [K1_STREFA_KONIEC_LIMIT] = TS("Strefa zużyła całą pamięć, którą K1 jej daje. Otwórz ją ponownie; zamykaj karty, "
                                   "których nie używasz."),
        [K1_STREFA_KONIEC_OBRAZ] = TS("Obraz tej aplikacji na dysku był uszkodzony, więc K1 go usunął. Zainstaluj ją "
                                   "ponownie. Twoje dane zostają."),
    };
    int apl = POZYCJA_STREFY(m->a), koniec = m->b >= K1_STREFA_KONIEC_OD;
    const char *powod = k1_t(powody[m->b]);
    struct k1_menu okno;
    char t[96], n[64];
    uruchamiane[apl] = 0;
    snprintf(t, sizeof t, "%s %s", nazwa_pozycji(apl, n, sizeof n), koniec ? T("zamknęła się") : T("nie może ruszyć"));
    k1_menu_zacznij(&okno, K1_MENU_SZER_PYTANIE);
    k1_menu_tekst(&okno, t)->mocna = 1;
    if (m->b == K1_STREFA_BRAK_OBRAZU && k1_strefa(m->a)->zrodlo == K1_OBRAZ_SKLEP)
        powod = T("Ta aplikacja nie jest zainstalowana. Zainstaluj ją ponownie.");
    else if (m->b == K1_STREFA_BRAK_OBRAZU && powitanie_z_plyty())
        powod = T("K1 nie widzi nośnika, z którego wystartował, a na nim leży ta aplikacja. Uruchom go z pendrive'a (plik "
                  "„-usb.img.xz”) albo zainstaluj na dysku.");
    else if (m->b == K1_STREFA_BEZ_WIRTUALIZACJI && k1_maszyna_wirtualna())
        powod = T("K1 działa w maszynie wirtualnej, która nie daje mu wirtualizacji. Włącz ją w ustawieniach tej maszyny. "
                  "VirtualBox: System → Procesor → „Enable Nested VT-x/AMD-V”.");
    k1_menu_tekst(&okno, powod);
    k1_menu_kreska(&okno);
    k1_menu_dodaj(&okno, T("Rozumiem"), K1_PO_OK, 0)->mocna = 1;
    k1_log(TAG, "strefa %d %s (powód %d): okienko", (int)m->a, koniec ? "zamknęła się" : "nie ruszyła", (int)m->b);
    kontekst_okienko(&okno, "strefa", (k.szer_ekranu - K1_MENU_SZER_PYTANIE) / 2, k.wys_ekranu / 3, rozumiem);
}

/* 0.25.1 (fixed 0.25.3): persistent okienko_wlasne (like pobranie.c) — fits KONT_SZER x KONT_WYS with room to spare so
 * "Rozumiem" is never clipped, and comes back after clicks outside until the user dismisses it. */
#define PROC_SZER 440
#define PROC_WYS 296
#define PROC_PAD 20
#define PROC_PRZ_Y (PROC_WYS - 52)
#define PROC_KOL 4
_Static_assert(PROC_SZER <= KONT_SZER && PROC_WYS <= KONT_WYS, "okienko rysowania procesorem w panelu");

static struct proc_wpis {
    int strefa, powod, karty, pamieci;
} proc_kol[PROC_KOL];
static int proc_n, proc_hover = -1;

static void proc_przycisk(struct k1_przycisk *p)
{
    p->etykieta = T("Rozumiem");
    p->w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, p->etykieta) + 32;
    p->h = 36;
    p->x = PROC_SZER - PROC_PAD - p->w;
    p->y = PROC_PRZ_Y;
    p->styl = K1_PRZ_GLOWNY;
}

static int proc_zawin(struct k1_obraz *o, int32_t x, int32_t y, const char *t, uint32_t kolor, int32_t max_w, int32_t lim_y)
{
    const char *p = t;
    while (*p && y <= lim_y) {
        char linia[128];
        size_t len = 0, ost_sp = 0;
        while (p[len] != '\0' && len + 1 < sizeof linia) {
            linia[len] = p[len];
            linia[len + 1] = '\0';
            if (p[len] == ' ')
                ost_sp = len;
            if (k1_tekst_szer(K1_CZ_MALA, linia) > max_w)
                break;
            len++;
        }
        if (p[len] != '\0' && ost_sp > 0)
            len = ost_sp;
        if (len == 0)
            break;
        memcpy(linia, p, len);
        linia[len] = '\0';
        k1_tekst(o, K1_CZ_MALA, x, y, linia, kolor, 0);
        y += 18;
        p += len;
        while (*p == ' ')
            p++;
    }
    return y;
}

static void proc_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y)
{
    static const char *const powody[K1_STREFA_PROC_MAKS + 1] = {
        [K1_STREFA_PROC_POSREDNIK] = TS("pośrednik grafiki się zakończył (jego awaria albo zawieszona karta). Otwórz sesję ponownie."),
        [K1_STREFA_PROC_BEZ_KARTY] = TS("program w strefie ani razu nie otworzył karty graficznej."),
        [K1_STREFA_PROC_ZAMKNELA] = TS("program w strefie przestał korzystać z karty graficznej w trakcie pracy."),
        [K1_STREFA_PROC_MIMO_KARTY] = TS("program w strefie ma kartę graficzną, ale obraz okna wypełnia sam."),
        [K1_STREFA_PROC_BEZ_MOSTU] = TS("karta graficzna nie dała tej sesji szybkiej grafiki przy starcie."),
    };
    const struct proc_wpis *w = &proc_kol[0];
    struct k1_przycisk p;
    char t[96], n[64], opis[220], liczby[96];
    int apl = POZYCJA_STREFY(w->strefa), ty = y + 60;
    if (proc_n == 0)
        return;
    k1_cien(o, (float)x, (float)y, PROC_SZER, PROC_WYS, 16, 4, 16, 60);
    k1_zaokraglony(o, (float)x, (float)y, PROC_SZER, PROC_WYS, 16, k1_kolor(m->tlo, m->panel_alfa));
    k1_obrys(o, (float)x, (float)y, PROC_SZER, PROC_WYS, 16, 1.0f, k1_kolor(m->tekst, 22));
    k1_kolo(o, (float)x + PROC_PAD + 5, (float)y + 29, 5, k1_kolor(k1_strefa(w->strefa)->kolor, 255));
    snprintf(t, sizeof t, T("%s rysuje procesorem"), nazwa_pozycji(apl, n, sizeof n));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + PROC_PAD + 18, y + 34, t, k1_kolor(m->tekst, 255), PROC_SZER - 2 * PROC_PAD - 18);
    ty = proc_zawin(o, x + PROC_PAD, ty, T("Szybka grafika jest włączona, a obraz tej sesji i tak rysuje procesor. "
                    "Strony i filmy zużywają przez to więcej prądu."), k1_kolor(m->tekst, 255),
                    PROC_SZER - 2 * PROC_PAD, y + PROC_PRZ_Y - 24);
    snprintf(opis, sizeof opis, T("Powód (kod %d): %s"), w->powod, k1_t(powody[w->powod]));
    ty = proc_zawin(o, x + PROC_PAD, ty + 8, opis, k1_kolor(m->tekst2, 255), PROC_SZER - 2 * PROC_PAD,
                    y + PROC_PRZ_Y - 24);
    snprintf(liczby, sizeof liczby, T("W ostatnich 10 s: %d %s z karty, %d z pamięci."), w->karty,
             k1_odmiana(w->karty, TS("obraz"), TS("obrazy"), TS("obrazów")), w->pamieci);
    ty = proc_zawin(o, x + PROC_PAD, ty + 8, liczby, k1_kolor(m->tekst2, 255), PROC_SZER - 2 * PROC_PAD,
                    y + PROC_PRZ_Y - 24);
    proc_zawin(o, x + PROC_PAD, ty + 8, T("Raport z Ustawień → Informacje pomoże znaleźć przyczynę."),
               k1_kolor(m->tekst2, 255), PROC_SZER - 2 * PROC_PAD, y + PROC_PRZ_Y - 24);
    k1_prostokat(o, x + 16, y + PROC_PRZ_Y - 12, PROC_SZER - 32, 1, k1_kolor(m->tekst, 22));
    proc_przycisk(&p);
    p.x += x, p.y += y;
    k1_przycisk(o, m, &p, K1_CZ_TEKST_MOCNA, proc_hover == 0, 1);
}

static void proc_loguj(int32_t x, int32_t y)
{
    struct k1_przycisk p;
    proc_przycisk(&p);
    k1_log(TAG, "okienko (rysuje procesorem): strefa %d, powód %d; Rozumiem %d,%d", proc_kol[0].strefa,
           proc_kol[0].powod, x + p.x + p.w / 2, y + p.y + p.h / 2);
}

static void proc_pokaz(void);

static void proc_wskaznik(int rodzaj, int przycisk, int32_t x, int32_t y)
{
    struct k1_przycisk p;
    int w;
    proc_przycisk(&p);
    w = rodzaj == K1_WSK_WYJSCIE ? -1 : k1_przycisk_pod(&p, 1, x, y);
    if (w != proc_hover) {
        proc_hover = w;
        kontekst.brudna = 1;
    }
    if (rodzaj != K1_WSK_PUSZCZENIE || przycisk != K1_PRZYCISK_LEWY || w < 0 || proc_n == 0)
        return;
    memmove(proc_kol, proc_kol + 1, (size_t)(proc_n - 1) * sizeof proc_kol[0]);
    proc_n--;
    proc_hover = -1;
    kontekst_zamknij();
    if (proc_n > 0)
        proc_pokaz();
}

/* k1: opis ekranu */
static const struct okienko_wlasne proc_okienko = { proc_rysuj, proc_loguj, proc_wskaznik, "Rysuje procesorem", 0 };

static void proc_pokaz(void)
{
    proc_hover = -1;
    kontekst_wlasne(&proc_okienko, 0, (k.szer_ekranu - PROC_SZER) / 2, (k.wys_ekranu - PROC_WYS) / 3);
}

void strefa_procesor(const struct k1_komunikat *m)
{
    if (proc_n >= PROC_KOL)
        return;
    proc_kol[proc_n++] = (struct proc_wpis){ (int)m->a, (int)m->b, (int)m->c, (int)m->d };
    k1_log(TAG, "strefa %d rysuje procesorem (powód %d): okienko", (int)m->a, (int)m->b);
    if (proc_n == 1 && !kontekst_otwarte)
        proc_pokaz();
}

void strefa_procesor_okresowe(void)
{
    if (proc_n > 0 && !kontekst_otwarte)
        proc_pokaz();
}
