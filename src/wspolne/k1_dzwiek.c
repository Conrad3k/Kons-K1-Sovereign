/* K1 — sound (0.12.0 step 1, ADR 0054): the client table, the ring's formats (0.12.3), a client's ring counted by the
 * service and the sample "Odtwórz próbę"; step 2: the outputs, the volume keys, what gui remembers (D5). Pure functions
 * (host test test_dzwiek, fuzzing fuzz_dzwiek). Mixing and the volume: k1_dzw_tor.c. See k1_dzwiek.h. */
#include "k1_dzwiek.h"
#include "k1_jezyk.h"

#include <stddef.h>
#include <string.h>

#include <linux/input-event-codes.h>

#define X_NAZWA(n, nr, nazwa, ...) [nr] = nazwa,
static const char *const nazwy[K1_DZW_KLIENCI_MAKS + 1] = { K1_DZW_KLIENCI(X_NAZWA) };
#define X_STERUJE(n, nr, nazwa, steruje, ...) [nr] = steruje,
static const int sterujacy[K1_DZW_KLIENCI_MAKS + 1] = { K1_DZW_KLIENCI(X_STERUJE) };
#define X_SLUCHA(n, nr, nazwa, steruje, slucha, ...) [nr] = K1_DZW_SLUCHA_##slucha,
static const int slucha_t[K1_DZW_KLIENCI_MAKS + 1] = { K1_DZW_KLIENCI(X_SLUCHA) };
#define X_WYSOKA(n, nr, nazwa, steruje, slucha, wysoka) [nr] = wysoka,
static const int wysoka_t[K1_DZW_KLIENCI_MAKS + 1] = { K1_DZW_KLIENCI(X_WYSOKA) };
#define X_SPR(n, nr, ...) _Static_assert(nr >= 1 && nr <= K1_DZW_KLIENCI_MAKS, #n ": numer klienta poza 1..MAKS");
K1_DZW_KLIENCI(X_SPR)
#define X_SPR_HZ(hz, okres, pierscien)                                                                                  \
    _Static_assert(okres <= K1_DZW_OKRES_MAKS && pierscien <= K1_DZW_PIERSCIEN_MAKS && pierscien % okres == 0 &&       \
                   (pierscien & (pierscien - 1)) == 0, #hz ": pierścień — potęga dwójki, wielokrotność okresu");
K1_DZW_CZESTOTLIWOSCI(X_SPR_HZ)

#define X_HZ(hz, okres, pierscien) { hz, okres, pierscien },
static const struct {
    int hz;
    uint32_t okres, pierscien;
} czestotliwosci[] = { K1_DZW_CZESTOTLIWOSCI(X_HZ) };
#define CZESTOTLIWOSCI ((int)(sizeof czestotliwosci / sizeof czestotliwosci[0]))

static int wiersz_hz(int hz)
{
    for (int i = 0; i < CZESTOTLIWOSCI; i++)
        if (czestotliwosci[i].hz == hz)
            return i;
    return -1;
}

uint32_t k1_dzw_okres(int hz)
{
    int i = wiersz_hz(hz);
    return i >= 0 ? czestotliwosci[i].okres : 0;
}

uint32_t k1_dzw_pierscien_ramek(int hz)
{
    int i = wiersz_hz(hz);
    return i >= 0 ? czestotliwosci[i].pierscien : 0;
}

uint32_t k1_dzw_czest_bit(int hz)
{
    int i = wiersz_hz(hz);
    return i >= 0 ? 1u << i : 0;
}

int k1_dzw_karta_hz(int strumien, int teraz, int wyjscie, int efekty, uint32_t odmowy, int *powod)
{
    *powod = K1_DZW_HZ_PELNA;
    if (wyjscie != K1_DZW_WYJSCIE_SLUCHAWKI || efekty) {
        if (strumien > K1_DZW_CZESTOTLIWOSC)
            *powod = wyjscie != K1_DZW_WYJSCIE_SLUCHAWKI ? K1_DZW_HZ_GLOSNIKI : K1_DZW_HZ_EFEKTY;
        return K1_DZW_CZESTOTLIWOSC;
    }
    if (strumien == 0)
        return odmowy & k1_dzw_czest_bit(teraz) ? K1_DZW_CZESTOTLIWOSC : teraz;
    for (int i = CZESTOTLIWOSCI - 1; i > 0; i--)
        if (strumien % czestotliwosci[i].hz == 0 && !(odmowy & 1u << i)) {
            *powod = czestotliwosci[i].hz == strumien ? K1_DZW_HZ_PELNA : K1_DZW_HZ_KARTA;
            return czestotliwosci[i].hz;
        }
    if (strumien > K1_DZW_CZESTOTLIWOSC)
        *powod = K1_DZW_HZ_KARTA;
    return K1_DZW_CZESTOTLIWOSC;
}

#define X_FORMAT(n, nr, bajty, nazwa) [nr] = { bajty, nazwa },
static const struct {
    uint32_t bajty;
    const char *nazwa;
} formaty[K1_DZW_FORMAT_MAKS + 1] = { K1_DZW_FORMATY(X_FORMAT) };
#define X_SPR_F(n, nr, bajty, ...)                                                                                     \
    _Static_assert(nr >= 0 && nr <= K1_DZW_FORMAT_MAKS && bajty <= K1_DZW_RAMKA_MAKS, #n ": format poza tabelą");
K1_DZW_FORMATY(X_SPR_F)

uint32_t k1_dzw_ramka_bajty(int format)
{
    return format >= 0 && format <= K1_DZW_FORMAT_MAKS ? formaty[format].bajty : 0;
}

const char *k1_dzw_format_nazwa(int format)
{
    return format >= 0 && format <= K1_DZW_FORMAT_MAKS ? formaty[format].nazwa : NULL;
}

size_t k1_dzw_pierscien_bajty(int format, int hz)
{
    return (size_t)k1_dzw_pierscien_ramek(hz) * k1_dzw_ramka_bajty(format);
}

const char *k1_dzw_klient_nazwa(int nr)
{
    return nr >= 1 && nr <= K1_DZW_KLIENCI_MAKS ? nazwy[nr] : NULL;
}

int k1_dzw_klient_steruje(int nr)
{
    return nr >= 1 && nr <= K1_DZW_KLIENCI_MAKS ? sterujacy[nr] : 0;
}

int k1_dzw_klient_slucha(int nr)
{
    return nr >= 1 && nr <= K1_DZW_KLIENCI_MAKS ? slucha_t[nr] : K1_DZW_SLUCHA_NIE;
}

int k1_dzw_klient_wysoka(int nr)
{
    return nr >= 1 && nr <= K1_DZW_KLIENCI_MAKS ? wysoka_t[nr] : 0;
}

const char *k1_dzw_zrodlo_nazwa(int zrodlo)
{
    return zrodlo == K1_DZW_ZRODLO_WBUDOWANY ? TS("Wbudowany")
           : zrodlo == K1_DZW_ZRODLO_SLUCHAWKI ? TS("W słuchawkach")
                                               : "";
}

void k1_dzw_pierscien_start(struct k1_dzw_pierscien *p, int hz)
{
    p->ramki = k1_dzw_pierscien_ramek(hz);
    p->zapisane = p->pobrane = 0;
}

uint32_t k1_dzw_czeka(const struct k1_dzw_pierscien *p)
{
    return p->zapisane - p->pobrane; /* modulo 2^32: never more than the ring (k1_dzw_zapisano) */
}

int k1_dzw_zapisano(struct k1_dzw_pierscien *p, uint32_t ramki)
{
    if (ramki == 0 || ramki > p->ramki - k1_dzw_czeka(p))
        return -1;
    p->zapisane += ramki;
    return 0;
}

uint32_t k1_dzw_pobierz(struct k1_dzw_pierscien *p, const uint8_t *pamiec, uint32_t ramka, uint8_t *cel, uint32_t ile)
{
    uint32_t n = k1_dzw_czeka(p), od, pierwsze;
    if (n > ile)
        n = ile;
    if (n == 0)
        return 0;
    od = p->pobrane % p->ramki;
    pierwsze = p->ramki - od < n ? p->ramki - od : n;
    memcpy(cel, pamiec + (size_t)od * ramka, (size_t)pierwsze * ramka);
    memcpy(cel + (size_t)pierwsze * ramka, pamiec, (size_t)(n - pierwsze) * ramka);
    p->pobrane += n;
    return n;
}

/* sin(2π·x) for x in [0, 1): a polynomial, no libm (the same numbers on every computer and in the fuzzer). */
static double sinus(double x)
{
    const double pi = 3.14159265358979323846;
    double t, t2;
    if (x >= 0.5)
        return -sinus(x - 0.5);
    t = (x > 0.25 ? 0.5 - x : x) * 2.0 * pi; /* 0..π/2 */
    t2 = t * t;
    return t * (1 - t2 / 6 * (1 - t2 / 20 * (1 - t2 / 42 * (1 - t2 / 72 * (1 - t2 / 110)))));
}

/* One note of `hz` (a whole number): a sine with a soft start (10 ms) and a slow fall to silence at its end. */
static int16_t nuta(uint32_t i, uint32_t hz)
{
    const double wej = 480.0;
    double obw = i < wej ? (double)i / wej : 1.0, v;
    obw *= 1.0 - (double)i / K1_DZW_PROBA_NUTA;
    v = K1_DZW_PROBA_SZCZYT * obw * sinus((double)((uint64_t)i * hz % K1_DZW_CZESTOTLIWOSC) / K1_DZW_CZESTOTLIWOSC);
    return (int16_t)(v >= 0 ? v + 0.5 : v - 0.5);
}

uint32_t k1_dzw_proba(int16_t *cel, uint32_t od, uint32_t ile)
{
    uint32_t n = 0;
    for (; n < ile && od + n < K1_DZW_PROBA_RAMKI; n++) {
        uint32_t i = od + n;
        int16_t s = i < K1_DZW_PROBA_NUTA ? nuta(i, 660) : nuta(i - K1_DZW_PROBA_NUTA, 880);
        cel[2 * n] = cel[2 * n + 1] = s;
    }
    return n;
}

/* ---- step 2: the outputs, the keys, what gui remembers ---- */

const char *k1_dzw_wyjscie_nazwa(int wyjscie)
{
    return wyjscie == K1_DZW_WYJSCIE_SLUCHAWKI ? TS("Słuchawki")
           : wyjscie == K1_DZW_WYJSCIE_GLOSNIKI ? TS("Głośniki")
           : wyjscie == K1_DZW_WYJSCIE_BLUETOOTH ? "Bluetooth"
                                                : "";
}

int k1_dzw_klawisz(unsigned kod, int wartosc, int *glosnosc, int *wyciszone)
{
    int v = *glosnosc;
    if (kod != KEY_VOLUMEUP && kod != KEY_VOLUMEDOWN && kod != KEY_MUTE)
        return 0;
    if (wartosc != 1 && (wartosc != 2 || kod == KEY_MUTE))
        return 1; /* a release, or the mute key held: nothing more */
    if (kod == KEY_MUTE) {
        *wyciszone = !*wyciszone;
        return 1;
    }
    v += kod == KEY_VOLUMEUP ? K1_DZW_KROK : -K1_DZW_KROK;
    *glosnosc = v < 0 ? 0 : v > K1_DZW_GLOSNOSC_MAKS ? K1_DZW_GLOSNOSC_MAKS : v;
    if (kod == KEY_VOLUMEUP)
        *wyciszone = 0;
    return 1;
}

int k1_dzw_gniazdo_sluchawek(const char *nazwa)
{
    size_t n = strlen(nazwa);
    const char *jack = " Jack", *faza = " Jack Phantom";
    size_t nj = strlen(jack), nf = strlen(faza);
    int koniec = (n > nj && strcmp(nazwa + n - nj, jack) == 0) || (n > nf && strcmp(nazwa + n - nf, faza) == 0);
    return koniec && strstr(nazwa, "Headphone") != NULL && strstr(nazwa, "Mic") == NULL;
}

static int konczy_sie(const char *nazwa, const char *koniec)
{
    size_t n = strlen(nazwa), nk = strlen(koniec);
    return n >= nk && strcmp(nazwa + n - nk, koniec) == 0;
}

int k1_dzw_kontrolka_usb(const char *nazwa, int glosnosc)
{
    static const char *const podsluch[] = { "Mic", "Line In", "Input", "Sidetone" }; /* what comes in, heard in the headphones */
    if (konczy_sie(nazwa, glosnosc ? "Capture Volume" : "Capture Switch"))
        return 1;
    if (!konczy_sie(nazwa, glosnosc ? "Playback Volume" : "Playback Switch"))
        return 0;
    for (size_t i = 0; i < sizeof podsluch / sizeof podsluch[0]; i++)
        if (strstr(nazwa, podsluch[i]) != NULL)
            return 0;
    return 1;
}

int k1_dzw_gniazdo_mikrofonu(const char *nazwa)
{
    size_t n = strlen(nazwa), nj = strlen(" Jack");
    return n > nj && strcmp(nazwa + n - nj, " Jack") == 0 && strstr(nazwa, "Mic") != NULL &&
           strstr(nazwa, "Phantom") == NULL && strstr(nazwa, "Internal") == NULL;
}

void k1_dzw_zapamietane_domyslne(struct k1_dzw_zapamietane *z)
{
    memset(z, 0, sizeof *z);
    for (int w = K1_DZW_WYJSCIE_BRAK; w <= K1_DZW_WYJSCIE_MAKS; w++) {
        z->glosnosc[w] = w != K1_DZW_WYJSCIE_BRAK ? K1_DZW_GLOSNOSC_START : 0;
        k1_prz_scena_start(&z->scena[w]);
        k1_prz_scena_start(&z->wlasna[w]);
        z->wlasna[w].wlaczona = 0; /* off: none yet */
    }
    z->mik_poziom = K1_DZW_MIK_START;
}

/* A scene in its 13 bytes: as the fields of a message (k1_prz_do_pol), little endian. */
static void scena_zapisz(const struct k1_prz_scena *s, uint8_t *b)
{
    int32_t f[4];
    k1_prz_do_pol(s, f);
    b[0] = (uint8_t)f[0];
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 4; i++)
            b[1 + 4 * j + i] = (uint8_t)((uint32_t)f[1 + j] >> (8 * i));
}

static int scena_czytaj(const uint8_t *b, struct k1_prz_scena *s)
{
    int32_t f[4] = { b[0], 0, 0, 0 };
    for (int j = 0; j < 3; j++)
        f[1 + j] = (int32_t)((uint32_t)b[1 + 4 * j] | (uint32_t)b[2 + 4 * j] << 8 | (uint32_t)b[3 + 4 * j] << 16 |
                             (uint32_t)b[4 + 4 * j] << 24);
    return k1_prz_z_pol(f, s);
}

size_t k1_dzw_zapamietane_zapisz(const struct k1_dzw_zapamietane *z, uint8_t *buf)
{
    memcpy(buf, "K1G5", 4);
    for (int w = K1_DZW_WYJSCIE_GLOSNIKI; w <= K1_DZW_WYJSCIE_MAKS; w++) {
        buf[4 + 2 * (w - 1)] = (uint8_t)z->glosnosc[w];
        buf[5 + 2 * (w - 1)] = (uint8_t)(z->wyciszone[w] != 0);
        for (int i = 0; i < K1_KOR_PASMA_N; i++)
            buf[K1_DZW_ZAPIS_G1_BAJTY + K1_KOR_PASMA_N * (w - 1) + i] = (uint8_t)z->korektor[w][i];
        scena_zapisz(&z->scena[w], buf + K1_DZW_ZAPIS_G2_BAJTY + K1_DZW_ZAPIS_SCENA * (w - 1));
        scena_zapisz(&z->wlasna[w], buf + K1_DZW_ZAPIS_G3_BAJTY + K1_DZW_ZAPIS_SCENA * (w - 1));
    }
    buf[K1_DZW_ZAPIS_G4_BAJTY] = (uint8_t)z->mik_poziom;
    buf[K1_DZW_ZAPIS_G4_BAJTY + 1] = (uint8_t)(z->mik_wyciszony != 0);
    return K1_DZW_ZAPIS_BAJTY;
}

int k1_dzw_zapamietane_czytaj(const uint8_t *buf, size_t n, struct k1_dzw_zapamietane *z)
{
    struct k1_dzw_zapamietane t;
    int g5 = n == K1_DZW_ZAPIS_BAJTY && memcmp(buf, "K1G5", 4) == 0;
    int g4 = g5 || (n == K1_DZW_ZAPIS_G4_BAJTY && memcmp(buf, "K1G4", 4) == 0);
    int g3 = g4 || (n == K1_DZW_ZAPIS_G3_BAJTY && memcmp(buf, "K1G3", 4) == 0);
    int g2 = g3 || (n == K1_DZW_ZAPIS_G2_BAJTY && memcmp(buf, "K1G2", 4) == 0);
    if (!g2 && (n != K1_DZW_ZAPIS_G1_BAJTY || memcmp(buf, "K1G1", 4) != 0))
        return -1;
    k1_dzw_zapamietane_domyslne(&t);
    for (int w = K1_DZW_WYJSCIE_GLOSNIKI; w <= K1_DZW_WYJSCIE_MAKS; w++) {
        uint8_t v = buf[4 + 2 * (w - 1)], m = buf[5 + 2 * (w - 1)];
        if (v > K1_DZW_GLOSNOSC_MAKS || m > 1)
            return -1;
        t.glosnosc[w] = v;
        t.wyciszone[w] = m;
        for (int i = 0; g2 && i < K1_KOR_PASMA_N; i++) {
            int8_t p = (int8_t)buf[K1_DZW_ZAPIS_G1_BAJTY + K1_KOR_PASMA_N * (w - 1) + i];
            if (p > K1_KOR_MAKS || p < -K1_KOR_MAKS)
                return -1;
            t.korektor[w][i] = p;
        }
        if (g3 && scena_czytaj(buf + K1_DZW_ZAPIS_G2_BAJTY + K1_DZW_ZAPIS_SCENA * (w - 1), &t.scena[w]) != 0)
            return -1;
        if (g4 && scena_czytaj(buf + K1_DZW_ZAPIS_G3_BAJTY + K1_DZW_ZAPIS_SCENA * (w - 1), &t.wlasna[w]) != 0)
            return -1;
    }
    if (g5) { /* 0.13.5: the microphone */
        if (buf[K1_DZW_ZAPIS_G4_BAJTY] > K1_DZW_GLOSNOSC_MAKS || buf[K1_DZW_ZAPIS_G4_BAJTY + 1] > 1)
            return -1;
        t.mik_poziom = buf[K1_DZW_ZAPIS_G4_BAJTY];
        t.mik_wyciszony = buf[K1_DZW_ZAPIS_G4_BAJTY + 1];
    }
    *z = t;
    return 0;
}
