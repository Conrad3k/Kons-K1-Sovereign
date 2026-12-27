/* K1 — a graphics card that is not there, for the contract test of the broker's families (test_rodziny_kart.c): every
 * file of it (the broker's fd numbers: 4 the common one, 4 + g guest context g's) with its own handles, contexts, address
 * spaces and syncobjs, as the kernel keeps them. It counts what is open — the broker must leave nothing behind — and
 * checks that every call is on the list of the sandbox of the card's family (nadzorca/ioctle_karty.h).
 * A new driver: its calls in karta_ioctl below. */
#ifndef K1_KARTA_FALSZYWA_H
#define K1_KARTA_FALSZYWA_H

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/mman.h>

#include <drm/amdgpu_drm.h>
#include <drm/drm.h>
#include <drm/i915_drm.h>

#include "../../src/nadzorca/ioctle_karty.h"
#include "../../src/posrednik/posrednik.h"
#include "k1_test_host.h"

#define PLIKI (FD_KARTA + K1_POSR_GOSCIE + 1)
#define UCHWYTY 512

static struct karta_falszywa {
    int rodzina;
    unsigned pliki;                 /* bit n: file n of the card is there (0: the common one) */
    int odmowa;                     /* the errno of the next submission (0: done) */
    int zawiesza;                   /* that submission's context was guilty */
    int brak_pamieci;               /* the errno of new buffers */
    uint32_t bufor[PLIKI][UCHWYTY]; /* handle → the buffer's number, 0: closed */
    uint8_t kontekst[PLIKI][UCHWYTY], przestrzen[PLIKI][UCHWYTY], syncobj[PLIKI][UCHWYTY];
    uint32_t dmabuf[1024];          /* fd → the buffer's number */
    uint32_t buforow;               /* how many ever */
    unsigned wywolania, spoza_listy, zle_uchwyty, zgloszenia;
    int cecha;                      /* i915: the parameter that says no (0: none) */
    uint32_t generacja;             /* amdgpu: AMDGPU_FAMILY_* (0: Ryzen 6000) */
} kf;

static uint32_t kf_wolny8(uint8_t *t)
{
    for (uint32_t i = 1; i < UCHWYTY; i++)
        if (!t[i])
            return t[i] = 1, i;
    return 0;
}

static uint32_t kf_uchwyt(int fd, uint32_t bufor)
{
    for (uint32_t i = 1; i < UCHWYTY; i++) /* the same buffer in the same file: the same handle (PRIME_FD_TO_HANDLE) */
        if (kf.bufor[fd][i] == bufor)
            return i;
    for (uint32_t i = 1; i < UCHWYTY; i++)
        if (kf.bufor[fd][i] == 0)
            return kf.bufor[fd][i] = bufor, i;
    return 0;
}

static int kf_jest(int fd, uint32_t uchwyt)
{
    int jest = uchwyt > 0 && uchwyt < UCHWYTY && kf.bufor[fd][uchwyt] != 0;
    kf.zle_uchwyty += !jest;
    return jest;
}

static int kf_zniszcz8(uint8_t *t, uint32_t id)
{
    if (id == 0 || id >= UCHWYTY || !t[id])
        return ENOENT;
    t[id] = 0;
    return 0;
}

/* What is still open in every file: handles, contexts, address spaces, syncobjs. */
static unsigned kf_otwarte(void)
{
    unsigned n = 0;
    for (int f = 0; f < PLIKI; f++)
        for (uint32_t i = 0; i < UCHWYTY; i++)
            n += (kf.bufor[f][i] != 0) + kf.kontekst[f][i] + kf.przestrzen[f][i] + kf.syncobj[f][i];
    return n;
}

static int kf_wersja(struct drm_version *v)
{
    const char *n = k1_rodzina_kart(kf.rodzina)->sterownik;
    size_t dl = strlen(n);
    v->version_major = kf.rodzina == K1_POSR_RODZINA_AMDGPU ? 3 : 1;
    v->version_minor = kf.rodzina == K1_POSR_RODZINA_AMDGPU ? 64 : 6;
    if (v->name != NULL)
        memcpy(v->name, n, dl < v->name_len ? dl : v->name_len);
    return 0;
}

