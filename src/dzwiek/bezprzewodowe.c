/* K1 dzwiek — wireless headphones and speakers (0.31.5, ADR 0127). The Bluetooth service gives a ring as a listener of the
 * microphone does (mikrofon.c): from then on it is the output of K1 — every stream, mixed, with the equalizer and the scene
 * of the headphones and a volume of its own, a period at a time by the clock (there is no card to ask for more), and
 * DZWIEK_NAGRANO after each. Nothing plays: no periods, so that the radio rests. The card closes meanwhile (kodek.c); when
 * the headphones go, it wakes for the streams that play on. The Bluetooth service is not trusted more than any client: its
 * ring is sealed against shrinking and only written. */
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "dzwiek.h"
#include "k1_log.h"
#include "k1_mikrofon.h"
#include "k1_teraz.h"

#define OKRES_S ((double)K1_DZW_OKRES / K1_DZW_CZESTOTLIWOSC)
#define ZAPAS 3       /* periods ahead at the start: what the radio loses now and then is made up from them */
#define SPOZNIONE 6   /* this many behind (the computer was busy, it slept): from now on, not all at once */

static uint8_t *pierscien; /* mapped for writing; NULL: the card is the output */
static int kto = -1;       /* the slot of the client */
static uint32_t zapisane;
static double nastepny;    /* when the next period is due, 0: nothing plays */

int bezprz_gra(void)
{
    return pierscien != NULL;
}

int wyjscie_teraz(void)
{
    return bezprz_gra() ? K1_DZW_WYJSCIE_BLUETOOTH : kontrolki_wyjscie();
}

int karta_potrzebna(void)
{
    return !bezprz_gra() && klienci_strumienie() > 0;
}

static void odmow(int i)
{
    klient_wyslij(i, k1_komunikat_nowy(K1_KOM_DZWIEK_NAGRANO, 0, 0, 1, 0, 0, 0));
}

int bezprz_otworz(int i, int fd, int format)
{
    const size_t bajty = k1_dzw_pierscien_bajty(format, K1_DZW_CZESTOTLIWOSC);
    struct stat st;
    int pieczecie = fd >= 0 ? fcntl(fd, F_GET_SEALS) : -1;
    void *m;
    if (bezprz_gra())
        return -1; /* one output at a time */
    if (fd < 0 || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || bajty == 0 || (uint64_t)st.st_size != bajty ||
        pieczecie < 0 || (pieczecie & (F_SEAL_SHRINK | F_SEAL_GROW)) != (F_SEAL_SHRINK | F_SEAL_GROW) ||
        (m = mmap(NULL, bajty, PROT_WRITE, MAP_SHARED, fd, 0)) == MAP_FAILED) {
        k1_log(TAG, "pierścień słuchawek bezprzewodowych odrzucony");
        odmow(i);
        return 0;
    }
    pierscien = m;
    kto = i;
    zapisane = 0;
    nastepny = 0;
    klienci_bezprzewodowe();
    k1_log(TAG, "wyjście: słuchawki bezprzewodowe");
    klienci_stan_wszystkim();
    return 0;
}

void bezprz_zamknij(int i)
{
    if (!bezprz_gra() || i != kto)
        return;
    munmap(pierscien, k1_dzw_pierscien_bajty(K1_DZW_FORMAT_F32, K1_DZW_CZESTOTLIWOSC));
    pierscien = NULL;
    kto = -1;
    k1_log(TAG, "wyjście: karta (%s)", k1_dzw_wyjscie_nazwa(kontrolki_wyjscie()));
    if (stan_karty != K1_DZW_KARTA_JEST) { /* no card to go on with */
        klienci_zerwij();
    } else if (klienci_strumienie() > 0 && karta_otwarta()) { /* closed: kodek.c asks for it */
        czestotliwosc_dobierz();
        if (karta_obudz() != 0 && kodek_awaria("parametry", k1_teraz()) != 0)
            kodek_zawiodla("parametry");
    }
    klienci_stan_wszystkim();
}

int bezprz_czas(int czas, double t)
{
    int ms;
    if (!bezprz_gra() || klienci_strumienie() == 0)
        return czas;
    ms = nastepny <= t ? 0 : (int)((nastepny - t) * 1000.0) + 1;
    return czas < 0 || ms < czas ? ms : czas;
}

void bezprz_okresowe(double t)
{
    static float suma[K1_DZW_OKRES * K1_DZW_KANALY];
    if (!bezprz_gra())
        return;
    if (klienci_strumienie() == 0) {
        nastepny = 0;
        return;
    }
    if (nastepny <= 0 || t - nastepny > SPOZNIONE * OKRES_S)
        nastepny = t - ZAPAS * OKRES_S;
    while (nastepny <= t && klienci_strumienie() > 0) {
        policz_okres(suma, K1_DZW_OKRES, K1_DZW_CZESTOTLIWOSC, K1_DZW_WYJSCIE_BLUETOOTH);
        k1_mik_do_pierscienia(pierscien, K1_DZW_FORMAT_F32, &zapisane, suma, K1_DZW_OKRES);
        klient_wyslij(kto, k1_komunikat_nowy(K1_KOM_DZWIEK_NAGRANO, 0, (int32_t)K1_DZW_OKRES, 0, 0, 0, 0));
        nastepny += OKRES_S;
    }
}
