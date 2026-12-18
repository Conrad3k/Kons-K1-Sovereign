/* K1 ekran — the screen's brightness (0.23.0, ADR 0092). ekran owns the picture, so the backlight is its too: nadzorca
 * gives it the backlight's "brightness" file, opened for writing (PODSWIETLENIE on the control channel, with the
 * highest level and the level now); ekran writes a level there as decimal text. The brightness is the setting
 * K1_UST_JASNOSC (K1_JASNOSC_MIN..100 %; 0 = no backlight): Ustawienia → Ekran and the shell's popover set it, the
 * brightness keys step it (wskaznik.c) and show the pill (glosnosc.c). Never saved: the screen starts at the level the
 * firmware left. Part of ekran (ekran.h). */
#include <stdio.h>
#include <unistd.h>

#include <linux/input-event-codes.h>

#include "ekran.h"
#include "k1_jasnosc.h"
#include "k1_log.h"
#include "k1_zdarzenie.h"

static struct {
    int fd;       /* the backlight's file, -1: none */
    int32_t maks; /* its highest level */
} j = { -1, 0 };

int jasnosc_jest(void)
{
    return j.fd >= 0;
}

/* The brightness to every client (as ustawienie does, without saving it). */
static void rozeslij(void)
{
    int i;
    for (i = 0; i < MAKS_KLIENTOW; i++)
        if (s.kl[i].fd >= 0 && s.kl[i].rola != K1_ROLA_WEJSCIE)
            wyslij(i, k1_komunikat_nowy(K1_KOM_USTAWIENIE, 0, K1_UST_JASNOSC, s.ust[K1_UST_JASNOSC], 0, 0, 0));
}

void jasnosc_podswietlenie(const struct k1_komunikat *k, int fd)
{
    if (j.fd >= 0)
        close(j.fd);
    j.fd = fd;
    j.maks = k->a;
    s.ust[K1_UST_JASNOSC] = k1_jasnosc_procent(k->b, k->a);
    k1_log(TAG, "jasność: podświetlenie (%d poziomów), teraz %d %%", (int)k->a, (int)s.ust[K1_UST_JASNOSC]);
    rozeslij();
}

void jasnosc_ustaw(int32_t procent)
{
    char b[16];
    int n;
    if (j.fd < 0 || procent < K1_JASNOSC_MIN || procent > 100)
        return;
    n = snprintf(b, sizeof b, "%d\n", (int)k1_jasnosc_poziom(procent, j.maks));
    if (write(j.fd, b, (size_t)n) != n) { /* sysfs takes the whole number in one write, or nothing */
        k1_log(TAG, "jasność: zapis się nie udał");
        return;
    }
    if (procent == s.ust[K1_UST_JASNOSC])
        return;
    s.ust[K1_UST_JASNOSC] = procent;
    k1_log(TAG, "jasność: %d %%", (int)procent);
    rozeslij();
}

int jasnosc_klawisz(const struct k1_zdarzenie *z)
{
    if (z->kod != KEY_BRIGHTNESSUP && z->kod != KEY_BRIGHTNESSDOWN)
        return 0;
    if (z->wartosc != 0 && j.fd >= 0) { /* pressed or held (the key repeats) */
        jasnosc_ustaw(k1_jasnosc_krok(s.ust[K1_UST_JASNOSC], z->kod == KEY_BRIGHTNESSUP));
        jasnosc_pokaz(s.ust[K1_UST_JASNOSC]);
    }
    return 1; /* never a window's: the brightness is K1's */
}
