/* K1 Pliki — the import from a USB stick (0.8.0 step 3, ADR 0031; its own module since 0.30.0): only what the user picks
 * ("Importuj") or a whole folder ("Importuj wszystkie"): pictures (PNG, JPEG) go to Obrazy, other files to Dokumenty, each
 * with the origin "z pendrive'a". The content goes from czytnik to skarbiec in the memfd czytnik made (name + content,
 * sealed): Pliki never read it, skarbiec checks it and finds the type again from the content. Piece by piece (1 MiB):
 * PEN_CZYTAJ(piece) → PEN_PLIK → DOK_NOWY (the first, "more follow") or DOK_KAWALEK → DOK_WYNIK → the next piece …,
 * DOK_KONIEC — one piece in flight, so a file of 4 GB takes as little memory as one of 1 MB. A file already imported (in its
 * folder, "z pendrive'a", the same name, size and time) is skipped, and the time from the stick goes with the file
 * (DOK_CZAS); no room, or no more entries, stops the import with a message that says why. Names and content never reach
 * the log — only counts. Part of Pliki (pliki.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_pendrive.h"
#include "k1_uslugi.h"
#include "pliki.h"

static char komunikat[256];
static struct {
    int nr; /* the stick the files come from */
    uint32_t pliki[K1_PEN_FOLDER_MAKS];
    uint8_t obraz[K1_PEN_FOLDER_MAKS];
    int64_t czas[K1_PEN_FOLDER_MAKS]; /* "changed" on the stick (0: none), kept with the file (0.8.2) */
    int n, i, czeka_skarbiec;
    uint32_t kawalek, kawalkow; /* the piece of the file being imported (0.8.1), of how many */
    int zapisane, do_obrazow, duze, bledy, pominiete;
    uint32_t cel; /* the folder dropped on (0.8.2 step 6); 0: pictures to Obrazy, other files to Dokumenty */
} imp;
int importuje;

/* A file cut off half way (the stick went, czytnik failed): skarbiec deletes its pieces. */
static void porzuc_plik(void)
{
    if (importuje && imp.kawalek > 0)
        do_skarbca(K1_KOM_DOK_KONIEC, 0, 1);
    imp.kawalek = 0;
}

void import_przerwij(int nr)
{
    if (!importuje || imp.nr != nr)
        return;
    porzuc_plik();
    importuje = 0;
}

static const char *plikow(int n)
{
    return k1_odmiana(n, TS("plik"), TS("pliki"), TS("plików"));
}

/* The end of the footer's message: where more goes, *zostalo = the room left (at least 1). */
static char *dalej_komunikat(size_t *zostalo)
{
    size_t d = strlen(komunikat);
    *zostalo = sizeof komunikat - d;
    return komunikat + d;
}

static void import_koniec(void)
{
    const char *gdzie = imp.do_obrazow == imp.zapisane       ? T(" do folderu Obrazy")
                        : imp.do_obrazow == 0                ? T(" do folderu Dokumenty")
                                                             : T(" (zdjęcia do Obrazów, reszta do Dokumentów)");
    const struct k1_dok_wpis *f = wpis(imp.cel);
    int n = imp.zapisane;
    snprintf(komunikat, sizeof komunikat, T("Zaimportowano %d %s%s."), n, plikow(n), n > 0 && imp.cel == 0 ? gdzie : "");
    if (n > 0 && imp.cel != 0) /* dropped on a folder */
        snprintf(komunikat, sizeof komunikat, T("Zaimportowano %d %s do „%s”."), n, plikow(n),
                 imp.cel <= K1_FOLDERY_MAKS ? k1_t(k1_folder_nazwa(imp.cel)) : f != NULL ? f->nazwa : "");
    if (n == 0 && imp.bledy == 0 && imp.duze == 0 && imp.pominiete > 0) /* D3: nothing new */
        komunikat[0] = '\0';
    size_t z;
    char *e = dalej_komunikat(&z);
    if (imp.pominiete > 0) {
        snprintf(e, z, T("%sPominięto %d, już zaimportowane."), komunikat[0] ? " " : "", imp.pominiete);
        e = dalej_komunikat(&z);
    }
    if (imp.duze > 0) {
        snprintf(e, z, T(" Pominięto %d: większe niż 4 GB."), imp.duze);
        e = dalej_komunikat(&z);
    }
    if (imp.bledy > 0)
        snprintf(e, z, T(" Nie udało się: %d."), imp.bledy);
    if (imp.zapisane == 0 && imp.bledy == 0 && imp.pominiete == 0 && imp.duze > 0) /* only too big ones */
        snprintf(komunikat, sizeof komunikat, "%s", imp.duze == 1 ? T("Nie zaimportowano: plik jest większy niż 4 GB.")
                                                                  : T("Nie zaimportowano: pliki są większe niż 4 GB."));
    blad = komunikat;
    importuje = 0;
    k1_log(TAG, "import: koniec — zapisane %d (do Obrazów %d), za duże %d, błędy %d, pominięte %d", imp.zapisane, imp.do_obrazow,
           imp.duze, imp.bledy, imp.pominiete);
}

