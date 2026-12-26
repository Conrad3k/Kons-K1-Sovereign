/* K1 gui — the desktop layer (0.7.5, ADR 0028; owner's sketch A "Kafelki"): one full-screen surface that ekran puts
 * right above the wallpaper and below the windows. Icons of applications, Kosz and the files of the Pulpit folder
 * (0.8.0, pliki.c) lie in a grid of cells (rozmieszczenie.h): a tile in the colour of the windows (light / dark theme)
 * with the line icon, the name under it in cream on a soft dark pill (it lies on the wallpaper; 0.10.7, D6). Click
 * selects, a double click opens, dragging moves an icon to another cell (an icon already there swaps places), the
 * right button opens the menu of the icon or of the desktop. A file dragged over Kosz or a folder of Pulpit (0.8.2
 * step 6): that cell is outlined, a see-through tile and the sign of what a drop does follow the pointer (the table of
 * dragging, przybornik k1_przeciaganie) — dropped, it goes there (pliki.c), or the window asks first (a folder into
 * Kosz, D8). More files than cells (L19): the last free cell shows "Jeszcze n". Between windows (0.11.0 step 4, ADR
 * 0052; D6: A): a file of Pulpit dragged over Pliki or a browser session's window — ekran says so (GDZIE: the icon
 * goes back to its cell, the other window draws) and where it was dropped (KONIEC: a session — a copy of it); files of
 * Pliki dragged over the desktop come as UPUSZCZANIE — the sign at the pointer, the target outlined, and at the drop
 * where it goes (PRZECIAGANIE_CEL: Pulpit, one of its folders, Kosz) — Pliki does it (the desktop sees only Pulpit).
 *
 * Only what changed is drawn and committed (k1_pow_zatwierdz_obszar): the half being drawn is two commits old, so a
 * change is drawn twice — now and in the next frame (brud_poprz). The grid, the screen's description and the log of
 * the icons: pulpit_siatka.c (0.21.5). */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "pulpit_wew.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_przeciaganie.h"
#include "k1_teraz.h"
#include "k1_wycinek.h"
#include "powitanie.h"

#define DWUKLIK 0.45     /* s between the two clicks of a double click */

static struct prost brud, brud_poprz; /* to draw now; drawn in the previous frame (w = 0: nothing) */
static uint32_t najechana; /* an icon key (rozmieszczenie.h), 0 = none; the selection: pulpit_zazn.c (0.21.5) */
static struct {
    uint32_t klucz;  /* icon pressed with the left button (0: none) */
    int32_t x, y;    /* where */
    int ciagnie;     /* moved far enough: dragging */
    int kol, wiersz; /* the cell under the pointer while dragging */
    int grupa;       /* 0.21.5 (#22): pressed on one of many selected icons — they move together */
    int grupa_ok;    /* the group fits where it is dragged (rozm_grupa_mozna) */
} wcisk;
static struct { uint32_t klucz; double t; } klik; /* the last click, for a double click */
static struct {
    int jest, zrodlo, ile, folderow; /* 0.11.0 step 4: files of Pliki over the desktop (UPUSZCZANIE_CO) */
    uint32_t skad;                   /* the folder they lie in */
} obcy;
static struct {
    int poza;           /* 0.11.0 step 4: the file dragged is over another window (ekran's GDZIE) */
    double koniec;      /* dropped there: ekran says where (KONIEC) until KONIEC_S after (0: no) */
    uint32_t klucz;
} miedzy;
#define KONIEC_S 3.0
static struct {
    int cel;            /* K1_PC_* under a file dragged (0: none — the icon only moves) */
    uint32_t cel_klucz; /* Kosz, or the folder's icon */
    int32_t px, py;     /* the pointer */
    struct k1_prz_ocena oc;
} upusc;
#define DUCH_W 340 /* the see-through tile and the sign at the pointer: the rectangle redrawn as it moves */
#define DUCH_H (KAFEL + 8 + K1_PRZ_ZNAK_WYS + 32)

int pulpit_wierszy(void)
{
    int n = (k.wys_ekranu - SIATKA_Y - DOL) / KOM_H;
    return n < 1 ? 1 : (n > ROZM_KOMORKA_MAKS + 1 ? ROZM_KOMORKA_MAKS + 1 : n);
}

