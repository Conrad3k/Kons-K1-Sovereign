/* K1 nadzorca — the language and the theme outside the vault (0.28.0, ADR 0100). Part of nadzorca (see main.c).
 *
 * The user's choice is a setting of ekran, in the vault. The password screen, the rescue screen and the first start after
 * an installation come before the vault's settings, so a copy of both is in grubenv (k1_jezyk, k1_motyw) of the medium K1
 * started from (ratunek.c found it): read here at the start, given to ekran after each of its starts, written when ekran
 * says that something else is in force. The writing program copies both from the stick to the disk (instalator/main.c).
 * The zones start in this language (strefy.c). Neither is a secret: a language and a theme. */
#include "nadzorca.h"

#include "k1_jezyk.h"

#define ZNAKI "/rdzen/czcionki/znaki" /* scripts/zbuduj-strefe.sh */

static int jezyk = K1_JEZYK_POLSKI, motyw; /* in force: grubenv's, then what ekran says */

int jezyk_systemu(void)
{
    return jezyk;
}

/* The grubenv of the medium K1 started from (ratunek.c, before any service). */
void jezyk_z_env(const struct k1_grubenv *e)
{
    jezyk = e->jezyk == 'a' ? K1_JEZYK_ANGIELSKI : K1_JEZYK_POLSKI;
    motyw = e->motyw == 'c';
    if (e->jezyk != 0 || e->motyw != 0)
        k1_log(TAG, "język i motyw z partycji startowej: %s, %s", jezyk == K1_JEZYK_ANGIELSKI ? "angielski" : "polski",
               motyw ? "ciemny" : "jasny");
}

static void do_env(struct k1_grubenv *e)
{
    e->jezyk = jezyk == K1_JEZYK_ANGIELSKI ? 'a' : 'p';
    e->motyw = motyw ? 'c' : 'j';
}

/* ekran has just started (uslugi.c): what is known now. */
void jezyk_dla_ekranu(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_JEZYK, 0, jezyk, motyw, 0, 0, 0);
    if (do_ekranu_fd() >= 0 && k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, -1) != 0)
        k1_log(TAG, "język do ekranu: %s", strerror(errno));
}

/* 0.31.0 (ADR 0123): the file of spare characters of the core — ekran hands it on to its clients. Without it a character no
 * font has is '?', nothing worse. */
void znaki_dla_ekranu(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_ZNAKI, 0, 0, 0, 0, 0, 0);
    int fd = open(ZNAKI, O_RDONLY | O_CLOEXEC);
    if (fd < 0 || do_ekranu_fd() < 0 || k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, fd) != 0)
        k1_log(TAG, "zapasowe znaki do ekranu: %s", strerror(errno));
    if (fd >= 0)
        close(fd);
}

/* ekran: the vault or the user set another language or theme (obsluz_ekran). */
void jezyk_od_ekranu(const struct k1_komunikat *k)
{
    int inny = k->a != jezyk;
    if (!inny && k->b == motyw)
        return;
    jezyk = k->a;
    motyw = k->b;
    k1_log(TAG, "język: %s, motyw: %s%s", jezyk == K1_JEZYK_ANGIELSKI ? "angielski" : "polski", motyw ? "ciemny" : "jasny",
           nosniki_zapisz_env(do_env) ? " (zapisane na partycji startowej)" : "");
    if (inny)
        sklep_katalog_jezyk(); /* ADR 0103 */
}
