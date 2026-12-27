/* K1 posrednik — the family i915: Intel's cards up to the 13th generation and Meteor Lake (0.10.9 step 5; since 0.31.5 a
 * file of its own; the rules and the layouts: k1_posr_i915.h, the checks: k1_posr_i915.c). The pattern: virglrenderer's i915
 * bridge (src/drm/i915/i915_ccmd.c), but every argument the kernel reads is built here from checked fields: the guest's
 * pointers are never used, its resource numbers become the card's handles, its extensions are linked anew. A refusal of
 * the kernel goes back to the guest in the reply (ret = errno), as there.
 * One file of the card (fd 4) serves every guest context: iris makes an address space of its own per process.
 * Fast graphics needs a card that keeps the zones apart by itself (ADR 0049 pkt 7, T15, S38): every client of the render
 * node in its own address space (full PPGTT: I915_PARAM_HAS_ALIASING_PPGTT >= 2 — Skylake yes, Ivy Bridge (X230) no),
 * the registers of each context its own (HAS_CONTEXT_ISOLATION), pinned addresses (EXEC_SOFTPIN — iris needs them;
 * K1 lets no relocation through) and out-fences (EXEC_FENCE). One failed check = no fast graphics (fail closed). */
#include <errno.h>
#include <string.h>

#include <drm/i915_drm.h>

#include "k1_posr_i915.h"
#include "posrednik.h"

/* The kernel's layouts are those of the protocol (k1_posr_i915.h) — the checks read one, the card gets the other. */
_Static_assert(sizeof(struct drm_i915_gem_exec_object2) == sizeof(struct k1_posr_i915_obiekt_exec), "exec_object2");
_Static_assert(sizeof(struct drm_i915_gem_context_param) == sizeof(struct k1_posr_i915_param), "context_param");
_Static_assert(sizeof(struct i915_engine_class_instance) == sizeof(struct k1_posr_i915_silnik), "engine_class_instance");
_Static_assert(sizeof(struct drm_i915_gem_memory_class_instance) == sizeof(struct k1_posr_i915_region), "memory_class");
_Static_assert(sizeof(struct drm_i915_gem_create_ext_set_pat) == sizeof(struct k1_posr_i915_pat), "create_ext_set_pat");
#define X_IOC(n, nr, kier, rozmiar, uchwyt) _Static_assert(K1_POSR_I915_IOCTL_##n == DRM_IOCTL_I915_##n, #n);
K1_POSR_I915_IOCTLE(X_IOC)
_Static_assert(I915_PARAM_HAS_CONTEXT_FREQ_HINT == K1_POSR_I915_PARAM_MAKS, "K1_POSR_I915_PARAM_MAKS");
_Static_assert(I915_CONTEXT_PARAM_ENGINES == K1_POSR_I915_PARAM_ENGINES && I915_CONTEXT_PARAM_VM == K1_POSR_I915_PARAM_VM &&
                   I915_CONTEXT_PARAM_PRIORITY == K1_POSR_I915_PARAM_PRIORITY && I915_EXEC_FENCE_OUT == K1_POSR_I915_EXEC_FENCE_OUT &&
                   I915_EXEC_RING_MASK == K1_POSR_I915_EXEC_PIERSCIEN && I915_MMAP_OFFSET_FIXED == K1_POSR_I915_MMAP_MAKS &&
                   I915_CONTEXT_MIN_USER_PRIORITY == K1_POSR_I915_PRIORYTET_MIN && I915_GEM_CREATE_EXT_SET_PAT == K1_POSR_I915_EXT_PAT &&
                   I915_CONTEXT_PARAM_PROTECTED_CONTENT == K1_POSR_I915_PARAM_PROTECTED,
               "k1_posr_i915.h: wartości z i915_drm.h");

static struct drm_i915_gem_exec_object2 bufory[K1_POSR_EXEC_BUFORY_MAKS];
static uint32_t konteksty, przestrzenie;      /* T15: a zone's contexts and address spaces are limited */
/* whose (the guest context) is each context and address space of the card: destroyed when it ends */
static uint8_t wlasciciel_ctx[K1_POSR_ID_MAKS], wlasciciel_vm[K1_POSR_ID_MAKS];

/* --- What the card can do --------------------------------------------------------------------------------------- */
static int param(int nr)
{
    int v = 0;
    struct drm_i915_getparam gp = { .param = nr, .value = &v };
    return posr_ioctl(0, DRM_IOCTL_I915_GETPARAM, &gp) == 0 ? v : -1;
}