static void dodaj_brud(struct prost r)
{
    int32_t x1, y1;
    if (r.w <= 0 || r.h <= 0)
        return;
    if (brud.w <= 0) {
        brud = r;
    } else {
        x1 = r.x + r.w > brud.x + brud.w ? r.x + r.w : brud.x + brud.w;
        y1 = r.y + r.h > brud.y + brud.h ? r.y + r.h : brud.y + brud.h;
        brud.x = r.x < brud.x ? r.x : brud.x;
        brud.y = r.y < brud.y ? r.y : brud.y;
        brud.w = x1 - brud.x;
        brud.h = y1 - brud.y;
    }
    pulpit.brudna = 1;
}

static void uszkodz_komorke(int kol, int wiersz)
{
    struct prost r = komorka(kol, wiersz);
    r.x -= 8; /* the tile's shadow */
    r.y -= 8;
    r.w += 16;
    r.h += 16;
    dodaj_brud(r);
}

static void uszkodz_ikone(uint32_t klucz)
{
    int kol, wiersz;
    if (klucz != 0 && komorka_klucza(klucz, &kol, &wiersz) == 0)
        uszkodz_komorke(kol, wiersz);
}

void pulpit_brud(struct prost r)
{
    dodaj_brud(r);
}

void pulpit_uszkodz_ikone(uint32_t klucz)
{
    uszkodz_ikone(klucz);
}

static void uszkodz_ducha(void)
{
    dodaj_brud((struct prost){ upusc.px - 8, upusc.py, DUCH_W, DUCH_H });
}

void pulpit_wszystko(void)
{
    dodaj_brud((struct prost){ 0, 0, k.szer_ekranu, k.wys_ekranu });
}

static void wcisk_sprawdz(void) /* the pressed icon went away (its file deleted, an app removed): no press (B6) */
{
    if (wcisk.klucz != 0 && rozm_ikona(&rozm, wcisk.klucz) < 0)
        memset(&wcisk, 0, sizeof wcisk);
}

/* The cell an icon is drawn in: while dragging, the dragged one under the pointer and the one there in its place. */
static void miejsce(int i, int *kol, int *wiersz)
{
    const struct rozm_ikona *ik = &rozm.ikony[i];
    *kol = ik->kol;
    *wiersz = ik->wiersz;
    if (!wcisk.ciagnie)
        return;
    if (wcisk.grupa) { /* 0.21.5: every selected icon by the pressed one's offset, when the group fits there */
        int j = rozm_ikona(&rozm, wcisk.klucz);
        if (wcisk.grupa_ok && zazn_jest(ik->klucz)) {
            *kol += wcisk.kol - rozm.ikony[j].kol;
            *wiersz += wcisk.wiersz - rozm.ikony[j].wiersz;
        }
        return;
    }
    if (ik->klucz == wcisk.klucz) {
        *kol = wcisk.kol;
        *wiersz = wcisk.wiersz;
    } else if (ik->kol == wcisk.kol && ik->wiersz == wcisk.wiersz) {
        int j = rozm_ikona(&rozm, wcisk.klucz);
        *kol = rozm.ikony[j].kol;
        *wiersz = rozm.ikony[j].wiersz;
    }
}

