/* K1 ekran — the only process with access to the display (DRM/KMS) and the window compositor.
 *
 * SPEC §7: sets the display mode, composes buffers, does page flips. Since (ADR 0008) it
 * composes the wallpaper, the windows of the applications and the panels of the shell (`gui`),
 * each drawn by its client into a sealed memfd (premultiplied ARGB), plus window shadows and the
 * mouse cursor. It routes input: pointer events to the surface under the cursor (implicit grab
 * while a button is held), keys to the focused window, the Super key to the shell. Policy that
 * touches other clients (activating/minimising someone else's window, settings) is accepted only
 * from the client whose role allows it — the role and UID come from the supervisor, and the UID of
 * every packet is checked (SO_PASSCRED). ekran never sees pixels it did not get, never parses
 * anything but fixed 16/32-byte messages, and keeps its own copy of the scene (clients cannot
 * change what is on screen without a commit).
 *
 * (ADR 0007): own UID, no capabilities, seccomp (ioctl only of the DRM type), Landlock without
 * any path; fd 3 = control channel from the supervisor, fd 4 = the card (DRM master).
 * Documentation: docs/komponenty/ekran.md. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ekran.h"
#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"
#include "k1_znaki_rys.h"

#define FD_KARTA 4
#define POWITANIE_S 2.0 /* a new client waits for the saved settings at most this long (powitaj_nowych) */

struct stan s;

/* 0.10.9 step 2 (S3): nadzorca confirms a new version (A/B) only once ekran saw its picture on the screen — a completed
 * page flip (the display engine runs our frames), or the mode set for simpledrm (no flips). Once per start of ekran. */
void zglos_obraz(void)
{
    static int zgloszony;
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_EKRAN_OBRAZ, 0, 1, 0, 0, 0, 0);
    if (zgloszony)
        return;
    zgloszony = 1;
    if (k1_kanal_wyslij(FD_STEROWANIE, &k, sizeof k, -1) != 0)
        k1_log(TAG, "zgłoszenie obrazu do nadzorcy: %s", strerror(errno));
    else
        k1_log(TAG, "obraz na ekranie — zgłoszony nadzorcy");
}

/* 0.28.0 (ADR 0100): the language and the theme in force (the vault's or the user's) — nadzorca keeps them in grubenv. */
void zglos_jezyk(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_JEZYK, 0, s.ust[K1_UST_JEZYK], s.ust[K1_UST_MOTYW], 0, 0, 0);
    if (k1_kanal_wyslij(FD_STEROWANIE, &k, sizeof k, -1) != 0)
        k1_log(TAG, "zgłoszenie języka do nadzorcy: %s", strerror(errno));
}

/* 0.20.11 (ADR 0088): the screen's refresh for WITAJ e (a zone's display runs at it), within the message's range. */
static int32_t odswiezanie(void)
{
    return s.tryb.vrefresh <= K1_HZ_MAKS ? (int32_t)s.tryb.vrefresh : 0;
}

/* 0.31.0 (ADR 0123): the file of spare characters from nadzorca — ours for the frames of windows, then every client's that
 * draws with przybornik. A client whose channel is full (it has just been made) goes without: '?' for such a character. */
static int znaki = -1;

static void znaki_od_nadzorcy(int fd)
{
    if (k1_znaki_z_fd(fd) != 0) {
        k1_log(TAG, "zapasowe znaki: plik nie do użycia");
        close(fd);
        return;
    }
    if (znaki >= 0)
        close(znaki);
    znaki = fd;
}

static void znaki_daj(int kl)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_ZNAKI, 0, 0, 0, 0, 0, 0);
    int rola = s.kl[kl].rola;
    if (znaki < 0 || (rola != K1_ROLA_APLIKACJA && rola != K1_ROLA_POWLOKA && rola != K1_ROLA_LOGOWANIE))
        return;
    if (k1_kanal_wyslij(s.kl[kl].fd, &k, sizeof k, znaki) != 0)
        k1_log(TAG, "zapasowe znaki dla klienta: %s", strerror(errno));
}

