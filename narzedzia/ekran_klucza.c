/* K1 — the pictures GRUB shows when Secure Boot does not know K1's key yet (0.29.0, ADR 0108): what will show in a moment
 * (shim's MokManager, a blue screen in English) and what to press there. Each is one card for the middle of a black
 * screen, in both languages and in four sizes: GRUB takes the largest one that fits its mode.
 *     ekran_klucza KATALOG_CZCIONEK KATALOG
 * Written into KATALOG: klucz-<pl|en>-<size>.png, klucz-<pl|en>-<size>.txt (the GRUB theme that puts the picture in the
 * middle; no menu is drawn — the card says the keys) and rozmiary.txt ("size width height" lines, largest first, for
 * scripts/wspolne.sh). The key labels in the footer are the hotkeys of the menu entries there.
 * The steps are those of MokManager 15.8, "Enroll key from disk" (checked by scripts/test-m6.sh, which presses them). */
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_grafika.h"
#include "k1_okno.h"
#include "k1_rysuj.h"
#include "obraz_png.h"

#define KARTA_W 920
#define KARTA_H 648
#define MARGINES 48
#define TABELA_Y 212  /* the first step's row */
#define WIERSZ_H 42
#define KOL_EKRAN 40  /* from the margin: what the blue screen shows */
#define KOL_KLAWISZ 460 /* what to press */
#define MOK_TLO 0x0000aau /* MokManager's colours: a chip looks like the line to choose */
#define MOK_WYBOR 0x000000u
#define MOK_TEKST 0xc8c8c8u

static const struct rozmiar {
    const char *nazwa;
    float s;
} ROZMIARY[] = { { "300", 3.0f }, { "200", 2.0f }, { "150", 1.5f }, { "100", 1.0f } };

enum { F_SERIF, F_SANS, F_SANS_M, F_MONO, F_ILE };
static const char *const CZCIONKI[F_ILE] = { "IBMPlexSerif-Regular.ttf", "IBMPlexSans-Regular.ttf", "IBMPlexSans-Medium.ttf",
                                             "IBMPlexMono-Regular.ttf" };

struct krok {
    const char *ekran;       /* the line of MokManager, exactly */
    int w_dol;               /* ↓ first: the line is the second one */
    const char *klawisz[2];  /* NULL: Enter; otherwise words instead of a key */
    const char *uwaga[2];
};
static const struct krok KROKI[] = {
    { "Press any key to perform MOK management", 0, { "dowolny klawisz", "any key" }, { "masz 10 sekund", "within 10 seconds" } },
    { "Enroll key from disk", 1, { NULL, NULL }, { NULL, NULL } },
    { "K1-EFI", 0, { NULL, NULL }, { "nazwa dysku z K1", "the name of K1's disk" } },
    { "K1.cer", 0, { NULL, NULL }, { "klucz K1", "K1's key" } },
    { "Continue", 1, { NULL, NULL }, { NULL, NULL } },
    { "Yes", 1, { NULL, NULL }, { NULL, NULL } },
    { "Reboot", 0, { NULL, NULL }, { "gotowe", "done" } },
};
#define N_KROKOW (int)(sizeof KROKI / sizeof KROKI[0])

static const struct jezyk {
    const char *kod, *tytul, *opis[2], *naglowki[2], *uwagi[2];
    struct {
        const char *klawisz, *opis;
    } stopka[4];
} JEZYKI[2] = {
    { "pl", "Jeszcze jeden krok: klucz K1",
      { "Secure Boot w tym komputerze nie zna jeszcze klucza K1. Dopisz go raz, a K1 będzie się uruchamiać",
        "z włączonym Secure Boot. Zaraz zobaczysz niebieski ekran, a te kroki znikną: zrób im zdjęcie telefonem." },
      { "Na niebieskim ekranie wybierz", "Naciśnij" },
      { "Startujesz z pendrive'a? Po ostatnim kroku wybierz go w menu startowym komputera jeszcze raz.",
        "Pomyłka niczego nie psuje: ten ekran po prostu wróci." },
      { { "Enter", "Dalej" }, { "L", "English" }, { "B", "Ustawienia BIOS-u" }, { "W", "Wyłącz komputer" } } },
    { "en", "One more step: K1's key",
      { "Secure Boot on this computer does not know K1's key yet. Add it once, and K1 will start with Secure Boot",
        "turned on. A blue screen comes next and these steps go away: take a photo of them with your phone." },
      { "On the blue screen choose", "Press" },
      { "Starting from a USB stick? After the last step choose it in the computer's boot menu once more.",
        "A mistake breaks nothing: this screen simply comes back." },
      { { "Enter", "Continue" }, { "L", "Polski" }, { "B", "BIOS settings" }, { "S", "Shut down" } } },
};

