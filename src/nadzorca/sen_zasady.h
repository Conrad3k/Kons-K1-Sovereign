/* K1 nadzorca — the rules of sleep (0.29.0, ADR 0109): pure decisions of sen.c, no I/O (test_sen_zasady).
 *
 * A computer asleep in a bag must not find its battery empty: an alarm of the hardware clock wakes it now and then for a
 * moment, K1 looks at the battery and either sleeps on or, at K1_SEN_BATERIA_KONIEC %, powers off. Awake for another
 * reason with its lid closed (a charger plugged in, a mouse in the bag) it goes back to sleep. */
#ifndef K1_SEN_ZASADY_H
#define K1_SEN_ZASADY_H

#define K1_SEN_BATERIA_KONIEC 5 /* percent: asleep on battery with this much or less, K1 powers off */

struct sen_bateria {
    int obecna, procent, zasilacz; /* procent -1: unknown */
};

/* What woke the computer up, as far as K1 can tell. */
struct sen_pobudka {
    int alarm;    /* our own alarm of the hardware clock */
    int pokrywa;  /* 1: closed and no other screen is connected; 0: open, none, or another screen */
    int przycisk; /* the power button, the sleep button or a key was pressed */
};

enum sen_dalej { SEN_WSTAN, SEN_SPIJ, SEN_WYLACZ };

/* Seconds to the next look at the battery; 0: no alarm (no battery). `spadek` — how fast it went down asleep so far, in
 * tenths of a percent an hour (-1: not measured yet). */
int sen_alarm_s(const struct sen_bateria *b, int spadek);

/* Awake: the desktop, sleep again, or power off. */
enum sen_dalej sen_po_pobudce(const struct sen_pobudka *p, const struct sen_bateria *b);

/* Seconds awake before sleeping again, after `n` short sleeps in a row (something keeps waking the computer). */
int sen_przerwa_s(int n);

/* Tenths of a percent an hour, from a loss of `promile` (tenths of a percent) in `s` seconds; -1 when too short to tell. */
int sen_spadek(int promile, double s);

#endif