/* One icon in `o` (a part of the layer whose top left is (ox, oy) on the screen). */
static void ikona(struct k1_obraz *o, int32_t ox, int32_t oy, uint32_t klucz, int kol, int wiersz)
{
    const struct k1_motyw *m = motyw();
    int ciemny = k.ustawienia[K1_UST_MOTYW] != 0, zazn = zazn_jest(klucz), nad = klucz == najechana;
    struct prost c = komorka(kol, wiersz);
    float x = (float)(c.x - ox), y = (float)(c.y - oy), cx = x + KOM_W / 2.0f;
    const char *nazwa = ikona_nazwa(klucz);
    int32_t sz = k1_tekst_szer(K1_CZ_MALA_MOCNA, nazwa), szw = sz < KOM_W - 4 ? sz : KOM_W - 4, tx = (int32_t)cx - szw / 2;
    int32_t pad = (KOM_W - szw) / 2 < 6 ? (KOM_W - szw) / 2 : 6;
    if (zazn || nad) { /* the selection follows the theme too: light — cream, dark — night */
        uint32_t tlo = ciemny ? k1_kolor(K1_NOC, zazn ? 110 : 60) : k1_kolor(K1_KREM, zazn ? 46 : 24);
        k1_zaokraglony(o, x, y, KOM_W, KOM_H - 4, 10, tlo);
        if (zazn)
            k1_obrys(o, x, y, KOM_W, KOM_H - 4, 10, 1.25f, k1_kolor(K1_KREM, ciemny ? 90 : 150));
    }
    if ((wcisk.ciagnie || obcy.jest) && upusc.cel != 0 && klucz == upusc.cel_klucz) { /* a drop goes here (0.8.2 step 6) */
        k1_zaokraglony(o, x, y, KOM_W, KOM_H - 4, 10, k1_kolor(K1_KREM, 70));
        k1_obrys(o, x, y, KOM_W, KOM_H - 4, 10, 2.0f, k1_kolor(K1_KREM, 255));
    }
    k1_cien(o, cx - KAFEL / 2.0f, y + 8, KAFEL, KAFEL, 14, 3, 10, 70);
    k1_zaokraglony(o, cx - KAFEL / 2.0f, y + 8, KAFEL, KAFEL, 14, k1_kolor(m->tlo, klucz == KLUCZ_WIECEJ ? 140 : 245));
    k1_obrys(o, cx - KAFEL / 2.0f, y + 8, KAFEL, KAFEL, 14, 1.0f, k1_kolor(m->tekst, 22));
    if (klucz == KLUCZ_WIECEJ) { /* L19: "+12" in the tile */
        char t[16];
        snprintf(t, sizeof t, "+%d", pliki_ukryte());
        k1_tekst(o, K1_CZ_TEKST_MOCNA, (int32_t)cx - k1_tekst_szer(K1_CZ_TEKST_MOCNA, t) / 2, (int32_t)y + 40, t,
                 k1_kolor(m->tekst, 255), KAFEL - 4);
    } else {
        if (pozycja_klucza(klucz))
            ikona_pozycji(o, pozycja_klucza(klucz), cx - 14, y + 20, 28, k1_kolor(m->tekst, 255));
        else
            k1_ikona(o, ikona_rysunek(klucz), cx - 14, y + 20, 28, k1_kolor(m->tekst, 255));
    }
    /* D6 (0.10.7): a soft dark pill under the name, readable on every wallpaper; it stays inside the cell */
    k1_zaokraglony(o, cx - (float)(szw + 2 * pad) / 2.0f, y + 65, (float)(szw + 2 * pad), 19, 6, k1_kolor(0x000000u, 89));
    k1_tekst(o, K1_CZ_MALA_MOCNA, tx, (int32_t)y + 78, nazwa, k1_kolor(K1_KREM, 255), KOM_W - 4);
}

static void duch(struct k1_obraz *o, int32_t ox, int32_t oy)
{
    const struct k1_motyw *m = motyw();
    float x = (float)(upusc.px + 6 - ox), y = (float)(upusc.py + 10 - oy);
    k1_cien(o, x, y, KAFEL, KAFEL, 14, 3, 10, 50);
    k1_zaokraglony(o, x, y, KAFEL, KAFEL, 14, k1_kolor(m->tlo, 180));
    if (pozycja_klucza(wcisk.klucz))
        ikona_pozycji(o, pozycja_klucza(wcisk.klucz), x + 12, y + 12, 28, k1_kolor(m->tekst, 190));
    else
        k1_ikona(o, ikona_rysunek(wcisk.klucz), x + 12, y + 12, 28, k1_kolor(m->tekst, 190));
    k1_prz_znak_rysuj(o, (int32_t)x, (int32_t)y + KAFEL + 8, &upusc.oc);
}

