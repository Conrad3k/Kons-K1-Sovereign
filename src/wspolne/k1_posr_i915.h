/* K1 — the graphics broker for cards of the i915 driver (0.10.9 step 5, ADR 0049 pkt 7; since 0.31.5 a file of its own, as
 * every family of cards has — ADR 0126): the formats of its requests. The transport, the window, the buffers' table, the
 * limits and the messages are the same for every family: k1_posrednik.h.
 *
 * In the zone runs Mesa's iris with "intel-virtio"; it writes the requests of virglrenderer's i915 bridge
 * (src/drm/i915/i915_proto.h, version 1.3.0) — their layout is copied here byte for byte (no code of virglrenderer in K1:
 * the pattern, not a library — T11). K1 accepts LESS than virglrenderer: no relocations (iris uses only pinned
 * addresses), no pointers of the guest anywhere (every pointer the kernel needs is ours), no extension the laptops' cards
 * lack, only the listed parameters with their ranges.
 * The card keeps the zones apart by itself: every client of the render node has its own address space (full PPGTT) — on a
 * card without it the broker does not start (K1_POSR_NIE_PPGTT; X230: ADR 0049 pkt 7). One file of the card serves every
 * guest context of the zone (iris makes an address space of its own per process: GEM_VM_CREATE).
 * Every structure has a fixed layout (_Static_assert in k1_posr_i915.c; src/posrednik/i915.c checks the kernel's ones
 * against i915_drm.h) and is read with memcpy. */
#ifndef K1_POSR_I915_H
#define K1_POSR_I915_H

#include <stddef.h>
#include <stdint.h>

#include "k1_posrednik.h"

/* --- The requests (one table: a new request = a row, its layout below and its check in k1_posr_i915.c) ---------------
 * X(NAME, number (vdrm cmd), the fixed part in bytes (its structure), 1: the fixed part may be followed by more,
 *   the reply's fixed part in bytes (0: no reply)). */
#define K1_POSR_I915_PROSBY(X)                                                                                    \
    X(IOCTL, 1, 24, 1, 8)          /* one of the simple ioctls of K1_POSR_I915_IOCTLE, its argument after it */ \
    X(GETPARAM, 2, 24, 0, 16)      /* one parameter of the card (K1_POSR_I915_PARAM_MAKS) */                    \
    X(QUERY, 3, 32, 0, 16)         /* one query of the card (DRM_I915_QUERY, the listed ones), up to 64 KiB */ \
    X(GEM_CREATE, 4, 32, 0, 0)     /* a buffer, named by the guest's blob number */                         \
    X(GEM_CREATE_EXT, 5, 40, 1, 0) /* … with the extensions "memory regions" and "PAT" (Meteor Lake) */      \
    X(KONTEKST, 6, 24, 1, 16)      /* a context of the card with its parameters (K1_POSR_KONTEKST_*) */      \
    X(EXECBUFFER, 7, 48, 1, 8)     /* a batch of work: its buffers (pinned addresses), no relocations */     \
    X(MMAP_MODE, 8, 24, 0, 0)      /* how the guest maps a buffer (caching) */                               \
    X(BUSY, 9, 24, 0, 16)          /* is the card still working on a buffer */

#define K1_X_POSR_I915_NR(n, nr, ...) K1_POSR_I915_##n = nr,
enum k1_posr_i915_prosba { K1_POSR_I915_PROSBY(K1_X_POSR_I915_NR) };
#define K1_X_POSR_I915_LICZ(...) +1
enum { K1_POSR_I915_PROSBY_MAKS = 0 K1_POSR_I915_PROSBY(K1_X_POSR_I915_LICZ) }; /* numbered 1..MAKS (checked in k1_posr_i915.c) */

/* The beginning of the shared memory (i915_shmem): `seqno` — of the last request done; `rsp_mem_offset` — where the
 * replies' area starts (sizeof this structure); `banned_ctx_mask` — bit n: context n was banned by the card (a hang). */
struct k1_posr_i915_wspolna {
    uint32_t seqno, rsp_mem_offset;
    uint64_t banned_ctx_mask;
};