static void import_dalej(void)
{
    if (imp.i >= imp.n || nosniki[imp.nr].fd < 0) {
        import_koniec();
        return;
    }
    snprintf(komunikat, sizeof komunikat, T("Importowanie: %d z %d…"), imp.i + 1, imp.n);
    blad = komunikat;
    imp.kawalek = 0;
    do_czytnika(imp.nr, K1_KOM_PEN_CZYTAJ, imp.pliki[imp.i], 0);
}

/* D3 (0.8.2 step 2): the file is in `folder` already from an import — "z pendrive'a", the same name, size and time
 * on the stick (a file renamed, changed or put in Kosz since is imported again). */
static int juz_jest(const struct k1_dok_wpis *p, uint32_t folder)
{
    if (p->zmieniono <= 0)
        return 0; /* no time on the stick: nothing to tell the same file by */
    for (int i = 0; i < n_wpisow; i++) {
        const struct k1_dok_wpis *w = &wpisy[i];
        if (w->rozmiar == p->rozmiar && w->zmieniono == p->zmieniono && w->rodzic == folder && w->rodzaj == K1_DOK_PLIK &&
            !k1_dok_w_koszu(w) && w->pochodzenie == K1_POCH_PENDRIVE && k1_dok_nazwy_rowne(w->nazwa, p->nazwa))
            return 1;
    }
    return 0;
}

void pendrive_importuj(int wszystkie, uint32_t folder)
{
    if (importuje || kopia_trwa() || zapis_trwa() || tu.pendrive == 0 || nosniki[tu.pendrive].fd < 0 || (wszystkie && pen_laduje))
        return;
    memset(&imp, 0, sizeof imp);
    imp.nr = tu.pendrive;
    imp.cel = folder;
    for (int i = 0; i < n_widok; i++) {
        const struct k1_dok_wpis *w = wiersz_wpisu(i);
        int obraz = k1_typ_rodzina(w->typ) == K1_RODZINA_OBRAZY;
        if (w->rodzaj != K1_DOK_PLIK || !(wszystkie || k1_zazn_jest(&zazn, w->id)))
            continue;
        if (juz_jest(w, folder != 0 ? folder : obraz ? K1_FOLDER_OBRAZY : K1_FOLDER_DOKUMENTY)) {
            imp.pominiete++;
            continue;
        }
        imp.obraz[imp.n] = (uint8_t)obraz;
        imp.czas[imp.n] = w->zmieniono;
        imp.pliki[imp.n++] = w->id;
    }
    k1_log(TAG, "import: start, %d plików (pominięte: %d — już zaimportowane)", imp.n, imp.pominiete);
    if (imp.n == 0) {
        if (imp.pominiete > 0)
            import_koniec();
        return;
    }
    importuje = 1;
    import_dalej();
}

/* czytnik gave a piece of the file: on to skarbiec — the first as a new file with the origin "z pendrive'a" ("more
 * follow" when it is not all), the others as the next pieces of that write. */
void import_kawalek(int nr, const struct k1_komunikat *k, int fd)
{
    struct k1_komunikat m;
    uint64_t rozmiar = k1_kom_u64(k->d, k->e);
    if (!importuje || nr != imp.nr || imp.czeka_skarbiec || k->obiekt != imp.pliki[imp.i] || (uint32_t)k->c != imp.kawalek)
        return;
    if (imp.kawalek == 0) {
        imp.kawalkow = (uint32_t)((rozmiar + K1_DOK_KAWALEK - 1) / K1_DOK_KAWALEK);
        m = k1_komunikat_nowy(K1_KOM_DOK_NOWY, imp.cel != 0 ? imp.cel : imp.obraz[imp.i] ? K1_FOLDER_OBRAZY : K1_FOLDER_DOKUMENTY, K1_DOK_PLIK, k->a,
                              k->b, K1_POCH_PENDRIVE, imp.kawalkow > 1);
    } else {
        m = k1_komunikat_nowy(K1_KOM_DOK_KAWALEK, 0, k->b, 0, 0, 0, 0);
    }
    if (imp.kawalkow > 1) { /* a large file: how far it is */
        snprintf(komunikat, sizeof komunikat, T("Importowanie: %d z %d… %u z %u MB"), imp.i + 1, imp.n, imp.kawalek + 1,
                 imp.kawalkow);
        blad = komunikat;
    }
    imp.czeka_skarbiec = 1;
    do_skarbca_z_fd(m, fd);
}

