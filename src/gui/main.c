/* K1 gui — the desktop shell (ADR 0008; desktop icons and menus 0.7.5, ADR 0028).
 *
 * Draws the desktop into its own surfaces and hands them to ekran: the desktop layer with the icons
 * (above the wallpaper, below the windows), the top bar (name of the active application, battery on
 * laptops, sound, clock), the bottom bar centred like Windows 11 (Start + the pinned applications and the
 * running ones, with running/active indicators), the Start menu, the sound popover and the menu under the
 * right mouse button. It asks the supervisor to start applications (fd 4, k1_komunikat URUCHOM / WYLACZ) and
 * ekran to activate, minimise or close windows (it is the only client ekran accepts that from). The battery
 * state comes from the supervisor on fd 5 (k1_komunikat BATERIA, and SESJA: whether a password is set —
 * only then the Start menu offers "Zablokuj", 0.11.5; one way, sender UID 0 checked). The desktop arrangement (pinned
 * applications, icon cells) is gui's own object in skarbiec on fd 6.
 *
 * Trust boundary: gui never sees the content of application windows (ekran composes them) and has
 * no access to files or devices — taking it over gives neither data nor the system (tests); in skarbiec it
 * reaches only its own arrangement.
 * Sandbox: UID 102, seccomp (base + memfd_create, ftruncate), Landlock without any path.
 * Modules: gui.h. Documentation: docs/komponenty/gui.md. */
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <time.h>

#include <linux/input-event-codes.h>

#include "gui.h"
#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "powitanie.h"

struct k1_klient k;
struct k1_powierzchnia gora, dok, menu, okienko_paska, pulpit, kontekst;
static struct k1_powierzchnia *wszystkie[] = { &gora, &dok, &menu, &okienko_paska, &pulpit, &kontekst, &zab, &wiadomosc, &pigulki };
#define WSZYSTKICH ((int)(sizeof wszystkie / sizeof wszystkie[0]))
_Static_assert(WSZYSTKICH == K1_POW_MAKS, "every surface of the shell hears that its frame was shown");
int32_t dok_x, dok_y, menu_x, menu_y;
struct rozmieszczenie rozm;

#define X_APL(n, apl, profil, uid, program, tag, tytul, opis, ikona, pasek, ...) [apl] = { tytul, opis, K1_IK_##ikona, pasek },
/* a zone: the window of its session (never pinned), and its Start-menu line when the row has one (0.10.5 step 6, D12:
 * on the bar and the desktop at the first start, like the applications marked so) */
