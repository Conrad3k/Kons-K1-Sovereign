/* K1 Sklep — the questions over the window (sklep.h): "Usunąć aplikację …?" with the box "Usuń też dane aplikacji"
 * (0.14.0, the owner's D3: A — off), and since 0.28.7, before an application that opens files is installed, "Co ma
 * otwierać …?" (the owner, 2026-12-23): the kinds of files another program opens now — a PDF, pictures, text — each with a
 * box; what nothing else in K1 opens needs no box. A box is the setting Ustawienia → Aplikacje shows
 * (K1_UST_OTWIERANIE), written at "Zainstaluj": until the application is there, the program of now keeps opening them
 * (k1_dok_czym_otworzyc). Discord opens no files: it is installed without a question. */
#include <stdio.h>
#include <string.h>

#include "k1_dokument.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_opis_klient.h"
#include "sklep.h"

#define USUN_W 340
#define USUN_H 204
#define INST_W 460
#define INST_NAGL 118 /* the title, what it opens by itself, "Zaznacz, co jeszcze…" */
#define INST_STOPKA 98
#define RODZAJ_H 40
#define RODZAJOW 8 /* kinds of files with a box, at most */

static int z_danymi; /* "Usuń też dane aplikacji" */
static struct {
    int typ;     /* its first type (its family's name is shown), as a row of Ustawienia → Aplikacje */
    int zaznaczony;
} rodzaje[RODZAJOW];
static int n_rodzajow;

static int program(void)
{
    return K1_PROGRAM_STREFY + wybrana;
}

/* The kinds another program opens by default, each with its present choice as the box. */
static void zbierz_rodzaje(void)
{
    n_rodzajow = 0;
    for (int t = 1; t <= K1_TYPY_MAKS && n_rodzajow < RODZAJOW; t++) {
        int r = k1_typ_rodzina(t), i = 0;
        if (!k1_dok_otwiera(program(), t) || k1_dok_domyslna(t) == program())
            continue;
        while (i < n_rodzajow && (r == 0 || k1_typ_rodzina(rodzaje[i].typ) != r))
            i++;
        if (i < n_rodzajow)
            continue;
        rodzaje[i].typ = t;
        rodzaje[i].zaznaczony = apl.k.ustawienia[K1_UST_OTWIERANIE + t - 1] == program();
        n_rodzajow++;
    }
}

/* The families only this application opens: "dokumenty, arkusze, prezentacje". */
static void sam_otworzy(char *buf, size_t n)
{
    size_t d = 0;
    buf[0] = '\0';
    for (int r = 1; r <= K1_RODZINY_MAKS && d < n; r++)
        for (int t = 1; t <= K1_TYPY_MAKS; t++)
            if (k1_typ_rodzina(t) == r && k1_dok_domyslna(t) == program()) {
                int w = snprintf(buf + d, n - d, "%s%s", d ? ", " : "", k1_t(k1_rodzina_nazwa(r)));
                d += w > 0 ? (size_t)w : 0;
                break;
            }
}

int pytanie_usun(void)
{
    z_danymi = 0; /* D3: A — the data stay unless the box is ticked */
    return PYT_USUN;
}

int pytanie_instaluj(void)
{
    zbierz_rodzaje();
    return n_rodzajow > 0 ? PYT_INSTALUJ : PYT_BRAK;
}

/* The question's window. */
static void okno(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *w = pytanie == PYT_USUN ? USUN_W : INST_W;
    *h = pytanie == PYT_USUN ? USUN_H : INST_NAGL + n_rodzajow * RODZAJ_H + INST_STOPKA;
    *x = (apl.szer - *w) / 2;
    *y = K1_OKNO_TYTUL + (apl.wys - K1_OKNO_TYTUL - *h) / 2;
    if (pytanie == PYT_USUN)
        *y = (apl.wys - *h) / 2;
}

int pytania_przyciski(struct k1_przycisk *p, int *rodzaj)
{
    int32_t x, y, w, h, s = pytanie == PYT_USUN ? 88 : 112;
    okno(&x, &y, &w, &h);
    p[0] = (struct k1_przycisk){ x + w - 20 - s - 8 - 88, y + h - 52, 88, 32, T("Anuluj"), K1_PRZ_ZWYKLY };
    p[1] = (struct k1_przycisk){ x + w - 20 - s, y + h - 52, s, 32, pytanie == PYT_USUN ? T("Usuń") : T("Zainstaluj"),
                                 K1_PRZ_GLOWNY };
    rodzaj[0] = W_P_ANULUJ;
    rodzaj[1] = W_P_TAK;
    return 2;
}

