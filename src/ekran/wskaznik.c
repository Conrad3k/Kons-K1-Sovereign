/* K1 ekran — input routing: the pointer (speed, hit testing against the pixels of the surfaces,
 * implicit grab, dragging windows), the keyboard (modifiers, focus, the Super key and Alt+Tab for the shell,
 * arrows as a keyboard-only pointer; Ctrl+Alt+Del and the security screen — zabezpieczenia.c). Split out of main.c. */
#include <string.h>

#include <linux/input-event-codes.h>

#include "ekran.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_zdarzenie.h"
#include "predkosc.h"

/* ---- input routing ---- */

static int trafia(const struct pow *p, int32_t x, int32_t y)
{
    int32_t lx = x - p->x, ly = y - p->y;
    if (!widac(p) || lx < 0 || ly < 0 || lx >= p->w || ly >= p->h)
        return 0;
    if (p->rodzaj == K1_POW_PULPIT)
        return 1; /* the desktop catches the pointer everywhere (clicks on the empty desktop, 0.7.5) */
    /* transparent pixels (rounded corners, shell panel margins) do not catch the pointer */
    return (p->mem[(size_t)p->polowa * (size_t)p->w * (size_t)p->h + (size_t)ly * (size_t)p->w + (size_t)lx] >> 24) > 8;
}

/* The surface under the pointer, or -1; *ramka = STREFA_* when it is the frame of a zone's window (K1's, not the
 * zone's: its title bar and outline lie outside the zone's picture), else 0. */
int pod_kursorem(int *ramka)
{
    int idx[MAKS_POW], n = kolejnosc(idx), i;
    *ramka = 0;
    if ((i = kurtyna_panel_pod()) >= 0 || kurtyna_zablokowane()) /* 0.29.0: a locked session — the password screen or nobody */
        return i;
    if ((i = zabezpieczenia()) >= 0) /* 0.13.0 step 6: the security screen takes the pointer everywhere */
        return i;
    for (i = n - 1; i >= 0; i--) {
        const struct pow *p = &s.p[idx[i]];
        if (okno_strefy(p) && (*ramka = strefa_trafienie(p, s.x, s.y)) != 0)
            return idx[i];
        if (trafia(p, s.x, s.y))
            return idx[i];
    }
    return -1;
}

static void do_wskaznika(int i, int rodzaj, int przycisk)
{
    struct pow *p = &s.p[i];
    wyslij(p->kl, k1_komunikat_nowy(K1_KOM_WSKAZNIK, p->id, s.x - p->x, s.y - p->y, rodzaj, przycisk, (int32_t)s.mody));
}

static void ruch_wskaznika(void)
{
    int cel;
    if (rozmiar_trwa()) { /* 0.10.5 step 4: an edge of a zone's window is dragged (rozmiar.c) */
        rozmiar_ruch();
        return;
    }
    if (s.ciagniete >= 0) {
        struct pow *p = &s.p[s.ciagniete];
        int32_t nx = s.x - s.ciag_dx, ny = s.y - s.ciag_dy, zostaje = na_ekran(80), dol = s.H - na_ekran(48),
                gora = na_ekran(K1_PASEK_GORNY) + (okno_strefy(p) ? strefa_nad() : 0);
        nx = nx < zostaje - p->w ? zostaje - p->w : (nx > s.W - zostaje ? s.W - zostaje : nx);
        ny = ny < gora ? gora : (ny > dol ? dol : ny);
        if (nx != p->x || ny != p->y) {
            uszkodz_pow(p);
            p->x = nx;
            p->y = ny;
            uszkodz_pow(p);
        }
        return;
    }
    if (s.chwyt >= 0) {
        cel = s.chwyt;
        przeciaganie_ruch(); /* 0.11.0 step 4: files dragged out of that window */
    } else if (pelny_wskaznik()) { /* 0.11.0 step 1: K1's bar over the full screen — nothing goes to the zone */
        cel = -1;
    } else {
        int ramka;
        cel = pod_kursorem(&ramka);
        strefa_najechanie(ramka != 0 ? cel : -1, ramka);
        if (ramka != 0)
            cel = -1; /* K1's frame of a zone: nothing goes to the zone */
    }
    if (cel != s.pod && s.pod >= 0 && s.p[s.pod].uzyta)
        do_wskaznika(s.pod, K1_WSK_WYJSCIE, K1_PRZYCISK_BRAK);
    s.pod = cel;
    if (cel >= 0)
        do_wskaznika(cel, K1_WSK_RUCH, K1_PRZYCISK_BRAK);
}

