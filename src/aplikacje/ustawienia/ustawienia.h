/* K1 Ustawienia — state shared by the modules (0.7.5 split): main.c (sections, Wygląd), czas.c (Data i czas — 0.32.12), wyglad.c (Wygląd: the wallpapers — 0.13.0 step 4), ekran.c (Ekran: the
 * resolution and the scale — 0.21.0 step 8), bateria.c (Bateria: from nadzorca, fd 4), haslo.c (Hasło: through skarbiec, fd 5),
 * aplikacje.c (Aplikacje: the default application of a file type, 0.8.0; aplikacje_sklep.c — the applications from
 * the Sklep, 0.14.0 step 2b), miejsce.c (Miejsce: the room for files and
 * what takes it, K1-DANE to the end of the stick — 0.8.5), siec.c (Sieć: the tabs and the network cards — 0.9.0),
 * wifi.c (Sieć → Wi-Fi: the radio and the networks around — 0.9.1), wifi_haslo.c (joining one: 0.9.1 step 2),
 * przegladarka.c (Przeglądarka: the browser's sessions, 0.10.0 step 5),
 * aktualizacje.c (Aktualizacje: the version, A/B, the update from a stick — 0.10.5 step 1), dzwiek.c (Dźwięk: the output, the
 * volume, the sample — 0.12.0 step 2), korektor.c (Dźwięk → Korektor — 0.12.3 step 2), bluetooth.c (Bluetooth, only with an
 * adapter — 0.31.5), powiadomienia.c (Powiadomienia — 0.32.0), informacje.c (Informacje: the system). */
#ifndef K1_USTAWIENIA_H
#define K1_USTAWIENIA_H

#include "k1_aplikacja.h"
#include "k1_opis_klient.h"
#include "k1_wifi.h"

#define TAG "K1-USTAWIENIA"
#define FD_NADZORCA 4
#define FD_SKARBIEC 5 /* The password */
#define FD_SIEC 6     /* 0.9.1 step 2: Wi-Fi requests straight to siec (KANAL_DO_SIECI) */
#define FD_AKTUALIZACJE 7 /* 0.10.5 step 1: updates (KANAL_AKTUALIZACJI) */
#define BOK 188        /* side navigation width */
#define NAV_Y (K1_OKNO_TYTUL + 8)
#define NAV_WIERSZ 36
#define TRESC_X (BOK + 28)
#define SEG_W 260
#define SEG_H 36

enum { S_WYGLAD, S_EKRAN, S_BATERIA, S_MYSZ, S_CZAS, S_HASLO, S_APLIKACJE, S_MIEJSCE, S_SIEC, S_PRZEGLADARKA,
       S_AKTUALIZACJE, S_DZWIEK, S_INFO, S_BLUETOOTH, S_POWIADOMIENIA, S_LICZBA }; /* the tests click by these numbers: a new one goes at the end;
                                                                   * the order on the list — na_liscie (main.c) */

extern struct k1_apl apl;
extern int sekcja;

/* The control of the current section: segmented buttons at (TRESC_X, seg_y). */
static inline int seg_y(void)
{
    return K1_OKNO_TYTUL + 72; /* 0.10.7 step 1: no description under the title (the owner's Z2) */
}

/* A changing place of the content (0.10.2 step 3, k1_opis.h K1_EL_ZMIENNE): rows y .. y + h, the content's whole width —
 * the reference screenshots leave it out. */
static inline void zmienne(const char *nazwa, int32_t y, int32_t h)
{
    k1_el(K1_EL_ZMIENNE, nazwa, TRESC_X - 4, y, apl.szer - TRESC_X - 12, h, 0);
}

/* Shows section `s` (as a click on its row). */
void ustawienia_pokaz(int s);
/* Shows a place nadzorca asked for (USTAWIENIA_MIEJSCE a: K1_UST_MIEJSCA — Korektor, Bateria, Aktualizacje). */
void ustawienia_miejsce(int miejsce);

