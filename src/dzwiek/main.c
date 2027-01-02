/* K1 dzwiek — the sound service (0.12.0 step 1, ADR 0054; T1–T4, T8).
 *
 * The only process with the sound card (as ekran with the screen): nadzorca opens the card's playback node and its controls
 * and hands them over on fd 3 (DZWIEK_KARTA), with every client's channel (DZWIEK_KLIENT: which row of K1_DZW_KLIENCI, its
 * UID). A client plays one stream: a ring of samples in a sealed memfd (DZWIEK_OTWORZ) and the number of new frames after
 * every write (DZWIEK_ZAPISANO). Every K1_DZW_OKRES frames the service copies what each stream has out of its ring, mixes
 * them, applies the volume of K1 and writes the period to the card. A steering client (gui) sets the volume and the mute
 * (DZWIEK_GLOSNOSC); every client hears the state (DZWIEK_STAN) and how much of its ring was played (DZWIEK_ODTWORZONO).
 * Nothing plays for K1_DZW_CISZA_S seconds: the card stops and frees its buffer (T8). Step 2: the output — the headphones
 * while something is in their jack (kontrolki.c; the kernel mutes the speakers itself), each output with a volume and a
 * mute of its own (D5: gui remembers them and gives them to every new service). Step 3: a zone's VMM is a client for
 * its guest (virtio-snd) — one per zone; each session has a volume and a mute of its own (DZWIEK_GLOSNOSC d), and the
 * steering clients hear which session plays (DZWIEK_SESJA: gui's list "Grają teraz", the speaker on its window's bar).
 * 0.12.3 step 1 (ADR 0055): the path in floats (k1_dzw_tor.c) — a ring of S16 or F32 (DZWIEK_OTWORZ a), the sum, the
 * volume, the limiter instead of clipping, the card's best format (karta.c: 24 bits when it takes them) with a dither.
 * Step 2: the system equalizer of each output on the sum, before the volume (korektor.c; DZWIEK_KOREKTOR from a steering
 * client, the same message back to them all as its state). Step 3: Kons Spatial Audio — the scene of each output after the equalizer
 * (przestrzen.c; DZWIEK_SCENA in the same way). 0.13.5 (ADR 0065): the microphone — the card's recording node
 * (nagrywanie.c) while someone hears it, its listeners (mikrofon.c: a ring of samples, or the level only). 0.30.0
 * (ADR 0118): the card follows the rate of Muzyka's track in the headphones (czestotliwosc_dobierz); a stream at another
 * rate than the card's is resampled (strumien.c).
 * Trust boundary: the clients are hostile (from step 3 a zone's VMM speaks for the guest): every message checked field by
 * field (k1_komunikat_sprawdz, sender UID), the frames counted by the service (k1_dzw_zapisano), the ring copied before
 * use. Sandbox: UID 111, no paths, seccomp: the base + the ALSA ioctls it uses (KLATKA_DZWIEK). The log: numbers and the
 * card's names only — never a sample. The clients, their streams and the mixing: klienci.c (0.13.5). Documentation:
 * docs/komponenty/dzwiek.md. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "dzwiek.h"
#include "k1_dzw_tor.h"
#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_teraz.h"

int stan_karty = K1_DZW_KARTA_SZUKA;
static struct k1_dzw_ogranicznik ogranicznik;
static struct k1_dzw_dither dither;
static unsigned long ograniczone, zle_probki;  /* periods the limiter lowered; F32 samples not finite or beyond ±1.0 */
static struct {
    double od;
    unsigned long ograniczone, zle_probki;
} minuta;                                       /* what the log said last (once a minute while it plays) */

/* A card from USB, just plugged in, that does not take the sound of K1: nadzorca hears it at once and gives the service the
 * computer's own card instead (dzwiek_karta.c) — K1 would be silent otherwise. 1: refused. */
static int odmowa(int wezel)
{
    static unsigned sprawdzone; /* the nodes come again after each sleep: once is enough */
    int gra = wezel == K1_DZW_WEZEL_ODTWARZANIE;
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_ODMOWA, 0, wezel, 0, 0, 0, 0);
    if (!kontrolki_usb(!gra) || (sprawdzone & 1u << wezel))
        return 0;
    sprawdzone |= 1u << wezel;
    if ((gra ? karta_pasuje() : nagr_pasuje()) == 0)
        return 0;
    k1_log(TAG, "karta z USB nie %s w 48 kHz%s — mówię nadzorcy", gra ? "gra" : "nagrywa", gra ? ", stereo" : "");
    return k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) == 0;
}