static int karta(struct posr_karta *k)
{
    if (param(I915_PARAM_HAS_ALIASING_PPGTT) < 2)
        return K1_POSR_NIE_PPGTT;
    if (param(I915_PARAM_HAS_CONTEXT_ISOLATION) <= 0)
        return K1_POSR_NIE_IZOLACJA;
    if (param(I915_PARAM_HAS_EXEC_SOFTPIN) <= 0)
        return K1_POSR_NIE_SOFTPIN;
    if (param(I915_PARAM_HAS_EXEC_FENCE) <= 0)
        return K1_POSR_NIE_PLOTY;
    k->pci = param(I915_PARAM_CHIPSET_ID) & 0xffff;
    k->rewizja = param(I915_PARAM_REVISION) & 0xff;
    return k->pci == 0 ? K1_POSR_NIE_WERSJA : 0;
}

/* --- The requests ---------------------------------------------------------------------------------------------- */
/* Bit ctx of the banned mask in the shared memory of the guest context that made ctx: set (ban) or cleared. */
static void maska(uint32_t ctx, int ban)
{
    volatile uint8_t *w = ctx < 64 ? wspolna[wlasciciel_ctx[ctx]] : NULL;
    volatile uint64_t *m;
    if (w == NULL)
        return;
    m = (volatile uint64_t *)(volatile void *)(w + 8); /* one store (0.16.5, S4): as posr_zapisz32_naraz */
    if (ban)
        __atomic_fetch_or(m, 1ull << ctx, __ATOMIC_RELEASE);
    else
        __atomic_fetch_and(m, ~(1ull << ctx), __ATOMIC_RELEASE);
}

static void ban(uint32_t g, uint32_t ctx)
{
    (void)g; /* the context's own guest context holds its bit */
    maska(ctx, 1);
}

/* A new context or address space `id` of the current guest context: 0, or ENOSPC when K1 cannot follow its number (it
 * is destroyed at once — the card gives the lowest free number, so this never happens with honest limits). */
static int32_t nowy_id(uint8_t *wlasciciele, uint32_t id, unsigned long zniszcz)
{
    if (id < K1_POSR_ID_MAKS) {
        wlasciciele[id] = (uint8_t)posr_biezacy;
        return 0;
    }
    if (zniszcz == DRM_IOCTL_I915_GEM_CONTEXT_DESTROY) {
        struct drm_i915_gem_context_destroy d = { .ctx_id = id };
        posr_ioctl(0, zniszcz, &d);
    } else {
        struct drm_i915_gem_vm_control v = { .vm_id = id };
        posr_ioctl(0, zniszcz, &v);
    }
    return ENOSPC;
}

static void gosc_koniec(uint32_t g)
{
    for (uint32_t id = 0; id < K1_POSR_ID_MAKS; id++) {
        if (wlasciciel_ctx[id] == g) {
            struct drm_i915_gem_context_destroy d = { .ctx_id = id };
            maska(id, 0);
            posr_ioctl(0, DRM_IOCTL_I915_GEM_CONTEXT_DESTROY, &d);
            wlasciciel_ctx[id] = 0;
            konteksty -= konteksty > 0;
        }
        if (wlasciciel_vm[id] == g) {
            struct drm_i915_gem_vm_control v = { .vm_id = id };
            posr_ioctl(0, DRM_IOCTL_I915_GEM_VM_DESTROY, &v);
            wlasciciel_vm[id] = 0;
            przestrzenie -= przestrzenie > 0;
        }
    }
}