void witaj(int kl)
{
    wyslij(kl, k1_komunikat_nowy(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_EKRANU, s.ust[K1_UST_SKALA_EKRANU], 0, 0, 0));
    wyslij(kl, k1_komunikat_nowy(K1_KOM_WITAJ, 0, s.W, s.H, s.kl[kl].rola, s.kl[kl].apl,
                                 s.kl[kl].rola == K1_ROLA_STREFA ? klatki_stref_hz(odswiezanie()) : odswiezanie()));
}

/* 0.25.12: the refresh rates of the resolution in force — Ustawienia → Ekran shows them to choose from */
static void odswiezania_daj(int kl)
{
    int32_t hz[K1_ODSW_MAKS];
    int n = tryb_odswiezania(hz);
    if (s.kl[kl].rola != K1_ROLA_APLIKACJA || s.kl[kl].apl != K1_APL_USTAWIENIA)
        return;
    for (int i = 0; i < n; i++)
        wyslij(kl, k1_komunikat_nowy(K1_KOM_ODSWIEZANIE, (uint32_t)i + 1, hz[i], n, 0, 0, 0));
}

static int zdarzenie_sterowania(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_SEN) { /* 0.29.0 (ADR 0109): the computer goes to sleep / woke up */
        sen_ekran(k->a, k->b);
        return 1;
    }
    if (k->typ == K1_KOM_BLOKADA) { /* 0.29.0: the session locked over its windows */
        kurtyna_blokada(k->a);
        return 1;
    }
    if (k->typ == K1_KOM_SKARB_STAN) { /* 0.21.5 (#21): the vault opened after the password — we stay */
        if (k->a != K1_SKARB_ZABLOKOWANY)
            ustawienia_odblokowane();
        return 1;
    }
    if (k->typ == K1_KOM_WYLACZANIE) { /* 0.10.7 step 6: K1 powers off */
        wylaczanie_start(k->a);
        schowek_wyczysc(); /* 0.11.0 step 5: the clipboard never outlives K1 */
        return 1;
    }
    if (k->typ == K1_KOM_STREFY_STAN || k->typ == K1_KOM_STREFA_NAZWA || k->typ == K1_KOM_STREFY_GRAFIKA) {
        strefy_sesje(k); /* the sessions (0.10.0 step 5) */
        return 1;
    }
    if (k->typ == K1_KOM_JEZYK) { /* 0.28.0 (ADR 0100): what grubenv says */
        jezyk_od_nadzorcy(k->a, k->b);
        return 1;
    }
    if (k->typ == K1_KOM_KLATKI_STREF) { /* 0.25.12 (ADR 0096): the plan of power */
        klatki_stref_limit(k->a);
        return 1;
    }
    return 0;
}

/* A new client: the screen's size and scale, the settings, for the shell the windows that are already open. */
static void powitaj(int kl)
{
    int i;
    s.kl[kl].niepowitany = 0;
    znaki_daj(kl);
    witaj(kl);
    if (s.kl[kl].rola == K1_ROLA_STREFA)
        rozmiar_sesji(kl); /* 0.30.0: its first surface in the size its session had */
    if (s.kl[kl].rola == K1_ROLA_APLIKACJA && s.kl[kl].apl == K1_APL_USTAWIENIA) /* the modes to choose from */
        for (i = 0; i < s.n_trybow; i++)
            wyslij(kl, k1_komunikat_nowy(K1_KOM_TRYB, (uint32_t)i + 1, s.tryby[i].hdisplay, s.tryby[i].vdisplay,
                                         (int32_t)s.tryby[i].vrefresh, i + 1 == s.tryb_zalecany, 0));
    odswiezania_daj(kl);
    for (i = 1; i <= K1_UST_MAKS; i++)
        wyslij(kl, k1_komunikat_nowy(K1_KOM_USTAWIENIE, 0, i, s.ust[i], 0, 0, 0));
    opis_klienci(); /* 0.10.2 step 2: a test client switches the description on (after its settings: no doubles) */
    for (i = 0; i < MAKS_POW && s.kl[kl].rola == K1_ROLA_POWLOKA; i++) /* a restarted shell */
        if (s.p[i].uzyta && s.p[i].okno != 0 && s.p[i].polowa >= 0) {
            zglos_okno(&s.p[i], K1_OKNO_NOWE);
            zglos_okno(&s.p[i], s.p[i].zmin ? K1_OKNO_ZMINIMALIZOWANE
                                            : (i == s.fokus ? K1_OKNO_AKTYWNE : K1_OKNO_NIEAKTYWNE));
        }
}