/* wyglad.c: Wygląd's wallpapers */
void wyglad_start(void);                                       /* the thumbnails, once */
void wyglad_uklad(int32_t *x, int32_t *y, int32_t *krok);      /* the first thumbnail's centre, the step between them */
void wyglad_karty(struct k1_obraz *o, const struct k1_motyw *m); /* Wygląd: "Tapeta" and the cards */
int wyglad_najechanie(int32_t x, int32_t y);                   /* x < 0: nowhere; 1 = redraw */
int wyglad_klik(int32_t x, int32_t y);                         /* 1 = handled */

/* ekran.c (0.21.0 step 8): Ekran — the resolution and the scale from dropdown lists */
void ekran_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void ekran_loguj(void);                     /* the tests choose by these lines */
int ekran_otwarta(void);                    /* a list is open: the pointer, the wheel and Esc go to it */
int ekran_najechanie(int32_t x, int32_t y); /* x < 0: nowhere; 1 = redraw */
int ekran_klik(int32_t x, int32_t y);       /* 1 = handled (a list opened, closed or chose) */
int ekran_przewin(int32_t x, int32_t y, int wiersze); /* 1 = handled */
int ekran_zamknij(void);                    /* Esc: 1 = a list closed */
int ekran_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk); /* 0.23.0: the brightness slider; 1 = redraw */

/* The title of a section (0.10.7 step 1: without a description, the owner's Z2). */
void naglowek(struct k1_obraz *o, const struct k1_motyw *m, const char *tytul);

/* mysz.c (0.30.0): the mouse and the touchpad */
void mysz_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int mysz_najechanie(int32_t x, int32_t y);
int mysz_klik(int32_t x, int32_t y);

/* czas.c (0.32.12): Data i czas — seconds toggle and system time zone dropdown */
void czas_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void czas_loguj(void);
int czas_otwarta(void);
int czas_najechanie(int32_t x, int32_t y);
int czas_klik(int32_t x, int32_t y);
int czas_przewin(int32_t x, int32_t y, int wiersze);
int czas_zamknij(void);
/* bateria.c & bateria_zasilanie.c (0.25.12, #123: tabs Stan | Zasilanie, power plans, GPU sleep) */
int bateria_odbierz(void); /* what nadzorca sent (Sieć's messages too: siec_odbierz); 1 = redraw */
void bateria_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void bateria_loguj(void); /* the tests check the chart by this line */
int bateria_brak(void);    /* nadzorca said: no battery (section stays on the list as "Zasilanie") */
int bateria_znana(void);   /* nadzorca said whether there is one */
int bateria_otwarta(void);
int bateria_najechanie(int32_t x, int32_t y);
int bateria_klik(int32_t x, int32_t y);
int bateria_przewin(int32_t x, int32_t y, int wiersze);
int bateria_zamknij(void);
void bateria_zasilanie_odbierz(const struct k1_komunikat *k);
void bateria_zasilanie_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t y_od);
int bateria_zasilanie_otwarta(void);
int bateria_zasilanie_najechanie(int32_t x, int32_t y);
int bateria_zasilanie_klik(int32_t x, int32_t y);
int bateria_zasilanie_przewin(int32_t x, int32_t y, int wiersze);
int bateria_zasilanie_zamknij(void);
/* bateria_sen.c (0.29.0, ADR 0109): the last sleep */
void sen_ust_odbierz(const struct k1_komunikat *k);
void sen_ust_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w);

/* haslo.c */
int haslo_start(void);      /* fd 5 when there is a channel to skarbiec, else -1 */
void haslo_odbierz(void);   /* what skarbiec said */
void haslo_info(void);      /* asks skarbiec for its state */
void haslo_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void haslo_loguj(void);     /* the state (0.13.0 step 6: the form is on the security screen) */
const char *haslo_gdzie_dane(void); /* Informacje: where the data is (the value, without its label) */
int skarbiec_kanal(void);   /* fd 5 while it is open, else -1 */
int haslo_tylko_pamiec(void); /* no K1-DANE: the data only in memory */
int haslo_na_pendrive(void);  /* K1-DANE on a USB stick */

