/* K1 Instalator (window) — when it goes wrong (0.33.6, ADR 0135): the reason in words, what it means for the disk, the details
 * somebody else can read (which medium, where, the kernel's error) and "Zapisz raport na pendrive" — before 0.33.6 the
 * owner of a failing disk saw one sentence and had nothing to send. While the disk writes: a line when it has been silent for
 * long — a slow disk and a hung program looked the same. */
#include <stdio.h>

#include "k1_inst_teksty.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_raport_opis.h"
#include "k1_teraz.h"
#include "instalacja.h"

#define MILCZY_PO_S 20.0 /* the kernel waits 30 s for one command of a disk, then tries it again */

static int raport = K1_RAP_NIC, raport_e;
static int nosnik, mib, blad; /* INST_WYNIK c, d, e */
static double ruch;           /* the last sign of life of the writing program */

void awaria_wynik(const struct k1_komunikat *k)
{
    nosnik = k->c;
    mib = k->d;
    blad = k->e;
    raport = K1_RAP_NIC;
    k1_log(TAG, "kod %d, nośnik %d, %d MiB, błąd jądra %d", (int)k->a, (int)k->c, (int)k->d, (int)k->e);
}

int awaria_raport_mozna(void)
{
    return raport != K1_RAP_ZAPISUJE;
}

void awaria_raport(void)
{
    raport = K1_RAP_ZAPISUJE;
}

void awaria_raport_wynik(const struct k1_komunikat *k)
{
    raport = k->a == 0 ? K1_RAP_ZAPISANY : k->a == K1_INST_BLAD_ZRODLO ? K1_RAP_BRAK_PENDRIVE : K1_RAP_BLAD;
    raport_e = k->a == 0 ? k->c : k->a;
    k1_log(TAG, "raport %s (kod %d)", k->a == 0 ? "zapisany" : "niezapisany", (int)k->a);
}

void postep_ruch(void)
{
    ruch = k1_teraz();
}

int postep_milczy(void)
{
    static double powiedziane; /* the last sign of life the log has a line about */
    double s = k1_teraz() - ruch;
    if (stan != S_POSTEP || s < MILCZY_PO_S)
        return 0;
    if (powiedziane < ruch) {
        powiedziane = ruch;
        k1_log(TAG, "zapis: nośnik nie odpowiada od %d s (%d %%)", (int)s, procent);
    }
    return (int)s;
}

struct linie {
    struct k1_obraz *o;
    enum k1_cz cz;
    int32_t y;
    uint32_t kolor;
};

static int32_t krok(enum k1_cz cz)
{
    return cz == K1_CZ_MALA ? 20 : 24;
}

static void linia(const char *t, int nr, void *kontekst)
{
    const struct linie *l = kontekst;
    k1_tekst(l->o, l->cz, LEWO, l->y + nr * krok(l->cz), t, l->kolor, 0);
}

/* The whole sentence, in as many lines as it takes (the reason was cut with "…" before); the y of the next line. */
static int32_t zdanie(struct k1_obraz *o, enum k1_cz cz, int32_t y, const char *t, uint32_t kolor)
{
    struct linie l = { o, cz, y, kolor };
    return y + k1_zawin(t, apl.szer - 2 * LEWO, cz, linia, &l) * krok(cz);
}

void rysuj_milczenie(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char b[200];
    int s = postep_milczy();
    if (s == 0)
        return;
    snprintf(b, sizeof b, T("Dysk długo nie odpowiada (%d s). K1 próbuje dalej, nie wyłączaj jeszcze komputera."), s / 5 * 5);
    zdanie(o, K1_CZ_MALA, y, b, k1_kolor(m->akcent_tekst, 255));
}

/* "Szczegóły dla pomocy: kod 4, dysk, 802 MB od początku, błąd jądra 5": nothing of the disk's content. */
static void szczegoly(char *b, size_t n)
{
    char gdzie[80] = "", jadro[48] = "";
    if (nosnik != K1_INST_NOSNIK_NIC)
        snprintf(gdzie, sizeof gdzie, nosnik != K1_INST_NOSNIK_ZRODLO ? T(", dysk, %d MB od początku")
                                     : z_plyty                       ? T(", płyta z K1, %d MB od początku")
                                                                     : T(", pendrive z K1, %d MB od początku"), mib);
    if (blad != 0)
        snprintf(jadro, sizeof jadro, T(", błąd jądra %d"), blad);
    snprintf(b, n, T("Szczegóły dla pomocy: kod %d%s%s"), -wynik, gdzie, jadro);
}

void rysuj_blad(struct k1_obraz *o, const struct k1_motyw *m)
{
    char b[200];
    const char *t;
    int pusty = cel == CEL_CALY && procent > K1_INST_PRZED_ZAPISEM && /* the wiping began */
                (wynik == K1_INST_BLAD_ZAPIS || wynik == K1_INST_BLAD_SPRAWDZ || wynik == K1_INST_BLAD_PRZERWANE ||
                 wynik == K1_INST_BLAD_ODCZYT);
    int32_t y;
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, T("Nie udało się"), k1_kolor(m->tekst, 255), 0);
    t = z_plyty && wynik == K1_INST_BLAD_ODCZYT
            ? T("Odczyt z płyty z K1 się nie udał. Wyczyść płytę albo pobierz obraz ISO jeszcze raz.")
            : k1_inst_blad_tekst(wynik);
    y = zdanie(o, K1_CZ_TEKST, GORA + 64, t, k1_kolor(m->tekst, 255)) + 4;
    if (pusty)
        y = zdanie(o, K1_CZ_MALA, y, T("Dysk może być teraz pusty. Spróbuj jeszcze raz: K1 nie zapisuje drugi raz tego, co już na nim jest."),
                   k1_kolor(m->tekst3, 255)) + 4;
    szczegoly(b, sizeof b);
    y = zdanie(o, K1_CZ_MALA, y + 8, b, k1_kolor(m->tekst3, 255)) + 12;
    t = raport == K1_RAP_NIC
            ? T("Raport to zapis pracy systemu i opis sprzętu, bez Twoich plików. Podłącz zwykły pendrive (FAT32), nie ten z K1.")
            : k1_raport_opis(raport, raport_e, b, sizeof b);
    zdanie(o, K1_CZ_MALA, y, t,
           k1_kolor(raport == K1_RAP_BLAD || raport == K1_RAP_BRAK_PENDRIVE ? m->akcent_tekst : m->tekst2, 255));
}
