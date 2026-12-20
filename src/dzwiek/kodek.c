/* K1 dzwiek — the codec's sleep (0.18.1). While nothing plays and nobody hears the microphone, the service closes the
 * card's PCM nodes (playback and recording; the controls stay open — their events, the jacks): with no PCM open the kernel
 * puts the HDA codec to sleep (runtime PM, SND_HDA_POWER_SAVE_DEFAULT = 1 s) and, when it wakes, sets it up again from the
 * start, with what is in the jacks then — as every Linux system with a sound server does. On the ASUS ROG Zephyrus G14
 * 2022 (Realtek ALC289) the kernel powers the outputs up only there (sound/hda/codecs/realtek/alc269.c, alc225_init: the
 * headphone path only when the jack is full at that moment): with the nodes always open, as until 0.18.0, its speakers
 * were silent and its headphones never came on unless they were in the jack at the start. A new stream or listener: the
 * service asks nadzorca for the nodes again (DZWIEK_OBUDZ on fd 3); a jack changes while the nodes are open: they are
 * closed, and asked for again KODEK_PO_GNIEZDZIE_S later (the codec has slept by then — the kernel sets it up for the
 * headphones or the speakers). The log: what happens, never a sample.
 * 0.24.2 (the owner's Zephyrus G14: "czasem nie wystartuje z systemem dźwięk", and a YouTube film that once stopped):
 * the card's guard. A write the card refuses, parameters it does not take, a card that takes no period for
 * KODEK_STOI_S while a stream plays (a stuck DMA: no POLLOUT, no error) — the nodes are closed and asked for anew, the
 * streams wait (until 0.24.1 one such error was "no sound" until the next start, and a client's stream stood still:
 * a zone's guest got its transfers back never, and its film waited for the sound). KODEK_PROBY times a minute, then the
 * card failed (K1_DZW_KARTA_BLAD): the streams end — their clients play by their own clocks — and the nodes are asked
 * for every KODEK_BLAD_PONOW_S; when they come, the card is back (DZWIEK_STAN to all — a zone opens its stream again).
 * A stream that waits KODEK_CZEKA_S for the nodes: the same.
 * 0.25.6 (the owner's Zephyrus G14: "wciąż czasem dźwięk się nie inicjalizuje"): the codec's state from the kernel's
 * start is the one without the speakers, so the first wake after the service got the card must follow a real sleep.
 * Until then a sound that came within a second of the first close reopened the nodes before the codec slept (power_save
 * 1 s), and the speakers stayed silent for as long as sounds kept it awake. Now the first close (the silence at the start,
 * or the service's own close when a stream already waits) holds the next request back KODEK_PO_GNIEZDZIE_S. */
#include <string.h>

#include "dzwiek.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_teraz.h"

#define KODEK_PO_GNIEZDZIE_S 1.5 /* the kernel's power_save (1 s) and a margin: the codec sleeps before we ask again */
#define KODEK_PONOW_S 2.0        /* no nodes after a request: ask again */
#define KODEK_STOI_S 2.0         /* 0.24.2: a playing card that took no period for this long has stopped */
#define KODEK_CZEKA_S 6.0        /* 0.24.2: a stream waited this long for the nodes — it plays without the card */
#define KODEK_PROBY 3            /* 0.24.2: the card opened anew at most this many times a minute, then it failed */
#define KODEK_BLAD_PONOW_S 15.0  /* 0.24.2: a failed card: its nodes asked for again this often */

static double prosba_od = -1.0; /* when DZWIEK_OBUDZ went (no nodes came yet), else -1 */
static double nie_przed;        /* after a jack or a failure: no request before this time */
static int zamkniete;           /* we closed the nodes (the card is known, the codec may sleep) */
static double czeka_od = -1.0;  /* 0.24.2: since when a stream waits for the closed card, else -1 */
static double zagrala;          /* 0.24.2: when the card last took a period (or began to play) */
static int grala;               /* 0.24.2: karta_gra() at the last pass */
static double proby[KODEK_PROBY]; /* 0.24.2: when the card was opened anew, the last KODEK_PROBY times */
static int proba;
static int przespal;            /* 0.25.6: the codec had its first full sleep since the service got the card */

static int potrzebne(void)
{
    return klienci_strumienie() > 0 || mikrofon_slucha();
}

/* Whether the nodes are wanted: someone needs them, or the card failed and may come back. */
static int chce(void)
{
    return potrzebne() || stan_karty == K1_DZW_KARTA_BLAD;
}

static double ponow(void)
{
    return potrzebne() ? KODEK_PONOW_S : KODEK_BLAD_PONOW_S;
}

static void zamknij(const char *powod)
{
    double t = k1_teraz();
    karta_zamknij();
    nagr_odloz();
    zamkniete = 1;
    if (!przespal) { /* 0.25.6: the first sleep is a whole one — no request before the codec slept */
        przespal = 1;
        if (nie_przed < t + KODEK_PO_GNIEZDZIE_S)
            nie_przed = t + KODEK_PO_GNIEZDZIE_S;
    }
    k1_log(TAG, "karta zamknięta (%s): kodek może zasnąć", powod);
}