/* ADR 0098: a new client is greeted once the screen's size is settled — the saved settings are here and their mode is
 * set. Greeted before, the desktop after the password drew itself in the old resolution first, and what it had on the
 * way was refused ("larger than the screen"). A vault that does not answer holds nobody longer than POWITANIE_S. The
 * time (ms) to the next look, -1: nobody waits. */
static int powitaj_nowych(void)
{
    int ustalony = !s.nowy_tryb && !ustawienia_czeka(), ms = -1;
    double t = k1_teraz();
    for (int i = 0; i < MAKS_KLIENTOW; i++) {
        if (s.kl[i].fd < 0 || !s.kl[i].niepowitany)
            continue;
        if (ustalony || t - s.kl[i].od >= POWITANIE_S)
            powitaj(i);
        else
            ms = (int)(POWITANIE_S * 1000.0) + 1;
    }
    return ms;
}

/* Control channel from the supervisor: new clients. Returns 0 when it is closed. */
static int odbierz_sterowanie(void)
{
    struct k1_komunikat k;
    int fd = -1, i, wejsc = 0, wolny = -1;
    /* Only the supervisor (root) holds the other end; check it anyway, and every field. */
    enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_STEROWANIE, 0, K1_KIER_STEROWANIE, &k, &fd);

    if (w == K1_ODB_PUSTO)
        return 1;
    if (w == K1_ODB_KONIEC)
        return 0;
    if (w != K1_ODB_JEST) {
        k1_log(TAG, "odrzucono komunikat sterujący");
        return 1;
    }
    if (k.typ == K1_KOM_PODSWIETLENIE) { /* 0.23.0 (ADR 0092): the backlight's file, ours from now on */
        jasnosc_podswietlenie(&k, fd);
        return 1;
    }
    if (k.typ == K1_KOM_ZNAKI) {
        znaki_od_nadzorcy(fd);
        return 1;
    }
    if (zdarzenie_sterowania(&k))
        return 1;
    if (k.typ != K1_KOM_KLIENT) {
        if (fd >= 0)
            close(fd);
        k1_log(TAG, "odrzucono komunikat sterujący");
        return 1;
    }
    for (i = 0; i < MAKS_KLIENTOW; i++) {
        if (s.kl[i].fd < 0 && wolny < 0)
            wolny = i;
        if (s.kl[i].fd >= 0 && s.kl[i].rola == K1_ROLA_WEJSCIE)
            wejsc++;
    }
    if (k.a == K1_ROLA_POWLOKA && (i = powloka()) >= 0) {
        k1_log(TAG, "nowa powłoka zastępuje poprzednią");
        rozlacz(i);
        if (wolny < 0)
            wolny = i;
    }
    if (wolny < 0 || (k.a == K1_ROLA_WEJSCIE && wejsc >= 4) || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        k1_log(TAG, "za dużo klientów — odrzucono");
        close(fd);
        return 1;
    }
    memset(&s.kl[wolny], 0, sizeof s.kl[wolny]);
    s.kl[wolny].fd = fd;
    s.kl[wolny].uid = (uid_t)k.c;
    s.kl[wolny].rola = k.a;
    s.kl[wolny].apl = k.b;
    s.kl[wolny].od = k1_teraz();
    s.kl[wolny].pamieta = k.a == K1_ROLA_STREFA && strefa_pamieta(k.b); /* as it started: a change waits for the next */
    if (k.a == K1_ROLA_WEJSCIE) {
        k1_log(TAG, "nowe źródło wejścia (uid %d)", (int)k.c);
        return 1;
    }
    k1_log(TAG, "klient %s połączony (uid %d)", nazwa_roli(&s.kl[wolny]), (int)k.c);
    s.kl[wolny].niepowitany = 1; /* powitaj_nowych, in the same pass unless the size is still to change */
    return 1;
}


