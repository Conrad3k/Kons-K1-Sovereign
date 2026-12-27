/* K1 posrednik — the card (0.10.9 step 5): DRM ioctls on its files from nadzorca (fd 4; fds 5..20 — one per guest
 * context), and which family it is of: by the name its driver gives (DRM_IOCTL_VERSION), then the family's own checks —
 * whether this card can keep the zones apart (struct rodzina: karta). A driver without a bridge: no (fail closed). */
#include <errno.h>
#include <string.h>
#include <sys/ioctl.h>

#include <drm/drm.h>

#include "posrednik.h"

static int karta_ioctl(int fd, unsigned long nr, void *arg)
{
    for (;;) {
        if (ioctl(fd, (int)nr, arg) == 0)
            return 0;
        if (errno != EINTR && errno != EAGAIN)
            return errno > 0 ? errno : EIO;
    }
}

const struct rodzina *rodzina; /* set by posr_karta: nothing of the common part runs before it says UMIE */

const struct silnik silnik_karty = { "karta", karta_ioctl };

int posr_ioctl(uint32_t plik, unsigned long nr, void *arg)
{
    return silnik->ioctl(plik == 0 ? FD_KARTA : FD_KARTA_GOSCIA(plik), nr, arg);
}

/* Every guest context's file of the card is there (a family that needs them: NA_GOSCIA). */
static int pliki_gosci(void)
{
    for (uint32_t g = 1; g <= K1_POSR_GOSCIE; g++) {
        struct drm_version v = { 0 };
        if (posr_ioctl(g, DRM_IOCTL_VERSION, &v) != 0)
            return 0;
    }
    return 1;
}

struct posr_karta posr_karta(int strefa)
{
    char nazwa[16] = { 0 };
    struct drm_version v = { .name_len = sizeof nazwa - 1, .name = nazwa };
    const struct posr_karta brak = { .stan = K1_POSR_KARTA_BRAK };
    struct posr_karta k = { .stan = K1_POSR_KARTA_NIE, .powod = K1_POSR_NIE_WERSJA };
    int nr;
    if (posr_ioctl(0, DRM_IOCTL_VERSION, &v) != 0)
        return brak; /* /dev/null (no card): not a DRM device */
    nr = k1_rodzina_sterownika(nazwa)->nr;
    if (v.version_major < 0 || v.version_major > 255 || v.version_minor < 0 || v.version_minor > 255 ||
        v.version_patchlevel < 0 || v.version_patchlevel > 255 || posr_rodziny[nr] == NULL)
        return k;
    rodzina = posr_rodziny[nr];
    k.wersja = v.version_major << 16 | v.version_minor << 8 | v.version_patchlevel;
    k.powod = rodzina->karta(&k);
    if (k.powod == 0 && strefa > 0 && k1_rodzina_kart(nr)->pliki_na_goscia && !pliki_gosci())
        k.powod = K1_POSR_NIE_PLIKI;
    if (k.powod == 0)
        k.stan = K1_POSR_KARTA_UMIE;
    return k;
}
