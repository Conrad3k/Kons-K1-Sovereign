/* K1 dzwiek — the sound service: what its parts share (main.c the channels and the streams, karta.c the card's playback
 * node, kontrolki.c the card's controls, korektor.c the system equalizer — 0.12.3 step 2, przestrzen.c Kons Spatial
 * Audio — step 3). */
#ifndef K1_DZWIEK_USLUGA_H
#define K1_DZWIEK_USLUGA_H

#include <stdint.h>

#include "k1_dzwiek.h"
#include "k1_komunikat.h"
#include "k1_uslugi.h"

#define TAG "K1-DZWIEK"
#define FD_NADZORCA 3 /* from nadzorca (its UID 0 checked): the card's nodes, the clients' channels; 0.18.1: to it
                       * DZWIEK_OBUDZ (kodek.c) */
#define KLIENCI_MAKS K1_DZW_NARAZ /* channels at once (gui, Ustawienia, Muzyka, the test program, a VMM per zone) */

/* parametry.c — HW_PARAMS of a node of ALSA (a format and its subformat, -1 any; a rate; periods of `okres` frames): 0 (the
 * card's significant bits in *msbits), or -1 and errno (EINVAL: the card cannot do it). */
struct alsa_format {
    unsigned format;
    int podformat;
};
int alsa_parametry(int pcm, const struct alsa_format *f, unsigned kanaly, unsigned hz, unsigned okres, unsigned *msbits);

struct pollfd;
extern int stan_karty;  /* K1_DZW_KARTA_* (main.c) */
extern double cisza_od; /* CLOCK_MONOTONIC when the last stream ended (klienci.c) */

/* klienci.c — the clients' channels, their messages and streams, the volume of K1 and of each session (0.13.5: split
 * from main.c). */
void klienci_start(void);
void klienci_nowy(const struct k1_komunikat *m, int fd); /* DZWIEK_KLIENT from nadzorca */
void klienci_poll(struct pollfd *pfd);                  /* KLIENCI_MAKS entries */
void klienci_obsluz(const struct pollfd *pfd);          /* the same entries after poll */
int klienci_czas(int czas);                             /* the poll's timeout for the sessions' state */
void klienci_sesje(void);                               /* which session plays, to the steering clients */
void klienci_stan_wszystkim(void);                      /* DZWIEK_STAN to every client */
int klienci_strumienie(void);                           /* streams open now */
int klienci_hz(void);                                   /* the rate of the stream the card follows (ADR 0118), 0: none */
/* one period of the card (`ramki` frames at `hz`) of each stream into the sum: bad F32 samples; `powod`: K1_DZW_HZ_* */
unsigned long klienci_zmieszaj(float *suma, uint32_t ramki, int hz, int powod);
float klienci_wzmocnienie(int wyjscie);                 /* the volume of K1 on `wyjscie` as a gain */
void klienci_bezprzewodowe(void);                       /* wireless headphones came: their volume, the first time */
void klienci_zerwij(void);                              /* the card failed: every stream ends */
void klient_wyslij(int i, struct k1_komunikat m);       /* to the client in slot i (0..KLIENCI_MAKS-1), if it is there */

/* strumien.c — one client's stream (0.30.0, ADR 0118): its sealed ring and, where its rate is not the card's, its change of
 * rate (k1_przelicz.h). The ring is hostile memory: copied before use. */
struct k1_przelicz;
struct strumien {
    const uint8_t *pierscien;  /* mapped read only; NULL: no stream */
    int format, hz;            /* K1_DZW_FORMAT_*, its rate */
    struct k1_dzw_pierscien p;
    int zamyka;                /* ZAMKNIJ after what was written plays */
    struct k1_przelicz *prz;   /* to `prz_hz`; NULL: none needed yet */
    int prz_hz;
    int dograny;               /* zamyka: nothing of it is left */
};
int strumien_otworz(struct strumien *s, int fd, int format, int hz); /* 0, or -1: not such a ring (nothing kept) */
void strumien_zamknij(struct strumien *s);
/* Its period (`ramki` frames at the card's `hz`) into the sum at the gain `wzm`: the frames taken from the ring; missing
 * ones are silence. *zle += the F32 samples that were not valid. */
uint32_t strumien_okres(struct strumien *s, float *suma, uint32_t ramki, int hz, float wzm, unsigned long *zle);

/* nagrywanie.c — the card's recording node (pcmC<k>D<u>c, 0.13.5 step 1, ADR 0065): it records only while someone hears
 * the microphone; 48 kHz, S32_LE or S16_LE, two channels or one, periods of K1_DZW_OKRES frames. */
