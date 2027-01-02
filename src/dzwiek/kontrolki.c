/* K1 dzwiek — the card's controls (ADR 0054 T3). The kernel starts every codec with its outputs muted (alsactl, which
 * restores them elsewhere, K1 does not have): the service switches on the playback switches of the outputs and sets their
 * hardware volume to 0 dB (no amplification: the volume of K1 is the service's own, done on the samples), and again each
 * time the card wakes (kontrolki_sprawdz — the kernel does nothing for a value that is already there). Only the controls
 * of the outputs, by name (the names of the kernel's HDA parser, sound/hda/codecs/generic.c): never a loopback of the
 * microphone or the beep. Reads the card's name for the log. The headphones — the card's jack controls ("Headphone Jack":
 * the parser reports what is in the jack and mutes the speakers itself): the service asks for their events
 * (SUBSCRIBE_EVENTS) and reads the jacks again on each. ADR 0065: the recording — the switch "Capture Switch" on and
 * "Capture Volume" at 0 dB (the level of the microphone is the service's own; the boosts stay as the kernel sets them),
 * and the jack of an outside microphone ("Mic Jack", "Headset Mic Jack"): the parser switches the recording to it by
 * itself (auto-mic), the service only says which one records. The node stays open as long as the card is there: an error
 * on it says that the card is gone (main.c), and it must be closed then — the kernel waits for that. ioctls: CARD_INFO,
 * ELEM_LIST, ELEM_INFO, ELEM_READ, ELEM_WRITE, TLV_READ, SUBSCRIBE_EVENTS — the sandbox allows no other on the controls (no
 * ELEM_ADD: no controls of our own). */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <sound/asound.h>
#include <sound/tlv.h>

#include "dzwiek.h"
#include "k1_log.h"

#define ELEMENTY_MAKS 256
#define GNIAZDA_MAKS 6 /* jacks of one card: headphones and microphones (front and back at most, in practice) */
#define NASZE_MAKS 32  /* the outputs' and the recording's switches and volumes of one card */

static int kfd = -1;                      /* the controls, open while the card is there */
/* The controls of a card that K1 sets, and their values. */
struct ustawiane {
    struct {
        unsigned numid, ile;              /* the control and its channels */
        long wartosc;
    } k[NASZE_MAKS];
    unsigned n;
    int usb;                              /* a card from USB (sound/usb) */
    int mikrofonu;                        /* another card plays: only its recording */
};
static struct ustawiane nasze;            /* of the card that plays; from USB: headphones, as far as K1 knows */
static int mikrofon_usb;                  /* the card that records, when it is another one, is from USB */
static struct {
    unsigned numid;
    int mikrofon;                         /* 0.13.5: an outside microphone's jack, else the headphones' */
} gniazda[GNIAZDA_MAKS];
static unsigned n_gniazd;
static int sluchawki, mikrofon;           /* something is in a headphone jack; in a microphone jack (0.13.5) */
static int test_sluchawki;                /* the test program said so (QEMU's codec has no jacks) */

/* The outputs: "<name> Playback Switch" / "<name> Playback Volume" (sound/hda/codecs/generic.c, the vmaster "Master"). */
static const char *const wyjscia[] = { "Master", "PCM", "Speaker", "Headphone", "Front", "Line Out", "Bass Speaker" };

static void drukowalne(unsigned char *s, size_t n)
{
    s[n - 1] = '\0';
    for (size_t i = 0; s[i]; i++)
        if (s[i] < 0x20 || s[i] > 0x7e)
            s[i] = '?';
}

/* 1 for "<output> Playback Switch" (rodzaj 0) or "<output> Playback Volume" (rodzaj 1); 0.13.5: the recording's
 * "Capture Switch", "Capture Volume" (the parser's own names for its converters, every index). */
