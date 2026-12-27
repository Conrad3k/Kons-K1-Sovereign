/* K1 gui — the notifications (0.32.0, ADR 0128; powiadomienia.h). Two kinds: a new version of K1 waits (aktualizacja.c),
 * and those of a zone's program (POWIADOMIENIE from nadzorca on fd 5: its text in a sealed memfd, checked again here).
 * A zone's is taken only while its window is there and the user's switches let it (K1_UST_POWIADOMIENIA,
 * K1_UST_POWIAD_STREFY); K1 always says which session it is from — in its own words, beside the zone's. It shows for
 * POKAZ_S as a pill (pigulki.c) and waits under the bell (dzwonek.c); with "Nie przeszkadzać" only there. The text is in
 * memory only, and only here: never on a disk, never in the log (numbers). A session that forgets takes its own with it. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "k1_czas.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_teraz.h"
#include "powiadomienia.h"
#include "powitanie.h"

#define POKAZ_S 8.0
#define NR_WERSJI 1 /* K1's only one: a new version */

struct powiad_lista powiadomienia;

static int32_t ust(void)
{
    return k.ustawienia[K1_UST_POWIADOMIENIA];
}

int powiad_cisza(void)
{
    return (ust() & K1_POWIAD_CISZA) != 0;
}

int powiad_wylaczone(void)
{
    return (ust() & K1_POWIAD_WYL) != 0;
}

/* The user's switches: may `skad` show anything? */
static int wolno(int skad)
{
    if (powiad_wylaczone())
        return 0;
    return skad == POWIAD_OD_K1 ? !(ust() & K1_POWIAD_BEZ_WERSJI)
                                : (k1_powiad_strefy(k.ustawienia[K1_UST_POWIAD_STREFY]) >> (skad - 1)) & 1;
}

void powiad_zmiana(void)
{
    gora.brudna = okienko_paska.brudna = 1;
    dzwonek_zmiana();
    pigulki_zmiana();
}

/* The zone's program hears what became of its notification `nr`. */
static void odpowiedz(int skad, uint32_t nr, int co)
{
    if (skad != POWIAD_OD_K1 && nr != 0)
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_POWIADOMIENIE_ODP, (uint32_t)skad, (int32_t)nr, co, 0, 0, 0));
}

static void nowe(const struct powiad *p)
{
    struct powiad_wypadlo w;
    powiad_dodaj(&powiadomienia, p, &w);
    odpowiedz(w.skad, w.nr, K1_POWIAD_ZAMKNIETE);
    k1_log(TAG, "powiadomienie: %s %d — %s, na liście %d", p->skad == POWIAD_OD_K1 ? "nowa wersja K1," : "sesja", p->skad,
           p->do_kiedy > 0 ? "pigułka" : "tylko dzwonek", powiadomienia.n);
    powiad_zmiana();
}

static struct powiad szablon(int skad, uint32_t nr)
{
    return (struct powiad){ .skad = skad, .nr = nr, .czas = (int64_t)time(NULL), .nowe = 1,
                            .do_kiedy = powiad_cisza() || powitanie_trwa() || pigulki_pelne() ? 0 : k1_teraz() + POKAZ_S };
}

/* POWIADOMIENIE from nadzorca (the caller closes fd): zone m->obiekt's number m->a — its text, or taken back. */
void powiad_komunikat(const struct k1_komunikat *m, int fd)
{
    uint8_t b[K1_POWIAD_MAKS];
    int skad = (int)m->obiekt;
    struct powiad p = szablon(skad, (uint32_t)m->a);
    if (m->b == 0) {
        int i = powiad_szukaj(&powiadomienia, skad, (uint32_t)m->a);
        if (i >= 0) {
            powiad_usun(&powiadomienia, i);
            powiad_zmiana();
        }
        return;
    }
    if (!wolno(skad) || okno_aplikacji(POZYCJA_STREFY(skad)) == NULL || fd < 0 || k1_memfd_czytaj(fd, b, (size_t)m->b) != 0 ||
        k1_powiad_czytaj(b, (size_t)m->b, &p.t) != 0) {
        k1_log(TAG, "powiadomienie: sesja %d — pominięte", skad);
        odpowiedz(skad, (uint32_t)m->a, K1_POWIAD_ZAMKNIETE);
        return;
    }
    nowe(&p);
}

/* aktualizacja.c: a new version waits for "Zainstaluj" (jest 1), or none any more. */
void powiad_wersja(int jest)
{
    struct powiad p = szablon(POWIAD_OD_K1, NR_WERSJI);
    int i = powiad_szukaj(&powiadomienia, POWIAD_OD_K1, NR_WERSJI);
    if (jest && wolno(POWIAD_OD_K1))
        nowe(&p);
    else if (!jest && i >= 0) {
        powiad_usun(&powiadomienia, i);
        powiad_zmiana();
    }
}

