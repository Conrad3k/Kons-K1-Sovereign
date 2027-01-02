/* K1 dzwiek — HW_PARAMS of ALSA without alsa-lib, for both nodes of a card (karta.c, nagrywanie.c): every parameter open, then
 * ours fixed — the kernel refines the rest (the sizes in bytes, the times) or refuses with EINVAL what the card cannot do. */
#include <string.h>
#include <sys/ioctl.h>

#include <sound/asound.h>

#include "dzwiek.h"

static void maska(struct snd_pcm_hw_params *p, int param, unsigned bit)
{
    struct snd_mask *m = &p->masks[param - SNDRV_PCM_HW_PARAM_FIRST_MASK];
    memset(m, 0, sizeof *m);
    m->bits[bit / 32] = 1u << (bit % 32);
}

static void przedzial(struct snd_pcm_hw_params *p, int param, unsigned wartosc)
{
    struct snd_interval *i = &p->intervals[param - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
    memset(i, 0, sizeof *i);
    i->min = i->max = wartosc;
    i->integer = 1;
}

int alsa_parametry(int pcm, const struct alsa_format *f, unsigned kanaly, unsigned hz, unsigned okres, unsigned *msbits)
{
    struct snd_pcm_hw_params p;
    memset(&p, 0, sizeof p);
    for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_MASK - SNDRV_PCM_HW_PARAM_FIRST_MASK; i++)
        memset(&p.masks[i], 0xff, sizeof p.masks[i]);
    for (int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; i++)
        p.intervals[i].max = ~0u;
    p.rmask = ~0u;
    maska(&p, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
    maska(&p, SNDRV_PCM_HW_PARAM_FORMAT, f->format);
    if (f->podformat >= 0)
        maska(&p, SNDRV_PCM_HW_PARAM_SUBFORMAT, (unsigned)f->podformat);
    przedzial(&p, SNDRV_PCM_HW_PARAM_CHANNELS, kanaly);
    przedzial(&p, SNDRV_PCM_HW_PARAM_RATE, hz);
    przedzial(&p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, okres);
    przedzial(&p, SNDRV_PCM_HW_PARAM_PERIODS, K1_DZW_OKRESY);
    if (ioctl(pcm, (int)SNDRV_PCM_IOCTL_HW_PARAMS, &p) != 0)
        return -1;
    *msbits = p.msbits;
    return 0;
}
