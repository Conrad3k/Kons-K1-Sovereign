/* K1 Pliki — state shared by the modules (0.8.0, ADR 0029):
 *   main.c   the window: places on the left, the path, the list
 *   wskaznik.c the mouse and keys
 *   przyciski.c the buttons of the place and what they do
 *   menu.c   the menu under the right mouse button (0.8.2 step 5: the desktop's, from przybornik k1_menu)
 *   rysuj.c  drawing the list, the details on the right and the footer
 *   dane.c   the files from skarbiec (fd 4): the list, the start of a text, requests and their results; places from
 *            nadzorca (fd 5, when the desktop opens Pliki at a file or Kosz)
 *   pendrive.c the USB sticks (fd 6 from nadzorca, the channels to their czytniki; 0.8.0 step 3, 0.30.0)
 *   import.c the import from a stick
 *   na_pendrive.c what is written onto a stick, through pisarz: copies, a new folder, a name, deleting (0.30.0)
 *   obrazy.c the thumbnail of a picture and "Ustaw jako tapetę" — through a dekoder (0.8.0 step 4)
 *   przeciaganie.c dragging onto folders, Kosz and the stick, and its windows (0.8.2 step 6)
 *   zbiorczo.c one action on many selected entries (0.8.2 step 6)
 *   kopia.c  a copy of files (0.11.0 step 4: dragged with Ctrl) */
#ifndef K1_PLIKI_H
#define K1_PLIKI_H

#include <stdint.h>

#include "k1_aplikacja.h"
#include "k1_dokument.h"
#include "k1_menu.h"
#include "k1_pendrive.h"
#include "k1_zaznaczenie.h"

#define TAG "K1-PLIKI"
#define FD_SKARBIEC 4
#define FD_NADZORCA 5
#define FD_PENDRIVE 6
#define KANAL_PENDRIVE 2 /* apl.kanaly[]: 0 skarbiec, 1 nadzorca (fd 5), 2 nadzorca (fd 6), 3.. a czytnik each, a dekoder,
                          * pisarz */
#define KANAL_CZYTNIK 3
#define KANAL_DEKODER (KANAL_CZYTNIK + K1_PENDRIVE_MAKS)
#define KANAL_PISARZ (KANAL_DEKODER + 1)
_Static_assert(KANAL_PISARZ < K1_APL_KANALY, "Pliki: more channels than the window reads");

/* Layout (window coordinates) */
#define OKNO_SZER 920                  /* the window wanted; on a small screen it is smaller (k1_apl: elastyczne) */
#define OKNO_WYS 560
#define SZER apl.szer
#define BOK 196                        /* the places on the left */
#define NAV_Y (K1_OKNO_TYTUL + 10)
#define NAV_WIERSZ 34
#define KOSZ_Y (NAV_Y + K1_FOLDERY_MAKS * NAV_WIERSZ + 14)
#define WYSUN_W 24                     /* "Wysuń" at the end of a stick's row */
#define WYSUN_X (BOK - 8 - WYSUN_W - 4)
#define LISTA_X (BOK + 16)
#define SZCZEGOLY_W 232                  /* the details on the right ("szczegóły") */
#define SZCZEGOLY_X (SZER - SZCZEGOLY_W - 12)
#define MIN_W (SZCZEGOLY_W - 32)         /* a thumbnail in the details (0.8.0 step 4) */
#define MIN_H 150
#define LISTA_W lista_w()             /* 0.10.7 step 3: the whole width without the details */
#define SCIEZKA_Y (K1_OKNO_TYTUL + 10) /* the "up" button and the path */
#define PRZYCISKI_Y (K1_OKNO_TYTUL + 52)
#define PRZYCISK_H 32
#define NAGL_Y (K1_OKNO_TYTUL + 104)   /* column titles (baseline) */
#define WIERSZE_Y (K1_OKNO_TYTUL + 114)
#define WIERSZ 32
#define STOPKA 40
#define PRZEWIJANIE 26                 /* the strip with the scroll arrows (only when needed) */
#define PRZYCISKI_MAKS 6               /* buttons of a place at most */
#define PUSTY_ZNAK 64                  /* an empty folder: the grey mark „Warstwy” (0.10.7 step 3) */
#define SZCZEGOLY_TAPETA_Y (SCIEZKA_Y + 16 + MIN_H + 40) /* "Ustaw jako tapetę" under the picture and its name */