static FT_Face f[F_ILE];
static struct k1_obraz o;
static float s;

static int px(float v)
{
    return (int)(v * s + 0.5f);
}

static void tekst(int cz, float rozm, float x, float y, const char *t, uint32_t kolor)
{
    if (obraz_png_napis(&o, f[cz], (unsigned)px(rozm), px(x), px(y), 0, t, kolor) != 0)
        exit(1);
}

static float szer(int cz, float rozm, const char *t)
{
    int w = obraz_png_szer(f[cz], (unsigned)px(rozm), t);
    if (w < 0)
        exit(1);
    return (float)w / s;
}

/* A key: its cap with the label (NULL: the arrow down); returns where the next thing may stand. */
static float klawisz(float x, float y, const char *etykieta, const struct k1_motyw *m)
{
    float w = etykieta != NULL ? szer(F_SANS_M, 14, etykieta) + 22 : 30, h = 28, cx = x + w / 2, cy = y + h / 2;
    k1_zaokraglony(&o, x * s, y * s, w * s, h * s, 7 * s, k1_kolor(m->pole, 255));
    k1_obrys(&o, x * s, y * s, w * s, h * s, 7 * s, 1.25f * s, k1_kolor(m->tekst3, 255));
    if (etykieta != NULL) {
        tekst(F_SANS_M, 14, x + 11, y + 19, etykieta, m->tekst);
    } else {
        k1_kreska(&o, cx * s, (cy - 6) * s, cx * s, (cy + 5) * s, 1.75f * s, k1_kolor(m->tekst, 255));
        k1_kreska(&o, (cx - 4.5f) * s, (cy + 0.5f) * s, cx * s, (cy + 5.5f) * s, 1.75f * s, k1_kolor(m->tekst, 255));
        k1_kreska(&o, (cx + 4.5f) * s, (cy + 0.5f) * s, cx * s, (cy + 5.5f) * s, 1.75f * s, k1_kolor(m->tekst, 255));
    }
    return x + w;
}

static void wiersz(int i, int j, const struct k1_motyw *m)
{
    const struct krok *k = &KROKI[i];
    float x = MARGINES, y = TABELA_Y + (float)i * WIERSZ_H, w, kx;
    char nr[2] = { (char)('1' + i), '\0' };
    k1_kolo(&o, (x + 11) * s, (y + 15) * s, 11 * s, k1_kolor(m->akcent, 255));
    if (obraz_png_napis(&o, f[F_SANS_M], (unsigned)px(13), px(x + 11), px(y + 19.5f), 1, nr, m->na_akcencie) != 0)
        exit(1);
    w = szer(F_MONO, 14, k->ekran) + 24;
    k1_prostokat(&o, px(x + KOL_EKRAN), px(y), px(w), px(30), k1_kolor(MOK_TLO, 255));
    k1_prostokat(&o, px(x + KOL_EKRAN) + px(4), px(y) + px(4), px(w) - 2 * px(4), px(30) - 2 * px(4), k1_kolor(MOK_WYBOR, 255));
    tekst(F_MONO, 14, x + KOL_EKRAN + 12, y + 20, k->ekran, MOK_TEKST);
    kx = x + KOL_KLAWISZ;
    if (k->w_dol)
        kx = klawisz(kx, y + 1, NULL, m) + 8;
    kx = klawisz(kx, y + 1, k->klawisz[j] != NULL ? k->klawisz[j] : "Enter", m) + 14;
    if (k->uwaga[j] != NULL)
        tekst(F_SANS, 14, kx, y + 20, k->uwaga[j], m->tekst2);
}

