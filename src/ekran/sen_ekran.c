/* K1 ekran — the picture and sleep (0.29.0, ADR 0109). Part of ekran (ekran.h).
 *
 * nadzorca says SEN 1 before the computer sleeps: the picture goes into the dark (kurtyna.c), then the display is
 * switched off — the CRTC without a framebuffer, so that nothing of the session is on it when the computer wakes up —
 * and ekran answers that it is off. While it is, nothing is composed and no key or click reaches anybody (the key that
 * woke the computer up is not a letter of the password); RAMKA waits too, so the applications and the zones draw nothing.
 * SEN 0 — the same mode again, and the picture comes out of the dark; nadzorca hears of it when the card has shown a frame
 * (0.29.8, sen_obraz.c: a card that shows none has the display switched on once more). The sleep and power keys of a keyboard
 * come here through wejscie: they are K1's, never a window's; ekran passes them to nadzorca. */
#include <errno.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "ekran.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_zdarzenie.h"
#include "sen_obraz.h"

#define GASNIE_S 0.25
#define WRACA_S 0.40

static int gasnie, zgaszony;
static int czarna; /* the last frame composed was all black */
static struct sen_obraz obraz;
static int bez_dotyku; /* nobody has pressed anything since the wake-up */
static double dotyk_t;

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

/* The CRTC without a framebuffer: the display is off. */
static void wylacz(void)
{
    struct drm_mode_crtc c;
    zgaszony = 1;
    warstwa_wylacz();
    ramki_po_flipie();
    memset(&c, 0, sizeof c);
    c.crtc_id = s.crtc;
    if (drm(s.fd, DRM_IOCTL_MODE_SETCRTC, &c) != 0) /* black is enough: the kernel switches it off itself */
        k1_log(TAG, "wyłączenie ekranu: %s", strerror(errno));
}

/* The display on, from the beginning: the same mode; when the card refuses it twice, the next slower rate too. */
static void wlacz(void)
{
    int przyjety;
    if (!zgaszony) /* on, but nothing is seen: the whole way again */
        wylacz();
    s.flip_w_toku = 0;
    s.flip_nr++; /* the event of an earlier frame may still come: it is not for the frames from now on */
    przyjety = (obraz.proby < 2 ? ustaw_crtc(s.buf[s.przedni].fb, &s.tryb) : pokaz_tryb(s.buf[s.przedni].fb, s.tryb_nr)) == 0;
    if (przyjety) {
        k1_log(TAG, "ekran włączony (tryb %ux%u @ %u Hz)", s.tryb.hdisplay, s.tryb.vdisplay, s.tryb.vrefresh);
        zgaszony = 0;
        uszkodz(0, 0, s.W, s.H); /* a frame to wait for */
    } else {
        k1_log(TAG, "ekran nie włącza się po śnie (próba %d): %s", obraz.proby + 1, strerror(errno));
    }
    sen_obraz_proba(&obraz, przyjety, k1_teraz());
    if (przyjety && s.brak_flip)
        sen_ekran_pokazany(); /* no flip will come: the mode set is the proof, as at the start */
}

void sen_ekran(int zgas, int od_nowa)
{
    if (zgas) {
        obraz.czeka = 0;
        if (zgaszony) { /* it had not come back yet */
            do_nadzorcy(K1_SEN_EKRAN_ZGASZONY);
        } else {
            gasnie = 1, czarna = 0;
            kurtyna_pusc_wszystko();
        }
        kurtyna_ciemnosc(1, GASNIE_S);
        return;
    }
    gasnie = 0;
    bez_dotyku = 1;
    if (zgaszony || (od_nowa && s.wlasny)) {
        sen_obraz_chce(&obraz, k1_teraz());
        wlacz();
    } else if (!obraz.czeka) {
        do_nadzorcy(K1_SEN_EKRAN_OBRAZ); /* it was not off, and is not the laptop's own display */
    }
    kurtyna_ciemnosc(0, WRACA_S);
}

/* The card has shown a frame. */
void sen_ekran_pokazany(void)
{
    double od = obraz.od;
    int n = sen_obraz_klatka(&obraz);
    if (n == 0)
        return;
    k1_log(TAG, "obraz wrócił po %.1f s (próba %d)", k1_teraz() - od, n);
    do_nadzorcy(K1_SEN_EKRAN_OBRAZ);
}

int sen_ekran_czas_ms(void)
{
    return sen_obraz_ms(&obraz, k1_teraz());
}

/* The loop: a picture that does not come back is asked for again. Between frames: the last frame was black — the display
 * off, nadzorca may put the computer to sleep. */
void sen_ekran_krok(void)
{
    enum sen_obraz_co co = sen_obraz_krok(&obraz, k1_teraz());
    if (co == SEN_OBRAZ_KONIEC)
        k1_koniec(TAG, "karta nie pokazuje obrazu po śnie"); /* nadzorca starts ekran again: from the beginning */
    if (co == SEN_OBRAZ_WLACZ) {
        if (!zgaszony)
            k1_log(TAG, "karta nie pokazała klatki po śnie — włączam ekran od nowa");
        wlacz();
    }
    if (!gasnie || !czarna || s.flip_w_toku)
        return;
    gasnie = 0;
    wylacz();
    k1_log(TAG, "ekran zgaszony");
    do_nadzorcy(K1_SEN_EKRAN_ZGASZONY);
}

/* Every input event: 1 — the display is off, it is for nobody. nadzorca hears that somebody pressed something (never what):
 * while it is off, twice a second at most, and once after it came back. */
int sen_ekran_dotyk(const struct k1_zdarzenie *z)
{
    if ((zgaszony || bez_dotyku) && z->wartosc == 1 && (z->typ == K1_ZD_KLAWISZ || z->typ == K1_ZD_PRZYCISK) &&
        k1_teraz() - dotyk_t >= 0.5) {
        dotyk_t = k1_teraz();
        bez_dotyku = 0;
        do_nadzorcy(K1_SEN_EKRAN_DOTYK);
    }
    return zgaszony;
}

int sen_ekran_klawisz(const struct k1_zdarzenie *z)
{
    if (z->kod != KEY_SLEEP && z->kod != KEY_POWER && z->kod != KEY_SUSPEND)
        return 0;
    if (z->wartosc == 1 && !gasnie && !zgaszony)
        do_nadzorcy(K1_SEN_EKRAN_KLAWISZ);
    return 1;
}