/* the place shown: a folder, Kosz, or a folder on the USB stick */
struct miejsce {
    uint32_t folder; /* standard 1..6 or a user folder; 0 with kosz; pendrive: its folder (0: the main one) */
    int kosz;
    int pendrive; /* which stick, 1..K1_PENDRIVE_MAKS; 0: none */
};

enum pytanie { PYT_BRAK = 0, PYT_USUN, PYT_OPROZNIJ }; /* "for good?" in the footer */

extern struct k1_apl apl;
extern struct miejsce tu;
extern struct k1_dok_wpis wpisy[K1_DOK_MAKS]; /* everything skarbiec sent */
extern int n_wpisow;
extern uint32_t w_koszu;
extern int widok[K1_DOK_MAKS]; /* indexes into wpisy of what this place shows, sorted */
extern int n_widok, od_wiersza;
extern uint32_t zaznaczony;    /* the entry clicked last (its details, the menu, renaming), 0 = none */
extern struct k1_zaznaczenie zazn; /* every entry selected (0.8.2 step 6: Ctrl+click, Shift+click, Ctrl+A) */
extern int najechany;          /* row under the pointer, -1 */
extern struct edycja {
    uint32_t id; /* entry being renamed (0: none) */
    char t[K1_DOK_NAZWA];
    size_t dl;
    int calosc; /* the whole name is selected: the first key replaces it (as in Windows) */
} edycja;
extern enum pytanie pytanie;
extern const char *blad;       /* a message for the footer (NULL: none) */
extern int gotowe;             /* the first list has arrived */

/* main.c */
extern int nad_miejscem, nad_przyciskiem, nad_w_gore, nad_tapeta, nad_pustym; /* under the pointer (drawn highlighted) */
extern int nad_wysun, nad_przerwij; /* "Wysuń" of the stick with this number; "Przerwij" in the footer */
int szczegoly_widac(void); /* the details on the right: only with something selected (0.10.7 step 3, D4) */
int32_t lista_w(void);     /* the list's width: up to the details, or to the window's edge */
int wierszy_widac(void);
int wiersz_zaznaczonego(void);
void zaznacz_wiersz(int i);
void zaznacz_jeden(uint32_t id);       /* only this entry selected (0: none) */
const uint32_t *kolejnosc_widoku(void); /* the ids of the rows shown, in their order (n_widok of them) */
int w_gore_mozna(void);
void w_gore(void);
int przewijanie_potrzebne(void);
const struct k1_dok_wpis *wiersz_wpisu(int i); /* row `i` of the place shown */
const struct k1_dok_wpis *wpis_tu(uint32_t id); /* an entry of the place shown (on the stick: from czytnik) */

/* wskaznik.c — the mouse and keys */
void otworz(uint32_t id); /* a folder: into it; a file: its default application, or why there is none (the footer) */
void otworz_zaznaczone(void); /* 0.28.7: the files selected (K1_MENU_OTWORZ_NARAZ at most), each as a double click */
void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk);
void klawisz(unsigned kod, int wartosc, unsigned mody);
void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy); /* the wheel or two fingers (0.10.0 step 4) */
void wklej_nazwe(const char *t, size_t n); /* apl.wklej (0.11.0 step 5): Ctrl+V while renaming */
int przewin_zegar(void);                                    /* apl.zegar: the scrolled list to the log */
void klik_zapomnij(void); /* the next click is never the second of a double click */
int miejsce_pod(int32_t x, int32_t y); /* a place on the left: 0..K1_FOLDERY_MAKS-1 a folder, then Kosz, the stick; -1 */
int wysun_pod(int32_t x, int32_t y);   /* "Wysuń" beside a stick's name: the stick's number, 0: none */
int wiersz_pod(int32_t x, int32_t y);  /* a row of the list shown, or -1 */

