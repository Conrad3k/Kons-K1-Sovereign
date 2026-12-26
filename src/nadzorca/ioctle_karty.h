/* K1 nadzorca — the ioctls of the graphics card in the sandboxes (0.26.0, ADR 0097; RYZYKA R18, R98, R100, R128): which
 * numbers each program may use, instead of the whole DRM type 'd' (about 150 calls of the kernel). Part of profile.c.
 *
 * Every number the program's code or its libraries can send is here, and nothing else: scripts/sprawdz-ioctle.py reads
 * the numbers out of the built programs and compares them with these lists (test-m1) — a call missing here would end the
 * service on a real card only (code 159), where no test in QEMU can see it. The kernel compares the number alone; the
 * argument and the state of the card it checks itself. */
#ifndef K1_NADZORCA_IOCTLE_KARTY_H
#define K1_NADZORCA_IOCTLE_KARTY_H

#include <sys/syscall.h>

#include <drm/amdgpu_drm.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <drm/i915_drm.h>
#include <linux/dma-buf.h>

#include "k1_klatka.h"
#include "k1_posr_i915.h"
#include "k1_rodziny_kart.h"

#define K1_IOCTL(nr) { SYS_ioctl, 1, 0xffffffffu, (uint32_t)(nr) }

/* ekran: the picture — the card's name and what it can, its outputs and planes, dumb buffers, the picture set and flipped;
 * a zone's buffer of the card taken in (PRIME_FD_TO_HANDLE) and, before the processor reads it, the card's caches written
 * back (DMA_BUF_IOCTL_SYNC, ADR 0051). Not: SET_MASTER / DROP_MASTER, the cursor plane, leases, property blobs, syncobj,
 * a buffer given away (HANDLE_TO_FD), any call of a driver (rendering). */
static const struct k1_warunek wa_ekran[] = {
    K1_IOCTL(DRM_IOCTL_MODE_ATOMIC), /* the busiest first */
    K1_IOCTL(DRM_IOCTL_MODE_PAGE_FLIP),
    K1_IOCTL(DMA_BUF_IOCTL_SYNC),
    K1_IOCTL(DRM_IOCTL_MODE_DIRTYFB),
    K1_IOCTL(DRM_IOCTL_VERSION),
    K1_IOCTL(DRM_IOCTL_GET_CAP),
    K1_IOCTL(DRM_IOCTL_SET_CLIENT_CAP),
    K1_IOCTL(DRM_IOCTL_GEM_CLOSE),
    K1_IOCTL(DRM_IOCTL_PRIME_FD_TO_HANDLE),
    K1_IOCTL(DRM_IOCTL_MODE_GETRESOURCES),
    K1_IOCTL(DRM_IOCTL_MODE_GETCONNECTOR),
    K1_IOCTL(DRM_IOCTL_MODE_GETENCODER),
    K1_IOCTL(DRM_IOCTL_MODE_GETPLANERESOURCES),
    K1_IOCTL(DRM_IOCTL_MODE_GETPLANE),
    K1_IOCTL(DRM_IOCTL_MODE_OBJ_GETPROPERTIES),
    K1_IOCTL(DRM_IOCTL_MODE_GETPROPERTY),
    K1_IOCTL(DRM_IOCTL_MODE_CREATE_DUMB),
    K1_IOCTL(DRM_IOCTL_MODE_MAP_DUMB),
    K1_IOCTL(DRM_IOCTL_MODE_DESTROY_DUMB),
    K1_IOCTL(DRM_IOCTL_MODE_ADDFB),
    K1_IOCTL(DRM_IOCTL_MODE_ADDFB2),
    K1_IOCTL(DRM_IOCTL_MODE_RMFB),
    K1_IOCTL(DRM_IOCTL_MODE_SETCRTC),
};

/* filmy: libva + i965 + libdrm_intel on a render node of i915 — the buffers, the batch, waiting for the card; the frame
 * written into a buffer of the zone (DMA_BUF_IOCTL_SYNC around it). Not, though libdrm has them: GEM_OPEN and GEM_FLINK
 * (buffers by a global name), GET_MAGIC and AUTH_MAGIC (a primary node), PIN and UNPIN, GET_PIPE_FROM_CRTC_ID — nothing
 * K1 asks of i965 leads there, and a render node refuses them. */
static const struct k1_warunek wa_filmy[] = {
    K1_IOCTL(DRM_IOCTL_I915_GEM_EXECBUFFER2_WR), /* the busiest first */
    K1_IOCTL(DRM_IOCTL_I915_GEM_BUSY),
    K1_IOCTL(DRM_IOCTL_I915_GEM_MADVISE),
    K1_IOCTL(DRM_IOCTL_I915_GEM_SET_DOMAIN),
    K1_IOCTL(DMA_BUF_IOCTL_SYNC),
    K1_IOCTL(DRM_IOCTL_VERSION),
    K1_IOCTL(DRM_IOCTL_GEM_CLOSE),
    K1_IOCTL(DRM_IOCTL_PRIME_HANDLE_TO_FD),
    K1_IOCTL(DRM_IOCTL_PRIME_FD_TO_HANDLE),
    K1_IOCTL(DRM_IOCTL_I915_GETPARAM),
    K1_IOCTL(DRM_IOCTL_I915_GEM_CREATE),
    K1_IOCTL(DRM_IOCTL_I915_GEM_PREAD),
    K1_IOCTL(DRM_IOCTL_I915_GEM_PWRITE),
    K1_IOCTL(DRM_IOCTL_I915_GEM_MMAP),
    K1_IOCTL(DRM_IOCTL_I915_GEM_MMAP_GTT),
    K1_IOCTL(DRM_IOCTL_I915_GEM_SW_FINISH),
    K1_IOCTL(DRM_IOCTL_I915_GEM_SET_TILING),
    K1_IOCTL(DRM_IOCTL_I915_GEM_GET_TILING),
    K1_IOCTL(DRM_IOCTL_I915_GEM_GET_APERTURE),
    K1_IOCTL(DRM_IOCTL_I915_GEM_GET_CACHING),
    K1_IOCTL(DRM_IOCTL_I915_GEM_USERPTR),
};