static void karta_od_nadzorcy(const struct k1_komunikat *m, int fd)
{
    switch (m->a) {
    case K1_DZW_WEZEL_KONTROLKI:
        kontrolki_przyjmij(fd);
        return;
    case K1_DZW_WEZEL_KONTROLKI_MIK:
        kontrolki_mikrofonu(fd);
        return;
    case K1_DZW_WEZEL_NAGRYWANIE: /* 0.13.5: the microphone */
        mikrofon_przyjmij(fd, m->b, m->c);
        odmowa(m->a);
        return;
    default:
        break;
    }
    if (karta_przyjmij(fd, m->b, m->c) == 0 && !odmowa(m->a)) {
        int byla = stan_karty == K1_DZW_KARTA_JEST;
        stan_karty = K1_DZW_KARTA_JEST;
        cisza_od = k1_teraz();
        kodek_karta(k1_teraz()); /* 0.18.1: again after the codec slept — a waiting stream plays */
        if (!byla)
            klienci_stan_wszystkim();
    }
}

static void od_nadzorcy(void)
{
    for (int i = 0; i < 16; i++) {
        struct k1_komunikat m;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_STEROWANIE, &m, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC)
            k1_koniec(TAG, "kanał od nadzorcy zamknięty");
        if (w != K1_ODB_JEST) {
            if (fd >= 0)
                close(fd);
            continue;
        }
        if (m.typ == K1_KOM_DZWIEK_KARTA && fd >= 0)
            karta_od_nadzorcy(&m, fd);
        else if (m.typ == K1_KOM_DZWIEK_KLIENT && fd >= 0)
            klienci_nowy(&m, fd);
        else if (m.typ == K1_KOM_DZWIEK_BEZ_KARTY && stan_karty == K1_DZW_KARTA_SZUKA) {
            k1_log(TAG, "komputer nie ma karty dźwiękowej");
            stan_karty = K1_DZW_KARTA_BRAK;
            klienci_stan_wszystkim();
        } else if (fd >= 0)
            close(fd);
    }
}

static int powod_hz; /* K1_DZW_HZ_*: why the card is below the rate of Muzyka's track */

/* 0.30.0 (ADR 0118): the card at the rate of the stream it follows, where the output and the effects of now let it
 * (k1_dzw_karta_hz) — each time something of it may have changed. A rate the card refused leaves it at 48 kHz: asked
 * again at once, half of the stream's rate may be one it takes. */
void czestotliwosc_dobierz(void)
{
    int w = kontrolki_wyjscie(), efekty = !korektor_plaski(w) || przestrzen_gra(w);
    if (bezprz_gra()) /* the card rests */
        return;
    for (int i = 0; i < 3; i++) {
        int hz = k1_dzw_karta_hz(klienci_hz(), karta_hz(), w, efekty, karta_odmowy(), &powod_hz);
        if (hz == karta_hz())
            return;
        if (karta_ustaw_hz(hz) != 0) {
            if (kodek_awaria("częstotliwość", k1_teraz()) != 0)
                kodek_zawiodla("częstotliwość");
            return;
        }
    }
}

/* One period of every stream, mixed, through the equalizer and the scene (at 48 kHz: above it they are off), at K1's
 * volume, limited. */
void policz_okres(float *suma, uint32_t ramki, int hz, int w)
{
    int e = k1_dzw_wyjscie_efektow(w);
    memset(suma, 0, (size_t)ramki * K1_DZW_KANALY * sizeof *suma);
    zle_probki += klienci_zmieszaj(suma, ramki, hz, w == K1_DZW_WYJSCIE_BLUETOOTH ? K1_DZW_HZ_GLOSNIKI : powod_hz);
    if (hz == K1_DZW_CZESTOTLIWOSC) {
        korektor_licz(suma, ramki, e);
        przestrzen_licz(suma, ramki, e);
    }
    k1_dzw_glosnosc(suma, ramki, klienci_wzmocnienie(w));
    ograniczone += (unsigned long)k1_dzw_ogranicz(&ogranicznik, suma, ramki);
}

/* One period in the card's format, to the card. */
static void okres(void)
{
    static float suma[K1_DZW_OKRES_MAKS * K1_DZW_KANALY];
    static uint8_t wyj[K1_DZW_OKRES_MAKS * K1_DZW_KANALY * KARTA_PROBKA_MAKS];
    int hz = karta_hz(), r;
    uint32_t ramki = k1_dzw_okres(hz);
    policz_okres(suma, ramki, hz, kontrolki_wyjscie());
    k1_dzw_na_karte(wyj, suma, ramki, karta_bajty(), karta_bity(), &dither);
    r = karta_zapisz(wyj);
    if (r >= 0)
        kodek_zagrala(k1_teraz());
    else if (kodek_awaria("zapis", k1_teraz()) != 0) /* 0.24.2: opened anew, the streams wait; too often — failed */
        kodek_zawiodla("zapis");
}

/* Once a minute while it plays: how often the limiter worked and how many samples of F32 rings were not valid — only
 * when there were any (numbers only). */