int nagr_przyjmij(int fd, int nr, int urzadzenie); /* 0, or -1: not a recording node we can use (fd closed) */
int nagr_jest(void);
int nagr_pasuje(void);                             /* a card from USB, just came: 0, or -1 — it does not record so */
int nagr_otworz(void);                             /* someone hears: the card records; 0 or -1 */
void nagr_zamknij(void);                           /* nobody hears: DROP, HW_FREE */
int nagr_fd(void);                                 /* for poll while it records (POLLIN: a period waits), else -1 */
int nagr_czytaj(uint8_t *ramki);                   /* one period: K1_DZW_OKRES frames read, 0 none yet, -1 failed */
int nagr_bajty(void);                              /* bytes of a sample it records (2, 4) */
int nagr_kanaly(void);                             /* 1 or 2 */
int nagr_otwarta(void);                            /* 0.18.1: the node is here (not closed by kodek.c) */
void nagr_odloz(void);                             /* 0.18.1: close the node; whoever heard waits for it again */

/* mikrofon.c — who hears the microphone and what they get (0.13.5 step 1): the clients' requests, each period. */
int32_t mikrofon_pole(void);                       /* DZWIEK_STAN e (k1_dzw_mik_pole) */
int mikrofon_otworz(int i, int rodzaj, int strefa, int wolno, int fd, int format); /* DZWIEK_OTWORZ SLUCHA: 0, or -1
                                                                                     * (rules broken) */
int mikrofon_sesja(int nr);                        /* step 2: DZWIEK_SESJA e of zone nr (K1_DZW_SES_*) */
void mikrofon_zamknij(int i, int powiedz);         /* ZAMKNIJ SLUCHA (powiedz 1), or the client's channel ended */
int mikrofon_prosba(int i, int rodzaj, const struct k1_komunikat *m); /* DZWIEK_MIKROFON: 0, or -1 (may not ask it) */
void mikrofon_przyjmij(int fd, int nr, int urzadzenie); /* DZWIEK_KARTA NAGRYWANIE */
int mikrofon_fd(void);                             /* nagr_fd */
void mikrofon_okres(void);                         /* a period recorded: to every listener */
int mikrofon_slucha(void);                         /* 0.18.1: someone hears (kodek.c) */

/* karta.c — the playback node (pcmC<k>D<u>p) from nadzorca: stereo, K1_DZW_OKRESY periods of k1_dzw_okres frames at the rate
 * main.c chooses (48 kHz, or that of Muzyka's track: 0.30.0, ADR 0118); 0.12.3 (ADR 0055, T1): the card's best format of its table — 24 bits (HDA: S32_LE with 24 significant), 20,
 * else 16 as before; plain writes (SNDRV_PCM_IOCTL_WRITEI_FRAMES), no mapped status pages. */
#define KARTA_PROBKA_MAKS 4 /* bytes of one sample of the card at most (S32_LE) */
int karta_przyjmij(int fd, int nr, int urzadzenie); /* 0, or -1: not a playback node we can use (fd closed) */
int karta_pasuje(void);                             /* a card from USB, just came: 0, or -1 — it does not play as K1 does */
int karta_fd(void);                                 /* for poll while it plays (POLLOUT: room for a period), else -1 */
int karta_obudz(void);                              /* parameters and PREPARE before the first period: 0 or -1 */
int karta_bajty(void);                              /* bytes of one sample in the format the card took (2, 3, 4) */
int karta_bity(void);                               /* the bits it really plays (16..24) */
int karta_zapisz(const uint8_t *ramki);             /* one period in that format: 1 written, 0 no room, -1 the card failed */
int karta_hz(void);                                 /* its rate now (asleep: the one it will wake with) */
int karta_ustaw_hz(int hz);                         /* another one (a playing card stops and starts): 0 or -1 */
uint32_t karta_odmowy(void);                        /* the rates it refused (k1_dzw_czest_bit) */
void karta_usypiaj(void);                           /* nothing plays: stop and free the card's buffer (T8) */
int karta_otwarta(void);                            /* 0.18.1: the node is here (not closed by kodek.c) */
int karta_gra(void);                                /* 0.18.1: it plays (parameters set, not asleep) */
void karta_zamknij(void);                           /* 0.18.1: close the node, so that the codec can sleep */

/* kodek.c — the codec's sleep (0.18.1): the PCM nodes closed while nobody needs them, asked for again (DZWIEK_OBUDZ);
 * closed and asked for again after a jack changes — the kernel sets the codec up for the new output when it wakes. */
