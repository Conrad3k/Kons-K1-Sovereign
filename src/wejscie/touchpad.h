/* K1 wejscie — a touchpad in its own (absolute) mode turned into K1's events (0.10.0 step 4, S29): one finger moves the
 * pointer (a little faster when the finger is fast), two fingers scroll — "naturally", the content follows the fingers
 * (the owner's D8) — a short tap is a click (one finger: left, two: right, three: middle) and a press of a "clickpad"
 * (the whole pad is the button, INPUT_PROP_BUTTONPAD) is the right button with two fingers or in the pad's lower right
 * corner. No knowledge of the device beyond evdev's ABS_X/ABS_Y, BTN_TOUCH and BTN_TOOL_* (every PS/2 touchpad driver
 * gives them: Synaptics, Elantech, ALPS). 0.14.8 step 4 (ADR 0078): a "precision" pad (I2C, hid-multitouch) marks a
 * resting palm as a contact of its own (ABS_MT_TOOL_TYPE = MT_TOOL_PALM) and counts it in BTN_TOOL_* and ABS_X/ABS_Y —
 * such a pad's contacts are followed slot by slot (tp_sloty) and palms are left out. 0.30.0 (ADR 0115): what the fingers do
 * together — a pinch (a pad with slots: both fingers' places), scrolling that runs on, three fingers — gesty.c. Pure: no
 * system calls — host test test_touchpad. */
#ifndef K1_WEJSCIE_TOUCHPAD_H
#define K1_WEJSCIE_TOUCHPAD_H

#include <stdint.h>

#include <linux/input.h>

#include "k1_zdarzenie.h"

#define TP_STUKNIECIE_MS 180  /* a tap: the fingers down and up within this */
#define TP_STUKNIECIE_MM 2.0f /* … moving at most this far */
#define TP_PISANIE_MS 400     /* no taps this long after a key (the hand resting on the pad while typing) */
#define TP_PROG_MM 1.5f       /* two fingers scroll after moving this far (a two finger tap does not scroll) */
#define TP_ZABEK_MM 8.0f      /* two fingers moved this far = one notch of a wheel */
#define TP_DOL 0.2f           /* the clickpad's lower part (of its height) … */
#define TP_PRAWO 0.5f         /* … right of this (of its width) is the right button */
#define TP_SLOTY 10           /* contacts followed on a pad with slots (hid-multitouch: up to 10 on PTP pads) */
/* gesty.c */
#define TP_SZCZYP_MM 3.0f     /* two fingers this much further apart or closer (and more than they moved together): a pinch */
#define TP_PARA_MIN_MM 5.0f   /* two fingertips are never closer: the scale of a pinch stays sane */
#define TP_GEST_MM 12.0f      /* three fingers moved this far: up, down, sideways … */
#define TP_GEST_KROK_MM 25.0f /* … and sideways one more each time after this */
#define TP_PROBKI 8           /* the last frames of scrolling … */
#define TP_ROZPED_MS 60       /* … the speed at the end is taken over */
#define TP_ROZPED_PRZERWA_MS 40 /* the fingers rested this long before they went up: no speed */
#define TP_ROZPED_MM_S 40.0f  /* slower than this: the scrolling just ends */
#define TP_PO_PRZEWIJANIU_MS 120 /* the fingers never go up together: the last one does not move the pointer this long */
enum { TPG_NIE_WIEM, TPG_CZEKAJ, TPG_PRZEWIJA, TPG_SZCZYPIE }; /* tpg_dwa: what the two fingers do */
enum { TPG_PION = 1, TPG_POZIOM = 2 };

