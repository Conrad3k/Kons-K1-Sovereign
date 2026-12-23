/* K1 kompozytor — an address typed into the browser (0.11.0 step 3, otworz.c: "Otwórz w…"): the address bar (Ctrl+L),
 * the address as keys of the keymap (US letters, digits and ".-_/:%" — what otworz.c lets through), Alt+Enter: Firefox
 * opens it in a new tab. The keys go in time: the address bar takes the focus some time after Ctrl+L (in Firefox's main
 * process, the page's keys go to its own). They reach the window like the user's keys (wejscie.c). Apart from wejscie.c
 * since 0.21.5. */
#include <string.h>

#include <linux/input.h>

#include "kompozytor.h"

#define WPIS_MAKS 4096
#define WPIS_CZEKA 16
#define ODSTEP_MS 700 /* a new tab takes the focus before the next Ctrl+L */
static struct klawisz_wpisu {
    uint16_t kod;
    uint8_t wartosc;
    uint32_t kiedy;
} wpis[WPIS_MAKS];
static unsigned wpis_n, wpis_od;
static char czeka[WPIS_CZEKA][WPIS_ADRES_MAKS + 1]; /* the addresses that wait */
static int czeka_n;
static uint32_t nastepny_od = 1; /* ms: not before */

static void wpis_klawisz(int kod, int wartosc, uint32_t kiedy)
{
    if (wpis_n < WPIS_MAKS)
        wpis[wpis_n++] = (struct klawisz_wpisu){ (uint16_t)kod, (uint8_t)wartosc, kiedy };
}

static void wpisz_znak(char c, uint32_t t)
{
    static const char gora[] = "qwertyuiop", srodek[] = "asdfghjkl", dol[] = "zxcvbnm";
    int kod = 0, shift = c >= 'A' && c <= 'Z';
    char m = shift ? (char)(c - 'A' + 'a') : c;
    const char *z;
    if (m != '\0' && (z = strchr(gora, m)) != NULL)
        kod = KEY_Q + (int)(z - gora);
    else if (m != '\0' && (z = strchr(srodek, m)) != NULL)
        kod = KEY_A + (int)(z - srodek);
    else if (m != '\0' && (z = strchr(dol, m)) != NULL)
        kod = KEY_Z + (int)(z - dol);
    else if (c >= '1' && c <= '9')
        kod = KEY_1 + (c - '1');
    else if (c == '0')
        kod = KEY_0;
    else if (c == '.' || c == '/' || c == '-')
        kod = c == '.' ? KEY_DOT : c == '/' ? KEY_SLASH : KEY_MINUS;
    else if (c == '_' || c == ':' || c == '%')
        shift = 1, kod = c == '_' ? KEY_MINUS : c == ':' ? KEY_SEMICOLON : KEY_5;
    if (kod == 0)
        return;
    if (shift)
        wpis_klawisz(KEY_LEFTSHIFT, 1, t);
    wpis_klawisz(kod, 1, t);
    wpis_klawisz(kod, 0, t);
    if (shift)
        wpis_klawisz(KEY_LEFTSHIFT, 0, t);
}

static void zacznij(const char *adres)
{
    uint32_t t = teraz_ms();
    kloguj("otwórz w: nowa karta z plikiem z K1");
    wpis_n = wpis_od = 0;
    for (int k = 1; k <= KEY_MAX; k++) /* what the user holds now is let go first */
        if (wejscie_wcisniety(k))
            wpis_klawisz(k, 0, t);
    wpis_klawisz(KEY_LEFTCTRL, 1, t);
    wpis_klawisz(KEY_L, 1, t);
    wpis_klawisz(KEY_L, 0, t);
    wpis_klawisz(KEY_LEFTCTRL, 0, t);
    t += 600;
    for (const char *c = adres; *c; c++, t += 15)
        wpisz_znak(*c, t);
    t += 500;
    wpis_klawisz(KEY_LEFTALT, 1, t);
    wpis_klawisz(KEY_ENTER, 1, t);
    wpis_klawisz(KEY_ENTER, 0, t);
    wpis_klawisz(KEY_LEFTALT, 0, t);
    nastepny_od = t + ODSTEP_MS;
}

/* 0.28.7: every address waits for its turn — for a window with the keyboard (a session that only starts has none yet) and
 * for the end of the one before. Until then an address without a window was gone, and so was one that came within a second
 * after another (several files opened at once). */
int wpis_adres(const char *adres)
{
    if (czeka_n == WPIS_CZEKA || strlen(adres) >= sizeof czeka[0])
        return -1;
    memcpy(czeka[czeka_n++], adres, strlen(adres) + 1);
    return 0;
}

static int moze_zaczac(void)
{
    return czeka_n > 0 && wpis_od >= wpis_n && wejscie_klient_klawiatury() != NULL;
}

/* The keys of the address whose time came; the next address when its turn did. */
void wpis_krok(void)
{
    if (moze_zaczac() && (int32_t)(teraz_ms() - nastepny_od) >= 0) {
        zacznij(czeka[0]);
        memmove(czeka[0], czeka[1], (size_t)--czeka_n * sizeof czeka[0]);
    }
    while (wpis_od < wpis_n && (int32_t)(teraz_ms() - wpis[wpis_od].kiedy) >= 0) {
        wejscie_klawisz(wpis[wpis_od].kod, wpis[wpis_od].wartosc);
        wpis_od++;
    }
}

/* ms until wpis_krok has something to do (-1: nothing; an address without a window waits for its client's messages) */
int wpis_czekaj(void)
{
    uint32_t kiedy = wpis_od < wpis_n ? wpis[wpis_od].kiedy : nastepny_od;
    if (wpis_od >= wpis_n && !moze_zaczac())
        return -1;
    return (int32_t)(kiedy - teraz_ms()) > 0 ? (int)(kiedy - teraz_ms()) : 0;
}