/* 0.24.2: the card failed now (`powod`): the nodes closed and asked for again a moment later; the streams wait. 0, or -1
 * after KODEK_PROBY times within a minute (then kodek_zawiodla). */
int kodek_awaria(const char *powod, double t)
{
    if (proby[proba] > 0 && t - proby[proba] < 60.0) {
        k1_log(TAG, "karta zawiodła %d razy w minucie (%s)", KODEK_PROBY, powod);
        return -1;
    }
    proby[proba] = t;
    proba = (proba + 1) % KODEK_PROBY;
    zamknij(powod);
    nie_przed = t + KODEK_PO_GNIEZDZIE_S;
    prosba_od = -1.0;
    return 0;
}

/* 0.24.2: the card cannot play: every stream ends (their clients play by their own clocks), the state says it, and
 * kodek_okresowe asks for the nodes every KODEK_BLAD_PONOW_S until they come back. */
void kodek_zawiodla(const char *powod, double t)
{
    k1_log(TAG, "karta przestała grać (%s): strumienie grają bez niej, karta wraca, gdy się da", powod);
    stan_karty = K1_DZW_KARTA_BLAD;
    klienci_zerwij();
    klienci_stan_wszystkim();
    if (karta_otwarta() || nagr_otwarta())
        zamknij("karta przestała grać");
    zamkniete = 1;
    nie_przed = t + KODEK_PO_GNIEZDZIE_S;
    prosba_od = -1.0;
    czeka_od = -1.0;
}

void kodek_zagrala(double t)
{
    zagrala = t;
}

/* 0.24.2: the guard — a playing card that stopped, a stream that waits too long for the nodes. 1: it acted. */
static int straznik(double t)
{
    int gra = karta_gra();
    if (gra && !grala)
        zagrala = t;
    grala = gra;
    if (gra && klienci_strumienie() > 0 && t - zagrala >= KODEK_STOI_S) {
        if (kodek_awaria("karta stoi", t) != 0)
            kodek_zawiodla("karta stoi", t);
        return 1;
    }
    if (!zamkniete || klienci_strumienie() == 0) {
        czeka_od = -1.0;
        return 0;
    }
    if (czeka_od < 0)
        czeka_od = t;
    else if (t - czeka_od >= KODEK_CZEKA_S) {
        kodek_zawiodla("karta nie wróciła", t);
        return 1;
    }
    return 0;
}

/* Every pass of the loop: close the nodes nobody needs, ask for them when someone does (or the card failed). */
void kodek_okresowe(double t)
{
    int otwarte = karta_otwarta() || nagr_otwarta();
    if (straznik(t))
        return;
    if (otwarte && !karta_gra() && nagr_fd() < 0 && !potrzebne()) {
        zamknij("cisza");
        return;
    }
    if (!zamkniete || otwarte || !chce() || t < nie_przed || (prosba_od >= 0 && t - prosba_od < ponow()))
        return;
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_OBUDZ, 0, 0, 0, 0, 0, 0);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0) {
        k1_log(TAG, "prośba o kartę nie poszła do nadzorcy");
        return;
    }
    if (prosba_od < 0) /* once per wait, not every 2 s (nor every 15 s of a failed card) */
        k1_log(TAG, "budzę kartę");
    prosba_od = t;
}

/* The playback node came (DZWIEK_KARTA ODTWARZANIE, the first or again): a stream waits — the card plays. */
void kodek_karta(double t)
{
    if (zamkniete)
        k1_log(TAG, "karta obudzona");
    zamkniete = 0;
    prosba_od = -1.0;
    czeka_od = -1.0;
    if (!przespal && klienci_strumienie() > 0) { /* 0.25.6: a stream already waits — the codec sleeps first */
        zamknij("pierwszy sen kodeka");
        return;
    }
    if (klienci_strumienie() > 0 && karta_obudz() != 0 && kodek_awaria("parametry po obudzeniu", t) != 0)
        kodek_zawiodla("parametry po obudzeniu", t);
}

/* The jacks changed (kontrolki_zdarzenia): the kernel sets the codec up for the new output only when it wakes — the
 * nodes are closed now and asked for again a moment later, if anyone still needs them. */
void kodek_gniazdo(double t)
{
    if (!karta_otwarta() && !nagr_otwarta())
        return; /* closed: the codec wakes by itself on the jack's event and is set up with it */
    zamknij("gniazdo");
    nie_przed = t + KODEK_PO_GNIEZDZIE_S;
    prosba_od = -1.0;
}

static int na_ms(int czas, double za)
{
    int ms = za <= 0 ? 0 : (int)(za * 1000.0) + 1;
    return czas < 0 || ms < czas ? ms : czas;
}

/* For poll: how long until kodek_okresowe has something to do (ms), or `czas` when sooner. */
int kodek_czas(int czas, double t)
{
    if (karta_gra() && klienci_strumienie() > 0)
        return na_ms(czas, zagrala + KODEK_STOI_S - t); /* 0.24.2: the guard looks at a playing card */
    if (!zamkniete || !chce())
        return czas;
    czas = na_ms(czas, prosba_od >= 0 ? prosba_od + ponow() - t : nie_przed - t);
    return czeka_od >= 0 && klienci_strumienie() > 0 ? na_ms(czas, czeka_od + KODEK_CZEKA_S - t) : czas;
}