static int32_t ioctl_prosty(const struct k1_posr_prosba_ok *ok, const uint8_t *p)
{
    uint8_t arg[K1_POSR_I915_IOCTL_ARG_MAKS];
    uint32_t n = k1_posr_i915_ioctl_rozmiar(ok->ioctl), res = 0;
    int32_t ret;
    memcpy(arg, p + sizeof(struct k1_posr_i915_ioctl), n);
    if (ok->uchwyt) { /* the guest's resource → the card's handle */
        struct k1_posr_obiekt *o;
        memcpy(&res, arg, 4);
        o = k1_posr_ob(&obiekty, res);
        if (o == NULL)
            return EINVAL;
        memcpy(arg, &o->uchwyt, 4);
    }
    if ((ok->ioctl == K1_POSR_I915_IOCTL_GEM_CONTEXT_CREATE && konteksty >= K1_POSR_KONTEKSTY_MAKS) ||
        (ok->ioctl == K1_POSR_I915_IOCTL_GEM_VM_CREATE && przestrzenie >= K1_POSR_I915_VM_MAKS))
        return ENOSPC;
    ret = posr_ioctl(0, ok->ioctl, arg);
    if (ret == 0) {
        uint32_t id;
        memcpy(&id, ok->ioctl == K1_POSR_I915_IOCTL_GEM_VM_CREATE || ok->ioctl == K1_POSR_I915_IOCTL_GEM_VM_DESTROY ? arg + 12 : arg,
               4);
        if (ok->ioctl == K1_POSR_I915_IOCTL_GEM_CONTEXT_CREATE && (ret = nowy_id(wlasciciel_ctx, id,
                                                                            DRM_IOCTL_I915_GEM_CONTEXT_DESTROY)) == 0)
            konteksty++;
        if (ok->ioctl == K1_POSR_I915_IOCTL_GEM_VM_CREATE &&
            (ret = nowy_id(wlasciciel_vm, id, DRM_IOCTL_I915_GEM_VM_DESTROY)) == 0)
            przestrzenie++;
        if (ok->ioctl == K1_POSR_I915_IOCTL_GEM_CONTEXT_DESTROY) {
            konteksty -= konteksty > 0;
            maska(id, 0);
            if (id < K1_POSR_ID_MAKS)
                wlasciciel_ctx[id] = 0;
        }
        if (ok->ioctl == K1_POSR_I915_IOCTL_GEM_VM_DESTROY) {
            przestrzenie -= przestrzenie > 0;
            if (id < K1_POSR_ID_MAKS)
                wlasciciel_vm[id] = 0;
        }
    }
    if (ok->uchwyt)
        memcpy(arg, &res, 4); /* the card's handle never goes back to the guest */
    if (ok->odp > 8)
        memcpy(posr_odp + 8, arg, n);
    return ret;
}

static int32_t getparam(const uint8_t *p)
{
    struct k1_posr_i915_getparam g;
    int wartosc = -1;
    struct drm_i915_getparam gp = { 0 };
    int32_t ret;
    memcpy(&g, p, sizeof g);
    gp.param = (int)g.param, gp.value = &wartosc;
    ret = posr_ioctl(0, DRM_IOCTL_I915_GETPARAM, &gp);
    if (g.param == I915_PARAM_MMAP_GTT_VERSION && wartosc >= 5)
        wartosc = 4; /* virtio-gpu maps no part of a buffer (virglrenderer: the same) */
    memcpy(posr_odp + 12, &wartosc, 4);
    return ret;
}

static int32_t query(const uint8_t *p)
{
    struct k1_posr_i915_query q;
    struct drm_i915_query_item item = { 0 };
    struct drm_i915_query zapytanie = { 0 };
    int32_t ret;
    memcpy(&q, p, sizeof q);
    item.query_id = q.query_id, item.length = (int32_t)q.length, item.flags = q.flags;
    item.data_ptr = q.length ? (uintptr_t)(posr_odp + 16) : 0;
    zapytanie.num_items = 1, zapytanie.items_ptr = (uintptr_t)&item;
    ret = posr_ioctl(0, DRM_IOCTL_I915_QUERY, &zapytanie);
    memcpy(posr_odp + 12, &item.length, 4);
    return ret;
}

/* GEM_CREATE and GEM_CREATE_EXT: T14 — refused before the card is asked when the zone's buffers would take more. */
static int nowy_bufor(const uint8_t *p, int ext)
{
    struct k1_posr_i915_gem_create_ext c = { 0 };
    struct k1_posr_i915_regiony r = { 0 };
    struct drm_i915_gem_memory_class_instance regiony[K1_POSR_I915_REGIONY_MAKS];
    struct drm_i915_gem_create_ext_memory_regions mr = { 0 };
    struct drm_i915_gem_create_ext_set_pat pat = { 0 };
    struct drm_i915_gem_create_ext n = { 0 };
    uint8_t mapa = K1_POSR_MAPA_CACHED;
    int w;
    memcpy(&c, p, ext ? sizeof c : sizeof(struct k1_posr_i915_gem_create));
    if (!ext)
        c.gem_flags = 0, c.ext_size = 0;
    w = k1_posr_ob_moze(&obiekty, posr_biezacy, c.blob_id, c.size);
    if (w != 0)
        return w;
    n.size = c.size, n.flags = c.gem_flags;
    if (c.ext_size != 0) {
        memcpy(&r, p + sizeof c, sizeof r);
        memcpy(regiony, p + sizeof c + sizeof r, r.num_regions * sizeof regiony[0]);
        mr.base.name = I915_GEM_CREATE_EXT_MEMORY_REGIONS;
        mr.num_regions = r.num_regions, mr.regions = (uintptr_t)regiony;
        n.extensions = (uintptr_t)&mr;
        for (uint32_t i = 0; i < r.num_regions; i++)
            if (regiony[i].memory_class == I915_MEMORY_CLASS_DEVICE)
                mapa = K1_POSR_MAPA_WC;
        if (c.ext_size > sizeof r + r.num_regions * sizeof regiony[0]) { /* "PAT" after them (checked) */
            struct k1_posr_i915_pat t;
            memcpy(&t, p + sizeof c + sizeof r + r.num_regions * sizeof regiony[0], sizeof t);
            pat.base.name = I915_GEM_CREATE_EXT_SET_PAT, pat.pat_index = t.pat_index;
            mr.base.next_extension = (uintptr_t)&pat;
        }
    }
    if (posr_ioctl(0, DRM_IOCTL_I915_GEM_CREATE_EXT, &n) != 0)
        return K1_POSR_BLAD_KARTA; /* the bridge has no reply for it: the stream stops (virglrenderer: the same) */
    w = k1_posr_ob_dodaj(&obiekty, posr_biezacy, c.blob_id, n.handle, c.size, mapa);
    if (w != 0) {
        struct drm_gem_close z = { .handle = n.handle };
        posr_ioctl(0, DRM_IOCTL_GEM_CLOSE, &z);
    }
    return w;
}