#define X_ZONA(n, nr, profil, uid, obraz, tytul, sesja, pamiec, procesory, kolor, trwalosc, ikona, log, menu, ...)          \
    [POZYCJA_STREFY(nr)] = { tytul, sesja, K1_IK_##ikona, -1, 0 },                                            \
    [POZYCJA_MENU_STREFY(nr)] = { tytul, menu, K1_IK_##ikona, sizeof(menu) > 1 ? 1 : -1, sizeof(menu) > 1 },
const struct aplikacja_opis aplikacje[POZYCJE_MAKS + 1] = { K1_APLIKACJE(X_APL) K1_STREFY(X_ZONA) };

const struct k1_motyw *motyw(void)
{
    return k1_motyw(k.ustawienia[K1_UST_MOTYW]);
}

void ikona_pozycji(struct k1_obraz *o, int apl, float x, float y, float rozmiar, uint32_t kolor)
{
    const struct k1_strefa_opis *z = k1_strefa(strefa_pozycji(apl));
    if (z != NULL && z->zrodlo == K1_OBRAZ_SKLEP) /* the circle a little bigger than a sign of K1 (7/6), on its centre */
        k1_ikona_w_kole(o, aplikacje[apl].ikona, x - rozmiar / 12, y - rozmiar / 12, rozmiar * 7 / 6,
                        k1_kolor(z->kolor, 255));
    else
        k1_ikona(o, aplikacje[apl].ikona, x, y, rozmiar, kolor);
}

void tlo_panelu(struct k1_obraz *o, float w, float h)
{
    const struct k1_motyw *m = motyw();
    k1_wyczysc(o, 0);
    k1_cien(o, MARG, MARG, w, h, 16, 4, 16, 60);
    k1_zaokraglony(o, MARG, MARG, w, h, 16, k1_kolor(m->tlo, m->panel_alfa));
    k1_obrys(o, MARG, MARG, w, h, 16, 1.0f, k1_kolor(m->tekst, 22));
}

void rozm_zmienione(const char *co)
{
    k1_log(TAG, "%s", co);
    rozm_zapisz_teraz();
    dok_zmiana();
    menu.brudna = 1;
    pulpit_wszystko();
    pulpit_loguj();
}

static void rysuj_wszystko(void)
{
    gora.brudna = dok.brudna = menu.brudna = okienko_paska.brudna = kontekst.brudna = zab.brudna = 1;
    pulpit_wszystko();
}

static void odswiez(void)
{
    if (pulpit.brudna)
        rysuj_pulpit();
    if (gora.brudna)
        rysuj_gora();
    if (dok.brudna)
        rysuj_dok();
    if (menu.brudna)
        rysuj_menu();
    if (okienko_paska.brudna)
        rysuj_okienko_paska();
    if (kontekst.brudna)
        rysuj_kontekst();
    if (zab.brudna && zab_otwarty())
        rysuj_zab();
    if (wiadomosc.brudna)
        rysuj_wiadomosc();
    if (pigulki.brudna)
        rysuj_pigulki();
}

/* The surfaces of the panels, hidden but the bars: at the start, and every one again at a new scale (ADR 0089: a
 * surface's memory is in screen px). The right-click menu last — above every other panel. */
static void panele_utworz(void)
{
    k1_pow_utworz(&k, &gora, P_GORA, k.szer_ekranu, K1_PASEK_GORNY, K1_POW_PANEL, 0, 0);
    k1_pow_utworz(&k, &dok, P_DOK, DOK_SZER + 2 * MARG, DOK_WYS + 2 * MARG, K1_POW_PANEL, dok_x, dok_y);
    k1_pow_utworz(&k, &menu, P_MENU, MENU_SZER + 2 * MARG, MENU_WYS + 2 * MARG, K1_POW_PANEL, menu_x, menu_y);
    okienko_paska_utworz(); /* moved under its icon when it opens */
    k1_pow_utworz(&k, &kontekst, P_KONTEKST, KONT_SZER + 2 * MARG, KONT_WYS + 2 * MARG, K1_POW_PANEL, 0, 0);
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_MENU, 0, 0, 0, 0, 0));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_POKAZ, P_KONTEKST, 0, 0, 0, 0, 0));
}

/* Positions of the panels for the current screen size (interface px). The first time it creates the surfaces; after a
 * change of the screen mode it recreates the desktop layer and the top bar (full screen and full width) and moves the
 * rest; at a new scale (0.21.0 step 5) it recreates every surface. */
static void uloz(int pierwszy)
{
    int32_t W = k.szer_ekranu, H = k.wys_ekranu;
    int skala = !pierwszy && k.nowa_skala;
    k.nowa_skala = 0;
    dok_x = (W - DOK_SZER) / 2 - MARG;
    dok_y = H - DOK_DOL - DOK_WYS - MARG;
    menu_dopasuj(H);
    menu_x = (W - MENU_SZER) / 2 - MARG;
    menu_y = dok_y + MARG - 8 - MENU_WYS - MARG;
    if (!pierwszy) {
        pokaz_menu(0);
        okienko_paska_zamknij();
        kontekst_zamknij();
        wiadomosc_zamknij();
    }
    if (skala) { /* the old panels go first: with them and the new desktop layer at once the shell's surfaces could
                  * exceed what ekran gives it (0.21.0 step 8: the new layer was refused at 125 % → 100 % on 1024 x 768) */
        k1_pow_usun(&k, &gora);
        k1_pow_usun(&k, &dok);
        k1_pow_usun(&k, &menu);
        k1_pow_usun(&k, &okienko_paska);
        k1_pow_usun(&k, &kontekst);
    }
    pulpit_utworz(pierwszy);
    if (skala)
        k1_log(TAG, "panele w skali %d %%", k1_skala());
    if (pierwszy || skala) {
        panele_utworz();
        zab_utworz(pierwszy ? ZAB_UTWORZ : ZAB_OD_NOWA); /* 0.13.0 step 6: the security screen, hidden until Ctrl+Alt+Del */
    } else {
        k1_pow_usun(&k, &gora);
        k1_pow_utworz(&k, &gora, P_GORA, W, K1_PASEK_GORNY, K1_POW_PANEL, 0, 0);
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_DOK, dok_x, dok_y, 0, 0, 0));
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZESUN, P_MENU, menu_x, menu_y, 0, 0, 0));
        zab_utworz(ZAB_PRZESUN);
    }
    if (powitanie_trwa()) /* 0.28.0 (ADR 0101): only the welcome screen until its end */
        powitanie_ukryj_panele();
    if (!pierwszy) {
        pigulki_od_nowa();
        rysuj_wszystko();
    }
    dok_zmiana();
    odswiez();
    dok_gotowy();
}

