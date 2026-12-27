/* K1 nadzorca — the consent to a new network card from USB (0.31.0, RYZYKA R66; like ADR 0060 for keyboards and mice).
 * Part of nadzorca (see main.c).
 *
 * A "pendrive" that says it is a network card with a cable in would become K1's way to the internet: it could listen to
 * every connection and answer for the router. So a card on USB that appears after the desktop showed for the first time
 * waits: siec.c does not switch it on (nothing goes out or in) until the owner clicks "Pozwól" in gui's window — the same
 * question as for a keyboard (OCHRONA USB, asked by wejscia.c: one question at a time). The same for a Wi-Fi card on USB
 * (0.32.3, ADR 0130; wifi_karty.c does not choose it before). At once: cards that are not on USB,
 * USB ones there before the first desktop or in the first moments of K1 (a dock's card can take a while), and the same card
 * again (its ids and its address) once allowed since the start. "Nie pozwalaj" — off, also when plugged in again, until
 * power off. Never in the log: the address of a card. */
#include "nadzorca.h"

#define ZNANE_MAKS 16
#define POCZATEK_S 30.0 /* s of K1's work: a card there by then was in the computer when it started */

enum { Z_CZEKA = 1, Z_DOZWOLONA, Z_ODMOWA };

static struct {
    uint32_t id;
    uint8_t mac[6], stan, jest; /* jest: seen at the last look */
} znane[ZNANE_MAKS];
static int n_znanych;

/* 1: card `nazwa` (USB) may work; 0: it waits, or was refused. Called for each USB card at each look (siec.c, wifi_karty.c). */
int siec_zgoda(const char *nazwa, uint32_t id, const uint8_t mac[6])
{
    int i;
    for (i = 0; i < n_znanych && (znane[i].id != id || memcmp(znane[i].mac, mac, 6) != 0); i++)
        ;
    if (i == n_znanych) {
        if (!wejscia_po_pulpicie() || k1_teraz() < POCZATEK_S)
            return 1; /* not remembered: a copy of its ids that comes later asks */
        if (n_znanych == ZNANE_MAKS)
            i--; /* full: the newest instead of the last */
        else
            n_znanych++;
        znane[i].id = id;
        memcpy(znane[i].mac, mac, 6);
        znane[i].stan = Z_CZEKA;
        wejscia_pytanie_zmienione();
        k1_log(TAG, "sieć: nowa karta sieciowa USB (%s) czeka na zgodę", nazwa);
    }
    znane[i].jest = 1;
    return znane[i].stan == Z_DOZWOLONA;
}

/* The look at the cards ended: one that waited and is gone is forgotten — the next time it asks again. A card that worked
 * since the start of the computer is not here: after it was allowed once at the start, `karta` of siec.c keeps it on. */
void siec_zgoda_koniec_przegladu(void)
{
    int i, n = 0;
    for (i = 0; i < n_znanych; i++) {
        if (znane[i].stan == Z_CZEKA && !znane[i].jest) {
            k1_log(TAG, "sieć: karta USB bez zgody odłączona");
            wejscia_pytanie_zmienione();
            continue;
        }
        znane[i].jest = 0;
        znane[n++] = znane[i];
    }
    n_znanych = n;
}

/* How many cards wait for the owner's answer. */
int siec_zgoda_czeka(void)
{
    int i, n = 0;
    for (i = 0; i < n_znanych; i++)
        n += znane[i].stan == Z_CZEKA;
    return n;
}

/* The owner's answer for the cards that wait. */
void siec_zgoda_odpowiedz(int pozwol)
{
    int i, n = 0;
    for (i = 0; i < n_znanych; i++)
        if (znane[i].stan == Z_CZEKA) {
            znane[i].stan = pozwol ? Z_DOZWOLONA : Z_ODMOWA;
            n++;
        }
    k1_log(TAG, "sieć: nowe karty USB (%d): %s", n, pozwol ? "Pozwól — włączam" : "Nie pozwalaj — zostają wyłączone");
    siec_zmiana();
}