static int karta(int j, const struct rozmiar *r, const char *katalog)
{
    const struct jezyk *t = &JEZYKI[j];
    const struct k1_motyw *m = k1_motyw(1);
    char sciezka[1024];
    float x = MARGINES;
    FILE *p;
    s = r->s;
    o = (struct k1_obraz){ NULL, (uint32_t)px(KARTA_W), (uint32_t)px(KARTA_H), (uint32_t)px(KARTA_W) };
    if ((o.px = malloc((size_t)o.szer * o.wys * sizeof *o.px)) == NULL)
        return -1;
    k1_wyczysc(&o, k1_kolor(0x000000u, 255));
    k1_zaokraglony(&o, 0, 0, (float)o.szer, (float)o.wys, 20 * s, k1_kolor(m->tlo, 255));
    k1_obrys(&o, 0, 0, (float)o.szer, (float)o.wys, 20 * s, 1.25f * s, k1_kolor(m->linia, 255));
    k1_rysuj_znak(&o, (x + 20) * s, 58 * s, 40 * s);
    tekst(F_SERIF, 27, x + 56, 67, t->tytul, m->tekst);
    tekst(F_SANS, 16, x, 114, t->opis[0], m->tekst);
    tekst(F_SANS, 16, x, 138, t->opis[1], m->tekst);
    tekst(F_SANS_M, 13, x + KOL_EKRAN, TABELA_Y - 18, t->naglowki[0], m->tekst2);
    tekst(F_SANS_M, 13, x + KOL_KLAWISZ, TABELA_Y - 18, t->naglowki[1], m->tekst2);
    for (int i = 0; i < N_KROKOW; i++)
        wiersz(i, j, m);
    tekst(F_SANS, 14, x, TABELA_Y + N_KROKOW * WIERSZ_H + 22, t->uwagi[0], m->tekst2);
    tekst(F_SANS, 14, x, TABELA_Y + N_KROKOW * WIERSZ_H + 43, t->uwagi[1], m->tekst2);
    k1_prostokat(&o, px(x), px(KARTA_H - 70), px(KARTA_W - 2 * MARGINES), px(1), k1_kolor(m->linia, 255));
    for (int i = 0; i < 4; i++) {
        x = klawisz(x, KARTA_H - 50, t->stopka[i].klawisz, m) + 10;
        tekst(i == 0 ? F_SANS_M : F_SANS, 15, x, KARTA_H - 30.5f, t->stopka[i].opis, i == 0 ? m->akcent_tekst : m->tekst);
        x += szer(i == 0 ? F_SANS_M : F_SANS, 15, t->stopka[i].opis) + 32;
    }
    snprintf(sciezka, sizeof sciezka, "%s/klucz-%s-%s.png", katalog, t->kod, r->nazwa);
    if (obraz_png_zapisz(&o, sciezka) != 0)
        return -1;
    free(o.px);
    snprintf(sciezka, sizeof sciezka, "%s/klucz-%s-%s.txt", katalog, t->kod, r->nazwa);
    if ((p = fopen(sciezka, "w")) == NULL)
        return -1;
    fprintf(p, "# Kons K1: narzedzia/ekran_klucza.c\ntitle-text: \"\"\ndesktop-color: \"#000000\"\n"
               "+ image {\n  left = 50%%-%u\n  top = 50%%-%u\n  width = %u\n  height = %u\n  file = \"klucz-%s-%s.png\"\n}\n",
            o.szer / 2, o.wys / 2, o.szer, o.wys, t->kod, r->nazwa);
    return fclose(p);
}

int main(int argc, char **argv)
{
    char sciezka[1024];
    FT_Library ft;
    FILE *roz;
    if (argc != 3 || FT_Init_FreeType(&ft) != 0)
        return 1;
    for (int i = 0; i < F_ILE; i++) {
        snprintf(sciezka, sizeof sciezka, "%s/%s", argv[1], CZCIONKI[i]);
        if (FT_New_Face(ft, sciezka, 0, &f[i]) != 0) {
            fprintf(stderr, "ekran_klucza: nie można wczytać %s\n", sciezka);
            return 1;
        }
    }
    snprintf(sciezka, sizeof sciezka, "%s/rozmiary.txt", argv[2]);
    if ((roz = fopen(sciezka, "w")) == NULL)
        return 1;
    for (size_t r = 0; r < sizeof ROZMIARY / sizeof ROZMIARY[0]; r++) {
        for (int j = 0; j < 2; j++)
            if (karta(j, &ROZMIARY[r], argv[2]) != 0)
                return 1;
        fprintf(roz, "%s %d %d\n", ROZMIARY[r].nazwa, px(KARTA_W), px(KARTA_H));
    }
    return fclose(roz) == 0 ? 0 : 1;
}