/* KONTEKST: the parameters linked anew; ENGINES' engines out of our copy. */
static int32_t kontekst(const uint8_t *p, uint32_t len)
{
    static struct drm_i915_gem_context_create_ext_setparam param[K1_POSR_I915_PARAMY_MAKS];
    static uint8_t silniki[K1_POSR_I915_PARAMY_MAKS][8 + K1_POSR_I915_SILNIKI_MAKS * 4];
    struct k1_posr_i915_kontekst k;
    struct drm_i915_gem_context_create_ext c = { 0 };
    uint32_t o = sizeof k, i = 0;
    int32_t ret;
    memcpy(&k, p, sizeof k);
    memset(param, 0, sizeof param);
    for (; o < len; i++) {
        struct k1_posr_i915_setparam s;
        memcpy(&s, p + o, sizeof s);
        o += sizeof s;
        param[i].base.name = I915_CONTEXT_CREATE_EXT_SETPARAM;
        param[i].param.param = s.param.param, param[i].param.size = s.param.size, param[i].param.value = s.param.value;
        if (s.param.size != 0) { /* ENGINES (checked: the only one with a size) */
            memcpy(silniki[i], p + o, s.param.size);
            param[i].param.value = (uintptr_t)silniki[i];
            o += s.param.size;
        }
        if (i > 0)
            param[i - 1].base.next_extension = (uintptr_t)&param[i];
    }
    if (konteksty >= K1_POSR_KONTEKSTY_MAKS)
        return ENOSPC;
    c.flags = k.flags, c.extensions = i > 0 ? (uintptr_t)&param[0] : 0;
    ret = posr_ioctl(0, DRM_IOCTL_I915_GEM_CONTEXT_CREATE_EXT, &c);
    if (ret == 0 && (ret = nowy_id(wlasciciel_ctx, c.ctx_id, DRM_IOCTL_I915_GEM_CONTEXT_DESTROY)) == 0)
        konteksty++;
    memcpy(posr_odp + 12, &c.ctx_id, 4);
    return ret;
}

static int32_t execbuffer(const uint8_t *p)
{
    struct k1_posr_i915_execbuffer e;
    struct drm_i915_gem_execbuffer2 x = { 0 };
    int32_t ret;
    memcpy(&e, p, sizeof e);
    memcpy(bufory, p + sizeof e, e.buffer_count * sizeof bufory[0]);
    for (uint32_t i = 0; i < e.buffer_count; i++) {
        struct k1_posr_obiekt *o = k1_posr_ob(&obiekty, bufory[i].handle);
        if (o == NULL)
            return EINVAL;
        bufory[i].handle = o->uchwyt, bufory[i].relocs_ptr = 0;
    }
    x.buffers_ptr = (uintptr_t)bufory, x.buffer_count = e.buffer_count;
    x.batch_start_offset = e.batch_start_offset, x.batch_len = e.batch_len;
    x.flags = e.flags | I915_EXEC_FENCE_OUT, x.rsvd1 = e.context_id;
    ret = posr_ioctl(0, DRM_IOCTL_I915_GEM_EXECBUFFER2_WR, &x);
    if (ret == 0) {
        plot_nowy(posr_biezacy, 1 + (uint32_t)(e.flags & I915_EXEC_RING_MASK), (int)(int32_t)(x.rsvd2 >> 32),
                  (uint32_t)e.context_id);
        praca_dodaj(POSR_PRACA_GRAFIKA); /* 0.24.4: counted for the log (praca.c) */
    }
    if (ret == EIO) { /* T15, S39: the context was banned after it hung the card — fast graphics of this zone ends */
        ban(posr_biezacy, (uint32_t)e.context_id);
        zawieszona = 1;
    }
    return ret;
}