/* Wallpaper and scene in the current size; the scene is our own copy of what is on screen. */
static int przygotuj_tlo(void)
{
    uint32_t *tlo = malloc((size_t)s.W * (size_t)s.H * sizeof(uint32_t)),
             *scena = malloc((size_t)s.W * (size_t)s.H * sizeof(uint32_t));
    if (tlo == NULL || scena == NULL) {
        free(tlo);
        free(scena);
        return -1;
    }
    free(s.tlo.px);
    free(s.scena.px);
    s.tlo.px = tlo;
    s.scena.px = scena;
    s.tlo.szer = s.tlo.krok = s.scena.szer = s.scena.krok = (uint32_t)s.W;
    s.tlo.wys = s.scena.wys = (uint32_t)s.H;
    rysuj_tlo(s.ust[K1_UST_TAPETA]);
    memcpy(s.scena.px, s.tlo.px, (size_t)s.W * (size_t)s.H * sizeof(uint32_t));
    return 0;
}

/* K1_UST_ROZDZIELCZOSC from Ustawienia: new mode, new wallpaper, windows kept on screen, every
 * client gets WITAJ with the new size (the shell lays its panels out anew). */
static void przestaw_tryb(void)
{
    int nr = s.nowy_tryb, i, stary = s.tryb_nr;
    double t0 = k1_teraz();
    s.nowy_tryb = 0;
    warstwa_wylacz(); /* 0.10.11 step 2: no layer over a mode set */
    ramki_po_flipie();
    if (zmien_tryb(nr) != 0) {
        k1_log(TAG, "nie udało się przełączyć na tryb %d — zostaje poprzedni", nr);
        ustawienie(K1_UST_ROZDZIELCZOSC, stary);
        return;
    }
    s.W = (int32_t)s.tryb.hdisplay;
    s.H = (int32_t)s.tryb.vdisplay;
    if (przygotuj_tlo() != 0)
        k1_koniec(TAG, "brak pamięci na tło %dx%d", (int)s.W, (int)s.H);
    kurtyna_nowy_rozmiar();
    animacje_koniec();
    s.x = s.x >= s.W ? s.W - 1 : s.x;
    s.y = s.y >= s.H ? s.H - 1 : s.y;
    for (i = 0; i < MAKS_POW; i++) {
        struct pow *p = &s.p[i];
        if (!p->uzyta || p->rodzaj != K1_POW_OKNO)
            continue;
        p->x = p->x > s.W - na_ekran(80) ? (s.W - p->w > 0 ? s.W - p->w : 0) : p->x;
        p->y = p->y > s.H - na_ekran(48) ? (s.H - p->h > na_ekran(K1_PASEK_GORNY) ? s.H - p->h : na_ekran(K1_PASEK_GORNY))
                                         : p->y;
    }
    s.nowe.n = s.buf[0].brud.n = s.buf[1].brud.n = 0;
    s.buf[0].ma_kursor = s.buf[1].ma_kursor = 0;
    uszkodz(0, 0, s.W, s.H);
    k1_log(TAG, "tryb %ux%u @ %u Hz (zmiana: %.1f s)", s.tryb.hdisplay, s.tryb.vdisplay, s.tryb.vrefresh, k1_teraz() - t0);
    skala_automat(); /* 0.21.0 step 8: another mode, maybe another automatic scale and another one that fits */
    for (i = 0; i < MAKS_KLIENTOW; i++)
        if (s.kl[i].fd >= 0 && s.kl[i].rola != K1_ROLA_WEJSCIE)
            wyslij(i, k1_komunikat_nowy(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_AUTO, s.ust[K1_UST_SKALA_AUTO], 0, 0, 0));
    skala_przestaw(0);
    for (i = 0; i < MAKS_KLIENTOW; i++)
        if (s.kl[i].fd >= 0 && s.kl[i].rola != K1_ROLA_WEJSCIE) {
            witaj(i);
            odswiezania_daj(i);
        }
    ustawienie(K1_UST_ROZDZIELCZOSC, s.tryb_nr);
}

