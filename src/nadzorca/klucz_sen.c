/* K1 nadzorca — the key of the data is not in the memory of a sleeping computer (0.31.0, ADR 0121). Part of nadzorca
 * (see main.c).
 *
 * With a password set, sleep (sen.c) locks the session first (haslo_ekran.c). Then the battery's history and the zones'
 * disks are saved, and skarbiec wipes the key (SKARB_KLUCZ) and says so; only then the computer sleeps. After the wake-up
 * the applications and the zones go on under the password screen, but what they ask of skarbiec waits — the zones are
 * told, so they wait as long as it takes instead of failing. The right password brings the key back (skarbiec: BLOKADA).
 * When the computer is switched off meanwhile, what was written since it fell asleep is lost; what was written before it
 * is on the disk. "Zablokuj" alone keeps the key: the work under it goes on, with its writes. */
#include "nadzorca.h"

static int spi;      /* skarbiec said: the key is gone */
static int strefy_wiedza;

int klucz_spi(void)
{
    return spi;
}

static void do_strefy(int nr)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_KLUCZ, 0, strefy_wiedza, 0, 0, 0, 0);
    if (strefa_kanal[nr] >= 0 && k1_kanal_wyslij(strefa_kanal[nr], &k, sizeof k, -1) != 0)
        k1_log(TAG, "strefa %d: wiadomość o kluczu danych nie doszła: %s", nr, strerror(errno));
}

static void do_stref(int bez_klucza)
{
    if (strefy_wiedza == bez_klucza)
        return;
    strefy_wiedza = bez_klucza;
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        do_strefy(nr);
}

void klucz_nowa_strefa(int nr)
{
    if (strefy_wiedza)
        do_strefy(nr);
}

void klucz_przed_snem(void)
{
    if (!blokada_trwa() || spi)
        return;
    bateria_archiwum_zapisz();
    do_stref(1);
}

int klucz_zabierz(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_KLUCZ, 0, 1, 0, 0, 0, 0);
    return blokada_trwa() && !spi && skarb_ster >= 0 && k1_kanal_wyslij(skarb_ster, &k, sizeof k, -1) == 0;
}

void klucz_od_skarbca(int nie_ma)
{
    if (nie_ma && !blokada_trwa()) /* the password was given just before: skarbiec has it back, or the screen asks again */
        blokada_zaloz();
    spi = nie_ma;
    if (!nie_ma)
        do_stref(0);
    k1_log(TAG, "sen: klucz danych %s", nie_ma ? "wymazany z pamięci" : "został w pamięci");
    sen_klucz();
}

void klucz_wrocil(void)
{
    spi = 0;
    do_stref(0);
}
