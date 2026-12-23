/* K1 gui — "Otwórz" and "Zapisz jako" of a program in a zone (0.28.5, ADR 0105): nadzorca says that the program of a zone
 * wants to open or save a file (OKNO_PLIKOW), and K1's own window "Wybór pliku" opens for it — only when the user clicked
 * or pressed a key in that window in the last GEST_S and not before the last such window closed (ekran counts:
 * STREFA_GEST), so a program cannot put windows on the screen by itself; else its own window opens in the zone (ODMOWA).
 * What the user picks goes from skarbiec to the zone: a file to open (DOK_DO_STREFY, K1_PS_TRYB_OKNO), a place to save
 * (skarbiec tells nadzorca itself); "Anuluj" — ANULOWANE to nadzorca. One window at a time: skarbiec has one picker. */
#include <string.h>
#include <unistd.h>

#include "gui.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_teraz.h"

#define GEST_S 30

enum { P_BRAK = 0, P_GEST, P_OKNO, P_PORZUCONA }; /* none; ekran asked; the picker is open; …for a zone that ended */

static struct {
    int stan, strefa, rodzaj; /* K1_OKNO_* */
    char nazwa[K1_DOK_NAZWA];
} prosba;
static double zamkniete[K1_STREFY_MAKS + 1]; /* when the last window for the zone's program closed */

int prosba_trwa(void)
{
    return prosba.stan == P_GEST || prosba.stan == P_OKNO;
}

static void nic(int strefa, int wynik)
{
    k1_log(TAG, "okno programu: sesja %d — %s", strefa, wynik == K1_OKNO_ANULOWANE ? "anulowane" : "odmowa");
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_OKNO_PLIKOW_ODP, (uint32_t)strefa, wynik, 0, 0, 0, 0));
}

/* OKNO_PLIKOW from nadzorca: the program of zone m->obiekt opens a file, or saves one under the name in fd. */
void prosba_komunikat(const struct k1_komunikat *m, int fd)
{
    int strefa = (int)m->obiekt;
    char nazwa[K1_DOK_NAZWA] = { 0 };
    if (prosba_trwa() || okno_wybiera() || skarb_fd < 0 ||
        (m->b > 0 && (fd < 0 || k1_memfd_czytaj(fd, nazwa, (size_t)m->b) != 0 || !k1_dok_nazwa_poprawna(nazwa, (size_t)m->b)))) {
        nic(strefa, K1_OKNO_ODMOWA);
        return;
    }
    prosba.stan = P_GEST, prosba.strefa = strefa, prosba.rodzaj = m->a;
    memcpy(prosba.nazwa, nazwa, sizeof nazwa);
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_STREFA_GEST, 0, strefa, 0, 0, 0, 0));
}

/* STREFA_GEST: the user's last click or key in the window of zone m->a was m->b seconds ago. */
void prosba_gest(const struct k1_komunikat *m)
{
    struct k1_komunikat w = k1_komunikat_nowy(K1_KOM_DOK_WYBIERZ, 0, 0, 0, m->a, (int32_t)strlen(prosba.nazwa), 0);
    int fd = -1, swiezy = m->b >= 0 && m->b <= GEST_S && k1_teraz() - (double)m->b >= zamkniete[m->a] - 1.0; /* whole seconds */
    if (prosba.stan != P_GEST || prosba.strefa != m->a)
        return;
    k1_log(TAG, "okno programu: sesja %d chce %s plik — gest %d s temu: %s", m->a,
           prosba.rodzaj == K1_OKNO_OTWORZ ? "otworzyć" : "zapisać", (int)m->b, swiezy ? "wybór pliku" : "bez okna K1");
    if (swiezy && w.d > 0)
        swiezy = (fd = k1_memfd_z_danymi("k1-nazwa", prosba.nazwa, (size_t)w.d)) >= 0;
    if (swiezy && k1_kanal_wyslij(skarb_fd, &w, sizeof w, fd) == 0) {
        prosba.stan = P_OKNO;
    } else {
        prosba.stan = P_BRAK;
        nic(m->a, K1_OKNO_ODMOWA);
    }
    if (fd >= 0)
        close(fd);
}

/* skarbiec could not open the picker (an application's is open). */
void prosba_odmowa(void)
{
    if (prosba.stan != P_OKNO)
        return;
    prosba.stan = P_BRAK;
    nic(prosba.strefa, K1_OKNO_ODMOWA);
}

/* DOK_WYBRANY: 1 when it was a window of a program. */
int prosba_wybrano(const struct k1_komunikat *m)
{
    const struct okno *o = okno_aplikacji(POZYCJA_STREFY(prosba.strefa));
    int stan = prosba.stan;
    if (stan != P_OKNO && stan != P_PORZUCONA)
        return 0;
    prosba.stan = P_BRAK;
    zamkniete[prosba.strefa] = k1_teraz();
    if (stan == P_PORZUCONA)
        return 1;
    if (m->obiekt != 0)
        plik_id_do_strefy(m->obiekt, prosba.strefa, K1_PS_TRYB_OKNO);
    else if (m->a == 0)
        nic(prosba.strefa, K1_OKNO_ANULOWANE);
    if (o != NULL)
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_AKTYWUJ_OKNO, o->id, 0, 0, 0, 0, 0));
    return 1;
}

/* The window of zone z closed: what its program asked for is nobody's now. */
void prosba_koniec(int z)
{
    if (prosba_trwa() && prosba.strefa == z)
        prosba.stan = prosba.stan == P_OKNO ? P_PORZUCONA : P_BRAK;
}
