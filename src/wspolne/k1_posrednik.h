/* K1 — the graphics broker (0.10.9 step 5, ADR 0049 pkt 7; plan 0.10.9 T10–T15, S37): what every family of cards has in
 * common — the transport, the header of a request, the buffers' table, the limits, what the card can do — shared by the
 * broker (src/posrednik), nadzorca, the VMM of a zone and the test program. The requests of a family: k1_posr_<driver>.h
 * (i915, amdgpu); the families themselves: k1_rodziny_kart.h.
 *
 * Fast graphics: in the zone runs a real driver of the card (Mesa) and builds its work itself; what crosses into K1 are
 * the simple requests of the bridge "native context" — create a buffer, share it, run a batch, wait for it. The broker
 * (usługa "posrednik", one per zone, its own UID and cgroup) checks each request field by field (the family's file: the
 * rules and the checks) and only then hands it to the card (the render node from nadzorca). The card itself keeps the
 * zones' work apart — on a card that does not the broker does not start (K1_POSR_NIE_*). The memory of one zone's buffers
 * is limited (T14).
 *
 * Transport: k1_komunikat (POSR_* types, directions K1_KIER_DO_POSREDNIKA / K1_KIER_OD_POSREDNIKA) + memfd from the
 * client: the window (POSR_OKNO, K1_POSR_OKNO bytes) into which the client copies a stream of requests (the guest's
 * submit), and the shared memory of the bridge (POSR_WSPOLNA — the blob 0 of the guest: the last request done and the
 * replies), all sealed against shrinking and growing.
 * Guest contexts (0.10.9 step 6): every process of the zone that opens the card (Firefox: its GL test at the start, its
 * GPU process; Mesa: one virtio-gpu context per open) is a context of its own on the guest's side — its shared memory,
 * its blob numbers, its timelines of fences. The VMM numbers them 1..K1_POSR_GOSCIE (the "gosc" of the messages) and
 * says when one ends (POSR_GOSC_KONIEC: its contexts and address spaces of the card go, its buffers not yet given a
 * resource number too). Resources are the zone's (the guest kernel numbers them for the whole device). The broker COPIES the stream out of the window before it checks a
 * single byte; into the shared memory it only writes (a reply is built in its own memory first). Every structure has a
 * fixed layout (no bit fields, no pointers of K1; _Static_assert) and is read with memcpy (no alignment assumed). Native
 * byte order (one machine). */
#ifndef K1_POSREDNIK_H
#define K1_POSREDNIK_H

#include <stddef.h>
#include <stdint.h>

#include "k1_rodziny_kart.h" /* K1_POSR_RODZINA_* */

/* The header of every request (vdrm_ccmd_req) and of every reply (vdrm_ccmd_rsp). `len` — the whole request with its
 * header, a multiple of 4 (virglrenderer: the i915 bridge aligns to 4); `rsp_off` — where in the replies' area of the
 * shared memory the reply goes (a multiple of 4; the reply must fit there whole). */
struct k1_posr_naglowek {
    uint32_t cmd, len, seqno, rsp_off;
};
struct k1_posr_odp {
    uint32_t len; /* the guest's size of the reply's place: we write at most that much */
};
/* The beginning of the shared memory is the family's (vdrm_shmem and what follows it), but its first two words are the same
 * everywhere: the last request done, and where the replies' area starts (the size of the family's header). */
#define K1_POSR_WSPOLNA_SEQNO 0
#define K1_POSR_WSPOLNA_ODP 4

/* --- Limits (K1's; the card may allow more) ---------------------------------------------------------------------- */
#define K1_POSR_PROSBY_BAJTY (1u << 20)   /* one stream of requests (the window) */
#define K1_POSR_OKNO (4u * K1_POSR_PROSBY_BAJTY) /* the window: streams one behind another (POSR_PROSBY e; ADR 0099) */
#define K1_POSR_WSPOLNA_MIN 4096u         /* the shared memory of the bridge: 4 KiB .. 1 MiB */
#define K1_POSR_WSPOLNA_MAKS (1u << 20)
#define K1_POSR_ZASOBY_MAKS 16384u        /* the guest's resource numbers 1..16383 (the guest kernel gives the lowest free) */
#define K1_POSR_CZEKAJACE_MAKS 512u       /* buffers created, not yet given a resource number */
#define K1_POSR_BUFOR_MAKS (512ull << 20) /* one buffer */
/* T14: every buffer of one zone together (counted before the card is asked); the sandbox adds the code and the window.
 * The guest's memory has its own limit — this one is the card's memory the zone may take on top of it. */
#define K1_POSR_PAMIEC (768ull << 20)
/* 0.20.0 (the GPU report, G2): a zone's limit grows with the computer — a quarter of its memory, from K1_POSR_PAMIEC up to
 * K1_POSR_PAMIEC_MAKS (heavy pages and WebGL games ran out of 768 MiB on a 16 GB laptop); nadzorca gives it to the broker
 * as its third argument. K1_POSR_ZAPAS: the broker's own memory on top (its sandbox). */