/* The calls of every driver (drm.h). */
static int kf_wspolne(int fd, unsigned long nr, void *arg)
{
    struct drm_prime_handle *p = arg;
    switch (nr) {
    case DRM_IOCTL_VERSION:
        return kf_wersja(arg);
    case DRM_IOCTL_GEM_CLOSE: {
        uint32_t u = ((struct drm_gem_close *)arg)->handle;
        if (!kf_jest(fd, u))
            return EINVAL;
        kf.bufor[fd][u] = 0;
        return 0;
    }
    case DRM_IOCTL_PRIME_HANDLE_TO_FD:
        if (!kf_jest(fd, p->handle) || (p->fd = memfd_create("dmabuf", MFD_CLOEXEC)) < 0)
            return ENOENT;
        kf.dmabuf[p->fd] = kf.bufor[fd][p->handle];
        return 0;
    case DRM_IOCTL_PRIME_FD_TO_HANDLE:
        p->handle = kf_uchwyt(fd, kf.dmabuf[p->fd]);
        return p->handle != 0 ? 0 : ENOSPC;
    case DRM_IOCTL_SYNCOBJ_CREATE:
        ((struct drm_syncobj_create *)arg)->handle = kf_wolny8(kf.syncobj[fd]);
        return 0;
    case DRM_IOCTL_SYNCOBJ_DESTROY:
        return kf_zniszcz8(kf.syncobj[fd], ((struct drm_syncobj_destroy *)arg)->handle);
    case DRM_IOCTL_SYNCOBJ_HANDLE_TO_FD:
        ((struct drm_syncobj_handle *)arg)->fd = eventfd(1, EFD_CLOEXEC); /* readable: the batch is done */
        return 0;
    default:
        return ENOTTY;
    }
}

static int kf_nowy_bufor(int fd, uint32_t *uchwyt)
{
    if (kf.brak_pamieci != 0)
        return kf.brak_pamieci;
    *uchwyt = kf_uchwyt(fd, ++kf.buforow);
    return 0;
}

static int kf_i915(int fd, unsigned long nr, void *arg)
{
    switch (nr) {
    case DRM_IOCTL_I915_GETPARAM: {
        struct drm_i915_getparam *g = arg;
        *g->value = g->param == kf.cecha                      ? 0
                    : g->param == I915_PARAM_CHIPSET_ID         ? 0x1916
                    : g->param == I915_PARAM_HAS_ALIASING_PPGTT ? 3
                                                                : 1;
        return 0;
    }
    case DRM_IOCTL_I915_GEM_CREATE_EXT:
        return kf_nowy_bufor(fd, &((struct drm_i915_gem_create_ext *)arg)->handle);
    case DRM_IOCTL_I915_GEM_CONTEXT_CREATE:
        ((struct drm_i915_gem_context_create *)arg)->ctx_id = kf_wolny8(kf.kontekst[fd]);
        return 0;
    case DRM_IOCTL_I915_GEM_CONTEXT_CREATE_EXT:
        ((struct drm_i915_gem_context_create_ext *)arg)->ctx_id = kf_wolny8(kf.kontekst[fd]);
        return 0;
    case DRM_IOCTL_I915_GEM_CONTEXT_DESTROY:
        return kf_zniszcz8(kf.kontekst[fd], ((struct drm_i915_gem_context_destroy *)arg)->ctx_id);
    case DRM_IOCTL_I915_GEM_VM_CREATE:
        ((struct drm_i915_gem_vm_control *)arg)->vm_id = kf_wolny8(kf.przestrzen[fd]);
        return 0;
    case DRM_IOCTL_I915_GEM_VM_DESTROY:
        return kf_zniszcz8(kf.przestrzen[fd], ((struct drm_i915_gem_vm_control *)arg)->vm_id);
    case DRM_IOCTL_I915_GEM_EXECBUFFER2_WR: {
        struct drm_i915_gem_execbuffer2 *x = arg;
        const struct drm_i915_gem_exec_object2 *o = (const void *)(uintptr_t)x->buffers_ptr;
        for (uint32_t i = 0; i < x->buffer_count; i++)
            if (!kf_jest(fd, o[i].handle) || o[i].relocs_ptr != 0)
                return ENOENT;
        kf.zgloszenia++;
        x->rsvd2 = (uint64_t)(uint32_t)eventfd(1, EFD_CLOEXEC) << 32;
        return kf.odmowa;
    }
    default:
        return kf_wspolne(fd, nr, arg);
    }
}