/* przyciski.c */
enum { B_NOWY, B_NAZWA, B_USUN, B_PRZYWROC, B_NA_ZAWSZE, B_OPROZNIJ, B_TAK, B_ANULUJ, B_OTWORZ, B_IMPORTUJ, B_IMPORTUJ_WSZ };
extern int rodzaje[PRZYCISKI_MAKS];   /* what the buttons of przyciski() do, in order */
int przyciski(struct k1_przycisk *p); /* the buttons of this place now (some only with a selection): how many */
int przycisk_pustego(struct k1_przycisk *p); /* "Nowy folder" in the middle of an empty folder: 1 when shown */
int dostepny(int r);                  /* whether button kind `r` can do anything now */
void wykonaj(int r);                  /* button kind `r` */
void do_sesji(uint32_t id, int strefa, int otworz); /* "Wyślij do", "Otwórz za pomocą" a session (0.11.0 step 3) */
void otworz_plik_w(uint32_t id, int a); /* file `id` in program `a` ("Otwórz za pomocą") */
void zacznij_edycje(void);
void skoncz_edycje(int zapisz);

/* menu.c — the menu under the right mouse button (0.8.2 step 5) */
void menu_otworz(uint32_t id, int32_t x, int32_t y); /* entry `id` of the place shown, at the pointer */
int menu_otwarte(void);
void menu_zamknij(void);
void menu_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int menu_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk); /* 1: the menu took it */

/* menu.c: the window of a question or a refusal after dragging (k1_prz_okienko…, its look is the menu's): the answer
 * (K1_PO_*) goes to `wybrano` — K1_PO_ANULUJ when it is closed otherwise; `rodzaj` names it in the log */
void okienko_otworz(const struct k1_menu *m, const char *rodzaj, int32_t x, int32_t y, void (*wybrano)(int));

/* przeciaganie.c — dragging with the left button (0.8.2 step 6) */
void przec_wcisniecie(int32_t x, int32_t y, int wr, int mj); /* pressed over row `wr` or place `mj` */
int przec_ruch(int32_t x, int32_t y);       /* 1 while dragging (the pointer is the drag's) */
int przec_puszczenie(int32_t x, int32_t y); /* 1: it was dragged and dropped (not a click) */
int przec_trwa(void);
int przec_cel_wiersz(int i);   /* row i / place mj is where a drop goes now (drawn as the target) */
int przec_cel_miejsca(int mj);
void przec_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void usun_zaznaczone(int32_t x, int32_t y); /* Delete, "Usuń": into Kosz, the window at (x, y) asks first (D8) */
/* 0.11.0 step 4 (ADR 0052): between windows, led by ekran */
void przec_gdzie(int poza);                            /* PRZECIAGANIE_GDZIE: the pointer over another window */
void przec_koniec(int cel, uint32_t b, unsigned mody); /* PRZECIAGANIE_KONIEC: dropped there (K1_PC_*) */
void przec_obcy(const struct k1_komunikat *m);         /* UPUSZCZANIE_CO, UPUSZCZANIE: a file of the desktop over us */

/* kopia.c — a copy of files (0.11.0 step 4, D6: A: dragged with Ctrl) */
void kopia_start(const uint32_t *id, int n, uint32_t folder);
int kopia_trwa(void);
int kopia_tresc(const struct k1_komunikat *k, int fd); /* DOK_TRESC: 1 when it was a piece of a file being copied */
int kopia_wynik(const struct k1_komunikat *k);         /* DOK_WYNIK: 1 when it was the answer to the copy */

