/* K1 nadzorca — the consent to a new network or sound card from USB (RYZYKA R66, R150; like ADR 0060 for keyboards and mice).
 * Part of nadzorca (see main.c).
 *
 * A "pendrive" that says it is a network card with a cable in would become K1's way to the internet: it could listen to
 * every connection and answer for the router. One that says it is a headset would hear what K1 plays and speak as the
 * microphone. So a card on USB that appears after the desktop showed for the first time waits: nobody uses it (siec.c and
 * wifi_karty.c do not switch it on, dzwiek_karta.c does not give it to the sound service) until the owner clicks "Pozwól"
 * in gui's window — the same question as for a keyboard (OCHRONA USB, asked by wejscia.c: one question at a time). At once:
 * cards that are not on USB, USB ones there before the first desktop or in the first moments of K1 (a dock's card can take
 * a while), and the same card again (its ids and its address or serial number) once allowed since the start. "Nie
 * pozwalaj" — off, also when plugged in again, until power off. Never in the log: the address of a card. */
#include "nadzorca.h"

#include "k1_urz_wejscia.h"

#define ZNANE_MAKS 16
#define POCZATEK_S 30.0 /* s of K1's work: a card there by then was in the computer when it started */

enum { Z_CZEKA = 1, Z_DOZWOLONA, Z_ODMOWA };

static struct {
    int rodzaj;                 /* K1_URZ_KARTA_SIECI, K1_URZ_DZWIEK */
    uint32_t id;
    uint8_t znak[6], stan, jest; /* znak: the card's address, or a digest of its serial number; jest: seen at the last look */
} znane[ZNANE_MAKS];
static int n_znanych;

static const char *co(int rodzaj)
{
    return rodzaj == K1_URZ_DZWIEK ? "dźwięk" : "sieć";
}

/* 1: card `nazwa` (USB) may work; 0: it waits, or was refused. Called for each USB card at each look. */
int zgoda_usb(int rodzaj, const char *nazwa, uint32_t id, const uint8_t znak[6])
{
    int i;
    for (i = 0; i < n_znanych && (znane[i].rodzaj != rodzaj || znane[i].id != id || memcmp(znane[i].znak, znak, 6) != 0); i++)
        ;
    if (i == n_znanych) {
        if (!wejscia_po_pulpicie() || k1_teraz() < POCZATEK_S)
            return 1; /* not remembered: a copy of its ids that comes later asks */
        if (n_znanych == ZNANE_MAKS)
            i--; /* full: the newest instead of the last */
        else
            n_znanych++;
        znane[i].rodzaj = rodzaj;
        znane[i].id = id;
        memcpy(znane[i].znak, znak, 6);
        znane[i].stan = Z_CZEKA;
        wejscia_pytanie_zmienione();
        k1_log(TAG, "%s: nowa karta %s USB (%s) czeka na zgodę", co(rodzaj),
               rodzaj == K1_URZ_DZWIEK ? "dźwiękowa" : "sieciowa", nazwa);
    }
    znane[i].jest = 1;
    return znane[i].stan == Z_DOZWOLONA;
}

/* The look at the cards of `rodzaj` ended: one that waited and is gone is forgotten — the next time it asks again. A card that worked
 * since the start of the computer is not here: after it was allowed once at the start, `karta` of siec.c keeps it on. */
void zgoda_usb_koniec_przegladu(int rodzaj)
{
    int i, n = 0;
    for (i = 0; i < n_znanych; i++) {
        if (znane[i].rodzaj == rodzaj && znane[i].stan == Z_CZEKA && !znane[i].jest) {
            k1_log(TAG, "%s: karta USB bez zgody odłączona", co(rodzaj));
            wejscia_pytanie_zmienione();
            continue;
        }
        if (znane[i].rodzaj == rodzaj)
            znane[i].jest = 0;
        znane[n++] = znane[i];
    }
    n_znanych = n;
}

/* How many cards of `rodzaj` wait for the owner's answer. */
int zgoda_usb_czeka(int rodzaj)
{
    int i, n = 0;
    for (i = 0; i < n_znanych; i++)
        n += znane[i].rodzaj == rodzaj && znane[i].stan == Z_CZEKA;
    return n;
}

/* The owner's answer for the cards of `rodzaj` that wait. */
void zgoda_usb_odpowiedz(int rodzaj, int pozwol)
{
    int i, n = 0;
    for (i = 0; i < n_znanych; i++)
        if (znane[i].rodzaj == rodzaj && znane[i].stan == Z_CZEKA) {
            znane[i].stan = pozwol ? Z_DOZWOLONA : Z_ODMOWA;
            n++;
        }
    k1_log(TAG, "%s: nowe karty USB (%d): %s", co(rodzaj), n, pozwol ? "Pozwól — włączam" : "Nie pozwalaj — zostają wyłączone");
    if (rodzaj == K1_URZ_DZWIEK)
        uevent_dzwiek = 1;
    else
        siec_zmiana();
}