void rysuj_pulpit(void)
{
    struct k1_obraz *o = k1_pow_rysuj(&pulpit), cz;
    struct prost r, nowe = brud, e = { 0, 0, pulpit.szer, pulpit.wys };
    int32_t x1, y1, y;
    int i, kol, wiersz;
    wcisk_sprawdz();
    zazn_przytnij();
    if (o == NULL)
        return;
    pulpit_elementy();
    dodaj_brud(brud_poprz); /* this half has not seen the previous frame's change yet */
    r = brud;
    x1 = r.x + r.w < e.w ? r.x + r.w : e.w;
    y1 = r.y + r.h < e.h ? r.y + r.h : e.h;
    r.x = r.x < 0 ? 0 : r.x & ~3; /* on the 4 px grid: its corner on a whole screen px at every scale (ADR 0089), so */
    r.y = r.y < 0 ? 0 : r.y & ~3; /* an icon drawn into the part lands on the same pixels as drawn into the whole */
    r.w = x1 - r.x;
    r.h = y1 - r.y;
    brud_poprz = nowe;
    brud.w = 0;
    if (r.w <= 0 || r.h <= 0) {
        pulpit.brudna = 0;
        return;
    }
    cz = k1_wycinek(o, r.x, r.y, r.w, r.h); /* the part in screen px */
    for (y = 0; y < (int32_t)cz.wys; y++) /* transparent: the wallpaper shows through */
        memset(cz.px + (size_t)y * cz.krok, 0, (size_t)cz.szer * sizeof(uint32_t));
    if (powitanie_trwa()) { /* 0.28.0 (ADR 0101): the welcome screen in place of the icons */
        powitanie_rysuj(&cz, r.x, r.y);
        k1_pow_zatwierdz_obszar(&k, &pulpit, r.x, r.y, r.w, r.h);
        return;
    }
    for (i = 0; i < rozm.n_ikon; i++) {
        miejsce(i, &kol, &wiersz);
        if (!(wcisk.ciagnie && !wcisk.grupa && rozm.ikony[i].klucz == wcisk.klucz)) /* the dragged one on top */
            ikona(&cz, r.x, r.y, rozm.ikony[i].klucz, kol, wiersz);
    }
    if (komorka_klucza(KLUCZ_WIECEJ, &kol, &wiersz) == 0)
        ikona(&cz, r.x, r.y, KLUCZ_WIECEJ, kol, wiersz);
    if (wcisk.ciagnie && !wcisk.grupa)
        ikona(&cz, r.x, r.y, wcisk.klucz, wcisk.kol, wcisk.wiersz);
    ramka_rysuj(&cz, r.x, r.y); /* 0.21.5: the selection frame over the icons */
    if (wcisk.ciagnie && upusc.cel != 0) /* a see-through tile and the sign at the pointer */
        duch(&cz, r.x, r.y);
    else if (obcy.jest && upusc.cel != 0) /* files of Pliki: the sign only (0.11.0 step 4) */
        k1_prz_znak_rysuj(&cz, upusc.px + 6 - r.x, upusc.py + 10 - r.y, &upusc.oc);
    k1_pow_zatwierdz_obszar(&k, &pulpit, r.x, r.y, r.w, r.h);
}

void pulpit_utworz(int pierwszy)
{
    if (!pierwszy) {
        k1_pow_usun(&k, &pulpit);
        if (rozm_dopasuj(&rozm, pulpit_kolumn(), pulpit_wierszy()) > 0)
            k1_log(TAG, "ikony spoza ekranu przeniesione na wolne miejsca");
    }
    k1_pow_utworz(&k, &pulpit, P_PULPIT, k.szer_ekranu, k.wys_ekranu, K1_POW_PULPIT, 0, 0);
    brud_poprz.w = 0;
    pulpit_wszystko();
    pulpit_loguj();
}

static uint32_t ikona_pod(int32_t x, int32_t y)
{
    int kol, wiersz, wk, ww;
    if (!pulpit_komorka(x, y, &kol, &wiersz))
        return 0;
    if (rozm_w_komorce(&rozm, kol, wiersz) == 0 && komorka_klucza(KLUCZ_WIECEJ, &wk, &ww) == 0 && wk == kol && ww == wiersz)
        return KLUCZ_WIECEJ;
    return rozm_w_komorce(&rozm, kol, wiersz);
}