/* posrednik: what a zone's checked requests become — a list per family of cards (K1_RODZINY_KART), and what every
 * family needs. A broker runs with the lists of its own card alone (klatka_posrednika, profile.c): the one of an Intel card
 * cannot make a call of amdgpu, and the other way round; the test engine — with the common one. scripts/sprawdz-karty.py
 * compares each list with the family's files. Not in any: buffers by a global name, USERPTR, perf, the card's registers
 * (AMDGPU_VM reservations, FENCE_TO_HANDLE, SCHED, USERQ). The busiest first. */
#define K1_IOCTLE_POSR_WSPOLNE          \
    K1_IOCTL(DRM_IOCTL_GEM_CLOSE),          \
    K1_IOCTL(DRM_IOCTL_PRIME_HANDLE_TO_FD), \
    K1_IOCTL(DRM_IOCTL_VERSION),
/* i915.c: the simple ioctls come from the table of the checks itself (K1_POSR_I915_IOCTLE) */
#define K1_X_IOCTL_POSR(n, nr, kier, rozmiar, uchwyt) K1_IOCTL(K1_POSR_I915_IOCTL_##n),
#define K1_IOCTLE_POSR_I915                        \
    K1_IOCTL(DRM_IOCTL_I915_GEM_EXECBUFFER2_WR),       \
    K1_IOCTL(DRM_IOCTL_I915_GEM_BUSY),                 \
    K1_IOCTL(DRM_IOCTL_I915_GEM_CREATE_EXT),           \
    K1_IOCTL(DRM_IOCTL_I915_GEM_CONTEXT_CREATE_EXT),   \
    K1_IOCTL(DRM_IOCTL_I915_GETPARAM),                 \
    K1_IOCTL(DRM_IOCTL_I915_QUERY),                    \
    K1_POSR_I915_IOCTLE(K1_X_IOCTL_POSR)
/* amdgpu.c, amdgpu_cs.c: a buffer from one guest context's file to another's, the out-fences' syncobjs */
#define K1_IOCTLE_POSR_AMDGPU                \
    K1_IOCTL(DRM_IOCTL_AMDGPU_CS),               \
    K1_IOCTL(DRM_IOCTL_AMDGPU_GEM_VA),           \
    K1_IOCTL(DRM_IOCTL_SYNCOBJ_CREATE),          \
    K1_IOCTL(DRM_IOCTL_SYNCOBJ_HANDLE_TO_FD),    \
    K1_IOCTL(DRM_IOCTL_SYNCOBJ_DESTROY),         \
    K1_IOCTL(DRM_IOCTL_SYNCOBJ_WAIT),            \
    K1_IOCTL(DRM_IOCTL_PRIME_FD_TO_HANDLE),      \
    K1_IOCTL(DRM_IOCTL_AMDGPU_GEM_CREATE),       \
    K1_IOCTL(DRM_IOCTL_AMDGPU_GEM_METADATA),     \
    K1_IOCTL(DRM_IOCTL_AMDGPU_GEM_OP),           \
    K1_IOCTL(DRM_IOCTL_AMDGPU_CTX),              \
    K1_IOCTL(DRM_IOCTL_AMDGPU_INFO),

/* Each family's list (a row MOST without its K1_IOCTLE_POSR_<NAME> does not compile), then all of them: what nadzorca's
 * own sandbox has to let through for its children (klatka_nadzorcy.c), and the profile's list until the card is known. */
#define K1_X_LISTA_MOST(n) static const struct k1_warunek wa_posrednik_##n[] = { K1_IOCTLE_POSR_WSPOLNE K1_IOCTLE_POSR_##n };
#define K1_X_LISTA_BEZ(n)
#define K1_X_LISTA(n, nr, sterownik, producent, pci, most, ...) K1_X_LISTA_##most(n)
K1_RODZINY_KART(K1_X_LISTA)
static const struct k1_warunek wa_posrednik_wspolne[] = { K1_IOCTLE_POSR_WSPOLNE };
#define K1_X_RAZEM_MOST(n) K1_IOCTLE_POSR_##n
#define K1_X_RAZEM_BEZ(n)
#define K1_X_RAZEM(n, nr, sterownik, producent, pci, most, ...) K1_X_RAZEM_##most(n)
static const struct k1_warunek wa_posrednik[] = { K1_IOCTLE_POSR_WSPOLNE K1_RODZINY_KART(K1_X_RAZEM) };

/* The list of a family: 0 or a family without a bridge — the common one. */
#define K1_X_WYBOR_MOST(n) { wa_posrednik_##n, sizeof wa_posrednik_##n / sizeof wa_posrednik_##n[0] }
#define K1_X_WYBOR_BEZ(n) { wa_posrednik_wspolne, sizeof wa_posrednik_wspolne / sizeof wa_posrednik_wspolne[0] }
#define K1_X_WYBOR(n, nr, sterownik, producent, pci, most, ...) [nr] = K1_X_WYBOR_##most(n),
static const struct k1_lista_rodziny {
    const struct k1_warunek *w;
    unsigned n;
} K1_LISTY_RODZIN[K1_POSR_RODZINA_MAKS + 1] = { [0] = K1_X_WYBOR_BEZ(), K1_RODZINY_KART(K1_X_WYBOR) };

#endif
