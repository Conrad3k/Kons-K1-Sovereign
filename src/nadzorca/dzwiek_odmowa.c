/* K1 nadzorca — sound cards from USB that do not take the sound of K1 (48 kHz; stereo to play). Part of nadzorca (see main.c).
 *
 * K1 plays through the headphones put in last. Some devices that say they are a sound card cannot play that: a speakerphone in
 * mono, a game pad with four channels. The sound service looks at once (DZWIEK_ODMOWA), and K1 goes on with the card it
 * would have without that node (dzwiek_karta.c): silence would be worse. Such a node is left out until the card is taken out —
 * plugged in again, it is asked again (its controls node is another one). What is refused now: to Ustawienia (Dźwięk) and, when
 * it was just plugged in, to gui, which says it in a window (DZWIEK_USB). */
#include "nadzorca.h"

#include "k1_dzwiek.h"
#include "k1_karty.h"

static unsigned long long odmowil[2][K1_DZW_KARTA_NR_MAKS + 1]; /* [0] to play, [1] to record: the card (its controls node) */
static int wyslane = -1; /* DZWIEK_USB a */

static int rodzaj(int wezel)
{
    return wezel == K1_DZW_WEZEL_NAGRYWANIE;
}

static int bity(void)
{
    int b = 0;
    for (int r = 0; r < 2; r++)
        for (int nr = 0; nr <= K1_DZW_KARTA_NR_MAKS; nr++)
            if (odmowil[r][nr] != 0 && dzwiek_znak_karty(nr) == odmowil[r][nr])
                b |= r ? K1_DZW_USB_NIE_NAGRA : K1_DZW_USB_NIE_GRA;
            else
                odmowil[r][nr] = 0; /* it is gone */
    return b;
}

void dzwiek_usb_wyslij(int nowy)
{
    struct k1_komunikat k;
    int b = bity();
    if (ustaw_kanal < 0) {
        wyslane = -1;
        return;
    }
    if (!nowy && b == wyslane)
        return;
    k = k1_komunikat_nowy(K1_KOM_DZWIEK_USB, 0, b, 0, 0, 0, 0);
    wyslane = k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) == 0 ? b : -1;
}

void dzwiek_odmowil(int wezel, int karta)
{
    int gra = !rodzaj(wezel), nowa = wejscia_po_pulpicie() && k1_teraz() >= ZGODA_POCZATEK_S;
    odmowil[!gra][karta] = dzwiek_znak_karty(karta);
    k1_log(TAG, "dźwięk: karta %d (USB) nie %s w 48 kHz%s — zostaje ta, co przedtem", karta, gra ? "gra" : "nagrywa",
           gra ? ", stereo" : "");
    if (nowa && bateria_kanal >= 0 && (gra || odmowil[0][karta] == 0)) { /* one window for one device */
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_USB, 0, gra ? K1_DZW_USB_NIE_GRA : K1_DZW_USB_NIE_NAGRA, 1, 0, 0, 0);
        k1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1);
    }
}

/* Without the nodes that refused; how many are left. */
int dzwiek_bez_odmow(struct k1_wezel_dzwieku *w, int n, int wezel)
{
    int ile = 0;
    for (int i = 0; i < n; i++) {
        unsigned long long o = odmowil[rodzaj(wezel)][w[i].karta];
        if (o == 0 || o != dzwiek_znak_karty(w[i].karta))
            w[ile++] = w[i];
    }
    return ile;
}