static int wyjscie(const struct ustawiane *u, const unsigned char *nazwa, int rodzaj)
{
    const char *koniec = rodzaj ? " Playback Volume" : " Playback Switch";
    if (u->mikrofonu && strstr((const char *)nazwa, "Playback") != NULL)
        return 0;
    if (u->usb)
        return k1_dzw_kontrolka_usb((const char *)nazwa, rodzaj);
    if (strcmp((const char *)nazwa, rodzaj ? "Capture Volume" : "Capture Switch") == 0)
        return 1;
    for (size_t i = 0; i < sizeof wyjscia / sizeof wyjscia[0]; i++) {
        size_t n = strlen(wyjscia[i]);
        if (strncmp((const char *)nazwa, wyjscia[i], n) == 0 && strcmp((const char *)nazwa + n, koniec) == 0)
            return 1;
    }
    return 0;
}

/* The value of 0 dB from its dB scale (TLV DB_SCALE: min and step in 1/100 dB; DB_MINMAX of a USB card: both ends, a straight
 * line between them), within min..max; without one: max. */
static long zero_db(int fd, const struct snd_ctl_elem_info *in)
{
    unsigned bufor[2 + 8];
    struct snd_ctl_tlv *t = (struct snd_ctl_tlv *)bufor;
    long min = in->value.integer.min, max = in->value.integer.max, v;
    int min_db, krok;
    memset(bufor, 0, sizeof bufor);
    t->numid = in->id.numid;
    t->length = sizeof bufor - sizeof *t;
    if (!(in->access & SNDRV_CTL_ELEM_ACCESS_TLV_READ) || ioctl(fd, (int)SNDRV_CTL_IOCTL_TLV_READ, t) != 0 ||
        t->tlv[1] < 8)
        return max;
    min_db = (int)t->tlv[2];
    if (t->tlv[0] == SNDRV_CTL_TLVT_DB_MINMAX || t->tlv[0] == SNDRV_CTL_TLVT_DB_MINMAX_MUTE) {
        int max_db = (int)t->tlv[3];
        return max_db <= 0 || max <= min ? max : min_db >= 0 ? min
               : min + (long)((long long)(max - min) * -(long long)min_db / ((long long)max_db - min_db));
    }
    if (t->tlv[0] != SNDRV_CTL_TLVT_DB_SCALE)
        return max;
    krok = (int)(t->tlv[3] & SNDRV_CTL_TLVD_DB_SCALE_MASK);
    if (krok <= 0 || min_db >= 0)
        return min_db >= 0 ? min : max;
    v = min + (long)((-min_db) / krok);
    return v > max ? max : v < min ? min : v;
}

/* Our controls written: how many the card took (the error of the last other one in errno). */
static unsigned zapisz(int fd, const struct ustawiane *u)
{
    struct snd_ctl_elem_value *v = calloc(1, sizeof *v);
    unsigned przyjete = 0;
    int blad = 0;
    for (unsigned i = 0; v != NULL && i < u->n; i++) {
        memset(v, 0, sizeof *v);
        v->id.numid = u->k[i].numid;
        for (unsigned j = 0; j < u->k[i].ile; j++)
            v->value.integer.value[j] = u->k[i].wartosc;
        if (ioctl(fd, (int)SNDRV_CTL_IOCTL_ELEM_WRITE, v) >= 0)
            przyjete++;
        else
            blad = errno;
    }
    free(v);
    errno = blad;
    return przyjete;
}

