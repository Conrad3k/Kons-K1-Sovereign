/* K1 strefa — the capset DRM of virtio-gpu: what the zone's Mesa reads about the card before it opens it (0.10.9 step 6;
 * since 0.31.5 a file of its own, a function per family of cards — ADR 0126). Pure (host test: test_gpu_most). */
#ifndef K1_STREFA_GPU_CAPSET_H
#define K1_STREFA_GPU_CAPSET_H

#include <stddef.h>
#include <stdint.h>

#include "k1_posr_amdgpu.h"
#include "k1_rodziny_kart.h"

/* The card as its broker described it: POSR_UMIE (its family K1_POSR_RODZINA_*, PCI id, revision, the driver's version
 * major << 16 | minor << 8 | patch) and POSR_CECHY (the family's own numbers). */
struct most_karta {
    int rodzina;
    uint32_t pci, rewizja, wersja;
    int32_t cechy[K1_POSR_CECHY_MAKS];
};

/* The capset DRM (VIRTIO_GPU_CAPSET_DRM) — Mesa's struct virgl_renderer_capset_drm (src/virtio/virtio-gpu/drm_hw.h,
 * Mesa 26.2.6) as our zone's Mesa sees it, built with amdgpu-virtio (0.14.8 step 5): 24 bytes, then the union whose
 * largest member is amdgpu's (with libdrm_amdgpu's alignments and gpu_info, which the guest never reads — it asks
 * the card itself). One size for both families; the context type says which part means something. */
struct most_capset {
    uint32_t wire_format_version, version_major, version_minor, version_patchlevel, context_type, pad;
    union {
        struct {
            uint32_t pci_bus, pci_dev, pci_func, pci_revision_id, pci_domain, pci_device_id;
        } intel; /* context_type 3 */
        struct {
            uint32_t address32_hi, flagi; /* flagi bit 0: has_vm_always_valid — K1 says no (the broker refuses it) */
            uint8_t zera[432];            /* struct amdgpu_buffer_size_alignments + struct amdgpu_gpu_info */
            char marketing_name[128];
        } amdgpu; /* context_type 2 */
    } u;
};
_Static_assert(sizeof(struct most_capset) == K1_POSR_AMD_CAPSET, "most_capset: Mesa's virgl_renderer_capset_drm");
_Static_assert(offsetof(struct most_capset, u.amdgpu.address32_hi) == K1_POSR_AMD_CAPSET_ADRES32 &&
                   offsetof(struct most_capset, u.amdgpu.marketing_name) == K1_POSR_AMD_CAPSET_NAZWA,
               "most_capset: amdgpu's part");

/* The capset of card `k`: the common head, then its family's part. */
void most_capset(struct most_capset *c, const struct most_karta *k);

#endif
