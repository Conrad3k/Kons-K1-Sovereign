/* K1 agent — the files of a browser zone (main.c; 0.11.0 steps 2, 3, ADR 0052): what its parts share. */
#ifndef K1_AGENT_H
#define K1_AGENT_H

#include <poll.h>
#include <stddef.h>
#include <stdint.h>

#include "k1_pliki_strefy.h"
#include "okno_gniazdo.h"

#define TAG "K1-AGENT"

/* main.c */
extern int vs;                               /* the files port (vsock), -1: not connected */
uint64_t teraz_ms(void);                     /* CLOCK_MONOTONIC */
void loguj(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int ramka(const struct k1_ps_ramka *r);      /* a frame to the VMM; -1: the port broke */
void rozlacz(void);
/* A file ready to be told to K1 (foldery.c): in folder `kat` (main.c keeps its own copy of the descriptor);
 * przeniesiony: renamed into place (may be empty); dotyczy: K1's number of the file it is a changed version of. */
void plik_gotowy(int kat, const char *nazwa, int przeniesiony, uint32_t dotyczy);
void plik_znany(int kat, const char *nazwa); /* as it is now it is not told: K1 gave it (odbior.c) */

/* foldery.c — the folders watched (0.11.4): the downloads, the browser's home and the user's folders in them, "Z K1" */
#define AGENT_PROFIL "profil" /* the browser's profile in its home (gosc/przegladarka.c): not the user's folder */
int foldery_start(const char *pobrane, const char *z_k1); /* the home is the downloads' parent; 0 or -1 */
int foldery_fd(void);      /* inotify */
void foldery_czytaj(void); /* its events */
int foldery_czekaj(void);  /* ms until foldery_czas has a file ready; -1: none waits */
void foldery_czas(void);   /* files quiet long enough go to plik_gotowy */
void foldery_zaraz(void);  /* 0.28.5: the session ends — all of them now */
int foldery_miejsce(const char *sciezka, uint32_t nr); /* 0.28.5: the folder of place nr (okno.c); 0 or -1 */
void foldery_bez_miejsca(uint32_t nr);                 /* …watched no more */

/* odbior.c — files from K1 into the session's folder "Z K1" (0.11.0 step 3) */
/* the folder, the compositor's FIFO ("Otwórz w…", drops, the clipboard), the FIFO of a program of documents that takes
 * the files itself (0.28.5: gosc/aplikacja_pliki.c; NULL: the compositor types them); 0 or -1 */
int odbior_start(const char *z_k1, const char *fifo, const char *fifo_programu);
void odbior_ramka(const struct k1_ps_ramka *r); /* PLIK, BAJTY */
void odbior_rozlacz(void);                   /* the port went: a file being received is dropped */
/* K1's number of a file K1 gave, of which `nazwa` is a changed version: in the folder of downloads (z_k1 0) the same
 * name or Firefox's "name(N).ext"; in "Z K1" (z_k1 1) the same name. 0: none. */
uint32_t odbior_dotyczy(const char *nazwa, int z_k1);
void odbior_zapisany(uint32_t nr, int dobrze); /* 0.28.5: K1 has the changed version of its file nr (or not: dobrze 0) */
void odbior_sprzatnij(void); /* the session ends: the copies K1 has go (the originals are in Pliki) */
int odbior_wolna(const char *nazwa, char *out, size_t n); /* a free name in "Z K1": `nazwa`, else "name (2).ext"…; 0 or -1 */
int odbior_tekst(uint32_t nr, const uint8_t *t, size_t n); /* 0.11.0 step 5: K1's text to the compositor; 0 or -1 */

/* okno.c — K1's window of files for "Otwórz" and "Zapisz jako" of a program (0.28.5, ADR 0105) */
#define AGENT_MIEJSC 48 /* places given in one session whose changes go into their files */
void okno_start(const char *z_k1, int gniazdo); /* the folder; the listening socket (okno_gniazdo.h), -1: none */
void okno_pollfd(struct pollfd p[2]);
void okno_zdarzenia(const struct pollfd p[2]);
void okno_ramka(const struct k1_ps_ramka *r);   /* MIEJSCE, OKNO_KONIEC from the VMM */
void okno_plik(const char *nazwa);              /* the file the user picked is in "Z K1" (NULL: it did not come) */
void okno_rozlacz(void);
uint32_t okno_dotyczy(uint32_t nr, const char *nazwa); /* nr when it is the file of place nr, else 0 */
void okno_zapisany(uint32_t nr, int dobrze);    /* K1 has its last version (or not) */
void okno_sprzatnij(void);                      /* the session ends: the places K1 has the files of go */

/* powiadomienia.c — the notifications of the zone's programs (0.32.0, ADR 0128) */
#define AGENT_POWIAD_FD 5 /* the listening socket (powiad_gniazdo.h) and the programs */
void powiad_start(int gniazdo); /* -1: none */
void powiad_pollfd(struct pollfd p[AGENT_POWIAD_FD]);
void powiad_zdarzenia(const struct pollfd p[AGENT_POWIAD_FD]);
void powiad_ramka(const struct k1_ps_ramka *r); /* POWIAD_ODP from the VMM */

/* schowek.c — the clipboard (0.11.0 step 5, ADR 0052 T8): the compositor's copies to K1, K1's text for a Ctrl+V */
void schowek_start(const char *fifo); /* the compositor's FIFO to us ("kopia", "wklejone") */
int schowek_fd(void);                 /* -1: not open yet */
void schowek_czytaj(void);
void schowek_ramka(const struct k1_ps_ramka *r); /* WKLEJ, WKLEJ_TEKST from the VMM */

#endif