/* One control: an output's switch (on) or its volume (0 dB) — remembered as ours. */
static void nasza(int fd, const struct snd_ctl_elem_id *id, struct ustawiane *u)
{
    struct snd_ctl_elem_info in;
    int przelacznik;
    memset(&in, 0, sizeof in);
    in.id = *id;
    if (u->n == NASZE_MAKS || id->iface != SNDRV_CTL_ELEM_IFACE_MIXER ||
        ioctl(fd, (int)SNDRV_CTL_IOCTL_ELEM_INFO, &in) != 0 || !(in.access & SNDRV_CTL_ELEM_ACCESS_WRITE) ||
        in.count == 0 || in.count > 128)
        return;
    przelacznik = in.type == SNDRV_CTL_ELEM_TYPE_BOOLEAN && wyjscie(u, id->name, 0);
    if (!przelacznik && !(in.type == SNDRV_CTL_ELEM_TYPE_INTEGER && wyjscie(u, id->name, 1)))
        return;
    u->k[u->n].numid = in.id.numid;
    u->k[u->n].ile = in.count;
    u->k[u->n++].wartosc = przelacznik ? 1 : zero_db(fd, &in);
    k1_log(TAG, "kontrolka „%s”: %s", (const char *)id->name, przelacznik ? "włączona" : "0 dB");
}

/* A headphone jack (step 2) or, 0.13.5, an outside microphone's: a boolean control of the card (iface CARD) named as
 * k1_dzw_gniazdo_sluchawek or k1_dzw_gniazdo_mikrofonu says. */
static void gniazdo(int fd, const struct snd_ctl_elem_id *id)
{
    struct snd_ctl_elem_info in;
    int mik = k1_dzw_gniazdo_mikrofonu((const char *)id->name);
    memset(&in, 0, sizeof in);
    in.id = *id;
    if (id->iface != SNDRV_CTL_ELEM_IFACE_CARD || n_gniazd >= GNIAZDA_MAKS ||
        !(mik || k1_dzw_gniazdo_sluchawek((const char *)id->name)) ||
        ioctl(fd, (int)SNDRV_CTL_IOCTL_ELEM_INFO, &in) != 0 || in.type != SNDRV_CTL_ELEM_TYPE_BOOLEAN ||
        !(in.access & SNDRV_CTL_ELEM_ACCESS_READ))
        return;
    gniazda[n_gniazd].numid = id->numid;
    gniazda[n_gniazd++].mikrofon = mik;
    k1_log(TAG, "gniazdo %s: „%s”", mik ? "mikrofonu" : "słuchawek", (const char *)id->name);
}

/* What is in the jacks now: the headphones' (bit 0), an outside microphone's (bit 1). */
static int czytaj_gniazda(void)
{
    struct snd_ctl_elem_value *v = calloc(1, sizeof *v);
    int jest = 0;
    for (unsigned i = 0; v != NULL && i < n_gniazd; i++) {
        memset(v, 0, sizeof *v);
        v->id.numid = gniazda[i].numid;
        if (ioctl(kfd, (int)SNDRV_CTL_IOCTL_ELEM_READ, v) == 0 && v->value.integer.value[0] != 0)
            jest |= gniazda[i].mikrofon ? 2 : 1;
    }
    free(v);
    return jest;
}

static void gniazda_od_nowa(void)
{
    int g = czytaj_gniazda();
    sluchawki = g & 1;
    mikrofon = (g & 2) != 0;
}

int kontrolki_fd(void)
{
    return kfd;
}

int kontrolki_wyjscie(void)
{
    return sluchawki || test_sluchawki || (nasze.usb && kfd >= 0) ? K1_DZW_WYJSCIE_SLUCHAWKI : K1_DZW_WYJSCIE_GLOSNIKI;
}

void kontrolki_test_sluchawki(int sa)
{
    test_sluchawki = sa;
}

int kontrolki_zrodlo(void)
{
    return mikrofon ? K1_DZW_ZRODLO_SLUCHAWKI : K1_DZW_ZRODLO_WBUDOWANY;
}

int kontrolki_zdarzenia(void)
{
    struct snd_ctl_event ev[8];
    int bylo = sluchawki | mikrofon << 1;
    while (kfd >= 0 && read(kfd, ev, sizeof ev) > 0) /* only that something changed: the jacks are read again */
        ;
    gniazda_od_nowa();
    return (sluchawki | mikrofon << 1) != bylo;
}

void kontrolki_zapomnij(void)
{
    if (kfd >= 0)
        close(kfd);
    kfd = -1;
    n_gniazd = nasze.n = 0;
    sluchawki = mikrofon = 0;
}

