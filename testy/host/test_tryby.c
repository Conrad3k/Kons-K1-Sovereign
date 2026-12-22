/* Host test of ekran's choice among the card's modes (src/ekran/tryby.c, 0.25.12): the largest refresh rate by default,
 * the chosen one, the nearest slower one when the resolution lacks it, modes the card refused. */
#include <string.h>

#include "k1_test_host.h"
#include "tryby.h"

static struct tryby_karty k;

static void tryb(int szer, int wys, uint32_t hz, uint32_t typ, uint32_t flagi)
{
    struct drm_mode_modeinfo *t = &k.t[k.n++];
    memset(t, 0, sizeof *t);
    t->hdisplay = (uint16_t)szer;
    t->vdisplay = (uint16_t)wys;
    t->vrefresh = hz;
    t->type = typ;
    t->flags = flagi;
}

/* A monitor that prefers 60 Hz and can do 144 */
static void monitor(void)
{
    memset(&k, 0, sizeof k);
    tryb(2560, 1440, 60, DRM_MODE_TYPE_PREFERRED, 0);
    tryb(2560, 1440, 144, 0, 0);
    tryb(2560, 1440, 120, 0, 0);
    tryb(2560, 1440, 60, 0, 0);
    tryb(2560, 1440, 24, 0, 0);
    tryb(1920, 1080, 60, 0, DRM_MODE_FLAG_INTERLACE);
    tryb(1920, 1080, 75, 0, 0);
    tryb(1920, 1080, 50, 0, 0);
    tryb(3840, 2160, 30, 0, 0);
    tryb(3840, 2160, 24, 0, 0);
}

static void t_lista(void)
{
    int32_t hz[K1_ODSW_MAKS];
    monitor();
    /* the largest first, each once; the film rates only when there is nothing faster */
    EXPECT(tryby_odswiezania(&k, 2560, 1440, hz) == 3 && hz[0] == 144 && hz[1] == 120 && hz[2] == 60);
    EXPECT(tryby_odswiezania(&k, 1920, 1080, hz) == 2 && hz[0] == 75 && hz[1] == 50);
    EXPECT(tryby_odswiezania(&k, 3840, 2160, hz) == 2 && hz[0] == 30 && hz[1] == 24);
    EXPECT(tryby_odswiezania(&k, 800, 600, hz) == 0);
    /* more rates than the list holds: the largest ones */
    memset(&k, 0, sizeof k);
    for (int i = 0; i < K1_ODSW_MAKS + 5; i++)
        tryb(1920, 1080, 60u + (uint32_t)i, 0, 0);
    EXPECT(tryby_odswiezania(&k, 1920, 1080, hz) == K1_ODSW_MAKS && hz[0] == 60 + K1_ODSW_MAKS + 4 && hz[K1_ODSW_MAKS - 1] == 65);
    /* a rate the card does not know, or one no screen has: not offered, but the mode can still be shown */
    memset(&k, 0, sizeof k);
    tryb(1024, 768, 0, DRM_MODE_TYPE_PREFERRED, 0);
    EXPECT(tryby_odswiezania(&k, 1024, 768, hz) == 0 && tryby_wybierz(&k, 1024, 768, 0) == 0);
}

static void t_wybor(void)
{
    monitor();
    EXPECT(tryby_wybierz(&k, 2560, 1440, 0) == 1);   /* the default: 144 Hz, though the monitor prefers 60 */
    EXPECT(tryby_wybierz(&k, 2560, 1440, 120) == 2);
    EXPECT(tryby_wybierz(&k, 2560, 1440, 60) == 0);  /* of two with 60 Hz: the preferred one */
    EXPECT(tryby_wybierz(&k, 2560, 1440, 100) == 0); /* not there: the nearest slower one */
    EXPECT(tryby_wybierz(&k, 1920, 1080, 144) == 6);
    EXPECT(tryby_wybierz(&k, 1920, 1080, 60) == 7);  /* 60 is interlaced: 50 */
    EXPECT(tryby_wybierz(&k, 1920, 1080, 48) == 7);  /* everything is faster: the slowest */
    EXPECT(tryby_wybierz(&k, 2560, 1440, 24) == 0);  /* a film rate beside faster ones is no choice */
    EXPECT(tryby_wybierz(&k, 3840, 2160, 0) == 8 && tryby_wybierz(&k, 3840, 2160, 24) == 9);
    EXPECT(tryby_wybierz(&k, 1280, 720, 0) == -1);
}

static void t_odrzucone(void)
{
    int32_t hz[K1_ODSW_MAKS];
    monitor();
    k.odrzucony[1] = 1; /* 144 Hz refused: the next one, and the list without it */
    EXPECT(tryby_wybierz(&k, 2560, 1440, 0) == 2);
    EXPECT(tryby_odswiezania(&k, 2560, 1440, hz) == 2 && hz[0] == 120);
    k.odrzucony[2] = k.odrzucony[0] = 1;
    EXPECT(tryby_wybierz(&k, 2560, 1440, 0) == 3); /* the other mode with 60 Hz */
    k.odrzucony[3] = 1;
    EXPECT(tryby_wybierz(&k, 2560, 1440, 0) == 4); /* 24 Hz: slow, but a picture */
    k.odrzucony[4] = 1;
    EXPECT(tryby_wybierz(&k, 2560, 1440, 0) == -1);
    /* a size with nothing but an interlaced mode (an old television): that one, and no rates to choose from */
    k.odrzucony[6] = k.odrzucony[7] = 1;
    EXPECT(tryby_wybierz(&k, 1920, 1080, 0) == 5 && tryby_odswiezania(&k, 1920, 1080, hz) == 0);
    k.odrzucony[5] = 1;
    EXPECT(tryby_wybierz(&k, 1920, 1080, 0) == -1);
}

int main(void)
{
    t_lista();
    t_wybor();
    t_odrzucone();
    return K1_TEST_KONIEC("test_tryby");
}
