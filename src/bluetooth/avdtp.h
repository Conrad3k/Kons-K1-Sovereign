/* K1 bluetooth — the conversation with headphones or a speaker before and around the music (AVDTP 1.3 with the profile
 * A2DP 1.4): what the device can play, one stream of SBC agreed on, opened, started and suspended. K1 is the source; either
 * side may lead (headphones switched on often do). Pure functions over packets (test_bluetooth_dzwiek, fuzz_bluetooth):
 * every byte of the other side is hostile, the channel is l2cap.c's. */
#ifndef K1_BLUETOOTH_AVDTP_H
#define K1_BLUETOOTH_AVDTP_H

#include <stddef.h>
#include <stdint.h>

#define AVDTP_PAKIET_MAKS 48 /* the longest K1 sends */
#define AVDTP_ODPOWIEDZ_S 6.0 /* the other side has this long to answer (RTX_SIG: 3–6 s) */
#define AVDTP_PULA 51        /* SBC: the bitpool K1 asks for at most */

enum avdtp_stan {
    AVDTP_WOLNY = 0,     /* the channel stands, nothing asked yet */
    AVDTP_PYTA,          /* K1 leads: what is there, what it can, the settings */
    AVDTP_USTAWIONY,     /* the stream is agreed on, not open */
    AVDTP_OTWIERA,       /* opened: the channel for the music comes (K1 leads: K1 opens it) */
    AVDTP_STOI,          /* ready, silent */
    AVDTP_GRA,
    AVDTP_ZLE            /* no way to play: K1 closes the connection */
};
struct avdtp {
    enum avdtp_stan stan;
    int prowadzi;            /* K1 leads (it opens the second channel) */
    uint8_t etykieta;        /* of our last command */
    uint8_t czeka_na;        /* the command K1 waits an answer to, 0: none */
    uint8_t ich[8];          /* their ends that play sound, not taken: the ones still to be asked about */
    int n_ich;
    uint8_t cel;             /* their end of the stream (its number) */
    int pula;                /* the bitpool agreed on */
    int chce_grac;           /* a START or a SUSPEND has to go out when the last answer came */
};
void avdtp_start(struct avdtp *a);
/* K1 leads from here (nothing happened yet): the first question. */
void avdtp_prowadz(struct avdtp *a);
void avdtp_graj(struct avdtp *a, int gra);     /* what the sound wants: 1 play, 0 rest */
void avdtp_kanal_jest(struct avdtp *a);        /* the channel for the music stands */
/* The next packet to send: its length, 0 — nothing now. */
size_t avdtp_wyslij(struct avdtp *a, uint8_t b[AVDTP_PAKIET_MAKS]);
/* A packet of theirs; the answer to a command of theirs into `odp` (*n_odp, 0: none). 0, or -1: not a packet of AVDTP (the
 * connection ends). */
int avdtp_odbierz(struct avdtp *a, const uint8_t *b, size_t n, uint8_t odp[AVDTP_PAKIET_MAKS], size_t *n_odp);

#endif