void kontrolki_sprawdz(void)
{
    static unsigned bylo; /* how many the card refused last time (said once) */
    unsigned odmowy;
    if (kfd < 0)
        return;
    odmowy = nasze.n - zapisz(kfd, &nasze);
    if (odmowy != 0 && odmowy != bylo)
        k1_log(TAG, "kontrolki karty: %u z %u odrzucone (%s) — ponowię, gdy karta się obudzi", odmowy, nasze.n,
               strerror(errno));
    bylo = odmowy;
}

/* Every control of the card behind `fd`: the ones K1 sets into `u` (and written), the jacks only of the card that plays.
 * Says the card's name. */
static void ustaw_karte(int fd, struct ustawiane *u, int mikrofonu)
{
    struct snd_ctl_card_info karta;
    struct snd_ctl_elem_list lista;
    struct snd_ctl_elem_id *id = calloc(ELEMENTY_MAKS, sizeof *id);
    memset(&karta, 0, sizeof karta);
    memset(&lista, 0, sizeof lista);
    memset(u, 0, sizeof *u);
    u->mikrofonu = mikrofonu;
    u->usb = ioctl(fd, (int)SNDRV_CTL_IOCTL_CARD_INFO, &karta) == 0 && strcmp((const char *)karta.driver, "USB-Audio") == 0;
    if (karta.name[0] != '\0') {
        drukowalne(karta.name, sizeof karta.name);
        drukowalne(karta.mixername, sizeof karta.mixername);
        k1_log(TAG, "karta %d%s: „%s”, kodek „%s”", karta.card, mikrofonu ? " (mikrofon)" : "", (const char *)karta.name,
               (const char *)karta.mixername);
    }
    lista.space = ELEMENTY_MAKS;
    lista.pids = id;
    if (id == NULL || ioctl(fd, (int)SNDRV_CTL_IOCTL_ELEM_LIST, &lista) != 0) {
        k1_log(TAG, "kontrolki karty: lista niedostępna: %s", strerror(errno));
        lista.used = 0;
    }
    for (unsigned i = 0; i < lista.used && i < ELEMENTY_MAKS; i++) {
        drukowalne(id[i].name, sizeof id[i].name);
        nasza(fd, &id[i], u);
        if (!mikrofonu)
            gniazdo(fd, &id[i]);
    }
    free(id);
    k1_log(TAG, "kontrolki karty: %u z %u ustawione", zapisz(fd, u), lista.count);
}

int kontrolki_usb(int mikrofonu)
{
    return mikrofonu ? mikrofon_usb : nasze.usb && kfd >= 0;
}

/* The microphone of a card that does not play (headphones from USB without one: the laptop's own; a microphone on the
 * desk). Once is enough: the kernel keeps the values over the codec's sleep. */
void kontrolki_mikrofonu(int fd)
{
    struct ustawiane u;
    ustaw_karte(fd, &u, 1);
    mikrofon_usb = u.usb;
    close(fd);
}

void kontrolki_przyjmij(int fd)
{
    int tak = 1;
    kontrolki_zapomnij(); /* nadzorca sends them with a card the service does not have yet */
    ustaw_karte(fd, &nasze, 0);
    mikrofon_usb = nasze.usb; /* until another card's controls say otherwise */
    kfd = fd;
    if (fcntl(fd, F_SETFL, O_NONBLOCK) != 0 || ioctl(fd, (int)SNDRV_CTL_IOCTL_SUBSCRIBE_EVENTS, &tak) != 0)
        n_gniazd = 0; /* no events of the jacks: the speakers and the built-in microphone always */
    gniazda_od_nowa();
    if (n_gniazd > 0)
        k1_log(TAG, "słuchawki: %s, mikrofon zewnętrzny: %s", sluchawki ? "podłączone" : "nie", mikrofon ? "tak" : "nie");
}