struct touchpad {
    /* the pad */
    int32_t min_x, max_x, min_y, max_y;
    float na_mm_x, na_mm_y; /* units per millimetre */
    int przyciskowy;        /* a clickpad */
    /* the frame being read (until SYN_REPORT) */
    int32_t x, y;
    int dotyk, narzedzie;   /* BTN_TOUCH; BTN_TOOL_*: fingers, 0 = none */
    int przycisk_nowy[3];   /* BTN_LEFT, BTN_RIGHT, BTN_MIDDLE this frame: -1 none, 0 up, 1 down */
    /* between frames */
    int palce, ma_poz;      /* fingers in the last frame; whether ref_* hold a position for them */
    int32_t ref_x, ref_y;
    float rx, ry;           /* parts of a pixel not sent yet */
    float sx, sy;           /* two fingers: moved before scrolling starts, then parts of a unit */
    int przewija;
    int64_t dotyk_od, klawisz_ms;
    float droga;            /* how far the fingers went since they touched (mm) */
    int stuk_palce, stuk_mozliwy;
    int wcisniety[3];       /* buttons held, as sent (a clickpad: which one its press became) */
    /* a pad with slots (tp_sloty): the kernel's slots as last reported; one that marks palms: also the finger whose
     * position is used */
    int sa_sloty, dlonie, slot;
    struct {
        int32_t id, x, y; /* ABS_MT_TRACKING_ID (-1: no contact), ABS_MT_POSITION_X/Y */
        int dlon;         /* ABS_MT_TOOL_TYPE == MT_TOOL_PALM */
    } sloty[TP_SLOTY];
    int32_t prowadzi; /* the tracking id of that finger, -1: none */
    /* gesty.c */
    struct {
        int jest;
        int32_t id[2];      /* their tracking ids */
        float odl, sx, sy;  /* mm: their distance and the middle when they touched (a pinch: when it started) */
    } para;
    int szczypie, szczyp_skala;
    int gest;               /* TPG_PION, TPG_POZIOM: this touch has made its gesture (until every finger is up) */
    struct {
        int64_t ms;
        float dx, dy;       /* mm */
    } probki[TP_PROBKI];
    int n_probek;
    int64_t bez_ruchu_do;
};

/* `ax`, `ay`: EVIOCGABS(ABS_X / ABS_Y); `przyciskowy`: INPUT_PROP_BUTTONPAD. */
void tp_start(struct touchpad *t, const struct input_absinfo *ax, const struct input_absinfo *ay, int przyciskowy);
/* After tp_start: the pad tells its contacts apart (ABS_MT_SLOT, ABS_MT_TRACKING_ID, ABS_MT_POSITION_X/Y; not
 * INPUT_PROP_SEMI_MT). `dlonie`: it marks palms too (ABS_MT_TOOL_TYPE up to MT_TOOL_PALM) — then the number of the
 * fingers and the position come from its slots, palms are not fingers. */
void tp_sloty(struct touchpad *t, int dlonie);
/* One event of the touchpad; whatever K1 events result go to `wyslij`. */
void tp_zdarzenie(struct touchpad *t, const struct input_event *ev, void (*wyslij)(const struct k1_zdarzenie *z));
/* A key went down (any keyboard), at `ms` (the event's time): no taps for TP_PISANIE_MS. */
void tp_klawisz(struct touchpad *t, int64_t ms);

/* gesty.c, for touchpad.c. A frame of two fingers, no button held: TPG_*, a pinch is sent as it goes. */
int tpg_dwa(struct touchpad *t, void (*wyslij)(const struct k1_zdarzenie *z));
/* Three or four fingers moved (dx, dy) mm. */
void tpg_trzy(struct touchpad *t, float dx, float dy, void (*wyslij)(const struct k1_zdarzenie *z));
/* Two fingers that scroll moved (dx, dy) mm. */
void tpg_probka(struct touchpad *t, int64_t czas, float dx, float dy);
/* The fingers on the pad change from t->palce to `palce`: before touchpad.c starts them afresh. */
void tpg_zmiana(struct touchpad *t, int palce, int64_t czas, void (*wyslij)(const struct k1_zdarzenie *z));

#endif
