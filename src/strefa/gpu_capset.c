/* K1 strefa — the capset DRM (gpu_capset.h): the head from the table of the families (K1_RODZINY_KART), then the part of the
 * card's family. A new family with a bridge = its function here (a row MOST without it does not compile). */
#include "gpu_capset.h"

#include <string.h>

typedef void czesc_rodziny(struct most_capset *c, const struct most_karta *k);

/* Intel (Mesa: src/intel/common/virtio/i915_virtio_device.c): iris asks the card itself for the rest (GETPARAM, QUERY). */
static void czesc_I915(struct most_capset *c, const struct most_karta *k)
{
    c->u.intel.pci_device_id = k->pci;
    c->u.intel.pci_revision_id = k->rewizja;
}

/* AMD (Mesa: src/amd/common/virtio): the upper half of the card's 32-bit addresses — radeonsi gives them out itself. */
static void czesc_AMDGPU(struct most_capset *c, const struct most_karta *k)
{
    c->u.amdgpu.address32_hi = (uint32_t)k->cechy[0];
    memcpy(c->u.amdgpu.marketing_name, K1_POSR_AMD_NAZWA, sizeof K1_POSR_AMD_NAZWA);
}

#define X_CZESC_MOST(n) czesc_##n
#define X_CZESC_BEZ(n) NULL
#define X_CZESC(n, nr, sterownik, producent, pci, most, ...) [nr] = X_CZESC_##most(n),
static czesc_rodziny *const CZESCI[K1_POSR_RODZINA_MAKS + 1] = { K1_RODZINY_KART(X_CZESC) };

void most_capset(struct most_capset *c, const struct most_karta *k)
{
    const struct k1_rodzina_kart *r = k1_rodzina_kart(k->rodzina);
    memset(c, 0, sizeof *c);
    c->wire_format_version = 1;
    c->version_major = k->wersja >> 16, c->version_minor = k->wersja >> 8 & 0xff, c->version_patchlevel = k->wersja & 0xff;
    c->context_type = r->kontekst;
    if (CZESCI[r->nr] != NULL)
        CZESCI[r->nr](c, k);
}