static void wskaznik(const struct k1_komunikat *m)
{
    /* a press anywhere but on the right-click menu closes it */
    if (kontekst_otwarte && m->obiekt != P_KONTEKST && m->c == K1_WSK_WCISNIECIE)
        kontekst_zamknij();
    if (powitanie_trwa() && m->obiekt == P_PULPIT) {
        powitanie_wskaznik(m);
        return;
    }
    switch (m->obiekt) {
    case 0: /* a click outside our panels */
        if (m->c == K1_WSK_WCISNIECIE) {
            pokaz_menu(0);
            okienko_paska_zamknij();
        }
        break;
    case P_PULPIT:
        if (m->c == K1_WSK_WCISNIECIE) {
            pokaz_menu(0);
            okienko_paska_zamknij();
        }
        wskaznik_pulpit(m);
        break;
    case P_DOK:
        wskaznik_dok(m);
        break;
    case P_MENU:
        wskaznik_menu(m);
        break;
    case P_GORA:
        wskaznik_gora(m);
        break;
    case P_KONTEKST:
        wskaznik_kontekst(m);
        break;
    case P_OKIENKO_PASKA: /* 0.11.8 step 3: the battery's popover has a button */
        wskaznik_okienka_paska(m);
        break;
    case P_WIADOMOSC: /* 0.28.5: "Zapisano w Pobranych" */
        wskaznik_wiadomosc(m);
        break;
    case P_POWIADOMIENIA: /* 0.32.0 */
        wskaznik_pigulki(m);
        break;
    case P_ZABEZPIECZENIA: /* 0.13.0 step 6: ekran gives it every click while it shows */
        wskaznik_zab(m);
        break;
    default:
        break;
    }
}

static void przewin(const struct k1_komunikat *m)
{
    if (m->obiekt == P_MENU)
        przewin_menu(m);
    else if (m->obiekt == P_OKIENKO_PASKA) /* 0.32.0: the list under the bell */
        dzwonek_przewin(m);
}

static void komunikat(struct k1_komunikat *m)
{
    switch (m->typ) {
    case K1_KOM_WSKAZNIK:
        wskaznik(m);
        break;
    case K1_KOM_UPUSZCZANIE_CO: /* 0.11.0 step 4: dragging between windows (ekran leads it) */
    case K1_KOM_UPUSZCZANIE:
        if (m->obiekt == P_PULPIT)
            pulpit_upuszczanie(m);
        break;
    case K1_KOM_PRZEWIN: /* the wheel or two fingers */
        przewin(m);
        break;
    case K1_KOM_PRZECIAGANIE_GDZIE:
        if (m->obiekt == P_PULPIT)
            pulpit_gdzie(m->a);
        break;
    case K1_KOM_PRZECIAGANIE_KONIEC:
        if (m->obiekt == P_PULPIT)
            pulpit_koniec(m->a, (uint32_t)m->b);
        break;
    case K1_KOM_KLAWISZ:
        if (m->obiekt == P_ZABEZPIECZENIA) { /* 0.13.0 step 6: Ctrl+Alt+Del, and every key while the screen shows */
            zab_klawisz(m);
            break;
        }
        if (dzwiek_klawisz(m)) /* 0.12.0 step 2: the volume keys (ekran gives them to the shell only) */
            break;
        if (powitanie_trwa()) { /* 0.28.0: no Start menu, no Alt+Tab; the rest of the keys while no window has them */
            if (m->obiekt == P_PULPIT)
                powitanie_klawisz(m);
        } else if ((m->a == KEY_LEFTMETA || m->a == KEY_RIGHTMETA) && m->b == 1) {
            kontekst_zamknij();
            pokaz_menu(!menu_otwarte);
        } else {
            przelacznik_klawisz(m); /* Tab with Alt held, Esc, Alt's release (0.10.5 step 6) */
        }
        break;
    case K1_KOM_GEST: /* 0.30.0 (ADR 0115): three fingers on the touchpad */
        gest_okien(m->a);
        break;
    case K1_KOM_STREFA_WYCISZ: /* 0.12.0 step 3 (D6: A): the speaker on a session's bar; 0.13.5 step 2: its microphone */
        if (m->b)
            mikrofon_sesja_wycisz(m->a);
        else
            dzwiek_sesja_wycisz(m->a);
        break;
    case K1_KOM_STREFA_PLIKI_KLIK: /* 0.28.5 (ADR 0104): "Pliki" on a zone's bar */
        okno_pliki_klik(m);
        break;
    case K1_KOM_STREFA_GEST:
        pobranie_gest(m);
        prosba_gest(m);
        break;
    case K1_KOM_OKNO:
        zmiana_okna(m);
        if (m->a == K1_APL_INSTALACJA)
            powitanie_okno(m->b);
        dok_zmiana(); /* a running application that is not pinned comes and goes on the bar */
        gora.brudna = 1;
        break;
    case K1_KOM_USTAWIENIE:
        if (m->a == K1_UST_JASNOSC) /* 0.23.0: only the sun and its popover show it (a slider moves it often) */
            gora.brudna = okienko_paska.brudna = 1;
        else
            rysuj_wszystko();
        powitanie_ustawienie(m->a);
        powiad_ustawienie(m->a);
        break;
    case K1_KOM_WITAJ:
        if (k.nowy_rozmiar) {
            k.nowy_rozmiar = 0;
            uloz(0);
        }
        break;
    default:
        break;
    }
}

