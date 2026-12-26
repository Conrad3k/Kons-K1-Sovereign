/* K1 skarbiec — the key of the data is not in the memory of a sleeping computer (0.31.0, ADR 0121). Part of skarbiec
 * (skarbiec.h).
 *
 * nadzorca says SKARB_KLUCZ when the session is locked and K1 is about to sleep. Then: what waits in the channels is done
 * (the applications and the zones save when the session locks — until the channels are quiet, SPRZATANIE_S at most), the
 * key and the plaintext in our buffers are wiped, nadzorca hears that the computer may sleep. Until the right password
 * (haslo.c: the header's wrapped key opens with it, as at the start) only the password screen is served: the requests of
 * the others wait in their channels, nothing is compacted or deleted, and what nadzorca asks for waits here. A vault
 * without a password keeps its key: anyone who has the disk has it too.
 * Names of files and the places of objects stay in memory; so does everything outside skarbiec (RYZYKA R142). */
#include <string.h>

#include "k1_log.h"
#include "monocypher.h"
#include "skarbiec.h"

#define ODLOZONE 8

static struct k1_komunikat odlozone[ODLOZONE]; /* of nadzorca, without a descriptor: done when the key is back */
static int n_odlozonych;

int klucz_spi(void)
{
    return trwaly && mag.bez_klucza;
}

void klucz_zabierz(void)
{
    int r = trwaly ? k1_mag_zapomnij_klucz(&mag) : K1_MAG_ARG;
    if (r == K1_MAG_OK) {
        dok_wymaz_bufory();
        k1_log(TAG, "klucz danych wymazany z pamięci na czas snu — wróci z hasłem");
    } else if (!klucz_spi()) {
        k1_log(TAG, "sen: klucz danych zostaje w pamięci (%s)", trwaly && mag.haslo ? "zapis w toku" : "magazyn bez hasła");
    }
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_SKARB_KLUCZ, 0, klucz_spi(), 0, 0, 0, 0));
}

int klucz_odloz(const struct k1_komunikat *m)
{
    if (!klucz_spi())
        return 0;
    if (n_odlozonych < ODLOZONE)
        odlozone[n_odlozonych++] = *m;
    else
        k1_log(TAG, "sen: za dużo próśb nadzorcy (typ %u) — pominięta", m->typ);
    return 1;
}

int klucz_przywroc(const char *haslo, void (*wykonaj)(const struct k1_komunikat *m))
{
    int r = k1_mag_przywroc_klucz(&mag, haslo);
    if (r != K1_MAG_OK)
        return r;
    k1_log(TAG, "klucz danych wrócił po haśle; odłożone prośby: %d", n_odlozonych);
    for (int i = 0; i < n_odlozonych; i++)
        wykonaj(&odlozone[i]);
    n_odlozonych = 0;
    return K1_MAG_OK;
}
