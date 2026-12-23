/* K1 Wybór pliku — "Zapisz jako" of a program in a zone (0.28.5, ADR 0105; the owner's sketch C): the same window, but
 * the user picks a folder and a name. Here: the field of the name (its caret before the ending, so that typing changes
 * "Bez nazwy 1" and keeps ".odt"; the first key replaces the whole of it), the folder it starts in, and the question when
 * a file of that name is there already. A click on a file takes its name. What the user agreed to goes to skarbiec
 * (dane.c: miejsce), which checks the name again. Part of Wybór pliku (wybor.h). */
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <linux/input-event-codes.h>

#include "k1_jezyk.h"
#include "k1_klawiatura.h"
#include "k1_log.h"
#include "k1_opis_klient.h"
#include "wybor.h"

#define MAKS (K1_DOK_NAZWA - 1)

static struct {
    char t[K1_DOK_NAZWA];
    size_t dl, kur; /* the caret: typed text goes here */
    int calosc;     /* the part before the ending is selected: the first key replaces it */
} pole;
static int pytanie; /* "Zastąpić?" is shown instead of the field */

/* Where the ending of the name starts (".odt"; the name's end when it has none). */
static size_t koncowka(void)
{
    const char *k = strrchr(pole.t, '.');
    return k != NULL && k != pole.t && k[1] != '\0' ? (size_t)(k - pole.t) : pole.dl;
}

void zapis_nazwa(const char *nazwa)
{
    snprintf(pole.t, sizeof pole.t, "%s", nazwa);
    pole.dl = strlen(pole.t);
    pole.kur = koncowka();
    pole.calosc = pole.kur > 0;
    pytanie = 0;
}