/* The fixed part of each request (after the header).
 * K1_POSR_PAD (0.15.7): the `pad` of the bridge's own structures (IOCTL, QUERY, GEM_CREATE, GEM_CREATE_EXT, BUSY) is
 * never read — Mesa builds those requests on its stack and leaves `pad` unset (i915_virtio_ccmd.c), virglrenderer does not
 * read it either. Requiring 0 there refused Firefox's first query of the card on real hardware, and Mesa waited for the
 * answer forever (0.15.5, IdeaPad). The kernel's own structures inside a request keep their checks (Mesa zeroes those). */
struct k1_posr_i915_ioctl {          /* IOCTL: + the ioctl's argument (its size from the ioctl's number) */
    struct k1_posr_naglowek h;
    uint32_t ioctl, pad;
};
struct k1_posr_i915_getparam {
    struct k1_posr_naglowek h;
    uint32_t param, value; /* value: unused (the reply carries it) */
};
struct k1_posr_i915_query {
    struct k1_posr_naglowek h;
    uint32_t query_id, length, flags, pad;
};
struct k1_posr_i915_gem_create {
    struct k1_posr_naglowek h;
    uint64_t size;
    uint32_t blob_id, pad;
};
struct k1_posr_i915_gem_create_ext { /* + ext_size bytes: "memory regions" (k1_posr_i915_regiony + its regions), then "PAT" */
    struct k1_posr_naglowek h;
    uint64_t size;
    uint32_t blob_id, gem_flags, ext_size, pad;
};
struct k1_posr_i915_kontekst {       /* + params_size bytes: k1_posr_i915_setparam, each followed by its `size` bytes */
    struct k1_posr_naglowek h;
    uint32_t flags, params_size;
};
struct k1_posr_i915_execbuffer {     /* + buffer_count × k1_posr_i915_obiekt_exec (relocs_count: always 0 in K1) */
    struct k1_posr_naglowek h;
    uint64_t flags, context_id;
    uint32_t buffer_count, batch_start_offset, batch_len, relocs_count;
};
struct k1_posr_i915_mmap_mode {
    struct k1_posr_naglowek h;
    uint32_t res_id, flags;
};
struct k1_posr_i915_busy {
    struct k1_posr_naglowek h;
    uint32_t res_id, pad;
};

/* The parts that follow (the kernel's own layouts — i915_drm.h; src/posrednik/i915.c checks the sizes against it). */
struct k1_posr_i915_rozszerzenie {   /* i915_user_extension */
    uint64_t next_extension;    /* the guest's: never used — K1 links the extensions itself */
    uint32_t name, flags;
    uint32_t rsvd[4];
};
struct k1_posr_i915_regiony {        /* drm_i915_gem_create_ext_memory_regions, then num_regions × k1_posr_i915_region */
    struct k1_posr_i915_rozszerzenie base;
    uint32_t pad, num_regions;
    uint64_t regions;           /* the guest's pointer: never used */
};
struct k1_posr_i915_region {         /* drm_i915_gem_memory_class_instance */
    uint16_t memory_class, memory_instance;
};
struct k1_posr_i915_pat {            /* drm_i915_gem_create_ext_set_pat (0.10.11 step 3: Mesa adds it to every buffer on Meteor /
                                 * Arrow Lake — intel_device_info.c: has_set_pat_uapi; the caching of the card's access) */
    struct k1_posr_i915_rozszerzenie base;
    uint32_t pat_index, rsvd;
};
struct k1_posr_i915_param {          /* drm_i915_gem_context_param */
    uint32_t ctx_id, size;
    uint64_t param, value;
};
struct k1_posr_i915_setparam {       /* drm_i915_gem_context_create_ext_setparam */
    struct k1_posr_i915_rozszerzenie base;
    struct k1_posr_i915_param param;
};
struct k1_posr_i915_silnik {         /* i915_engine_class_instance */
    uint16_t engine_class, engine_instance;
};
struct k1_posr_i915_obiekt_exec {    /* drm_i915_gem_exec_object2; handle: the guest's resource number (res_id) */
    uint32_t handle, relocation_count;
    uint64_t relocs_ptr, alignment, offset, flags, rsvd1, rsvd2;
};