static void co_minute(void)
{
    double t = k1_teraz();
    if (t - minuta.od < 60.0)
        return;
    if (ograniczone != minuta.ograniczone || zle_probki != minuta.zle_probki)
        k1_log(TAG, "ostatnia minuta: ogranicznik w %lu okresach, złe próbki od klientów: %lu",
               ograniczone - minuta.ograniczone, zle_probki - minuta.zle_probki);
    korektor_minuta();
    przestrzen_minuta();
    minuta.od = t;
    minuta.ograniczone = ograniczone;
    minuta.zle_probki = zle_probki;
}

/* The card plays while a stream is open and K1_DZW_CISZA_S seconds after the last one ended (silence), then sleeps.
 * `miejsce`: the card has room for a period (POLLOUT: at least avail_min = one period) — one period per wake-up, so that
 * nothing taken from a ring is lost on a full card. */
static void graj(int miejsce)
{
    static int gralo;
    if (karta_fd() < 0)
        return;
    if (bezprz_gra()) { /* the sound went to the wireless headphones */
        karta_usypiaj();
        gralo = 0;
        return;
    }
    if (klienci_strumienie() == 0 && k1_teraz() - cisza_od >= K1_DZW_CISZA_S) {
        karta_usypiaj();
        karta_ustaw_hz(K1_DZW_CZESTOTLIWOSC); /* whoever wakes it next: 48 kHz, unless it is Muzyka again */
        k1_log(TAG, "cisza: karta uśpiona (przerwy w dźwięku: %lu, ogranicznik w okresach: %lu, złe próbki: %lu)",
               karta_przerwy(), ograniczone, zle_probki);
        gralo = 0;
        return;
    }
    if (!miejsce)
        return;
    if (!gralo) {
        k1_log(TAG, "karta gra");
        minuta.od = k1_teraz();
    }
    gralo = 1;
    okres();
    co_minute();
}

int main(void)
{
    k1_klatka_w_usludze(TAG);
    klienci_start();
    k1_dzw_ogranicznik_start(&ogranicznik);
    k1_dzw_dither_start(&dither);
    korektor_start();
    przestrzen_start();
    k1_log(TAG, "gotowa (48 kHz, muzyka do 192 kHz, stereo, liczy w liczbach zmiennoprzecinkowych; głośność %d%%)",
           K1_DZW_GLOSNOSC_START);
    for (;;) {
        struct pollfd pfd[4 + KLIENCI_MAKS];
        int n = 0, kfd = karta_fd(), czas = -1;
        pfd[n++] = (struct pollfd){ FD_NADZORCA, POLLIN, 0 };
        pfd[n++] = (struct pollfd){ kfd, POLLOUT, 0 };
        pfd[n++] = (struct pollfd){ kontrolki_fd(), POLLIN, 0 };
        klienci_poll(&pfd[n]);
        n += KLIENCI_MAKS;
        pfd[n++] = (struct pollfd){ mikrofon_fd(), POLLIN, 0 }; /* 0.13.5: a period of the microphone */
        if (kfd >= 0 && klienci_strumienie() == 0)
            czas = 250; /* the silence after the last stream: look whether it is time to sleep */
        czas = klienci_czas(czas);
        czas = kodek_czas(czas, k1_teraz());
        czas = bezprz_czas(czas, k1_teraz());
        for (int j = 0; j < 2; j++) { /* 0.12.3 steps 2–3: the last change of the bands, of a scene, said within 0.5 s */
            int zal = j == 0 ? korektor_zalegle(k1_teraz()) : przestrzen_zalegle(k1_teraz());
            if (zal >= 0 && (czas < 0 || czas > zal))
                czas = zal;
        }
        if (poll(pfd, (nfds_t)n, czas) < 0 && errno != EINTR)
            k1_koniec(TAG, "poll: %s", strerror(errno));
        if (pfd[0].revents & (POLLIN | POLLHUP | POLLERR))
            od_nadzorcy();
        if (pfd[2].revents & (POLLERR | POLLHUP | POLLNVAL)) { /* the card is gone: every node of it closes */
            kodek_zniknela(k1_teraz());
            kontrolki_zapomnij();
        } else if ((pfd[2].revents & POLLIN) && kontrolki_zdarzenia()) {
            k1_log(TAG, "wyjście karty: %s, mikrofon: %s", k1_dzw_wyjscie_nazwa(kontrolki_wyjscie()),
                   k1_dzw_zrodlo_nazwa(kontrolki_zrodlo()));
            kodek_gniazdo(k1_teraz()); /* 0.18.1: the kernel sets the codec up for it when it wakes */
            klienci_stan_wszystkim();
        }
        klienci_obsluz(&pfd[3]);
        if (pfd[3 + KLIENCI_MAKS].revents & (POLLIN | POLLERR))
            mikrofon_okres();
        czestotliwosc_dobierz();
        if (kfd >= 0)
            graj((pfd[1].revents & (POLLOUT | POLLERR)) != 0);
        bezprz_okresowe(k1_teraz());
        kodek_okresowe(k1_teraz());
        klienci_sesje();
    }
}