/* The folder the window opens in: by the ending of the name (a type is known only from a content, skarbiec's). */
uint32_t zapis_folder(void)
{
    static const struct {
        const char *koniec;
        uint32_t folder;
    } t[] = {
        { ".png", K1_FOLDER_OBRAZY }, { ".jpg", K1_FOLDER_OBRAZY }, /* k1: bez tłumaczenia — końcówka */
        { ".jpeg", K1_FOLDER_OBRAZY }, { ".webp", K1_FOLDER_OBRAZY }, /* k1: bez tłumaczenia — końcówka */
        { ".gif", K1_FOLDER_OBRAZY }, { ".svg", K1_FOLDER_OBRAZY }, /* k1: bez tłumaczenia — końcówka */
        { ".mp3", K1_FOLDER_MUZYKA }, { ".flac", K1_FOLDER_MUZYKA }, /* k1: bez tłumaczenia — końcówka */
        { ".ogg", K1_FOLDER_MUZYKA }, { ".mp4", K1_FOLDER_WIDEO }, /* k1: bez tłumaczenia — końcówka */
        { ".webm", K1_FOLDER_WIDEO }, { ".mkv", K1_FOLDER_WIDEO }, /* k1: bez tłumaczenia — końcówka */
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (strcasecmp(pole.t + koncowka(), t[i].koniec) == 0)
            return t[i].folder;
    return K1_FOLDER_DOKUMENTY;
}

int zapis_mozna(void)
{
    return prosba.jest && k1_dok_nazwa_poprawna(pole.t, pole.dl);
}

int zapis_pyta(void)
{
    return pytanie;
}

void zapis_pytaj(int tak)
{
    pytanie = tak;
}

/* "Zapisz" (or, `zastap`, "Zastąp"): the place to skarbiec — or the question first. */
void zapis_zapisz(uint32_t folder, int zastap)
{
    const struct k1_dok_wpis *w = NULL;
    if (!zapis_mozna())
        return;
    for (int i = 0; i < n_wpisow; i++)
        if (wpisy[i].rodzic == folder && wpisy[i].kosz == 0 && k1_dok_nazwy_rowne(wpisy[i].nazwa, pole.t))
            w = &wpisy[i];
    if (w != NULL && w->rodzaj == K1_DOK_FOLDER) {
        blad = T("Tak nazywa się tu folder. Wpisz inną nazwę.");
        return;
    }
    if (w != NULL && !zastap) {
        pytanie = 1;
        k1_log(TAG, "plik o tej nazwie już jest — pytanie");
        return;
    }
    miejsce(folder, pole.t, pole.dl, zastap);
}

/* ---- keys ---- */

/* A key at the caret: k1_pole_klawisz on the part before it. */
static int wpisz(unsigned kod, unsigned mody)
{
    char lewa[K1_DOK_NAZWA], prawa[K1_DOK_NAZWA];
    size_t dl = pole.kur, reszta = pole.dl - pole.kur;
    memcpy(lewa, pole.t, dl);
    lewa[dl] = '\0';
    memcpy(prawa, pole.t + pole.kur, reszta + 1);
    if (!k1_pole_klawisz(lewa, &dl, MAKS - reszta, kod, mody))
        return 0;
    memcpy(pole.t, lewa, dl);
    memcpy(pole.t + dl, prawa, reszta + 1);
    pole.kur = dl, pole.dl = dl + reszta;
    return 1;
}

static void przesun(int o)
{
    pole.calosc = 0;
    if (o < 0 && pole.kur > 0)
        do
            pole.kur--;
        while (pole.kur > 0 && ((unsigned char)pole.t[pole.kur] & 0xc0) == 0x80);
    else if (o > 0 && pole.kur < pole.dl)
        do
            pole.kur++;
        while (pole.kur < pole.dl && ((unsigned char)pole.t[pole.kur] & 0xc0) == 0x80);
}

/* 1: a key of the field (the text, the caret). */
int zapis_klawisz(unsigned kod, unsigned mody)
{
    if (kod == KEY_LEFT || kod == KEY_RIGHT) {
        przesun(kod == KEY_LEFT ? -1 : 1);
        return 1;
    }
    if (kod == KEY_HOME || kod == KEY_END) {
        pole.calosc = 0;
        pole.kur = kod == KEY_HOME ? 0 : pole.dl;
        return 1;
    }
    if (kod == KEY_DELETE) {
        size_t przed = pole.kur;
        if (!pole.calosc)
            przesun(1);
        if (pole.calosc || pole.kur > przed)
            wpisz(KEY_BACKSPACE, 0);
        return 1;
    }
    if (pole.calosc && (k1_znak_klawisza(kod, mody) >= 0x20 || kod == KEY_BACKSPACE)) {
        memmove(pole.t, pole.t + pole.kur, pole.dl - pole.kur + 1); /* the selected name goes */
        pole.dl -= pole.kur, pole.kur = 0, pole.calosc = 0;
        if (kod == KEY_BACKSPACE)
            return 1;
    }
    return wpisz(kod, mody);
}

void zapis_wklej(const char *t, size_t n)
{
    char lewa[K1_DOK_NAZWA], prawa[K1_DOK_NAZWA];
    size_t dl = pole.calosc ? 0 : pole.kur, reszta = pole.dl - pole.kur;
    memcpy(lewa, pole.t, dl);
    lewa[dl] = '\0';
    memcpy(prawa, pole.t + pole.kur, reszta + 1);
    k1_pole_wklej(lewa, &dl, MAKS - reszta, t, n);
    memcpy(pole.t, lewa, dl);
    memcpy(pole.t + dl, prawa, reszta + 1);
    pole.kur = dl, pole.dl = dl + reszta, pole.calosc = 0;
}

/* ---- drawing ---- */

/* The field from x to `prawa` (the buttons), or the question. */
void zapis_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w)
{
    char lewa[K1_DOK_NAZWA], b[K1_DOK_NAZWA + 64];
    size_t od = 0;
    int32_t do_kursora;
    if (pytanie) {
        snprintf(b, sizeof b, T("„%s” już tu jest. Zastąpić?"), pole.t);
        k1_tekst(o, K1_CZ_TEKST_MOCNA, x, y + 14, b, k1_kolor(m->tekst, 255), w);
        k1_tekst(o, K1_CZ_MALA, x, y + 32, T("Poprzedni plik trafi do Kosza."), k1_kolor(m->tekst2, 255), w);
        return;
    }
    k1_zaokraglony(o, (float)x, (float)y, (float)w, PRZYCISK_H, 8, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)x, (float)y, (float)w, PRZYCISK_H, 8, 1.5f, k1_kolor(m->akcent, 255));
    for (;;) { /* a long name: its part around the caret */
        memcpy(lewa, pole.t + od, pole.kur - od);
        lewa[pole.kur - od] = '\0';
        do_kursora = k1_tekst_szer(K1_CZ_TEKST, lewa);
        if (do_kursora <= w - 40 || od >= pole.kur)
            break;
        do
            od++;
        while (od < pole.kur && ((unsigned char)pole.t[od] & 0xc0) == 0x80);
    }
    if (pole.calosc)
        k1_zaokraglony(o, (float)x + 10, (float)y + 6, (float)do_kursora + 4, PRZYCISK_H - 12, 4, k1_kolor(m->akcent, 70));
    k1_tekst(o, K1_CZ_TEKST, x + 12, y + 22, pole.t + od, k1_kolor(m->tekst, 255), w - 24);
    if (!pole.calosc)
        k1_prostokat(o, x + 12 + do_kursora, y + 8, 1, PRZYCISK_H - 16, k1_kolor(m->tekst, 255));
    k1_el(K1_EL_POLE, "Nazwa pliku", x, y, w, PRZYCISK_H, 0); /* k1: opis ekranu */
}
