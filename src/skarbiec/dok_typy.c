/* K1 skarbiec — the types of files saved before this K1 knew them (0.28.5, ADR 0104): a .docx kept as "Archiwum ZIP",
 * a film kept as "Plik". After a start of a new version of K1 the files of the general types are looked at once more,
 * a few at a time in the quiet moments (przerwy.c), and only their entries change — never the content, nor the time of
 * the last change. Object "rozpoznane" holds the build time of the K1 that did it. Part of skarbiec (dok_wew.h). */
#include "dok_wew.h"
#include "k1_bajty.h"
#include "k1_log.h"
#include "skarbiec.h"

#define OBIEKT "rozpoznane"
#define PLIKOW_NARAZ 32 /* files in one step; */
#define BAJTOW_NARAZ (4u << 20) /* …or this much read of them */

static struct {
    int trwa, sprawdzone, zmienione;
    uint32_t ostatni; /* the files up to this number are done */
} tp;

void dok_typy_zacznij(void)
{
    uint8_t b[8];
    uint32_t dl;
    int zrobione = ob_czytaj(WL, OBIEKT, b, sizeof b, &dl) == K1_MAG_OK && dl == sizeof b &&
                   (int64_t)k1_c64(b) == (int64_t)K1_CZAS_BUDOWY;
    tp.trwa = !zrobione;
    tp.sprawdzone = tp.zmienione = 0;
    tp.ostatni = 0;
}

int dok_typy_czeka(void)
{
    return tp.trwa;
}

/* The file with the lowest number above `po` whose type may be a more exact one, or -1. */
static int nastepny_ogolny(uint32_t po)
{
    int naj = -1;
    for (int i = 0; i < n_wpisow; i++)
        if (wpisy[i].id > po && wpisy[i].rodzaj == K1_DOK_PLIK && wpisy[i].rozmiar > 0 &&
            (wpisy[i].typ == K1_TYP_INNY || wpisy[i].typ == K1_TYP_ZIP || wpisy[i].typ == K1_TYP_TEKST) &&
            (naj < 0 || wpisy[i].id < wpisy[naj].id))
            naj = i;
    return naj;
}

static void koniec(void)
{
    uint8_t b[8];
    tp.trwa = 0;
    if (tp.sprawdzone == 0) /* nothing read: the next start asks as cheaply */
        return;
    k1_z64(b, (uint64_t)K1_CZAS_BUDOWY);
    ob_zapisz(WL, OBIEKT, b, sizeof b); /* failing: once more after the next start */
    if (tp.zmienione > 0)
        k1_log(TAG, "pliki: rozpoznane na nowo %d z %d", tp.zmienione, tp.sprawdzone);
}

int dok_typy_krok(void)
{
    uint64_t bajty = 0;
    if (!tp.trwa)
        return 0;
    for (int n = 0; n < PLIKOW_NARAZ && bajty < BAJTOW_NARAZ; n++) {
        int i = nastepny_ogolny(tp.ostatni), typ;
        if (i < 0) {
            koniec();
            return tp.zmienione > 0;
        }
        tp.ostatni = wpisy[i].id;
        tp.sprawdzone++;
        typ = dok_typ_tresci(&wpisy[i]);
        bajty += wpisy[i].rozmiar < K1_DOK_KAWALEK ? wpisy[i].rozmiar : K1_DOK_KAWALEK;
        if (typ != wpisy[i].typ) {
            struct k1_dok_wpis w = wpisy[i];
            w.typ = (uint8_t)typ;
            if (zapisz_wpis(&w) == 0) {
                wpisy[i] = w;
                tp.zmienione++;
            }
        }
    }
    return 0;
}