/* The card, the mode, the saved settings, the wallpaper and the first frame on screen. */
static void start(void)
{
    struct drm_get_cap cap;
    double t0;
    int i;
    uint32_t y;

    for (i = 0; i < MAKS_KLIENTOW; i++)
        s.kl[i].fd = -1;
    s.pod = s.chwyt = s.ciagniete = s.fokus = s.strefa_okno = -1;
    s.ust[K1_UST_MOTYW] = 0;
    s.ust[K1_UST_SEKUNDY] = 0;
    s.ust[K1_UST_MYSZ] = 2;
    s.ust[K1_UST_GLADZIK] = K1_GLADZIK_DOMYSLNY;
    s.ust[K1_UST_SKALA_EKRANU] = 100; /* 0.21.0 (ADR 0089): skala.c — skala_start after the saved settings */
    for (i = 1; i <= K1_TYPY_MAKS; i++) /* the default application of every file type (ADR 0030) */
        s.ust[K1_UST_OTWIERANIE + i - 1] = k1_dok_domyslna(i);
    for (i = 1; i <= K1_STREFY_MAKS; i++) /* the zones of the release; the shell adds what the Sklep installed */
        if (k1_strefa_z_plikami(i) && !k1_strefa_ze_sklepu(i))
            s.ust[K1_UST_PROGRAMY] |= 1 << (i - 1);
    if (fcntl(FD_STEROWANIE, F_SETFL, O_NONBLOCK) < 0 || fcntl(FD_KARTA, F_GETFD) < 0)
        k1_koniec(TAG, "brak kanału sterującego (fd %d) albo karty graficznej (fd %d)", FD_STEROWANIE, FD_KARTA);
    s.fd = FD_KARTA;
    memset(&cap, 0, sizeof cap);
    cap.capability = DRM_CAP_DUMB_BUFFER;
    if (drm(s.fd, DRM_IOCTL_GET_CAP, &cap) < 0 || cap.value == 0)
        k1_koniec(TAG, "sterownik nie obsługuje buforów „dumb”");
    sprawdz_sterownik();
    wybierz_wyjscie();
    s.W = (int32_t)s.tryb.hdisplay;
    s.H = (int32_t)s.tryb.vdisplay;
    skala_automat();

    s.ust[K1_UST_ROZDZIELCZOSC] = s.tryb_nr;
    k1_log(TAG, "tryby do wyboru: %d", s.n_trybow);

    ustawienia_wczytaj(); /* Saved wallpaper, theme, pointer speed (before the first frame) */
    zdjecie_wczytaj();    /* 0.8.0: the wallpaper photo, if there is one */
    skala_start();        /* 0.21.0 step 8: the saved choice or the automat */
    t0 = k1_teraz();
    if (przygotuj_tlo() != 0)
        k1_koniec(TAG, "brak pamięci na tło");
    kurtyna_start(); /* 0.29.0 (ADR 0110): the vault waits for its password — the picture comes out of the dark */
    kursor_przygotuj(); /* also the grips of a zone's frame (0.10.5 step 4); 0.21.0 step 6: at the scale */
    for (i = 0; i < 2; i++) {
        if (utworz_bufor(&s.buf[i], s.tryb.hdisplay, s.tryb.vdisplay) != 0)
            k1_koniec(TAG, "nie można utworzyć bufora obrazu");
        for (y = 0; y < s.tlo.wys && !kurtyna_rysuje(); y++) /* else black, as the buffer comes */
            memcpy(s.buf[i].obraz.px + (size_t)y * s.buf[i].obraz.krok, s.tlo.px + (size_t)y * s.tlo.krok,
                   (size_t)s.tlo.szer * sizeof(uint32_t));
    }
    s.x = s.W * 3 / 4;
    s.y = s.H / 2;
    if (!kurtyna_rysuje())
        zapisz_klatke(&s.buf[0], NULL, NULL);

    if (pokaz_tryb(s.buf[0].fb, s.tryb_nr) != 0)
        k1_koniec(TAG, "karta nie pokazuje żadnego trybu %ux%u", s.tryb.hdisplay, s.tryb.vdisplay);
    s.przedni = 0;
    k1_log(TAG, "tryb %ux%u @ %u Hz", s.tryb.hdisplay, s.tryb.vdisplay, s.tryb.vrefresh);
    k1_log(TAG, "pierwsza klatka: %s (%.1f s)", kurtyna_rysuje() ? "ciemność przed ekranem hasła" : "tapeta", k1_teraz() - t0);
    strefa_bufory_start(); /* 0.10.11 step 2 (ADR 0051): zones' windows from buffers of the card, the layer */
    warstwa_start();
    if (s.brak_flip)
        zglos_obraz(); /* simpledrm: no flip will come, the mode set is the proof */
    ustawienia_po_starcie();
    kurtyna_po_starcie();
}