static void przycisk(int nr, int wcisniety)
{
    int sh = powloka();
    if (nr == K1_PRZYCISK_LEWY)
        s.wcisniety = wcisniety;
    if (wcisniety && s.chwyt < 0 && pelny_wskaznik()) { /* 0.11.0 step 1: a press on K1's bar over the full screen */
        s.przyciski |= 1 << nr;
        if (nr == K1_PRZYCISK_LEWY)
            pelny_klik();
        s.zmiana = 1;
        return;
    }
    if (wcisniety) {
        int ramka, cel = pod_kursorem(&ramka);
        s.przyciski |= 1 << nr;
        if (s.chwyt < 0 && ramka == 0)
            s.chwyt = cel;
        if (cel >= 0 && s.p[cel].rodzaj == K1_POW_OKNO) {
            if (cel != s.fokus || s.p[cel].z != s.z_licznik)
                aktywuj(cel);
        }
        /* The shell closes its menus when the user clicks anywhere else — first: "Pliki" on a frame opens its panel. */
        if (sh >= 0 && (cel < 0 || s.p[cel].kl != sh) && !kurtyna_zablokowane())
            wyslij(sh, k1_komunikat_nowy(K1_KOM_WSKAZNIK, 0, s.x, s.y, K1_WSK_WCISNIECIE, nr, (int32_t)s.mody));
        if (ramka != 0 && s.chwyt < 0 && nr == K1_PRZYCISK_LEWY)
            strefa_wcisniecie(cel, ramka); /* a zone's frame: K1's buttons, moving the window */
        if (s.chwyt >= 0) {
            do_wskaznika(s.chwyt, K1_WSK_WCISNIECIE, nr);
            pelny_gest(s.chwyt); /* 0.11.0 step 1: the user's gesture in that window */
            schowek_gest(s.chwyt); /* step 5: a copy or a paste soon after it */
            strefa_pliki_gest(s.chwyt); /* 0.28.5: a download soon after it goes to Pliki at once */
        }
    } else {
        s.przyciski &= ~(1 << nr);
        if (s.chwyt >= 0 && s.p[s.chwyt].uzyta)
            do_wskaznika(s.chwyt, K1_WSK_PUSZCZENIE, nr);
        if (nr == K1_PRZYCISK_LEWY)
            przeciaganie_puszczenie(); /* 0.11.0 step 4: files dropped on another window */
        if (s.przyciski == 0) {
            rozmiar_koniec();
            if (s.ciagniete >= 0)
                k1_log(TAG, "okno %u przesunięte do %d,%d (klatek %lu, procesor %.0f ms)", s.p[s.ciagniete].okno,
                       (int)s.p[s.ciagniete].x, (int)s.p[s.ciagniete].y, s.klatki - s.ciag_klatki,
                       (czas_procesora() - s.ciag_cpu) * 1000.0);
            s.chwyt = -1;
            s.ciagniete = -1;
            ruch_wskaznika();
        }
    }
    s.zmiana = 1;
}

/* The security screen comes (audit 0.16.0, B1): a button held in a window lets go of it — the window sees it go up,
 * a move, a resize and files dragged end, and the next moves go to the security screen, not to that window. */
void wskaznik_puszczony(void)
{
    if (s.chwyt >= 0 && s.p[s.chwyt].uzyta)
        for (int nr = 0; nr < 8; nr++)
            if (s.przyciski & (1 << nr))
                do_wskaznika(s.chwyt, K1_WSK_PUSZCZENIE, nr);
    rozmiar_usun(-1);
    przeciaganie_przerwij();
    s.chwyt = -1;
    s.ciagniete = -1;
}

void wskaznik_od_nowa(void)
{
    ruch_wskaznika();
    s.zmiana = 1;
}

/* A key for the shell (the Super key, Alt+Tab): to its first surface — never to the window with the focus. */
static void do_powloki(const struct k1_zdarzenie *z)
{
    int sh = powloka();
    for (int i = 0; i < MAKS_POW && sh >= 0; i++)
        if (s.p[i].uzyta && s.p[i].kl == sh) {
            wyslij(sh, k1_komunikat_nowy(K1_KOM_KLAWISZ, s.p[i].id, z->kod, z->wartosc, s.mody, 0, 0));
            return;
        }
}

