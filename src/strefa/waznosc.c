/* K1 strefa — what the zone says of itself for the computer's memory (ADR 0044, 0137): how much of it K1 holds and how much its
 * guest has free (STREFA_PAMIEC), and how much the zone matters now (STREFA_WAZNOSC) — whether anybody sees or hears it, and how
 * long its programs wait for memory. Hints only: nadzorca's rozdzielacz orders the zones by them, the sandbox's memory.max stays.
 * The numbers go every second (every 5 s from a zone nobody sees); a change of the importance at once. The main thread. */
#include <stdint.h>

#include "k1_kanal.h"
#include "k1_teraz.h"
#include "okno.h"
#include "polaczenia.h"
#include "pomiar.h"
#include "strefa.h"

#define GRA_JESZCZE_S 10.0 /* the silence between two songs is still playing */
#define ZMIANA_CO_S 0.25   /* STREFA_WAZNOSC at most this often */
#define NACISK_WAZNY_S 3.0 /* a guest that stopped telling waits no more */

static int nacisk; /* ms of the last second the guest's programs waited for memory ("nacisk"; under mz.zamek) */
static double nacisk_t;

void waznosc_nacisk(uint32_t ms)
{
    nacisk = ms > K1_STREFA_NACISK_MAKS ? K1_STREFA_NACISK_MAKS : (int)ms;
    nacisk_t = k1_teraz();
    obudz();
}

/* 1: nobody sees the window and nothing happens — the numbers may be older. */
int waznosc_cicho(void)
{
    return mz.tryb == 0 && !mz.zamykana && okno_niewidoczne() && !balon_pracuje();
}

static int jak_wazna(void)
{
    static double gralo_t;
    double t = k1_teraz();
    if (dzwiek_gra())
        gralo_t = t;
    if (!mz.opis->okno) /* the download zone: it works for K1, though nobody sees it */
        return K1_WAZNOSC_GRA;
    if (!okno_niewidoczne())
        return K1_WAZNOSC_WIDOCZNA;
    return gralo_t > 0 && t - gralo_t < GRA_JESZCZE_S ? K1_WAZNOSC_GRA : K1_WAZNOSC_UKRYTA;
}

static void wyslij(const struct k1_komunikat *k)
{
    if (k1_kanal_wyslij(FD_NADZORCA, k, sizeof *k, -1) != 0)
        mz.nieznane++;
}

void waznosc_krok(void)
{
    static int byla = -1, byl_nacisk;
    static double t, t_pamiec;
    int cicho = waznosc_cicho(), w, n;
    struct balon_stan b;
    struct k1_komunikat k;
    zamek_wez("balon: krok");
    w = jak_wazna();
    if (nacisk > 0 && k1_teraz() - nacisk_t > NACISK_WAZNY_S)
        nacisk = 0;
    n = nacisk;
    zamek_oddaj();
    if ((w != byla || n != byl_nacisk) && k1_teraz() - t >= ZMIANA_CO_S) {
        k = k1_komunikat_nowy(K1_KOM_STREFA_WAZNOSC, 0, w, n, 0, 0, 0);
        wyslij(&k);
        if (w != byla) /* the numbers of a zone nobody saw are up to 15 s old */
            t_pamiec = 0;
        byla = w, byl_nacisk = n, t = k1_teraz();
    }
    if (k1_teraz() - t_pamiec < (cicho ? 5.0 : 1.0))
        return;
    t_pamiec = k1_teraz();
    zamek_wez("balon: krok");
    balon_krok(balon_pracuje() || n > 0 ? 1.0 : cicho ? 15.0 : 5.0);
    balon_stan(&b);
    vsock_liczniki();
    zamek_oddaj();
    pomiar_loguj(); /* 0.10.11 step 1: the picture's way, every 10 s (its own lock) */
    k = k1_komunikat_nowy(K1_KOM_STREFA_PAMIEC, 0, (int32_t)b.w_k1_mib, (int32_t)b.dostepna_mib, (int32_t)b.balon_mib,
                          (int32_t)b.cel_mib, (int32_t)(b.oddane_mib > INT32_MAX ? INT32_MAX : b.oddane_mib));
    wyslij(&k);
}