static void mmap_mode(const uint8_t *p)
{
    struct k1_posr_i915_mmap_mode m;
    struct k1_posr_obiekt *o;
    memcpy(&m, p, sizeof m);
    o = k1_posr_ob(&obiekty, m.res_id);
    if (o != NULL) /* unknown: nothing (virglrenderer: the same) */
        o->mapa = m.flags == I915_MMAP_OFFSET_WB ? K1_POSR_MAPA_CACHED
                  : m.flags == I915_MMAP_OFFSET_UC ? K1_POSR_MAPA_UNCACHED
                                                   : K1_POSR_MAPA_WC;
}

static int32_t busy(const uint8_t *p)
{
    struct k1_posr_i915_busy b;
    struct drm_i915_gem_busy x = { 0 };
    struct k1_posr_obiekt *o;
    int32_t ret;
    memcpy(&b, p, sizeof b);
    o = k1_posr_ob(&obiekty, b.res_id);
    if (o == NULL)
        return EINVAL;
    x.handle = o->uchwyt;
    ret = posr_ioctl(0, DRM_IOCTL_I915_GEM_BUSY, &x);
    memcpy(posr_odp + 12, &x.busy, 4);
    return ret;
}

/* Did context ctx hang the card (it was guilty in a reset)? */
static int winny(uint32_t g, uint32_t ctx)
{
    struct drm_i915_reset_stats s = { .ctx_id = ctx };
    (void)g;
    return posr_ioctl(0, DRM_IOCTL_I915_GET_RESET_STATS, &s) == 0 && s.batch_active > 0;
}

/* Where `ret` is in a reply: after the header (4 bytes) — at 4 for IOCTL and EXECBUFFER, after a pad at 8 for the others. */
static uint32_t miejsce_ret(uint32_t cmd)
{
    return cmd == K1_POSR_I915_IOCTL || cmd == K1_POSR_I915_EXECBUFFER ? 4 : 8;
}

/* A refusal in the reply (its fixed part up to `ret`): EINVAL, as the kernel refuses an ioctl (i915: ret = errno). */
static uint32_t odmowa(uint32_t cmd)
{
    int32_t ret = EINVAL;
    uint32_t m = miejsce_ret(cmd);
    memset(posr_odp, 0, m + 4);
    memcpy(posr_odp + m, &ret, 4);
    return m + 4;
}

/* One checked request: 0 (its reply, if any, written) or K1_POSR_BLAD_*. */
static int wykonaj(const struct k1_posr_prosba_ok *ok, const uint8_t *p)
{
    int32_t ret = 0;
    memset(posr_odp, 0, ok->odp);
    switch (ok->cmd) {
    case K1_POSR_I915_IOCTL:
        ret = ioctl_prosty(ok, p);
        break;
    case K1_POSR_I915_GETPARAM:
        ret = getparam(p);
        break;
    case K1_POSR_I915_QUERY:
        ret = query(p);
        break;
    case K1_POSR_I915_GEM_CREATE:
    case K1_POSR_I915_GEM_CREATE_EXT:
        return nowy_bufor(p, ok->cmd == K1_POSR_I915_GEM_CREATE_EXT);
    case K1_POSR_I915_KONTEKST:
        ret = kontekst(p, ok->len);
        break;
    case K1_POSR_I915_EXECBUFFER:
        ret = execbuffer(p);
        break;
    case K1_POSR_I915_MMAP_MODE:
        mmap_mode(p);
        return 0;
    default: /* BUSY */
        ret = busy(p);
        break;
    }
    memcpy(posr_odp + miejsce_ret(ok->cmd), &ret, 4);
    posr_odpowiedz(ok);
    return 0;
}

const struct rodzina rodzina_I915 = {
    .nr = K1_POSR_RODZINA_I915,
    .naglowek = sizeof(struct k1_posr_i915_wspolna),
    .karta = karta,
    .sprawdz = k1_posr_i915_sprawdz,
    .wykonaj = wykonaj,
    .odmowa = odmowa,
    .gosc_koniec = gosc_koniec,
    .winny = winny,
    .zawieszony = ban,
};