/* okna.c: the window of zone nr closed, or a new one opened: the zone these were from is over. */
void powiad_koniec_sesji(int nr)
{
    powiad_koniec_strefy(&powiadomienia, nr, !sesja_pamieta(nr));
    powiad_zmiana();
}

/* A setting changed: what must not show any more goes. */
void powiad_ustawienie(int klucz)
{
    if (klucz != K1_UST_POWIADOMIENIA && klucz != K1_UST_POWIAD_STREFY)
        return;
    for (int i = powiadomienia.n - 1; i >= 0; i--)
        if (!wolno(powiadomienia.p[i].skad)) {
            odpowiedz(powiadomienia.p[i].skad, powiadomienia.p[i].nr, K1_POWIAD_ZAMKNIETE);
            powiad_usun(&powiadomienia, i);
        }
    if (powiad_cisza())
        powiad_zdejmij(&powiadomienia);
    if (akt_czeka() && powiad_szukaj(&powiadomienia, POWIAD_OD_K1, NR_WERSJI) < 0 && wolno(POWIAD_OD_K1)) {
        struct powiad p = szablon(POWIAD_OD_K1, NR_WERSJI);
        p.do_kiedy = 0; /* switched on again: under the bell */
        nowe(&p);
    }
    powiad_zmiana();
}

void powiad_kliknij(int i)
{
    struct powiad p;
    if (i < 0 || i >= powiadomienia.n)
        return;
    p = powiadomienia.p[i];
    if (p.skad == POWIAD_OD_K1) { /* it stays until the version is installed */
        powiadomienia.p[i].do_kiedy = 0;
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_OTWORZ_AKTUALIZACJE, 0, 0, 0, 0, 0, 0));
    } else {
        powiad_usun(&powiadomienia, i);
        odpowiedz(p.skad, p.nr, K1_POWIAD_KLIK);
        otworz_aplikacje(POZYCJA_STREFY(p.skad)); /* its window — or the session, opened again */
    }
    k1_log(TAG, "powiadomienie: kliknięte (%s %d)", p.skad == POWIAD_OD_K1 ? "nowa wersja K1," : "sesja", p.skad);
    powiad_zmiana();
}

void powiad_zamknij(int i)
{
    if (i < 0 || i >= powiadomienia.n)
        return;
    odpowiedz(powiadomienia.p[i].skad, powiadomienia.p[i].nr, K1_POWIAD_ZAMKNIETE);
    powiad_usun(&powiadomienia, i);
    k1_log(TAG, "powiadomienie: zamknięte, zostaje %d", powiadomienia.n);
    powiad_zmiana();
}

void powiad_zamknij_wszystkie(void)
{
    for (int i = 0; i < powiadomienia.n; i++)
        odpowiedz(powiadomienia.p[i].skad, powiadomienia.p[i].nr, K1_POWIAD_ZAMKNIETE);
    powiadomienia.n = 0;
    k1_log(TAG, "powiadomienia: lista wyczyszczona");
    powiad_zmiana();
}

/* ---- the words ---- */

/* "teraz", "14:32", "25 gru" */
static void kiedy(int64_t czas, char *b, size_t n)
{
    int64_t t = (int64_t)time(NULL);
    struct k1_data d, dzis;
    k1_czas_warszawa(czas, &d);
    k1_czas_warszawa(t, &dzis);
    if (t >= czas && t - czas < 60)
        snprintf(b, n, "%s", T("teraz"));
    else if (d.dzien == dzis.dzien && d.miesiac == dzis.miesiac)
        snprintf(b, n, "%d:%02d", d.godzina, d.minuta);
    else
        snprintf(b, n, "%d %s", d.dzien, k1_t(k1_miesiac_skrot(d.miesiac)));
}

void powiad_slowa(const struct powiad *p, struct powiad_slowa *s)
{
    char wersja[40];
    memset(s, 0, sizeof *s);
    kiedy(p->czas, s->czas, sizeof s->czas);
    if (p->skad != POWIAD_OD_K1) {
        s->ikona = aplikacje[POZYCJA_STREFY(p->skad)].ikona;
        s->kropka = k1_strefa(p->skad)->kolor;
        nazwa_pozycji(POZYCJA_STREFY(p->skad), s->skad, sizeof s->skad);
        s->tytul = p->t.tytul;
        snprintf(s->tresc, sizeof s->tresc, "%s", p->t.tresc);
        snprintf(s->krotko, sizeof s->krotko, "%s", p->t.tresc);
        return;
    }
    s->ikona = K1_IK_AKTUALIZACJE;
    snprintf(s->skad, sizeof s->skad, "Kons K1"); /* k1: bez tłumaczenia — nazwa systemu */
    s->tytul = T("Jest nowa wersja K1");
    akt_opis(wersja, sizeof wersja, s->tresc, sizeof s->tresc);
    snprintf(s->druga, sizeof s->druga, "%s", T("Komputer uruchomi się ponownie (ok. 30 s)."));
    snprintf(s->krotko, sizeof s->krotko, T("%s czeka: kliknij, aby zainstalować"), wersja);
}