void kodek_zniknela(double t);       /* the card is gone (its controls say so): every node closed */
void kodek_okresowe(double t);
void kodek_karta(double t);          /* the playback node came */
int kodek_awaria(const char *powod, double t);   /* 0.24.2: the card failed — opened anew (0), or too often (-1) */
void kodek_zawiodla(const char *powod); /* 0.24.2: the card cannot play: streams end, it comes back later */
void kodek_zagrala(double t);                    /* 0.24.2: the card took a period */
void kodek_gniazdo(double t);        /* the jacks changed */
int kodek_czas(int czas, double t);  /* the poll's timeout */
void czestotliwosc_dobierz(void);    /* main.c: the card at the rate of the streams and the output of now (ADR 0118) */
unsigned long karta_przerwy(void);                  /* underruns since the start (the log: a number only) */

/* kontrolki.c — the card's controls (controlC<k>): the outputs on, their hardware volume at 0 dB (T3: the volume is the
 * service's own); the card's name for the log; the headphone jacks and their events. */
void kontrolki_przyjmij(int fd);
void kontrolki_mikrofonu(int fd); /* another card's that records: its recording on, at 0 dB — then closed */
int kontrolki_usb(int mikrofonu);  /* 1: the card that plays (1: that records) is from USB */
void kontrolki_test_sluchawki(int sa); /* the test program (DZWIEK_TEST): as if headphones were in the jack */
void kontrolki_sprawdz(void);   /* the card wakes: every value of ours again */
void kontrolki_zapomnij(void);  /* the card is gone: its node closed (the kernel waits for that) */
int kontrolki_fd(void);         /* for poll (POLLIN: an event of a control; an error: the card is gone), -1 without a card */
int kontrolki_zdarzenia(void);  /* the events read, the jacks read again: 1 when the output or the microphone changed */
int kontrolki_zrodlo(void);      /* 0.13.5: K1_DZW_ZRODLO_WBUDOWANY or _SLUCHAWKI (an outside microphone in its jack) */
int kontrolki_wyjscie(void);    /* K1_DZW_WYJSCIE_GLOSNIKI or _SLUCHAWKI: the card's own */

/* bezprzewodowe.c — wireless headphones and speakers (ADR 0127): while the client BLUETOOTH has its ring open, the sound of K1
 * goes there, by the clock, and the card rests. */
int bezprz_otworz(int i, int fd, int format); /* DZWIEK_OTWORZ WYJSCIE of the client in slot i: 0, or -1 (rules broken) */
void bezprz_zamknij(int i);                   /* it ended (or its channel): the card plays on */
int bezprz_gra(void);                         /* 1: they are the output */
int bezprz_czas(int czas, double t);          /* the poll's timeout */
void bezprz_okresowe(double t);               /* the periods due now */
int wyjscie_teraz(void);                      /* K1_DZW_WYJSCIE_*: where the sound goes */
int karta_potrzebna(void);                    /* streams for the card to play */
/* main.c: a period of every stream, mixed, with the effects and the volume of `w`, limited (±1.0) */
void policz_okres(float *suma, uint32_t ramki, int hz, int w);

/* korektor.c — the system equalizer (0.12.3 step 2, ADR 0055): ten bands of each output, on the sum before K1's volume. */
void korektor_start(void);                         /* both outputs flat */
struct k1_komunikat korektor_stan(int wyjscie);   /* DZWIEK_KOREKTOR (its state) of that output */
int korektor_ustaw(const struct k1_komunikat *m, double t); /* DZWIEK_KOREKTOR: 1 changed, 0 the same, -1 refused */
int korektor_plaski(int wyjscie);                 /* 1: the bands of that output change nothing (ADR 0118) */
int korektor_zalegle(double t);                   /* the log's line it owes: ms until it says it, -1 none */
void korektor_licz(float *suma, uint32_t ramki, int wyjscie); /* one period of the sum, the bands of `wyjscie` */
void korektor_minuta(void);                       /* the log once a minute: the mean cost of a period (T6) */

/* przestrzen.c — Kons Spatial Audio (0.12.3 step 3, ADR 0055): the scene of each output, after the equalizer. */
void przestrzen_start(void);                       /* both outputs off */
struct k1_komunikat przestrzen_stan(int wyjscie); /* DZWIEK_SCENA (its state) of that output */
struct k1_komunikat przestrzen_wlasna_stan(int wyjscie); /* step 4: … of its "Własna" (a = wyjscie + SCENA_WLASNA) */
/* DZWIEK_SCENA: 1 changed (the scene of an output), 2 changed (its "Własna", step 4), 0 the same, -1 refused */
int przestrzen_ustaw(const struct k1_komunikat *m, double t);
int przestrzen_gra(int wyjscie);                  /* 1: the scene of that output is on (ADR 0118) */
int przestrzen_zalegle(double t);                 /* the log's line it owes: ms until it says it, -1 none */
void przestrzen_licz(float *suma, uint32_t ramki, int wyjscie); /* one period of the sum, the scene of `wyjscie` */
void przestrzen_minuta(void);                     /* the log once a minute: the mean cost of a period (T6) */

#endif
