/* K1 dzwiek — the card's recording node, the microphone (0.13.5 step 1, ADR 0065): ALSA without alsa-lib, as karta.c.
 * nadzorca gives it with the card (DZWIEK_KARTA NAGRYWANIE: pcmC<k>D<u>c of the same card). It records only while
 * someone hears the microphone (mikrofon.c opens and closes it — T4: the card never records "in case"): HW_PARAMS
 * (48 kHz; S32_LE, else S16_LE; two channels, else one), SW_PARAMS (avail_min one period, start at the first read),
 * PREPARE and one read, which starts it (sound/core/pcm_lib.c: a read of a prepared capture of at least start_threshold
 * frames starts it; without data a non-blocking read says EAGAIN); then a period whenever poll says one waits
 * (READI_FRAMES). An overrun (nobody read in time: XRUN, the read says EPIPE) — PREPARE and on. Nobody hears it: DROP and
 * HW_FREE. The ioctls: INFO, HW_PARAMS, SW_PARAMS, PREPARE, READI_FRAMES, DROP, HW_FREE — KLATKA_DZWIEK. */
#include <errno.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <sound/asound.h>

#include "dzwiek.h"
#include "k1_log.h"

static int pcm = -1, otwarte, bajty = 2, kanaly = 2;
static int znana, chce; /* 0.18.1: a recording node came once; someone hears while it is closed (kodek.c asks for it) */
static unsigned long przepelnienia, puste; /* puste: poll said a period waits, the read had none */

/* What K1 asks the card for, the best first (rule 5: a row each): the format and its bytes, the channels. */
static const struct {
    struct alsa_format f;
    int bajty, kanaly;
} ustawienia[] = {
    { { SNDRV_PCM_FORMAT_S32_LE, -1 }, 4, 2 }, /* HDA: its 20 or 24 bits in a 32-bit word */
    { { SNDRV_PCM_FORMAT_S16_LE, -1 }, 2, 2 },
    { { SNDRV_PCM_FORMAT_S32_LE, -1 }, 4, 1 }, /* a card with one microphone channel */
    { { SNDRV_PCM_FORMAT_S16_LE, -1 }, 2, 1 },
};
#define USTAWIENIA ((int)(sizeof ustawienia / sizeof ustawienia[0]))

int nagr_jest(void)
{
    return pcm >= 0 || znana;
}

int nagr_otwarta(void)
{
    return pcm >= 0;
}

/* 0.18.1 (kodek.c): the node closed — after the silence (nobody hears) or a jack (whoever heard waits for it again) */
void nagr_odloz(void)
{
    if (otwarte) {
        nagr_zamknij();
        chce = 1;
    }
    if (pcm >= 0)
        close(pcm);
    pcm = -1;
}

int nagr_fd(void)
{
    return otwarte ? pcm : -1;
}

int nagr_bajty(void)
{
    return bajty;
}

int nagr_kanaly(void)
{
    return kanaly;
}

int nagr_przyjmij(int fd, int nr, int urzadzenie)
{
    struct snd_pcm_info info;
    memset(&info, 0, sizeof info);
    if (pcm >= 0 || ioctl(fd, (int)SNDRV_PCM_IOCTL_INFO, &info) != 0 || info.stream != SNDRV_PCM_STREAM_CAPTURE) {
        k1_log(TAG, "karta %d, urządzenie %d: nie przyjmuję (%s)", nr, urzadzenie,
               pcm >= 0 ? "mikrofon już jest" : "to nie nagrywanie");
        close(fd);
        return -1;
    }
    info.name[sizeof info.name - 1] = '\0';
    for (char *c = (char *)info.name; *c; c++)
        if (*c < 0x20 || *c > 0x7e)
            *c = '?';
    pcm = fd;
    if (!znana)
        k1_log(TAG, "karta %d, urządzenie %d: nagrywanie „%s”", nr, urzadzenie, (const char *)info.name);
    znana = 1;
    if (chce && nagr_otworz() != 0) /* 0.18.1: someone heard before the node was closed, or asked while it was */
        k1_log(TAG, "mikrofon nie wrócił po obudzeniu karty");
    return 0;
}

/* The row of `ustawienia` the card takes — USTAWIENIA: none. */
static int ustawienie_karty(void)
{
    unsigned msbits;
    int u = 0;
    while (u < USTAWIENIA && alsa_parametry(pcm, &ustawienia[u].f, (unsigned)ustawienia[u].kanaly, K1_DZW_CZESTOTLIWOSC, K1_DZW_OKRES,
                                            &msbits) != 0)
        u++;
    return u;
}