/* Alt+Tab (0.10.5 step 6, T16): from the first Tab with Alt held until Alt goes up, Tab (with Shift: back), Esc and
 * Alt's release go to the shell — it shows the switcher and picks the window. A zone with the focus got Alt going
 * down: it gets Alt going up first, or its guest would keep Alt held (S43); after that nothing of the switching reaches
 * it. A zone has no message to switch windows nor a way to keep the keys (they come through ekran). 1: taken. */
static int przelaczanie(const struct k1_zdarzenie *z)
{
    struct pow *f = s.fokus >= 0 ? &s.p[s.fokus] : NULL;
    if (z->kod == KEY_LEFTALT && z->wartosc == 0 && s.przelaczanie) {
        s.przelaczanie = 0;
        s.mody &= ~K1_MOD_ALT;
        do_powloki(z);
        return 1;
    }
    if (z->kod != KEY_TAB && !(z->kod == KEY_ESC && s.przelaczanie))
        return 0;
    if (z->kod == KEY_TAB && !s.przelaczanie) {
        if (!(s.mody & K1_MOD_ALT) || z->wartosc == 0 || powloka() < 0)
            return 0;
        s.przelaczanie = 1;
        pelny_koniec("Alt+Tab"); /* 0.11.0 step 1: the switcher is a panel of the shell — never under the full screen */
        if (f != NULL && s.kl[f->kl].rola == K1_ROLA_STREFA)
            wyslij(f->kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, f->id, KEY_LEFTALT, 0, s.mody & ~K1_MOD_ALT, 0, 0));
        k1_log(TAG, "Alt+Tab: przełączanie okien w powłoce%s", f != NULL && s.kl[f->kl].rola == K1_ROLA_STREFA
                                                                  ? " (strefa z fokusem: puszczony Alt)" : "");
    }
    do_powloki(z);
    return 1;
}

static int trzymany; /* the last key (no modifier) that went down in the window with the focus, 0: it went up */

/* Any of them may be down: a guest that never sees a key go up repeats it for ever (its programs repeat keys themselves). */
void klawisze_strefy(void)
{
    static const int mody[] = { KEY_LEFTCTRL, KEY_LEFTALT, KEY_RIGHTCTRL, KEY_RIGHTALT, KEY_LEFTSHIFT, KEY_RIGHTSHIFT };
    const struct pow *f = s.fokus >= 0 ? &s.p[s.fokus] : NULL;
    if (f == NULL || s.kl[f->kl].rola != K1_ROLA_STREFA)
        return;
    if (trzymany != 0)
        wyslij(f->kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, f->id, trzymany, 0, 0, 0, 0));
    for (size_t i = 0; i < sizeof mody / sizeof mody[0]; i++)
        wyslij(f->kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, f->id, mody[i], 0, 0, 0, 0));
    trzymany = 0;
}

void klawisze_koniec(void)
{
    struct k1_zdarzenie alt = { .typ = K1_ZD_KLAWISZ, .kod = KEY_LEFTALT, .wartosc = 0 };
    klawisze_strefy();
    s.mody = 0;
    if (s.przelaczanie)
        do_powloki(&alt);
    s.przelaczanie = 0;
}

/* A key to the window with the focus; 0.11.0 step 5: Ctrl+V to a zone — its text first (D5: A). */
static void do_fokusu(const struct k1_zdarzenie *z)
{
    struct pow *p = &s.p[s.fokus];
    trzymany = z->wartosc ? z->kod : z->kod == trzymany ? 0 : trzymany;
    if (z->wartosc == 1)
        schowek_gest(s.fokus); /* Ctrl+C, Ctrl+V of the user */
    if (z->kod == KEY_V && z->wartosc == 1 && (s.mody & K1_MOD_CTRL) && !(s.mody & K1_MOD_ALT) &&
        s.kl[p->kl].rola == K1_ROLA_STREFA)
        schowek_do_strefy(s.fokus);
    wyslij(p->kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, p->id, z->kod, z->wartosc, s.mody, 0, 0));
    if (z->wartosc == 1)
        pelny_gest(s.fokus), strefa_pliki_gest(s.fokus); /* 0.11.0 step 1: the user's gesture in that window */
}

static void strzalki(const struct k1_zdarzenie *z);