int pytania_pod(int32_t mx, int32_t my)
{
    int32_t x, y, w, h;
    okno(&x, &y, &w, &h);
    if (mx < x || mx >= x + w || my < y || my >= y + h)
        return -1;
    if (mx >= x + 20 && mx < x + w - 20) {
        if (pytanie == PYT_USUN && my >= y + 104 && my < y + 144)
            return W_P_DANE;
        if (pytanie == PYT_INSTALUJ && my >= y + INST_NAGL && my < y + INST_NAGL + n_rodzajow * RODZAJ_H)
            return W_P_RODZAJ + (my - y - INST_NAGL) / RODZAJ_H;
    }
    return W_P_OKNO;
}

/* The boxes written as settings: a ticked kind opens with the application, one unticked again with its first program. */
static void zapisz_rodzaje(void)
{
    for (int i = 0; i < n_rodzajow; i++) {
        struct k1_komunikat ust[K1_TYPY_MAKS];
        int t = rodzaje[i].typ, byl = apl.k.ustawienia[K1_UST_OTWIERANIE + t - 1] == program();
        if (byl == rodzaje[i].zaznaczony)
            continue;
        k1_log(TAG, "pliki typu %d: %s", t, byl ? "jak przedtem" : "otworzy instalowana aplikacja"); /* k1: napis do logu */
        for (int j = k1_menu_zawsze(t, byl ? k1_dok_domyslna(t) : program(), ust); j > 0; j--)
            k1_wyslij(&apl.k, ust[j - 1]);
    }
}

int pytania_klik(int co, int *dane)
{
    if (co == W_P_DANE)
        z_danymi = !z_danymi;
    else if (co >= W_P_RODZAJ && co < W_P_RODZAJ + n_rodzajow)
        rodzaje[co - W_P_RODZAJ].zaznaczony ^= 1;
    if (co != W_P_TAK) {
        if (co == W_P_ANULUJ || co < 0) /* outside the window of the question: Anuluj */
            pytanie = PYT_BRAK;
        return 0;
    }
    if (pytanie == PYT_INSTALUJ)
        zapisz_rodzaje();
    *dane = z_danymi;
    co = pytanie;
    pytanie = PYT_BRAK;
    return co;
}

/* A box, 16 px, its top left at (x, y). */
static void pole(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int zaznaczone)
{
    float fx = (float)x, fy = (float)y;
    if (zaznaczone)
        k1_zaokraglony(o, fx, fy, 16, 16, 4, k1_kolor(m->akcent, 255));
    k1_obrys(o, fx, fy, 16, 16, 4, 1, k1_kolor(zaznaczone ? m->akcent : m->tekst3, 255));
    if (!zaznaczone)
        return;
    k1_kreska(o, fx + 4, fy + 8, fx + 7, fy + 11, 1.6f, k1_kolor(m->na_akcencie, 255));
    k1_kreska(o, fx + 7, fy + 11, fx + 12, fy + 4, 1.6f, k1_kolor(m->na_akcencie, 255));
}

static void rysuj_usun(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y)
{
    char t[96];
    snprintf(t, sizeof t, T("Usunąć aplikację %s?"), k1_t(k1_strefa(wybrana)->tytul));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 20, y + 34, t, k1_kolor(m->tekst, 255), USUN_W - 40);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 62, T("Zniknie z menu Start i z paska."), k1_kolor(m->tekst2, 255), 0);
    snprintf(t, sizeof t, T("Zwolni się ok. %d MB."), (int)stany[wybrana].mib);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 82, t, k1_kolor(m->tekst2, 255), 0);
    pole(o, m, x + 20, y + 110, z_danymi);
    k1_tekst(o, K1_CZ_MALA, x + 46, y + 123, T("Usuń też dane aplikacji"), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, x + 46, y + 142, T("(logowanie i ustawienia)"), k1_kolor(m->tekst3, 255), 0);
    k1_el(K1_EL_PRZYCISK, "Usuń też dane aplikacji", x + 20, y + 104, USUN_W - 40, 40, z_danymi ? K1_EL_WYBRANY : 0);
}