/* siec.c */
void siec_odbierz(const struct k1_komunikat *k); /* SIEC_* from nadzorca (bateria_odbierz) */
void siec_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void siec_zegar_tekst(char *buf, size_t n); /* Data i czas: whether the clock came from the internet, when */

/* Sieć (0.9.1, D1: sketch A): the tabs "Wi-Fi | Karty sieciowe" under the title, where other sections have their
 * control (0.10.7 step 1); SIEC_Y: Sieć's content under them, as seg_y() is under the title elsewhere */
#define ZAKLADKI_Y (seg_y())
#define SIEC_Y (ZAKLADKI_Y + 50)
#define ZAKLADKI_W 260
#define ZAKLADKI_H 32
int siec_klik(int32_t x, int32_t y); /* 1 = handled */
void siec_pokazana(void);            /* the section was opened */

/* siec_brak.c (#123): no network card (`karta` NULL), or one without an interface — its name, K1_SIEC_KF_* flags and
 * whether K1 knows it: 1 when it drew the content (what happens, what helps, the button) */
int siec_brak_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const char *karta, int flagi, int znana);
int siec_brak_klik(int32_t x, int32_t y); /* the button: 1 = handled */

/* wifi.c (0.9.1): Sieć → Wi-Fi */
void wifi_odbierz(const struct k1_komunikat *k); /* WIFI_STAN, WIFI_SIEC, WIFI_NAZWA (bateria_odbierz) */
int wifi_jest(void);                             /* 1: a Wi-Fi card K1 uses */
int wifi_stan_radia(void);                       /* K1_WIFI_*, -1 not known yet */
void wifi_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const char *karta_bez_obslugi, int bez_zgody);
int wifi_klik(int32_t x, int32_t y);             /* the switch: 1 = handled */
void wifi_pokazane(void);                        /* the list is shown: ask nadzorca to look for networks */
/* what wifi.c and wifi_haslo.c share (0.9.1 step 2) */
#define WIFI_WIERSZ_H 40
#define WIFI_LISTA_Y (SIEC_Y - 8)
#define ROZWINIETY_H 96 /* the open row: the password field, "Połącz", a line of message */
struct wifi_ust {
    int znany, stan, n, szukam;
    int polaczenie, indeks, zapamietane; /* WIFI_POLACZENIE: K1_WIFI_P_*, its network (-1), bit i: network i remembered */
};
extern struct wifi_ust wf;
extern struct k1_wifi_siec sieci[];
int wifi_siec_dobra(int i);       /* network i is in and its name is safe to show */
/* wifi_haslo.c (0.9.1 step 2, D1): the open row of a network — the password, "Połącz", "Zapomnij tę sieć" */
int wifi_rozwiniety(void);        /* the open network, -1 */
int wifi_pierwszy_wiersz(void);   /* the first row shown (the open one must fit) */
void wifi_rozwiniety_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t y, int32_t szer);
int wifi_haslo_klik(int32_t x, int32_t y);      /* 1 = handled */
int wifi_haslo_klawisz(unsigned kod, int wartosc, unsigned mody); /* 1 = handled */
int wifi_haslo_wklej(const char *t, size_t n); /* 0.11.0 step 5: Ctrl+V into the password; 1 = taken */
void wifi_zamknij(void);          /* leaving the section: the row closes, a typed password is wiped */
void wifi_lista_zmieniona(void);  /* a new list: the open network found again by its name */