/* zbiorczo.c — one request per entry, one after another; the footer says how it went */
void zbiorczo(int typ, const uint32_t *id, int n, uint32_t folder, int b); /* DOK_PRZENIES (b: keep both names) … */
int zbiorczo_trwa(void);
int zbiorczo_wynik(const struct k1_komunikat *k); /* DOK_WYNIK: 1 when it was the answer to one of them */

/* dane.c */
int dane_start(void);              /* fd 4, or -1 without skarbiec */
void dane_odbierz(void);           /* fd 4 */
void nadzorca_odbierz(void);       /* fd 5 */
const struct k1_dok_wpis *wpis(uint32_t id);
void przejdz(struct miejsce m);    /* show a place (selection and scroll from the start) */
void loguj_widok(void);
void ulozy_widok(void);            /* what this place shows, sorted: folders first, then by name */
void do_skarbca(int typ, uint32_t obiekt, int32_t a); /* a request without data */
void do_skarbca_z_fd(struct k1_komunikat m, int fd);  /* a request with a memfd (the import) */
void nowy_folder(void);
void przywroc(uint32_t id);        /* from Kosz (its folder in Kosz: Dokumenty, and the footer says so) */
void zmien_nazwe(uint32_t id, const char *t, size_t dl);
void szczegoly_zadaj(uint32_t id);   /* what the details of entry `id` need: the start of a text, a thumbnail */
extern char poczatek[K1_DOK_POCZATEK + 1];
extern int32_t miejsce_zajete, miejsce_calosc; /* the room for files, MiB (0.8.1 step 3) */
extern int miejsce_w_pamieci;      /* no K1-DANE: files are kept in memory (0.8.2 step 2) */
int malo_miejsca(void);            /* under a tenth of it left: the footer says so */
extern uint32_t poczatek_id, poczatek_dl;

/* pendrive.c */
enum { PEN_ZAMKNIETY = 1, PEN_CZEKA = 2, PEN_GOTOWY = 3 }; /* a stick's `stan`; < 0: K1_PEN_BLAD_* */
/* A stick by its number (from 1): plugged in (a place on the left), its size, the channel to its czytnik (-1: none), its
 * file system (PEN_STAN a) and its label ("": none). [0]: nothing. */
extern struct nosnik {
    int jest, fd, stan, system, wysuwany, karta_sd;
    int32_t mib;
    char nazwa[K1_DOK_NAZWA];
} nosniki[K1_PENDRIVE_MAKS + 1];
extern struct k1_dok_wpis pen[];   /* the folder of the stick shown */
extern int n_pen, pen_laduje;      /* pen_laduje: the next list of the folder is on the way (0.8.2) */
int pen_ile(void);                 /* places of the sticks on the left */
int pen_nr(int i);                 /* the stick of the i-th of them (from 0); 0: none */
int pen_stan(void);                /* of the stick shown */
const char *pen_nazwa(int nr);     /* its label, or "Pendrive 32 GB", "Karta SD 32 GB" */
void pendrive_start(void);
void pendrive_otworz(int nr);      /* the place clicked */
int pen_zapis(void);               /* K1 can write on the stick shown (not NTFS) */
int wysun_mozna(int nr);           /* nothing is being copied from or to it */
void pendrive_wysun(int nr);       /* "Wysuń" */
void pendrive_popros_pisarza(int nr);
/* After K1 wrote there: the folder shown is listed again, what is in it stays where it was; the entry at place `zaznacz`
 * (0: none) is selected, `nazwa` 1: its name ready to be typed over. The footer's message stays. */