/* --- The simple ioctls (IOCTL) — one table. X(NAME, number after DRM_COMMAND_BASE, direction (1 in, 2 out, 3 both),
 * the argument's size, 1: its first 4 bytes are a buffer (the guest's res_id — K1 puts the card's handle there)). The
 * ioctl's number is the kernel's _IOC(direction, 'd', 0x40 + number, size) — i915.c checks it against i915_drm.h. */
#define K1_POSR_I915_IOCTLE(X)                                                                                     \
    X(REG_READ, 0x31, 3, 16, 0)            /* the card's clock (the only register the kernel lets read) */   \
    X(GEM_GET_APERTURE, 0x23, 2, 16, 0)                                                                       \
    X(GEM_SET_TILING, 0x21, 3, 16, 1)                                                                         \
    X(GEM_GET_TILING, 0x22, 3, 16, 1)                                                                         \
    X(GEM_SET_DOMAIN, 0x1f, 1, 12, 1)                                                                         \
    X(GET_RESET_STATS, 0x32, 3, 24, 0)     /* was a context of ours at fault in a hang */                    \
    X(GEM_CONTEXT_CREATE, 0x2d, 3, 8, 0)                                                                      \
    X(GEM_CONTEXT_DESTROY, 0x2e, 1, 8, 0)                                                                     \
    X(GEM_CONTEXT_GETPARAM, 0x34, 3, 24, 0)                                                                   \
    X(GEM_CONTEXT_SETPARAM, 0x35, 3, 24, 0)                                                                   \
    X(GEM_VM_CREATE, 0x3a, 3, 16, 0)       /* an address space of the card (of this zone's file only) */     \
    X(GEM_VM_DESTROY, 0x3b, 1, 16, 0)
#define K1_POSR_I915_IOCTL_NR(nr, kier, rozmiar) \
    ((uint32_t)(kier) << 30 | (uint32_t)(rozmiar) << 16 | (uint32_t)'d' << 8 | (uint32_t)(0x40 + (nr)))
#define K1_X_POSR_I915_IOCTL(n, nr, kier, rozmiar, uchwyt) K1_POSR_I915_IOCTL_##n = K1_POSR_I915_IOCTL_NR(nr, kier, rozmiar),
enum k1_posr_i915_ioctl_nr { K1_POSR_I915_IOCTLE(K1_X_POSR_I915_IOCTL) };
#define K1_POSR_I915_IOCTL_ARG_MAKS 24 /* the largest argument of the table */

/* --- Limits (K1's; the card may allow more) ---------------------------------------------------------------------- */
#define K1_POSR_I915_VM_MAKS 64u               /* address spaces of one zone */
#define K1_POSR_I915_QUERY_MAKS (64u << 10)    /* one query's reply */
#define K1_POSR_I915_PARAM_MAKS 59             /* GETPARAM 1..59 (I915_PARAM_HAS_CONTEXT_FREQ_HINT, Linux 7.3) */
#define K1_POSR_I915_PARAMY_MAKS 8             /* parameters of one new context */
#define K1_POSR_I915_SILNIKI_MAKS 8            /* engines of one context (I915_CONTEXT_PARAM_ENGINES) */