#define K1_POSR_PAMIEC_MAKS (4ull << 30)
#define K1_POSR_ZAPAS (128ull << 20)
uint64_t k1_posr_pamiec(uint64_t ram); /* RAM in bytes → the limit in bytes, whole MiB */
#define K1_POSR_ODP_MAKS (16u + (64u << 10)) /* the longest reply of any family (a query of 64 KiB) */
#define K1_POSR_EXEC_BUFORY_MAKS 4096u    /* buffers of one batch */
#define K1_POSR_KONTEKSTY_MAKS 64u        /* contexts of one zone (the banned mask has 64 bits) */
#define K1_POSR_PIERSCIENIE 65            /* the timelines of fences: 0 (none) and 1 + the batch's engine 0..63 */
#define K1_POSR_PLOTY_MAKS 256u           /* fences waiting at once */
#define K1_POSR_GOSCIE 16                 /* guest contexts at once (processes of the zone with the card open) */
#define K1_POSR_ID_MAKS 256u              /* the card's context and address space numbers K1 follows (whose they are) */

/* --- The checks: pure, no card ----------------------------------------------------------------------------------- */
/* What failed (K1_KOM_POSR_WYNIK b; the stream of requests stops at the first failed one, as in virglrenderer). A refusal
 * of the kernel is not a failure: it goes back to the guest in the reply (ret = its errno). */
enum k1_posr_blad {
    K1_POSR_BLAD_FORMAT = -1,  /* a header: length, alignment, the place of the reply */
    K1_POSR_BLAD_PROSBA = -2,  /* an unknown request or ioctl */
    K1_POSR_BLAD_POLE = -3,    /* a field outside what K1 lets through */
    K1_POSR_BLAD_ZASOB = -4,   /* an unknown resource or blob number, or one already in use */
    K1_POSR_BLAD_PAMIEC = -5,  /* T14: more memory than K1_POSR_PAMIEC */
    K1_POSR_BLAD_OKNO = -6,    /* the window or the shared memory missing or wrong */
    K1_POSR_BLAD_KARTA = -7,   /* the card did not do it (no card: the test engine; a buffer not shared) */
    K1_POSR_BLAD_LIMIT = -8,   /* too many contexts, address spaces, buffers waiting or fences */
};
#define K1_POSR_BLAD_MIN K1_POSR_BLAD_LIMIT

/* One request, checked: its kind, length, reply place and length, and — for i915's IOCTL — which ioctl. */
struct k1_posr_prosba_ok {
    uint32_t cmd, len, seqno, rsp_off;
    uint32_t odp;   /* the reply's length (the fixed part + what follows: IOCTL out, QUERY's length) */
    uint32_t ioctl; /* i915 IOCTL: the ioctl's number (K1_POSR_I915_IOCTL_*); 0 otherwise */
    int uchwyt;     /* i915 IOCTL: its argument starts with a resource number */
};
/* What the check of every family does the same way (a family adds its table and its fields). `w` — the family's table by
 * the request's number (0..ile: row 0 unused): the length of the fixed part, 1: more may follow it, the reply's fixed
 * part. The header (length, alignment, a known number), then `pola` — the request's fields (it adds to ok->odp what
 * follows the reply's fixed part) — then whether the reply fits in the `odp_miejsce` bytes of the replies' area.
 * Returns 0 or K1_POSR_BLAD_*; ok->len 0: the header itself is wrong (where the next request starts is not known). */
struct k1_posr_wiersz {
    uint32_t stala, zmienna, odp;
};
typedef int k1_posr_pola(uint32_t cmd, const uint8_t *p, uint32_t len, struct k1_posr_prosba_ok *ok);
int k1_posr_sprawdz(const struct k1_posr_wiersz *w, uint32_t ile, k1_posr_pola *pola, const uint8_t *p, size_t n,
                    uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok);
uint32_t k1_posr_u32(const uint8_t *p, size_t o); /* a field at offset o, no alignment assumed */
uint64_t k1_posr_u64(const uint8_t *p, size_t o);
int k1_posr_res_dobry(uint32_t r); /* a resource number the guest may have: 1..K1_POSR_ZASOBY_MAKS - 1 */
/* The broker's buffers (T14): the guest names a new buffer by its blob number; when it creates a resource of it, the
 * buffer gets the resource number (res_id) the requests use from then on. The memory of all of them is counted. */
