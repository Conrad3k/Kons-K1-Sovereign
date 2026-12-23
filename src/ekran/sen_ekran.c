/* K1 ekran — the picture and sleep (0.29.0, ADR 0109). Part of ekran (ekran.h).
 *
 * nadzorca says SEN 1 before the computer sleeps: the picture goes into the dark (kurtyna.c), then the display is
 * switched off — the CRTC without a framebuffer, so that nothing of the session is on it when the computer wakes up —
 * and ekran answers that it is off. While it is, nothing is composed and no key or click reaches anybody (the key that
 * woke the computer up is not a letter of the password); RAMKA waits too, so the applications and the zones draw nothing.
 * SEN 0 — the same mode again, and the picture comes out of the dark. The sleep and power keys of a keyboard come here
 * through wejscie: they are K1's, never a window's; ekran passes them to nadzorca. */
#include <errno.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "ekran.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_zdarzenie.h"

#define GASNIE_S 0.25
#define WRACA_S 0.40

static int gasnie, zgaszony;
static int czarna; /* the last frame composed was all black */

static void do_nadzorcy(int32_t co)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SEN_EKRAN, 0, co, 0, 0, 0, 0);
    if (k1_kanal_wyslij(FD_STEROWANIE, &k, sizeof k, -1) != 0)
        k1_log(TAG, "sen: nadzorca nie przyjął: %s", strerror(errno));
}

int sen_ekran_zgaszony(void)
{
    return zgaszony;
}

void sen_ekran_klatka(void)
{
    czarna = kurtyna_ciemno();
}

void sen_ekran(int zgas)
{
    if (zgas) {
        if (!zgaszony) {
            gasnie = 1, czarna = 0;
            kurtyna_pusc_wszystko();
        }
        kurtyna_ciemnosc(1, GASNIE_S);
        return;
    }
    gasnie = 0;
    if (zgaszony) {
        zgaszony = 0;
        if (pokaz_tryb(s.buf[s.przedni].fb, s.tryb_nr) != 0)
            k1_koniec(TAG, "karta nie pokazuje obrazu po śnie"); /* nadzorca starts ekran again: from the beginning */
        k1_log(TAG, "ekran włączony (tryb %ux%u @ %u Hz)", s.tryb.hdisplay, s.tryb.vdisplay, s.tryb.vrefresh);
    }
    kurtyna_ciemnosc(0, WRACA_S);
}

/* The loop, between frames: the last frame was black — the display off, nadzorca may put the computer to sleep. */
void sen_ekran_krok(void)
{
    struct drm_mode_crtc c;
    if (!gasnie || !czarna || s.flip_w_toku)
        return;
    gasnie = 0;
    zgaszony = 1;
    warstwa_wylacz();
    ramki_po_flipie();
    memset(&c, 0, sizeof c);
    c.crtc_id = s.crtc;
    if (drm(s.fd, DRM_IOCTL_MODE_SETCRTC, &c) != 0) /* black is enough: the kernel switches it off itself */
        k1_log(TAG, "wyłączenie ekranu: %s", strerror(errno));
    k1_log(TAG, "ekran zgaszony");
    do_nadzorcy(K1_SEN_EKRAN_ZGASZONY);
}

int sen_ekran_klawisz(const struct k1_zdarzenie *z)
{
    if (z->kod != KEY_SLEEP && z->kod != KEY_POWER && z->kod != KEY_SUSPEND)
        return 0;
    if (z->wartosc == 1 && !gasnie && !zgaszony)
        do_nadzorcy(K1_SEN_EKRAN_KLAWISZ);
    return 1;
}
