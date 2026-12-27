/* K1 nadzorca — the notifications of a zone's programs on their way to the desktop (0.32.0, ADR 0128). A zone's VMM says one
 * (STREFA_POWIAD: its number in the zone, the text in a sealed memfd), nadzorca checks what K1 decides: the zone's row has
 * the permission (K1_ZGODA_POWIADOMIENIA), the text is one of K1 (k1_powiad_czytaj), there are not too many — a burst of
 * SERIA, then one in ODSTEP_S. gui gets it from here with the zone's number (POWIADOMIENIE), never from the VMM; what the
 * user did goes back (STREFA_POWIAD_ODP). What does not pass is answered as closed. The user's switches are gui's. The
 * text is never logged. */
#include "nadzorca.h"

#include "k1_memfd.h"
#include "k1_powiad.h"

#define SERIA 8
#define ODSTEP_S 2.0
#define ZNANYCH 32 /* numbers gui has of one zone: more than its list keeps (gui/powiad_lista.h) */

static struct {
    uint32_t nr[ZNANYCH]; /* 0: free */
    unsigned nastepny;
    double zetony, kiedy;
    unsigned long wszystkie, odmowy;
} strefy[K1_STREFY_MAKS + 1];

static void odpowiedz(int strefa, uint32_t nr, int wynik)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POWIAD_ODP, nr, wynik, 0, 0, 0, 0);
    if (strefa_kanal[strefa] >= 0 && k1_kanal_wyslij(strefa_kanal[strefa], &k, sizeof k, -1) != 0)
        k1_log(TAG, "strefa %d: odpowiedź o powiadomieniu do VMM nieudana", strefa);
}

static uint32_t *znane(int strefa, uint32_t nr)
{
    for (int i = 0; i < ZNANYCH; i++)
        if (strefy[strefa].nr[i] == nr)
            return &strefy[strefa].nr[i];
    return NULL;
}

/* 1: this one may go now. */
static int w_limicie(int strefa)
{
    double t = k1_teraz();
    if (strefy[strefa].kiedy <= 0)
        strefy[strefa].zetony = SERIA;
    else
        strefy[strefa].zetony += (t - strefy[strefa].kiedy) / ODSTEP_S;
    strefy[strefa].kiedy = t;
    if (strefy[strefa].zetony > SERIA)
        strefy[strefa].zetony = SERIA;
    if (strefy[strefa].zetony < 1)
        return 0;
    strefy[strefa].zetony -= 1;
    return 1;
}

/* The text of `fd` checked and copied into a memfd of ours; -1: not one of K1. */
static int tekst(int fd, size_t n)
{
    uint8_t b[K1_POWIAD_MAKS];
    struct k1_powiad p;
    if (fd < 0 || k1_memfd_czytaj(fd, b, n) != 0 || k1_powiad_czytaj(b, n, &p) != 0)
        return -1;
    return k1_memfd_z_danymi("k1-powiadomienie", b, n);
}

/* STREFA_POWIAD from zone `strefa`'s VMM (the caller closes fd). */
void strefa_powiad(int strefa, const struct k1_komunikat *k, int fd)
{
    struct k1_komunikat g = k1_komunikat_nowy(K1_KOM_POWIADOMIENIE, (uint32_t)strefa, (int32_t)k->obiekt, k->a, 0, 0, 0);
    uint32_t *z = znane(strefa, k->obiekt);
    const char *czemu = NULL;
    int kopia = -1;
    if (k->a == 0) { /* its program took it back */
        if (z != NULL) {
            *z = 0;
            if (bateria_kanal >= 0)
                k1_kanal_wyslij(bateria_kanal, &g, sizeof g, -1);
        }
        return;
    }
    if (!k1_strefa_moze(k1_strefa(strefa), K1_ZGODA_POWIADOMIENIA))
        czemu = "bez zgody";
    else if (!w_limicie(strefa))
        czemu = "za często";
    else if ((kopia = tekst(fd, (size_t)k->a)) < 0)
        czemu = "zły tekst";
    else if (bateria_kanal < 0 || k1_kanal_wyslij(bateria_kanal, &g, sizeof g, kopia) != 0)
        czemu = "bez pulpitu";
    if (kopia >= 0)
        close(kopia);
    if (czemu != NULL) {
        if (strefy[strefa].odmowy++ == 0) /* once a zone: a hostile one must not fill the log (the rest: at its end) */
            k1_log(TAG, "strefa %d: powiadomienie pominięte — %s", strefa, czemu);
        odpowiedz(strefa, k->obiekt, K1_POWIAD_ZAMKNIETE);
        return;
    }
    if (z == NULL)
        strefy[strefa].nr[strefy[strefa].nastepny++ % ZNANYCH] = k->obiekt;
    if (strefy[strefa].wszystkie++ == 0)
        k1_log(TAG, "strefa %d: pierwsze powiadomienie", strefa);
}

/* POWIADOMIENIE_ODP from gui: the user clicked or closed number k->a of zone k->obiekt (or its switch is off). */
void strefa_powiad_odp(const struct k1_komunikat *k)
{
    uint32_t *z = znane((int)k->obiekt, (uint32_t)k->a);
    if (z == NULL) /* its zone ended since */
        return;
    *z = 0;
    odpowiedz((int)k->obiekt, (uint32_t)k->a, k->b);
}

void strefa_powiad_koniec(int strefa)
{
    if (strefy[strefa].wszystkie + strefy[strefa].odmowy > 0)
        k1_log(TAG, "strefa %d: powiadomienia %lu, pominięte %lu", strefa, strefy[strefa].wszystkie, strefy[strefa].odmowy);
    memset(&strefy[strefa], 0, sizeof strefy[strefa]);
}