/* przegladarka.c (0.10.0 step 5): the browser's sessions */
void przegladarka_odbierz(const struct k1_komunikat *k); /* STREFY_STAN, STREFA_NAZWA, STREFA_WYCZYSZCZONO, FILMY_KARTA, POSR_KARTA */
void przegladarka_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int przegladarka_klik(int32_t x, int32_t y);                  /* 1 = handled */
int przegladarka_najechanie(int32_t x, int32_t y);            /* x < 0: the pointer left; 1 = redraw (0.10.1 step 4) */
int przegladarka_klawisz(unsigned kod, int wartosc, unsigned mody); /* the new name being typed; 1 = handled */
int przegladarka_wklej(const char *t, size_t n); /* 0.11.0 step 5: Ctrl+V into the new name; 1 = taken */
void przegladarka_zamknij(void);                              /* leaving the section */
void przegladarka_loguj(void);                                /* the tests click by this line */

/* aktualizacje.c (0.10.5 step 1, D1: sketch A) — nadzorca on fd 7 */
int aktualizacje_start(void);   /* fd 7 when there is the channel, else -1 */
void aktualizacje_dane(void);   /* what nadzorca sent */
void aktualizacje_pokazane(void); /* the section was opened: the disks again */
void aktualizacje_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int aktualizacje_otwarta(void); /* 0.22.0 step 5: branch dropdown or Beta confirm modal open (takes pointer and Esc) */
int aktualizacje_zamknij(void); /* Esc or leaving the section: 1 = closed */
int aktualizacje_najechanie(int32_t x, int32_t y); /* x < 0: the pointer left; 1 = redraw */
int aktualizacje_klik(int32_t x, int32_t y);       /* 1 = handled */
void aktualizacje_wyslij(struct k1_komunikat k); /* to nadzorca on fd 7 */
/* aktualizacje_siec.c — updates through the network (0.10.5 step 2b) */
int akt_siec_komunikat(const struct k1_komunikat *k, int fd); /* 1: it was AKT_STAN, AKT_ETAP or AKT_OPIS */
int akt_siec_widok(void);           /* 1: K1 runs from a disk with K1 — the view of updates through the network */
int akt_siec_sprawdza(void); /* 0.24.0 (#70): 1 until nadzorca read the disk's state */
int akt_siec_proba(void);    /* 0.25.6: the version that runs is on trial */
int akt_siec_pendrive(char *buf, size_t n); /* 1: on a stick, a newer version (D5): the line in buf */
void akt_siec_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);
int akt_siec_otwarte(void);
int akt_siec_zamknij(void);
int akt_siec_najechanie(int32_t x, int32_t y);
int akt_siec_klik(int32_t x, int32_t y);
/* aktualizacje_galaz.c (0.22.0 step 5, ADR 0090, D1/D3/D7): "Gałąź aktualizacji" dropdown, Beta confirm modal, D3 line */
int32_t akt_galaz_sam_y(int d3);
void akt_galaz_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int beta, int d3, const char *wersja);
void akt_galaz_nakladka(struct k1_obraz *o, const struct k1_motyw *m);
int akt_galaz_otwarte(void);
int akt_galaz_pytanie(void);
int akt_galaz_najechanie(int32_t x, int32_t y);
int akt_galaz_klik(int32_t x, int32_t y, int beta, int *nowa);
int akt_galaz_zamknij(void);

/* dzwiek.c (0.12.0 step 2): Ustawienia → Dźwięk, a client of the sound service (its channel: kanaly[3]) */
void dzwiek_usb(int32_t bity); /* DZWIEK_USB: what the cards from USB do not do (K1_DZW_USB_*) */
void dzwiek_kanal(int fd);  /* DZWIEK_KANAL from nadzorca (fd 4): the caller closes `fd` */
void dzwiek_dane(void);     /* what the sound service said */
void dzwiek_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int dzwiek_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk); /* x < 0: not on its content; 1 = redraw */
void dzwiek_pokazany(void); /* the section was opened (the tests: its state in the log) */
/* 0.12.3 steps 2, 4: the section on its tab Korektor or Kons Spatial Audio (nadzorca's USTAWIENIA_MIEJSCE a: KOREKTOR,
 * PRZESTRZEN) */