/* A file dragged over Kosz or a folder of Pulpit: what a drop does there (the table of dragging). */
static void cel_upuszczenia(int32_t x, int32_t y, int kopia)
{
    uint32_t kl = ikona_pod(x, y);
    int grupa_folderow = 0, grupa_plikow = wcisk.grupa ? zazn_plikow(&grupa_folderow) : 0;
    int cel = !obcy.jest && (wcisk.grupa ? grupa_plikow == 0 : !rozm_plik(wcisk.klucz)) ? 0
              : kl == ROZM_KOSZ      ? K1_PC_KOSZ
              : kl != wcisk.klucz && !(wcisk.grupa && zazn_jest(kl)) && plik_nazwa_folderu(kl) != NULL ? K1_PC_FOLDER
              : obcy.jest            ? K1_PC_FOLDER /* files of Pliki: anywhere else — into Pulpit */
                                     : 0;
    int folder = 0;
    struct k1_prz_co c;
    if ((wcisk.ciagnie || obcy.jest) && upusc.cel != 0)
        uszkodz_ducha(); /* where it was drawn */
    upusc.px = x;
    upusc.py = y;
    if (obcy.jest && cel == K1_PC_FOLDER && plik_nazwa_folderu(kl) == NULL)
        kl = 0; /* Pulpit itself */
    if (cel != upusc.cel || kl != upusc.cel_klucz || kopia != (upusc.oc.dzialanie == K1_PD_KOPIUJ)) {
        uszkodz_ikone(upusc.cel_klucz);
        upusc.cel = cel;
        upusc.cel_klucz = cel != 0 ? kl : 0;
        uszkodz_ikone(upusc.cel_klucz);
        memset(&c, 0, sizeof c);
        if (!obcy.jest && !wcisk.grupa)
            plik_typ(wcisk.klucz, &folder);
        c.zrodlo = obcy.jest ? obcy.zrodlo : K1_PZ_PULPIT;
        c.cel = cel;
        c.ile = obcy.jest ? obcy.ile : wcisk.grupa ? grupa_plikow : 1;
        c.folderow = obcy.jest ? obcy.folderow : wcisk.grupa ? grupa_folderow : folder;
        c.w_srodku = -1; /* the desktop does not see inside folders: it asks for every folder (D8) */
        c.wolne_mb = -1;
        c.cel_nazwa = cel != K1_PC_FOLDER ? NULL : kl != 0 ? plik_nazwa_folderu(kl) : k1_t(k1_folder_nazwa(K1_FOLDER_PULPIT));
        c.nazwa = obcy.jest || wcisk.grupa ? "" : ikona_nazwa(wcisk.klucz);
        c.kopia = kopia;
        c.ten_sam = obcy.jest && cel == K1_PC_FOLDER && (kl != 0 ? (uint32_t)rozm_plik(kl) : K1_FOLDER_PULPIT) == obcy.skad;
        k1_prz_ocen(&c, &upusc.oc);
    }
    if (cel != 0)
        uszkodz_ducha();
}

static int wcisk_zaczete; /* ekran heard of this drag (PRZECIAGANIE) */

/* 0.11.0 step 4: a file of Pulpit may leave the desktop — ekran leads it (Pliki, a browser session). */
static void przeciaganie_zacznij(void)
{
    int folder = 0, typ;
    uint32_t id = (uint32_t)rozm_plik(wcisk.klucz);
    miedzy.poza = 0, miedzy.koniec = 0;
    if (id == 0)
        return;
    typ = plik_typ(wcisk.klucz, &folder);
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZECIAGANIE, pulpit.id, K1_PZ_PULPIT, 1, folder != 0, (int32_t)id,
                                    K1_FOLDER_PULPIT));
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZECIAGANIE_APL, pulpit.id, folder ? 0 : k1_dok_maska(typ), 0, 0, 0, 0));
}