static int kf_amd_info(struct drm_amdgpu_info *i)
{
    static struct drm_amdgpu_info_device d = { .device_id = 0x1681, .pci_rev = 0xc8, .high_va_offset = 0xffff800000000000ull,
                                               .high_va_max = 0xffffffffffe00000ull, .virtual_address_max = 0x7fffffe00000ull };
    void *cel = (void *)(uintptr_t)i->return_pointer;
    d.family = kf.generacja != 0 ? kf.generacja : AMDGPU_FAMILY_YC;
    memset(cel, 0, i->return_size);
    if (i->query == AMDGPU_INFO_ACCEL_WORKING)
        *(uint32_t *)cel = 1;
    if (i->query == AMDGPU_INFO_DEV_INFO)
        memcpy(cel, &d, i->return_size < sizeof d ? i->return_size : sizeof d);
    return 0;
}

static int kf_amd_zgloszenie(int fd, const union drm_amdgpu_cs *c)
{
    const uint64_t *w = (const void *)(uintptr_t)c->in.chunks;
    if (c->in.ctx_id == 0 || c->in.ctx_id >= UCHWYTY || !kf.kontekst[fd][c->in.ctx_id])
        return ENOENT;
    for (uint32_t i = 0; i < c->in.num_chunks; i++) {
        const struct drm_amdgpu_cs_chunk *k = (const void *)(uintptr_t)w[i];
        const struct drm_amdgpu_bo_list_in *l = (const void *)(uintptr_t)k->chunk_data;
        const struct drm_amdgpu_bo_list_entry *b;
        if (k->chunk_id != AMDGPU_CHUNK_ID_BO_HANDLES)
            continue;
        b = (const void *)(uintptr_t)l->bo_info_ptr;
        for (uint32_t j = 0; j < l->bo_number; j++)
            if (!kf_jest(fd, b[j].bo_handle))
                return ENOENT;
    }
    kf.zgloszenia++;
    return kf.odmowa;
}

static int kf_amdgpu(int fd, unsigned long nr, void *arg)
{
    switch (nr) {
    case DRM_IOCTL_AMDGPU_INFO:
        return kf_amd_info(arg);
    case DRM_IOCTL_AMDGPU_GEM_CREATE:
        return kf_nowy_bufor(fd, &((union drm_amdgpu_gem_create *)arg)->out.handle);
    case DRM_IOCTL_AMDGPU_GEM_VA:
        return kf_jest(fd, ((struct drm_amdgpu_gem_va *)arg)->handle) ? 0 : ENOENT;
    case DRM_IOCTL_AMDGPU_CTX: {
        union drm_amdgpu_ctx *c = arg;
        uint32_t id = c->in.ctx_id;
        if (c->in.op == AMDGPU_CTX_OP_FREE_CTX)
            return kf_zniszcz8(kf.kontekst[fd], id);
        if (c->in.op == AMDGPU_CTX_OP_ALLOC_CTX)
            c->out.alloc.ctx_id = kf_wolny8(kf.kontekst[fd]);
        else
            c->out.state.flags = kf.zawiesza ? AMDGPU_CTX_QUERY2_FLAGS_GUILTY : 0;
        return 0;
    }
    case DRM_IOCTL_AMDGPU_CS:
        return kf_amd_zgloszenie(fd, arg);
    default:
        return kf_wspolne(fd, nr, arg);
    }
}

/* The engine of the test (struct silnik): one call on file `fd`. */
static int karta_ioctl(int fd, unsigned long nr, void *arg)
{
    const struct k1_lista_rodziny *l = &K1_LISTY_RODZIN[kf.rodzina];
    unsigned i = 0;
    kf.wywolania++;
    while (i < l->n && l->w[i].wartosc != (uint32_t)nr)
        i++;
    kf.spoza_listy += i == l->n;
    if (fd < FD_KARTA || fd >= PLIKI || !(kf.pliki & 1u << (fd - FD_KARTA)))
        return ENOTTY; /* /dev/null */
    return kf.rodzina == K1_POSR_RODZINA_I915     ? kf_i915(fd, nr, arg)
           : kf.rodzina == K1_POSR_RODZINA_AMDGPU ? kf_amdgpu(fd, nr, arg)
                                                  : kf_wspolne(fd, nr, arg);
}

#endif