/* The file is in skarbiec (or not): the next one. A new file `id` keeps the time it had on the stick (DOK_CZAS, 0.8.2:
 * the next import knows it); its answer comes before the next file's and is only logged when it fails. */
static void nastepny_plik(int zapisany, uint32_t id)
{
    int64_t t = imp.czas[imp.i];
    if (zapisany && id >= K1_DOK_PIERWSZY && t >= 1 && t <= K1_DOK_CZAS_MAKS)
        do_skarbca_z_fd(k1_komunikat_nowy(K1_KOM_DOK_CZAS, id, k1_kom_niskie((uint64_t)t), k1_kom_wysokie((uint64_t)t), 0, 0, 0),
                        -1);
    imp.kawalek = 0;
    if (zapisany) {
        imp.zapisane++;
        imp.do_obrazow += imp.obraz[imp.i];
        if (imp.kawalkow > 1) /* a large file; small ones only in the count at the end (thousands of them, 0.8.2) */
            k1_log(TAG, "import: plik %d z %d zapisany w skarbcu", imp.i + 1, imp.n);
    }
    imp.i++;
    import_dalej();
}

/* No room or no more entries: the rest of the import would fail too — stop, and say why (L16 of plan 0.8.2). */
static void import_przerwany(int wynik)
{
    const char *dlaczego = wynik == K1_DOK_BLAD_PELNO ? T("Za dużo plików i folderów (K1 mieści 16 384)")
                           : miejsce_w_pamieci       ? T("Brak miejsca w pamięci (K1 działa bez nośnika danych)")
                                                     : T("Brak miejsca na pliki");
    imp.bledy += imp.n - imp.i - 1;
    imp.i = imp.n;
    import_koniec();
    snprintf(komunikat, sizeof komunikat, T("%s. Zaimportowano %d z %d."), dlaczego, imp.zapisane, imp.n);
}

int pendrive_wynik_skarbca(const struct k1_komunikat *k)
{
    if (k->a == K1_KOM_DOK_CZAS) { /* the time of an imported file (nastepny_plik) */
        if (k->b != 0)
            k1_log(TAG, "import: czas pliku nie zapisany (wynik %d)", k->b);
        return 1;
    }
    if (!importuje || !imp.czeka_skarbiec ||
        (k->a != K1_KOM_DOK_NOWY && k->a != K1_KOM_DOK_KAWALEK && k->a != K1_KOM_DOK_KONIEC))
        return 0;
    imp.czeka_skarbiec = 0;
    if (k->b != 0) { /* skarbiec dropped the write: its pieces are gone already */
        imp.bledy++;
        imp.kawalek = 0;
        k1_log(TAG, "import: skarbiec odmówił (wynik %d)", k->b);
        if (k->b == K1_SKARB_PELNY || k->b == K1_DOK_BLAD_BRAK_MIEJSCA || k->b == K1_DOK_BLAD_PELNO) {
            import_przerwany(k->b);
            return 1;
        }
        nastepny_plik(0, 0);
        return 1;
    }
    if (k->a == K1_KOM_DOK_KONIEC || imp.kawalkow <= 1) {
        nastepny_plik(1, (uint32_t)k->c);
        return 1;
    }
    if (++imp.kawalek < imp.kawalkow) {
        do_czytnika(imp.nr, K1_KOM_PEN_CZYTAJ, imp.pliki[imp.i], (int32_t)imp.kawalek);
    } else {
        imp.czeka_skarbiec = 1;
        do_skarbca(K1_KOM_DOK_KONIEC, 0, 0);
    }
    return 1;
}

/* czytnik could not give a piece: the next file. */
void import_bez_kawalka(int nr, const struct k1_komunikat *k)
{
    if (!importuje || nr != imp.nr || k->obiekt != imp.pliki[imp.i] || imp.czeka_skarbiec)
        return;
    if (k->b == K1_PEN_BLAD_DUZY)
        imp.duze++;
    else
        imp.bledy++;
    k1_log(TAG, "import: czytnik nie dał pliku (wynik %d)", k->b);
    porzuc_plik();
    imp.i++;
    import_dalej();
}