static void ruch(int32_t x, int32_t y)
{
    int kol, wiersz;
    uint32_t nad = ikona_pod(x, y);
    if (nad != najechana && !wcisk.ciagnie) {
        uszkodz_ikone(najechana);
        najechana = nad;
        uszkodz_ikone(nad);
    }
    if (wcisk.klucz == 0)
        return;
    if (!wcisk.ciagnie && (x - wcisk.x) * (x - wcisk.x) + (y - wcisk.y) * (y - wcisk.y) > 64) {
        int i = rozm_ikona(&rozm, wcisk.klucz);
        wcisk.ciagnie = 1;
        wcisk.kol = rozm.ikony[i].kol;
        wcisk.wiersz = rozm.ikony[i].wiersz;
        uszkodz_ikone(najechana);
        najechana = 0;
    }
    if (wcisk.ciagnie && !wcisk_zaczete) {
        wcisk_zaczete = 1;
        if (!wcisk.grupa) /* a group stays on the desktop (0.21.5) */
            przeciaganie_zacznij();
    }
    if (miedzy.poza) /* over another window: it draws (0.11.0 step 4) */
        return;
    if (wcisk.ciagnie)
        cel_upuszczenia(x, y, 0);
    if (wcisk.ciagnie && upusc.cel != 0) { /* over Kosz or a folder: the icon stays in its cell */
        int i = rozm_ikona(&rozm, wcisk.klucz);
        kol = rozm.ikony[i].kol;
        wiersz = rozm.ikony[i].wiersz;
    } else if (!wcisk.ciagnie || !pulpit_komorka(x, y, &kol, &wiersz)) {
        return;
    }
    if ((kol != wcisk.kol || wiersz != wcisk.wiersz) && wcisk.grupa) { /* 0.21.5: does the whole group fit there? */
        uint32_t klucze[ROZM_IKON_MAKS];
        int i = rozm_ikona(&rozm, wcisk.klucz), n = zazn_klucze(klucze, ROZM_IKON_MAKS);
        wcisk.kol = kol;
        wcisk.wiersz = wiersz;
        wcisk.grupa_ok = rozm_grupa_mozna(&rozm, klucze, n, kol - rozm.ikony[i].kol, wiersz - rozm.ikony[i].wiersz,
                                          pulpit_kolumn(), pulpit_wierszy());
        pulpit_wszystko();
    } else if (kol != wcisk.kol || wiersz != wcisk.wiersz) {
        uszkodz_komorke(wcisk.kol, wcisk.wiersz); /* the old target and the one leaving it */
        wcisk.kol = kol;
        wcisk.wiersz = wiersz;
        uszkodz_komorke(kol, wiersz);
        uszkodz_ikone(wcisk.klucz);
        uszkodz_ikone(rozm_w_komorce(&rozm, kol, wiersz));
    }
}

static uint32_t do_kosza_klucz; /* a folder waiting for the answer "Przenieść do Kosza?" */

static void do_kosza(int odpowiedz)
{
    if (odpowiedz == K1_PO_TAK) {
        k1_log(TAG, "pulpit: folder %d do Kosza", rozm_plik(do_kosza_klucz));
        plik_do_kosza(do_kosza_klucz);
    }
}

static void nic(int odpowiedz)
{
    (void)odpowiedz;
}

/* A file dropped on Kosz or on a folder (0.8.2 step 6): what the table said. */
static void upusc_plik(void)
{
    /* k1: napis do logu */
    static const char *const dzialania[] = { "nic", "przenieś", "do Kosza", "przywróć", "import", "odmowa" };
    struct k1_menu okno;
    k1_log(TAG, "pulpit: upuszczono plik %d na %s — %s%s", rozm_plik(wcisk.klucz), upusc.cel == K1_PC_KOSZ ? "Kosz" : "folder",
           dzialania[upusc.oc.dzialanie], upusc.oc.pytaj ? " (pytanie)" : "");
    if (upusc.oc.dzialanie == K1_PD_KOSZ && !upusc.oc.pytaj) {
        plik_do_kosza(wcisk.klucz);
    } else if (upusc.oc.dzialanie == K1_PD_KOSZ) {
        do_kosza_klucz = wcisk.klucz;
        k1_prz_okienko(&okno, &upusc.oc);
        kontekst_okienko(&okno, "pytanie", upusc.px, upusc.py, do_kosza);
    } else if (upusc.oc.dzialanie == K1_PD_PRZENIES) {
        plik_przenies(wcisk.klucz, upusc.cel_klucz, upusc.px, upusc.py);
    } else if (upusc.oc.dzialanie == K1_PD_ODMOWA) {
        k1_prz_okienko(&okno, &upusc.oc);
        kontekst_okienko(&okno, "odmowa", upusc.px, upusc.py, nic);
    }
}

/* 0.21.5 (#22): the selected icons dropped on the grid — all moved by the same offset, or none. */
static void puszczenie_grupy(void)
{
    char co[96];
    uint32_t klucze[ROZM_IKON_MAKS];
    int i = rozm_ikona(&rozm, wcisk.klucz), n = zazn_klucze(klucze, ROZM_IKON_MAKS);
    int dk = wcisk.kol - rozm.ikony[i].kol, dw = wcisk.wiersz - rozm.ikony[i].wiersz;
    if (wcisk.grupa_ok && rozm_przenies_grupe(&rozm, klucze, n, dk, dw, pulpit_kolumn(), pulpit_wierszy())) {
        /* k1: napis do logu */
        snprintf(co, sizeof co, "zaznaczone ikony (%d) przeniesione: kolumny %+d, wiersze %+d", n, dk, dw);
        wcisk.ciagnie = 0;
        rozm_zmienione(co);
    } else if (dk != 0 || dw != 0) {
        k1_log(TAG, "pulpit: zaznaczone ikony (%d) się tam nie mieszczą — zostają", n);
    }
    pulpit_wszystko();
}