/* As karta_pasuje (karta.c), the recording node. */
int nagr_pasuje(void)
{
    if (pcm < 0 || otwarte)
        return 0;
    if (ustawienie_karty() == USTAWIENIA)
        return errno == EINVAL ? -1 : 0;
    ioctl(pcm, (int)SNDRV_PCM_IOCTL_HW_FREE);
    return 0;
}

/* One read of a period into `ramki` (K1_DZW_OKRES frames of at most 2 channels of 4 bytes): the frames read (a whole
 * period, or 0), -1 the card failed. A prepared capture starts here. */
int nagr_czytaj(uint8_t *ramki)
{
    struct snd_xferi x;
    memset(&x, 0, sizeof x);
    x.buf = ramki;
    x.frames = K1_DZW_OKRES;
    if (!otwarte)
        return -1;
    if (ioctl(pcm, (int)SNDRV_PCM_IOCTL_READI_FRAMES, &x) == 0)
        return x.result == (snd_pcm_sframes_t)K1_DZW_OKRES ? (int)K1_DZW_OKRES : (puste++, 0);
    if (errno == EAGAIN) {
        puste++;
        return 0;
    }
    if (errno == EPIPE || errno == ESTRPIPE) { /* an overrun (0.29.0: or the computer slept): prepare, and a read now starts it again (start_threshold 1) — a prepared
                           * capture never wakes poll, so waiting for the next read froze the microphone (audit W2) */
        przepelnienia++;
        if (ioctl(pcm, (int)SNDRV_PCM_IOCTL_PREPARE) != 0)
            return -1;
        x.result = 0;
        if (ioctl(pcm, (int)SNDRV_PCM_IOCTL_READI_FRAMES, &x) == 0)
            return x.result == (snd_pcm_sframes_t)K1_DZW_OKRES ? (int)K1_DZW_OKRES : 0;
        return errno == EAGAIN ? 0 : -1;
    }
    k1_log(TAG, "odczyt mikrofonu: %s", strerror(errno));
    return -1;
}

/* Someone hears the microphone: the card records. 0, or -1 (it takes none of our formats, or failed). */
int nagr_otworz(void)
{
    static uint8_t pierwszy[K1_DZW_OKRES * 2 * 4];
    struct snd_pcm_sw_params s;
    int u;
    if (pcm < 0) {
        chce = znana; /* 0.18.1: closed — it records when the node comes again (kodek.c asks for it) */
        return znana ? 0 : -1;
    }
    chce = 0;
    if (otwarte)
        return 0;
    if ((u = ustawienie_karty()) == USTAWIENIA) {
        k1_log(TAG, "mikrofon nie przyjął 48 kHz (32 ani 16 bitów, stereo ani mono): %s", strerror(errno));
        return -1;
    }
    bajty = ustawienia[u].bajty;
    kanaly = ustawienia[u].kanaly;
    memset(&s, 0, sizeof s);
    s.avail_min = K1_DZW_OKRES;
    s.start_threshold = 1; /* the first read starts it */
    s.stop_threshold = K1_DZW_OKRES * K1_DZW_OKRESY;
    s.proto = SNDRV_PCM_VERSION;
    if (ioctl(pcm, (int)SNDRV_PCM_IOCTL_SW_PARAMS, &s) != 0 || ioctl(pcm, (int)SNDRV_PCM_IOCTL_PREPARE) != 0) {
        k1_log(TAG, "mikrofon: SW_PARAMS / PREPARE: %s", strerror(errno));
        ioctl(pcm, (int)SNDRV_PCM_IOCTL_HW_FREE);
        return -1;
    }
    otwarte = 1;
    przepelnienia = puste = 0;
    if (nagr_czytaj(pierwszy) < 0) {
        nagr_zamknij();
        return -1;
    }
    k1_log(TAG, "mikrofon nagrywa (%d bitów, %s)", 8 * bajty, kanaly == 2 ? "stereo" : "mono");
    return 0;
}

void nagr_zamknij(void)
{
    chce = 0;
    if (!otwarte)
        return;
    ioctl(pcm, (int)SNDRV_PCM_IOCTL_DROP);
    ioctl(pcm, (int)SNDRV_PCM_IOCTL_HW_FREE);
    otwarte = 0;
    k1_log(TAG, "mikrofon nie nagrywa (przepełnienia: %lu, odczyty bez okresu: %lu)", przepelnienia, puste);
}
