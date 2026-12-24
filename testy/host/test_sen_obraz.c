/* K1 — host test: the picture after sleep (src/ekran/sen_obraz.c; 0.29.8, ADR 0109). A small card: it refuses the mode for a
 * while, or takes it and loses the frame, and time goes on as the loop of ekran would let it. */
#include "k1_test_host.h"
#include "sen_obraz.h"

struct karta {
    double odmawia_do; /* the mode is refused until then */
    int gubi;          /* so many first frames are never shown */
    double trzyma;     /* the kernel holds every try so long */
};

/* The try that brought the picture; 0: ekran gave up. *kiedy: when. */
static int pobudka(const struct karta *k, double *kiedy)
{
    struct sen_obraz o = { 0, 0, 0, 0 };
    double t = 100;
    int gubi = k->gubi;
    sen_obraz_chce(&o, t);
    for (int i = 0; i < 1000; i++) {
        enum sen_obraz_co co = sen_obraz_krok(&o, t);
        int ms;
        if (co == SEN_OBRAZ_KONIEC) {
            *kiedy = t - 100;
            return 0;
        }
        if (co == SEN_OBRAZ_WLACZ) {
            int przyjety = t - 100 >= k->odmawia_do;
            t += k->trzyma;
            sen_obraz_proba(&o, przyjety, t);
            if (przyjety && gubi-- <= 0) {
                int n = sen_obraz_klatka(&o);
                EXPECT(n > 0 && sen_obraz_klatka(&o) == 0 && sen_obraz_ms(&o, t) == -1); /* told once, then quiet */
                *kiedy = t - 100;
                return n;
            }
        }
        ms = sen_obraz_ms(&o, t);
        EXPECT(ms >= 0 && ms <= 3001);
        t += ms / 1000.0;
    }
    EXPECT(0); /* neither a picture nor the end */
    return -1;
}

int main(void)
{
    struct sen_obraz spokoj = { 0, 0, 0, 0 };
    double t;
    EXPECT(sen_obraz_krok(&spokoj, 5) == SEN_OBRAZ_NIC && sen_obraz_ms(&spokoj, 5) == -1 && sen_obraz_klatka(&spokoj) == 0);

    EXPECT(pobudka(&(struct karta){ 0, 0, 0 }, &t) == 1 && t < 0.01); /* as almost always */
    EXPECT(pobudka(&(struct karta){ 2.0, 0, 0 }, &t) == 5 && t >= 2.0 && t < 2.6);
    EXPECT(pobudka(&(struct karta){ 0, 1, 0 }, &t) == 2 && t >= 3.0 && t < 3.1); /* the lost frame: until 0.29.8 black for good */
    EXPECT(pobudka(&(struct karta){ 0, 3, 0 }, &t) == 4 && t < 9.1);
    EXPECT(pobudka(&(struct karta){ 1e9, 0, 0 }, &t) == 0 && t >= 15 && t < 15.6); /* a dead card: a new ekran, not black for ever */
    EXPECT(pobudka(&(struct karta){ 0, 1000, 0 }, &t) == 0 && t >= 15 && t < 18.1);
    EXPECT(pobudka(&(struct karta){ 0, 2, 10 }, &t) == 3); /* the kernel waits 10 s for a lost frame: still three tries */

    { /* a frame shown before the first try is one from before the sleep */
        struct sen_obraz o;
        sen_obraz_chce(&o, 1);
        EXPECT(sen_obraz_klatka(&o) == 0 && sen_obraz_krok(&o, 1) == SEN_OBRAZ_WLACZ);
    }
    return K1_TEST_KONIEC("test_sen_obraz");
}