static void puszczenie(void)
{
    char co[96];
    if (wcisk.ciagnie && miedzy.poza) { /* dropped on another window: ekran says where (pulpit_koniec) */
        miedzy.koniec = k1_teraz(), miedzy.klucz = wcisk.klucz, miedzy.poza = 0;
        pulpit_wszystko();
    } else if (wcisk.ciagnie && upusc.cel != 0) {
        if (wcisk.grupa)
            zazn_upusc(upusc.cel, upusc.cel_klucz, &upusc.oc, upusc.px, upusc.py);
        else
            upusc_plik();
        upusc.cel = 0;
        upusc.cel_klucz = 0;
        pulpit_wszystko();
    } else if (wcisk.ciagnie && wcisk.grupa) {
        puszczenie_grupy();
    } else if (wcisk.ciagnie) {
        int i = rozm_ikona(&rozm, wcisk.klucz);
        if (rozm.ikony[i].kol != wcisk.kol || rozm.ikony[i].wiersz != wcisk.wiersz) {
            rozm_przenies_ikone(&rozm, wcisk.klucz, wcisk.kol, wcisk.wiersz);
            /* k1: napis do logu */
            snprintf(co, sizeof co, "ikona %s przeniesiona do kolumny %d, wiersza %d",
                     rozm_plik(wcisk.klucz) ? "pliku" : ikona_nazwa(wcisk.klucz), wcisk.kol + 1, wcisk.wiersz + 1);
            wcisk.ciagnie = 0;
            rozm_zmienione(co);
        }
        pulpit_wszystko();
    } else if (wcisk.grupa) { /* a click on one of many selected, without moving: only that one now */
        zazn_jeden(wcisk.klucz);
    }
    wcisk.klucz = 0;
    wcisk.ciagnie = 0;
    wcisk.grupa = wcisk.grupa_ok = 0;
    wcisk_zaczete = 0;
}

/* ---- between windows (0.11.0 step 4, ADR 0052) ---- */

void pulpit_gdzie(int poza)
{
    wcisk_sprawdz();
    if (!wcisk.ciagnie || miedzy.poza == poza)
        return;
    miedzy.poza = poza;
    if (poza) { /* the icon back in its cell while it is over another window */
        int i = rozm_ikona(&rozm, wcisk.klucz);
        uszkodz_ikone(upusc.cel_klucz);
        if (upusc.cel != 0)
            uszkodz_ducha();
        upusc.cel = 0, upusc.cel_klucz = 0;
        wcisk.kol = rozm.ikony[i].kol, wcisk.wiersz = rozm.ikony[i].wiersz;
    }
    pulpit_wszystko();
}

void pulpit_koniec(int cel, uint32_t b)
{
    if (miedzy.koniec <= 0 || k1_teraz() - miedzy.koniec > KONIEC_S ||
        (cel != K1_PC_STREFA && cel != K1_PC_APLIKACJA))
        return;
    miedzy.koniec = 0;
    if (cel == K1_PC_APLIKACJA) { /* 0.30.0: dropped on the window of an application */
        plik_otworz_w(miedzy.klucz, (int)b);
        return;
    }
    plik_do_sesji(miedzy.klucz, (int)b, K1_PS_TRYB_UPUSC);
}