/* Rate-limited status line (never key codes): used by the tests as evidence. */
static double kursor_t_log;
static int32_t kursor_ost_x = -1, kursor_ost_y = -1;
static int kursor_ost_w = -1;
static unsigned long kursor_ost_odrzucone, kursor_ost_przewiniecia;

static int kursor_zmieniony(void)
{
    return s.x != kursor_ost_x || s.y != kursor_ost_y || s.wcisniety != kursor_ost_w ||
           s.odrzucone != kursor_ost_odrzucone || s.przewiniecia != kursor_ost_przewiniecia;
}

static int kursor_log_czas_ms(void)
{
    double zostalo;
    if (s.flip_w_toku || s.zmiana || !kursor_zmieniony())
        return -1;
    zostalo = kursor_t_log + 0.5 - k1_teraz();
    return zostalo > 0 ? (int)(zostalo * 1000.0) + 1 : 0;
}

static void loguj_kursor(void)
{
    double t = k1_teraz();
    /* also when only the count of rejected input changed: the tests read it here (test-m1, "odrzucone 5)") — a valid
     * event among rejected ones may not move the cursor in time (0.8.1: CI run 44 missed the line) */
    if (t - kursor_t_log >= 0.5 && kursor_zmieniony() && !s.flip_w_toku && !s.zmiana) {
        k1_log(TAG, "kursor %d,%d przycisk %s (zdarzenia: klawiatura %lu, mysz %lu, przewijanie %lu, odrzucone %lu)",
               (int)s.x, (int)s.y, s.wcisniety ? "wciśnięty" : "puszczony", s.klawisze, s.ruchy, s.przewiniecia,
               s.odrzucone);
        kursor_ost_x = s.x;
        kursor_ost_y = s.y;
        kursor_ost_w = s.wcisniety;
        kursor_ost_odrzucone = s.odrzucone;
        kursor_ost_przewiniecia = s.przewiniecia;
        kursor_t_log = t;
    }
}

static void skroc(int *czekaj, int ms)
{
    if (ms >= 0 && (*czekaj < 0 || ms < *czekaj))
        *czekaj = ms;
}

static int powitanie_ms = -1; /* a new client waits for its greeting: the next look at the latest */