/* The values the checks know (i915_drm.h, Linux 7.3.5 — i915.c checks them). */
enum {
    K1_POSR_I915_KONTEKST_EXT = 1u << 0,  /* I915_CONTEXT_CREATE_FLAGS_USE_EXTENSIONS */
    K1_POSR_I915_KONTEKST_JEDNA_OS = 1u << 1, /* …_SINGLE_TIMELINE */
    K1_POSR_I915_PARAM_GTT_SIZE = 0x3, K1_POSR_I915_PARAM_NO_ERROR_CAPTURE = 0x4, K1_POSR_I915_PARAM_BANNABLE = 0x5,
    K1_POSR_I915_PARAM_PRIORITY = 0x6, K1_POSR_I915_PARAM_RECOVERABLE = 0x8, K1_POSR_I915_PARAM_VM = 0x9, K1_POSR_I915_PARAM_ENGINES = 0xa,
    K1_POSR_I915_PARAM_PERSISTENCE = 0xb, K1_POSR_I915_PARAM_PROTECTED = 0xd, /* PROTECTED_CONTENT: only read (iris after a hang) */
    K1_POSR_I915_PRIORYTET_MIN = -1023,   /* I915_CONTEXT_MIN_USER_PRIORITY .. I915_CONTEXT_DEFAULT_PRIORITY (0) */
    K1_POSR_I915_REGION_SYSTEM = 0, K1_POSR_I915_REGION_DEVICE = 1,
    K1_POSR_I915_EXT_REGIONY = 0,         /* I915_GEM_CREATE_EXT_MEMORY_REGIONS */
    K1_POSR_I915_REGIONY_MAKS = 4,
    K1_POSR_I915_EXT_PAT = 2,             /* I915_GEM_CREATE_EXT_SET_PAT */
    K1_POSR_I915_PAT_MAKS = 4,            /* the highest PAT index of i915 (i915_pci.c: mtl_info.max_pat_index) */
    K1_POSR_I915_GEM_POTRZEBA_CPU = 1u << 0, /* I915_GEM_CREATE_EXT_FLAG_NEEDS_CPU_ACCESS */
    K1_POSR_I915_SILNIK_MAKS_KLASA = 4,   /* I915_ENGINE_CLASS_RENDER .. _COMPUTE */
    K1_POSR_I915_REG_ZEGAR = 0x2358,      /* RING_TIMESTAMP(RENDER_RING_BASE) (| 1: I915_REG_READ_8B_WA) */
    K1_POSR_I915_DOMENY = 0x01 | 0x40 | 0x80, /* I915_GEM_DOMAIN_CPU | _GTT | _WC */
    K1_POSR_I915_TILING_MAKS = 2,         /* I915_TILING_NONE, _X, _Y */
    K1_POSR_I915_MMAP_MAKS = 4,           /* I915_MMAP_OFFSET_GTT .. _FIXED */
};
/* EXECBUFFER: the batch's flags K1 lets through — the engine (I915_EXEC_RING_MASK, a number of the context's engines),
 * NO_RELOC, HANDLE_LUT, the BSD ring, BATCH_FIRST. Not: SECURE, IS_PINNED, the fences of the guest (K1 asks for the
 * out-fence itself), FENCE_ARRAY and USE_EXTENSIONS (pointers), RESOURCE_STREAMER, CONSTANTS, SOL_RESET. */
#define K1_POSR_I915_EXEC_PIERSCIEN 0x3fu
#define K1_POSR_I915_EXEC_FLAGI (0x3fu | 1u << 11 | 1u << 12 | 3u << 13 | 1u << 18)
#define K1_POSR_I915_EXEC_FENCE_OUT (1u << 17)
/* …and of each buffer: NEEDS_FENCE, NEEDS_GTT, WRITE, SUPPORTS_48B_ADDRESS, PINNED, ASYNC, CAPTURE (not PAD_TO_SIZE). */
#define K1_POSR_I915_OBIEKT_FLAGI (0x1fu | 1u << 6 | 1u << 7)

/* --- The checks (k1_posr_i915.c): pure, no card ------------------------------------------------------------------- */
/* The request at `p` (`n` bytes left in the stream): the header and every field K1 can check without the broker's state
 * (k1_posr_obiekty below holds that). `odp_miejsce` — the size of the replies' area. Returns 0 or K1_POSR_BLAD_*. */
int k1_posr_i915_sprawdz(const uint8_t *p, size_t n, uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok);
/* The ioctl `nr` of K1_POSR_I915_IOCTLE: its argument's size, or 0 (not in the table). */
uint32_t k1_posr_i915_ioctl_rozmiar(uint32_t nr);

#endif