struct k1_posr_obiekt {
    uint64_t rozmiar;
    uint32_t uchwyt; /* the card's GEM handle (0: no buffer) */
    uint32_t blob;
    uint8_t mapa;    /* K1_POSR_MAPA_*: how the guest maps it */
    uint8_t gosc;    /* the guest context whose blob number it is (1..K1_POSR_GOSCIE) */
    uint8_t gdzie;   /* which card file holds uchwyt: 0 home (FD_KARTA), 1..K1_POSR_GOSCIE guest context's file */
};
enum { K1_POSR_MAPA_CACHED = 1, K1_POSR_MAPA_UNCACHED = 2, K1_POSR_MAPA_WC = 3 }; /* VIRGL_RENDERER_MAP_CACHE_* */
struct k1_posr_obiekty {
    struct k1_posr_obiekt zasoby[K1_POSR_ZASOBY_MAKS]; /* by res_id */
    struct k1_posr_obiekt czekajace[K1_POSR_CZEKAJACE_MAKS]; /* created, not yet given a res_id */
    uint64_t pamiec;
    uint64_t limit; /* 0.20.0 (G2): this zone's limit for pamiec (k1_posr_pamiec); 0: K1_POSR_PAMIEC */
};
/* May guest context `gosc` create a buffer of `rozmiar` with its blob number `blob`: 0 or K1_POSR_BLAD_* (before the
 * card is asked). Blob numbers are per guest context (each process of the zone counts its own from 1). */
int k1_posr_ob_moze(const struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint64_t rozmiar);
int k1_posr_ob_dodaj_w(struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint32_t uchwyt, uint64_t rozmiar,
                       uint8_t mapa, uint8_t gdzie);
int k1_posr_ob_dodaj(struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint32_t uchwyt, uint64_t rozmiar,
                     uint8_t mapa);
/* The buffer of blob `blob` of `gosc` becomes resource `res` (the guest's size must agree): 0 or K1_POSR_BLAD_ZASOB. */
int k1_posr_ob_przypnij(struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint32_t res, uint64_t rozmiar);
/* Guest context `gosc` ended: one of its buffers not yet given a resource number goes — its handle (to close), or 0
 * when none is left (call until 0). `*gdzie` (if non-NULL): which card file holds it. */
uint32_t k1_posr_ob_usun_czekajacy(struct k1_posr_obiekty *t, uint32_t gosc, uint8_t *gdzie);
struct k1_posr_obiekt *k1_posr_ob(struct k1_posr_obiekty *t, uint32_t res); /* NULL: no such resource */
/* Resource `res` goes: its handle (to close), or 0. */
uint32_t k1_posr_ob_usun(struct k1_posr_obiekty *t, uint32_t res);

/* --- What the card can do (the broker's first message, nadzorca's question at boot) ------------------------------- */
enum k1_posr_karta {
    K1_POSR_KARTA_SPRAWDZA = 0, /* nadzorca → Ustawienia only: not known yet */
    K1_POSR_KARTA_BRAK = 1,     /* no card of a family K1 knows (a virtual machine, another card) */
    K1_POSR_KARTA_NIE = 2,      /* a card that cannot keep the zones apart (the reason: K1_POSR_NIE_*) */
    K1_POSR_KARTA_UMIE = 3,     /* fast graphics possible */
    K1_POSR_KARTA_BLAD = 4,     /* nadzorca → Ustawienia only: the question ended without an answer (code) */
};
#define K1_POSR_KARTA_MAKS 4
enum k1_posr_nie { /* why not (POSR_UMIE b with NIE) — one check each, in this order */
    K1_POSR_NIE_WERSJA = 1,   /* DRM_IOCTL_VERSION failed, a driver without a bridge, or one too old / its card not working
                               * (amdgpu older than 3.40) */
    K1_POSR_NIE_PPGTT = 2,    /* I915_PARAM_HAS_ALIASING_PPGTT < 2: no address space per client (Ivy Bridge — X230) */
    K1_POSR_NIE_IZOLACJA = 3, /* I915_PARAM_HAS_CONTEXT_ISOLATION 0 */
    K1_POSR_NIE_SOFTPIN = 4,  /* I915_PARAM_HAS_EXEC_SOFTPIN 0 (iris needs pinned addresses) */
    K1_POSR_NIE_PLOTY = 5,    /* I915_PARAM_HAS_EXEC_FENCE 0 (no out-fence) */
    K1_POSR_NIE_PLIKI = 6,    /* a family with a file per guest context (NA_GOSCIA): a zone's broker without all of them */
    K1_POSR_NIE_MOST = 7,     /* 0.31.5: a card K1 knows by its driver, but its bridge does not exist yet (nadzorca says it);
                               * 0.32.3: a Radeon older than GCN 3 (the broker says it) */
};
#define K1_POSR_NIE_MAKS 7
/* The test engine (src/posrednik/testowy.c — test image only): a batch of this length "hangs the card". */
#define K1_POSR_TEST_ZAWIESZENIE 0x7fff0000u

/* Why a broker ended (its exit code — nadzorca logs the reason; posrednik.c). */
#define K1_POSR_KONIEC_ZAWIESZENIE 3 /* a context of the zone hung the card: fast graphics of this zone ends (T15, S39) */

#endif