static int czas_czekania(void)
{
    int czekaj = powitanie_ms;
    if (s.nowy_tryb && !s.flip_w_toku && !sen_ekran_zgaszony())
        return 0; /* the saved resolution after the first frame: at once, not on the first client's message */
    /* Without page flip (simpledrm, ThinkPad X230) nothing paces us: at most 60 frames a second,
     * otherwise every mouse event (125–1000 a second) would compose a frame. */
    if (s.zmiana && s.brak_flip) {
        double zostalo = s.ost_klatka + 1.0 / 60.0 - k1_teraz();
        skroc(&czekaj, zostalo > 0 ? (int)(zostalo * 1000.0) + 1 : 0);
    }
    skroc(&czekaj, sen_ekran_czas_ms());   /* 0.29.8: the picture after sleep has not come */
    skroc(&czekaj, kurtyna_czas_ms());     /* 0.29.0: the password screen comes or goes, the picture darkens */
    skroc(&czekaj, animacje_czas_ms());    /* 0.30.0: a window comes or goes */
    skroc(&czekaj, gladzik_czas_ms());     /* 0.30.0: scrolling runs on after the fingers let go */
    skroc(&czekaj, wylaczanie_czas_ms());  /* 0.10.7 step 6: the dots of the screen "Wyłączanie" move */
    skroc(&czekaj, pelny_czas_ms());       /* 0.11.0 step 1: the pill over the full screen goes */
    skroc(&czekaj, schowek_czas_ms());     /* step 5: "Wklejono z: …" on a zone's frame goes */
    skroc(&czekaj, glosnosc_czas_ms());    /* 0.12.0 step 2: the pill of the volume goes */
    skroc(&czekaj, klatki_stref_czas_ms()); /* 0.25.12: a zone's window covered for a while — or seen again */
    skroc(&czekaj, strefa_pliki_czas_ms()); /* 0.28.5: "Zapisano w Plikach" on a zone's bar goes */
    skroc(&czekaj, strefy_kolor_czas_ms()); /* 0.20.0 (ADR 0086): a zone's bar samples or changes its colour */
    skroc(&czekaj, kursor_log_czas_ms());
    skroc(&czekaj, pomiar_czas_ms());
    return czekaj;
}

int main(void)
{
    struct pollfd pfd[3 + MAKS_KLIENTOW];
    int i;

    k1_klatka_w_usludze(TAG);
    start();
    for (;;) {
        pfd[0].fd = s.fd;
        pfd[0].events = POLLIN;
        pfd[1].fd = FD_STEROWANIE;
        pfd[1].events = POLLIN;
        for (i = 0; i < MAKS_KLIENTOW; i++) {
            pfd[2 + i].fd = s.kl[i].fd;
            pfd[2 + i].events = POLLIN | (s.kl[i].zal.n > 0 ? POLLOUT : 0);
        }
        pfd[2 + MAKS_KLIENTOW].fd = ustawienia_fd();
        pfd[2 + MAKS_KLIENTOW].events = POLLIN;
        if (poll(pfd, 3 + MAKS_KLIENTOW, czas_czekania()) < 0 && errno != EINTR)
            k1_koniec(TAG, "poll: %s", strerror(errno));
        if (pfd[2 + MAKS_KLIENTOW].fd >= 0 && pfd[2 + MAKS_KLIENTOW].revents)
            ustawienia_odbierz();
        if (pfd[0].revents & POLLIN)
            odbierz_drm();
        if ((pfd[1].revents & (POLLIN | POLLHUP | POLLERR)) && !odbierz_sterowanie())
            k1_koniec(TAG, "nadzorca zamknął kanał sterujący");
        for (i = 0; i < MAKS_KLIENTOW; i++)
            if (s.kl[i].fd >= 0 && pfd[2 + i].fd == s.kl[i].fd && (pfd[2 + i].revents & POLLOUT))
                wyslij_zalegle(i);
        for (i = 0; i < MAKS_KLIENTOW; i++)
            if (s.kl[i].fd >= 0 && pfd[2 + i].fd == s.kl[i].fd && (pfd[2 + i].revents & (POLLIN | POLLHUP | POLLERR)) &&
                !odbierz_klienta(i)) {
                if (s.kl[i].rola == K1_ROLA_WEJSCIE)
                    k1_log(TAG, "źródło wejścia zamknięte");
                rozlacz(i);
            }
        if (s.nowy_tryb && !s.flip_w_toku && !sen_ekran_zgaszony())
            przestaw_tryb();
        powitanie_ms = powitaj_nowych();
        rozmiar_sprawdz(); /* 0.10.5 step 4: a new work area — maximized zone windows follow it */
        sen_ekran_krok();
        gladzik_krok();
        if (s.zmiana && !s.flip_w_toku && !sen_ekran_zgaszony() && (!s.brak_flip || k1_teraz() - s.ost_klatka >= 1.0 / 60.0)) {
            s.zmiana = 0;
            s.ost_klatka = k1_teraz();
            sen_ekran_klatka();
            pokaz();
        }
        loguj_kursor();
        loguj_zalegle();
        pomiar_loguj();
    }
}