void dzwiek_miejsce(int miejsce);
void dzwiek_klawisz(unsigned kod, int wartosc, unsigned mody); /* step 4: the keys of the scene */
void dzwiek_ukryty(void); /* 0.13.5: another section shown — "Powiedz coś" stops */
/* mikrofon.c (0.13.5 step 1, ADR 0065; D3: A): the part "Mikrofon" of Dźwięk → Głośność, under the volume, from MIK_Y */
#define MIK_Y (ZAKLADKI_Y + 238)
struct k1_dzw_polaczenie;
void mikrofon_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_dzw_polaczenie *dz);
int mikrofon_wskaznik(struct k1_dzw_polaczenie *dz, int rodzaj, int32_t x, int32_t y, int przycisk); /* 1 = redraw */
void mikrofon_poziom(const struct k1_dzw_polaczenie *dz); /* a new level came (K1_DZWK_POZIOM) */
void mikrofon_stop(struct k1_dzw_polaczenie *dz);         /* "Powiedz coś" off (another tab, section) */

/* korektor.c (0.12.3 step 2, D2: A): Dźwięk → Korektor — the ten bands of an output, the ready settings */
struct k1_dzw_polaczenie;
void korektor_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_dzw_polaczenie *dz);
int korektor_wskaznik(struct k1_dzw_polaczenie *dz, int rodzaj, int32_t x, int32_t y, int przycisk); /* 1 = redraw */
void korektor_pokazany(const struct k1_dzw_polaczenie *dz); /* the tab opened: the output playing now, its log line */

/* przestrzen.c (0.12.3 step 3, D3: A, D5, D7: A; step 4, D4: A, D6: A): Dźwięk → Kons Spatial Audio — the switch, the
 * scene to drag (scena.c), the ready scenes and "Własna", the bands, "Posłuchaj" */
void przestrzen_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_dzw_polaczenie *dz);
int przestrzen_wskaznik(struct k1_dzw_polaczenie *dz, int rodzaj, int32_t x, int32_t y, int przycisk); /* 1 = redraw */
int przestrzen_klawisz(struct k1_dzw_polaczenie *dz, unsigned kod, int wartosc, unsigned mody);  /* 1 = redraw */
int przestrzen_gra(const struct k1_dzw_polaczenie *dz); /* "Posłuchaj" moved to another band: 1 = redraw */
void przestrzen_pokazany(const struct k1_dzw_polaczenie *dz); /* the tab opened: the output playing now, its log line */

/* bluetooth.c (0.31.5, ADR 0127): a client of the Bluetooth service (its channel: kanaly[4]) */
struct k1_btk;
extern struct k1_btk bt;
void bluetooth_kanal(int fd);     /* BT_KANAL from nadzorca (fd 4): the caller closes `fd` */
void bluetooth_dane(void);        /* what the service said */
int bluetooth_jest(void);         /* 1: an adapter — the section is on the list */
void bluetooth_pokazany(int tak); /* the section was opened / left: the service looks around only then */
void bluetooth_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int bluetooth_najechanie(int32_t x, int32_t y); /* x < 0: nowhere; 1 = redraw */
int bluetooth_klik(int32_t x, int32_t y);       /* 1 = handled */
int bluetooth_przewin(int32_t x, int32_t y, int32_t d); /* 1 = moved */
/* bluetooth_kod.c: the question of a pairing, over the section (takes the pointer and Esc) */
void bluetooth_kod_nowe(void);
void bluetooth_kod_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int bluetooth_kod_otwarte(void);
int bluetooth_kod_najechanie(int32_t x, int32_t y);
int bluetooth_kod_klik(int32_t x, int32_t y);
int bluetooth_kod_zamknij(void); /* 1 = a question refused */

const char *przegladarka_nazwa(int nr); /* the session's name as the user sees it */

/* powiadomienia.c (0.32.0, ADR 0128): which notifications show */
void powiad_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int powiad_najechanie(int32_t x, int32_t y); /* x < 0: nowhere; 1 = redraw */
int powiad_klik(int32_t x, int32_t y);       /* 1 = handled */