/* 0.28.0 (ADR 0101): no focused window and the shell's desktop layer asked for the keys (its welcome screen): 1. */
static int do_pulpitu(const struct k1_zdarzenie *z)
{
    for (int i = 0; i < MAKS_POW; i++)
        if (s.p[i].uzyta && s.p[i].rodzaj == K1_POW_PULPIT && s.p[i].klawisze) {
            wyslij(s.p[i].kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, s.p[i].id, z->kod, z->wartosc, s.mody, 0, 0));
            return 1;
        }
    return 0;
}

static void klawisz(const struct k1_zdarzenie *z)
{
    int bit = 0, i;
    if (sen_ekran_klawisz(z)) /* 0.29.0 (ADR 0109): the sleep key is K1's, on the password screen too */
        return;
    if (zab_ctrl_alt_del(z)) /* 0.13.0 step 6 (ADR 0061): never to a window — the shell's security screen */
        return;
    switch (z->kod) {
    case KEY_LEFTSHIFT:
    case KEY_RIGHTSHIFT:
        bit = K1_MOD_SHIFT;
        break;
    case KEY_LEFTCTRL:
    case KEY_RIGHTCTRL:
        bit = K1_MOD_CTRL;
        break;
    case KEY_LEFTALT:
        bit = K1_MOD_ALT;
        break;
    case KEY_RIGHTALT:
        bit = K1_MOD_ALTGR;
        break;
    default:
        break;
    }
    if (bit && logowanie() < 0 && !kurtyna_zablokowane() && zabezpieczenia() < 0 && przelaczanie(z)) /* Alt let go: the shell shows the window picked */
        return;
    if (bit) {
        s.mody = z->wartosc ? (s.mody | bit) : (s.mody & ~bit);
        if (s.przelaczanie) /* Shift while switching: the shell reads it from Tab's message, the zone never sees it */
            return;
        /* K1's applications read the modifiers from each key's message (c). A zone's guest has a keyboard of its own:
         * it must see Shift, Ctrl and Alt go down and up, or nothing typed there is a capital, ":" or Ctrl+C. */
        if (logowanie() < 0 && !kurtyna_zablokowane() && zabezpieczenia() < 0 && s.fokus >= 0 && s.kl[s.p[s.fokus].kl].rola == K1_ROLA_STREFA)
            wyslij(s.p[s.fokus].kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, s.p[s.fokus].id, z->kod, z->wartosc, s.mody, 0, 0));
        return;
    }
    /* The password screen takes every key: nothing else is on screen while it runs. */
    if ((i = logowanie()) >= 0) {
        int j;
        for (j = 0; j < MAKS_POW; j++)
            if (s.p[j].uzyta && s.p[j].kl == i) {
                wyslij(i, k1_komunikat_nowy(K1_KOM_KLAWISZ, s.p[j].id, z->kod, z->wartosc, s.mody, 0, 0));
                break;
            }
        return;
    }
    if (kurtyna_zablokowane()) /* 0.29.0: locked, and the password screen is not here yet: nobody gets it */
        return;
    if (zab_klawisz(z)) /* 0.13.0 step 6: the security screen takes every key, as the password screen does */
        return;
    /* 0.12.0 step 2: the volume keys are the shell's (gui changes the volume of K1, ekran shows the pill) — never the
     * focused window's, a zone's neither; the microphone's key (X230) too: no effect while K1 has no microphone (D1). */
    if (z->kod == KEY_VOLUMEUP || z->kod == KEY_VOLUMEDOWN || z->kod == KEY_MUTE || z->kod == KEY_MICMUTE) {
        do_powloki(z);
        return;
    }
    if (jasnosc_klawisz(z)) /* 0.23.0: the brightness keys are ekran's own (the backlight is ekran's) */
        return;
    if (z->kod == KEY_LEFTMETA || z->kod == KEY_RIGHTMETA) {
        if (z->wartosc)
            pelny_koniec("klawisz Start"); /* 0.11.0 step 1: the Start menu, never under the full screen */
        do_powloki(z);
        return;
    }
    if (przelaczanie(z))
        return;
    if (s.fokus >= 0) {
        do_fokusu(z);
        return;
    }
    if (!do_pulpitu(z))
        strzalki(z);
}

/* The pointer moved: it stays on the screen, the surface under it hears about it. */
static void po_ruchu(void)
{
    s.x = s.x < 0 ? 0 : (s.x >= s.W ? s.W - 1 : s.x);
    s.y = s.y < 0 ? 0 : (s.y >= s.H ? s.H - 1 : s.y);
    s.zmiana = 1;
    ruch_wskaznika();
}