/* Files of Pliki over the desktop (UPUSZCZANIE_CO, UPUSZCZANIE): the sign, the target, and at the drop — where. */
void pulpit_upuszczanie(const struct k1_komunikat *m)
{
    wcisk_sprawdz();
    if (m->typ == K1_KOM_UPUSZCZANIE_CO) {
        obcy.jest = !wcisk.ciagnie, obcy.zrodlo = m->a, obcy.ile = m->b, obcy.folderow = m->c, obcy.skad = (uint32_t)m->e;
        upusc.cel = 0, upusc.cel_klucz = 0;
        return;
    }
    if (!obcy.jest)
        return;
    if (m->c != K1_UP_WYJSCIE)
        cel_upuszczenia(m->a, m->b, (m->d & K1_MOD_CTRL) != 0);
    if (m->c == K1_UP_UPUSC) {
        int a = upusc.oc.dzialanie == K1_PD_NIC ? 0 : upusc.cel;
        uint32_t f = a == K1_PC_FOLDER ? (upusc.cel_klucz != 0 ? (uint32_t)rozm_plik(upusc.cel_klucz) : K1_FOLDER_PULPIT) : 0;
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_PRZECIAGANIE_CEL, pulpit.id, a, (int32_t)f, 0, 0, 0));
        k1_log(TAG, "pulpit: upuszczono %d elementów z Plików — %s", obcy.ile,
               a == K1_PC_KOSZ ? "Kosz" : a == 0 ? "nic" : upusc.cel_klucz != 0 ? "folder" : "Pulpit");
    }
    if (m->c != K1_UP_RUCH) {
        if (upusc.cel != 0)
            uszkodz_ducha();
        uszkodz_ikone(upusc.cel_klucz);
        upusc.cel = 0, upusc.cel_klucz = 0, obcy.jest = 0;
    }
}

void wskaznik_pulpit(const struct k1_komunikat *m)
{
    uint32_t kl = ikona_pod(m->a, m->b);
    wcisk_sprawdz();
    if (m->c == K1_WSK_RUCH && ramka_trwa()) {
        ramka_ruch(m->a, m->b); /* 0.21.5: the selection frame */
    } else if (m->c == K1_WSK_RUCH) {
        ruch(m->a, m->b);
    } else if (m->c == K1_WSK_WYJSCIE && !wcisk.ciagnie) {
        uszkodz_ikone(najechana);
        najechana = 0;
    } else if (m->c == K1_WSK_WCISNIECIE && m->d == K1_PRZYCISK_LEWY && (kl == 0 || (m->e & K1_MOD_CTRL))) {
        klik.klucz = 0; /* 0.21.5 (#22): an empty place starts the selection frame, Ctrl+click adds or takes away */
        if (kl == 0)
            ramka_zacznij(m->a, m->b, (m->e & K1_MOD_CTRL) != 0);
        else
            zazn_przelacz(kl);
    } else if (m->c == K1_WSK_WCISNIECIE && m->d == K1_PRZYCISK_LEWY) {
        wcisk.grupa = zazn_ile() > 1 && zazn_jest(kl) && kl != KLUCZ_WIECEJ; /* many selected: they go together */
        if (!wcisk.grupa)
            zazn_jeden(kl);
        if (kl != 0 && klik.klucz == kl && k1_teraz() - klik.t < DWUKLIK) {
            klik.klucz = 0;
            k1_log(TAG, "pulpit: otwieram %s", rozm_plik(kl) ? "plik" : ikona_nazwa(kl));
            ikona_otworz(kl, m->a, m->b);
            return;
        }
        klik.klucz = kl;
        klik.t = k1_teraz();
        wcisk.klucz = kl == KLUCZ_WIECEJ ? 0 : kl; /* "Jeszcze n" never moves */
        wcisk.x = m->a;
        wcisk.y = m->b;
    } else if (m->c == K1_WSK_WCISNIECIE && m->d == K1_PRZYCISK_PRAWY && zazn_ile() > 1 && zazn_jest(kl)) {
        kontekst_otworz(K_ZAZNACZONE, 0, m->a, m->b); /* 0.21.5: the menu of the selected icons */
    } else if (m->c == K1_WSK_WCISNIECIE && m->d == K1_PRZYCISK_PRAWY) {
        zazn_jeden(kl);
        kontekst_otworz(kl && kl != KLUCZ_WIECEJ ? K_IKONA : K_PULPIT, kl == KLUCZ_WIECEJ ? 0 : kl, m->a, m->b);
    } else if (m->c == K1_WSK_PUSZCZENIE && m->d == K1_PRZYCISK_LEWY && ramka_trwa()) {
        ramka_koniec();
    } else if (m->c == K1_WSK_PUSZCZENIE && m->d == K1_PRZYCISK_LEWY) {
        puszczenie();
    }
}