/* The name of the kind: as in Ustawienia → Aplikacje; of a family this application partly opens anyway (drawings), the
 * type alone ("Rysunek SVG"). */
static const char *nazwa_rodzaju(int typ, char *buf, size_t n)
{
    int r = k1_typ_rodzina(typ);
    for (int t = 1; r != 0 && t <= K1_TYPY_MAKS; t++)
        if (k1_typ_rodzina(t) == r && k1_dok_domyslna(t) == program())
            return k1_t(k1_typ_nazwa(typ));
    return k1_rodzaj_nazwa(typ, buf, n);
}

/* One kind of files: its box, its name, what opens it now. */
static void rysuj_rodzaj(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t x, int32_t y)
{
    int t = rodzaje[i].typ;
    uint32_t strefy = (uint32_t)apl.k.ustawienia[K1_UST_PROGRAMY] & ~(1u << (wybrana - 1));
    int teraz = k1_dok_czym_otworzyc(t, apl.k.ustawienia[K1_UST_OTWIERANIE + t - 1], strefy);
    char nazwa[48], buf[96], prog[64];
    if (najechany == W_P_RODZAJ + i)
        k1_zaokraglony(o, (float)x + 12, (float)y, INST_W - 24, RODZAJ_H, 8, k1_kolor(m->najechanie, 255));
    pole(o, m, x + 20, y + 12, rodzaje[i].zaznaczony);
    k1_tekst(o, K1_CZ_TEKST, x + 48, y + 25, nazwa_rodzaju(t, nazwa, sizeof nazwa),
             k1_kolor(m->tekst, 255), 180);
    if (teraz != 0) {
        snprintf(buf, sizeof buf, T("teraz: %s"), k1_program_nazwa(teraz, prog, sizeof prog));
        k1_tekst(o, K1_CZ_MALA, x + 236, y + 25, buf, k1_kolor(m->tekst3, 255), INST_W - 256);
    }
    k1_el(K1_EL_PRZYCISK, k1_typ_nazwa(t), x + 20, y, INST_W - 40, RODZAJ_H, rodzaje[i].zaznaczony ? K1_EL_WYBRANY : 0);
}

static void rysuj_instaluj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y)
{
    const char *tytul = k1_t(k1_strefa(wybrana)->tytul);
    char t[200], sam[120];
    snprintf(t, sizeof t, T("Co ma otwierać %s?"), tytul);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 20, y + 34, t, k1_kolor(m->tekst, 255), INST_W - 40);
    sam_otworzy(sam, sizeof sam);
    snprintf(t, sizeof t, T("Od razu otworzy: %s."), sam);
    if (sam[0] != '\0')
        k1_tekst(o, K1_CZ_MALA, x + 20, y + 62, t, k1_kolor(m->tekst2, 255), INST_W - 40);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 98, T("Zaznacz, co jeszcze ma otwierać zamiast obecnego programu:"),
             k1_kolor(m->tekst2, 255), INST_W - 40);
    for (int i = 0; i < n_rodzajow; i++)
        rysuj_rodzaj(o, m, i, x, y + INST_NAGL + i * RODZAJ_H);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + INST_NAGL + n_rodzajow * RODZAJ_H + 26,
             T("Możesz to potem zmienić w Ustawieniach → Aplikacje."), k1_kolor(m->tekst3, 255), INST_W - 40);
}

void pytania_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t x, y, w, h;
    okno(&x, &y, &w, &h);
    k1_zaokraglony(o, 1, K1_OKNO_TYTUL, (float)apl.szer - 2, (float)(apl.wys - K1_OKNO_TYTUL) - 1, 0, k1_kolor(0x000000, 64));
    k1_cien(o, (float)x, (float)y, (float)w, (float)h, 12, 4, 16, 60);
    k1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, 12, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)x, (float)y, (float)w, (float)h, 12, 1, k1_kolor(m->linia, 255));
    if (pytanie == PYT_USUN)
        rysuj_usun(o, m, x, y);
    else
        rysuj_instaluj(o, m, x, y);
}