/* No focused window: the arrows move the pointer (keyboard-only fallback). */
static void strzalki(const struct k1_zdarzenie *z)
{
    if (z->wartosc == 0)
        return;
    if (z->kod == KEY_LEFT)
        s.x -= KROK_STRZALEK;
    else if (z->kod == KEY_RIGHT)
        s.x += KROK_STRZALEK;
    else if (z->kod == KEY_UP)
        s.y -= KROK_STRZALEK;
    else if (z->kod == KEY_DOWN)
        s.y += KROK_STRZALEK;
    else
        return;
    po_ruchu();
}

/* The wheel or two fingers on a touchpad (0.10.0 step 4): to the surface under the pointer — any window, not only the
 * focused one, as in other systems; while a button is held, to the one holding the pointer. Never to a zone through
 * K1's frame of its window. The direction is already K1's (wejscie: the touchpad's natural one, D8). */
static void przewin(const struct k1_zdarzenie *z)
{
    int ramka = 0, cel = s.chwyt >= 0 ? s.chwyt : pod_kursorem(&ramka);
    int kierunek = z->kod == K1_ZD_TOUCHPAD ? gladzik_kierunek() : 1;
    struct pow *p;
    gladzik_stop();
    if (cel < 0 || ramka != 0)
        return;
    p = &s.p[cel];
    s.przewiniecia++;
    gladzik_przewija(z->kod == K1_ZD_TOUCHPAD ? cel : -1); /* 0.30.0: this one, when the fingers let go */
    wyslij(p->kl, k1_komunikat_nowy(K1_KOM_PRZEWIN, p->id, s.x - p->x, s.y - p->y, z->dx * kierunek, z->dy * kierunek, z->kod));
}

void zastosuj(const struct k1_zdarzenie *z)
{
    switch (z->typ) {
    case K1_ZD_RUCH: {
        float k = z->kod == K1_ZD_TOUCHPAD ? gladzik_predkosc() : predkosc_myszy(s.ust[K1_UST_MYSZ]);
        int32_t dx, dy;
        s.ruchy++;
        s.rx += (float)z->dx * k;
        s.ry += (float)z->dy * k;
        dx = (int32_t)s.rx;
        dy = (int32_t)s.ry;
        s.rx -= (float)dx;
        s.ry -= (float)dy;
        s.x += dx;
        s.y += dy;
        po_ruchu();
        break;
    }
    case K1_ZD_POLOZENIE: /* 0.30.2: a virtual machine's tablet — its pointer is where the one outside is, at any speed set */
        s.ruchy++;
        s.rx = s.ry = 0;
        s.x = (z->dx * (s.W - 1) + K1_ZD_POLOZENIE_MAX / 2) / K1_ZD_POLOZENIE_MAX;
        s.y = (z->dy * (s.H - 1) + K1_ZD_POLOZENIE_MAX / 2) / K1_ZD_POLOZENIE_MAX;
        po_ruchu();
        break;
    case K1_ZD_KLAWISZ:
        s.klawisze++;
        if (z->wartosc == 1)
            gladzik_stop();
        klawisz(z);
        break;
    case K1_ZD_PRZEWIJANIE:
        przewin(z);
        break;
    case K1_ZD_PALCE: /* 0.30.0 (ADR 0115): the touchpad's fingers — gladzik.c */
        gladzik_palce(z);
        break;
    case K1_ZD_SZCZYPANIE:
        gladzik_szczypanie(z);
        break;
    case K1_ZD_GEST:
        gladzik_gest(z);
        break;
    case K1_ZD_PRZYCISK:
        if (z->dx == K1_ZD_STUKNIECIE && !gladzik_klika())
            break;
        gladzik_stop();
        s.ruchy++;
        if (z->kod == BTN_LEFT)
            przycisk(K1_PRZYCISK_LEWY, z->wartosc != 0);
        else if (z->kod == BTN_RIGHT)
            przycisk(K1_PRZYCISK_PRAWY, z->wartosc != 0);
        else if (z->kod == BTN_MIDDLE)
            przycisk(K1_PRZYCISK_SRODKOWY, z->wartosc != 0);
        break;
    default:
        break;
    }
}

/* Reads pending messages of client `kl`; returns 0 when its channel is closed. */