int main(void)
{
    struct k1_komunikat m;
    int64_t ost_krok = -1;

    k1_klatka_w_usludze(TAG);
    k1_klient_start(&k, TAG);
    rozm_wczytaj();
    dzwiek_wczytaj(); /* 0.12.0 step 2 (D5): the volume as it was */
    powitanie_start(); /* 0.28.0 (ADR 0101): a start from a stick — before the first frame */
    uloz(1);
    pliki_start(); /* the files of the Pulpit folder join the icons when skarbiec answers */

    for (;;) {
        struct pollfd p[5] = { { k.fd, POLLIN, 0 }, { bat_kanal ? FD_BATERIA : -1, POLLIN, 0 }, { skarb_fd, POLLIN, 0 },
                               { dzwiek_fd(), POLLIN, 0 }, /* 0.12.0 step 1: the sound service */
                               { bluetooth_fd(), POLLIN, 0 } }; /* 0.31.5: the Bluetooth service */
        struct timespec t;
        int64_t krok;
        int czekaj, dz_ms;
        clock_gettime(CLOCK_REALTIME, &t);
        if (k.ustawienia[K1_UST_SEKUNDY])
            czekaj = (int)(1000 - t.tv_nsec / 1000000) + 5;
        else
            czekaj = (int)((60 - t.tv_sec % 60) * 1000 - t.tv_nsec / 1000000) + 5;
        dz_ms = dzwiek_czas_ms(k1_teraz());
        if (dz_ms >= 0 && dz_ms < czekaj)
            czekaj = dz_ms;
        dz_ms = powitanie_czas_ms(k1_teraz());
        if (dz_ms >= 0 && dz_ms < czekaj)
            czekaj = dz_ms;
        dz_ms = wiadomosc_czas_ms(k1_teraz()); /* 0.28.5 */
        if (dz_ms >= 0 && dz_ms < czekaj)
            czekaj = dz_ms;
        dz_ms = pigulki_czas_ms(k1_teraz()); /* 0.32.0 */
        if (dz_ms >= 0 && dz_ms < czekaj)
            czekaj = dz_ms;
        if (poll(p, 5, czekaj) < 0 && errno != EINTR)
            k1_koniec(TAG, "poll: %s", strerror(errno));
        if (p[1].revents != 0)
            odbierz_od_nadzorcy();
        if (p[2].revents != 0)
            odbierz_skarbiec();
        if (p[3].revents != 0)
            dzwiek_odbierz();
        if (p[4].revents != 0)
            bluetooth_odbierz();
        while (k1_odbierz(&k, wszystkie, WSZYSTKICH, &m))
            komunikat(&m);
        clock_gettime(CLOCK_REALTIME, &t);
        krok = k.ustawienia[K1_UST_SEKUNDY] ? (int64_t)t.tv_sec : (int64_t)(t.tv_sec / 60);
        if (krok != ost_krok) {
            if (ost_krok >= 0)
                gora.brudna = 1;
            ost_krok = krok;
        }
        okno_pliki_okresowe();
        pobranie_okresowe();
        strefa_procesor_okresowe();
        powitanie_okresowe(k1_teraz()); /* 0.28.0: the next frame of its animation */
        dzwiek_okresowe(k1_teraz()); /* 0.12.0 step 2: the remembered volume written */
        odswiez();
    }
}