/* informacje.c */
void informacje_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int informacje_najechanie(int32_t x, int32_t y);         /* 0.13.0 step 4: the report's button; x < 0: none; 1 = redraw */
int informacje_klik(int32_t x, int32_t y);               /* 1 = handled */
void informacje_brak(int32_t rodzaje, int32_t ile);      /* SPRZET_BRAK from nadzorca */
void informacje_wynik(int32_t wynik, int32_t plik);      /* INST_WYNIK b=K1_INST_RAPORT from nadzorca */

/* miejsce.c */
void miejsce_info(void);                           /* asks skarbiec: SKARB_INFO and SKARB_PODZIAL */
int miejsce_zegar(void);                           /* asks again every 3 s while shown; ms to the next time, -1 none */
void miejsce_dane(const struct k1_komunikat *k);   /* SKARB_MIEJSCE */
void miejsce_czesc(const struct k1_komunikat *k);  /* SKARB_CZESC */
void miejsce_podzial(void);                        /* WYNIK of SKARB_PODZIAL: every part came */
void miejsce_wynik(const struct k1_komunikat *k);  /* WYNIK of SKARB_POWIEKSZ */
void miejsce_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int miejsce_najechanie(int32_t x, int32_t y);      /* 1 = redraw */
int miejsce_klik(int32_t x, int32_t y);            /* 1 = handled */

/* aplikacje.c */
void aplikacje_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int aplikacje_najechanie(int32_t x, int32_t y); /* 1 = redraw */
int aplikacje_klik(int32_t x, int32_t y);       /* 1 = handled */
void aplikacje_od_gory(void);                   /* 0.28.8: the kinds of files from the first one */
int aplikacje_otwarta(void);                    /* 0.28.5: a list of programs is open (as ekran_otwarta) */
int aplikacje_przesun(int32_t x, int32_t y, int32_t d); /* 0.28.7: the wheel over the kinds of files: 1 = moved */
int aplikacje_przewin(int32_t x, int32_t y, int ile); /* 1 = handled */
int aplikacje_zamknij(void);                    /* 1 = a list closed */
void aplikacje_loguj(void);                     /* the tests click by this line */
/* aplikacje_sklep.c (0.14.0 step 2b): Aplikacje → "Ze Sklepu" — the installed applications from the Sklep */
void sklep_ust_odbierz(const struct k1_komunikat *k); /* SKLEP_STAN, SKLEP_WERSJA, STREFY_STAN, STREFY_GRAFIKA, POSR_KARTA */
#define POBRANE_NAPIS T("Pobrane od razu w Plikach") /* 0.28.5 (ADR 0104): the switch of a session and of an application */
/* A switch at `g` with its label on the left, and its element for the tests ("Szybka grafika 7": the zone's number, never
 * the session's name); 1: (x, y) is on it or on its label. */
void przelacznik_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przycisk *g, const char *napis,
                       const char *nazwa, int nr, int wlaczony, int dostepny);
int przelacznik_pod(const struct k1_przycisk *g, const char *napis, int32_t x, int32_t y);
int sklep_ust_jest(int nr);   /* 1: the application of zone nr is installed */
int sklep_ust_zakladki(void); /* 1: one is installed — the tabs "Ze Sklepu | Otwieranie plików" */
int sklep_ust_pliki(void);    /* 1: the default applications of file types are shown (no tabs, or that tab) */
void sklep_ust_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int sklep_ust_najechanie(int32_t x, int32_t y); /* x < 0: the pointer left; 1 = redraw */
int sklep_ust_klik(int32_t x, int32_t y);       /* 1 = handled */
int sklep_ust_przewin(int32_t x, int32_t y, int32_t d); /* 0.26.0: the wheel over the cards: 1 = moved */
void sklep_ust_zamknij(void);                   /* leaving the section: the question goes */

#endif