void pendrive_odswiez(uint64_t zaznacz, int nazwa);
/* The way to folder `id`: the one shown or a folder in it — its length, or -1. */
int pen_droga(uint32_t id, uint64_t droga[K1_PEN_GLEBOKOSC]);
uint64_t pen_polozenie(uint32_t id); /* the place of an entry shown on the stick, 0: no such entry */
void pendrive_wejdz(uint32_t id);  /* a folder on the stick */
void pendrive_otworz_plik(uint32_t id, int aplikacja, int strefa, int tryb); /* without an import */
int pendrive_w_gore_mozna(void);
void pendrive_w_gore(void);
void do_czytnika(int nr, int typ, uint32_t obiekt, int32_t a);
const struct k1_dok_wpis *pen_wpis(uint32_t id);
uint32_t pen_folder(void);
int pen_sciezka(const char *nazwy[K1_PEN_GLEBOKOSC + 1]); /* the stick's name, then the folders entered */
const char *pendrive_stopka(void);

/* import.c */
extern int importuje;
/* the files selected, or every file of the folder shown; into `folder` (dropped on it), 0: pictures to Obrazy, others
 * to Dokumenty */
void pendrive_importuj(int wszystkie, uint32_t folder);
int pendrive_wynik_skarbca(const struct k1_komunikat *k);         /* 1: the result of an import's DOK_NOWY */
void import_kawalek(int nr, const struct k1_komunikat *k, int fd); /* PEN_PLIK */
void import_bez_kawalka(int nr, const struct k1_komunikat *k);     /* PEN_WYNIK of a PEN_CZYTAJ */
void import_przerwij(int nr);                                      /* the stick went away */

/* na_pendrive.c — jobs written onto a stick, one at a time (0.30.0) */
void zapis_start(void);
int zapis_trwa(void);
int zapis_na(int nr);              /* a job on this stick is going on */
void zapis_kopiuj(const uint32_t *id, int n, int nr, uint32_t folder); /* files and folders of K1 → folder of stick nr */
void zapis_folder(void);           /* "Nowy folder" in the folder of the stick shown */
void zapis_nazwij(uint32_t id, const char *nazwa);
void zapis_usun(const uint32_t *id, int n);
void zapis_anuluj(void);           /* "Przerwij" */
int zapis_przerwij(int nr);        /* the stick went away: 1 when it did in the middle of a job (`blad` says how far) */
void zapis_kanal(int nr, int fd);  /* PENDRIVE_PISARZ */
int zapis_tresc(const struct k1_komunikat *k, int fd);
int zapis_wynik_skarbca(const struct k1_komunikat *k);
const char *zapis_stopka(void);    /* how far the job is (NULL: none) */
int zapis_przycisk(struct k1_przycisk *p); /* "Przerwij" in the footer: 1 when shown */

/* obrazy.c */
extern const char *tapeta_stan;    /* the wallpaper being set, or how it went (the footer; NULL: nothing) */
void obrazy_start(int skarbiec);   /* skarbiec: its channel (-1: none) */
int obraz_pliku(const struct k1_dok_wpis *w); /* a picture file of the user's (family "obrazy", not on the stick) */
void obraz_miniatura(uint32_t id); /* decode a thumbnail for the details (if not done already) */
void obraz_tapeta(uint32_t id);    /* decode and set as the wallpaper */
int obraz_tresc(const struct k1_komunikat *k, int fd); /* DOK_TRESC: 1 when it was a piece of a picture */
int obraz_wynik(const struct k1_komunikat *k);         /* DOK_WYNIK: 1 when a piece of a picture could not be read */
void obraz_kanal(int fd);          /* DEKODER_KANAL from nadzorca */
int32_t obraz_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_dok_wpis *w, int32_t x, int32_t y);
int obraz_przycisk(struct k1_przycisk *p); /* "Ustaw jako tapetę": 1 when shown */

/* rysuj.c */
void rysuj_liste(struct k1_obraz *o, const struct k1_motyw *m);
void rysuj_szczegoly(struct k1_obraz *o, const struct k1_motyw *m);
void rysuj_stopke(struct k1_obraz *o, const struct k1_motyw *m);
void rysuj_cel(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h); /* a drop goes here */
enum k1_ikona ikona_wpisu(const struct k1_dok_wpis *w);

#endif
