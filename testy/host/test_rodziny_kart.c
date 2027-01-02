/* K1 — the families of graphics cards (0.31.5, ADR 0126): the table (k1_rodziny_kart.h) and the contract every family the
 * broker serves keeps (posrednik.h: struct rodzina). The broker's own files run here as they are, with a card that is not
 * there (karta_falszywa.h) — the same course for each family: the card's answer, a guest context with its shared
 * memory, a context, buffers, a submission with its fence, a buffer shared between two guest contexts, refusals, a hang,
 * the end — and at the end nothing of the zone may be left on the card.
 * A new family: its requests in PROBY below (a row MOST without them does not compile). */
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../../src/posrednik/posrednik.h"
#include "k1_posr_amdgpu.h"
#include "k1_posr_i915.h"
#include "k1_test_host.h"
#include "karta_falszywa.h"

#define WSPOLNA 65536u

/* --- what the broker's files need of main.c and wysylka.c ----------------------------------------------------------- */
const struct silnik silnik_falszywy = { "test", karta_ioctl };
const struct silnik *silnik = &silnik_falszywy;
int zawieszona;
static struct k1_komunikat ostatni;
static unsigned wyslane;

void wyslij(struct k1_komunikat k, int fd)
{
    ostatni = k, wyslane++;
    (void)fd;
}
void wysylka_pchnij(int czekaj)
{
    (void)czekaj;
}
int wysylka_czeka(void)
{
    return 0;
}

/* --- the requests of each family ------------------------------------------------------------------------------------ */
static uint8_t s[4096]; /* one stream */
static uint32_t dl, seqno;

static struct k1_posr_naglowek glowka(uint32_t cmd, uint32_t len)
{
    memset(s, 0, sizeof s);
    dl = len;
    return (struct k1_posr_naglowek){ cmd, len, ++seqno, 0 };
}

static void i915_bufor(uint32_t blob, uint64_t rozmiar)
{
    struct k1_posr_i915_gem_create c = { .size = rozmiar, .blob_id = blob };
    c.h = glowka(K1_POSR_I915_GEM_CREATE, sizeof c);
    memcpy(s, &c, sizeof c);
}
static void i915_kontekst(void)
{
    struct k1_posr_i915_kontekst k = { .flags = 0 };
    k.h = glowka(K1_POSR_I915_KONTEKST, sizeof k);
    memcpy(s, &k, sizeof k);
}
static void i915_zgloszenie(uint32_t ctx, uint32_t res)
{
    struct k1_posr_i915_execbuffer e = { .context_id = ctx, .buffer_count = 1, .batch_len = 64 };
    struct k1_posr_i915_obiekt_exec o = { .handle = res, .offset = 0x100000, .flags = 1u << 4 };
    e.h = glowka(K1_POSR_I915_EXECBUFFER, sizeof e + sizeof o);
    memcpy(s, &e, sizeof e), memcpy(s + sizeof e, &o, sizeof o);
}
static void amd_bufor(uint32_t blob, uint64_t rozmiar)
{
    struct k1_posr_amd_gem_new n = { .blob_id = blob, .alloc_size = rozmiar, .preferred_heap = 0x2 };
    n.h = glowka(K1_POSR_AMD_GEM_NEW, sizeof n);
    memcpy(s, &n, sizeof n);
}
static void amd_kontekst(void)
{
    struct k1_posr_amd_create_ctx k = { .priority_id = 0 };
    k.h = glowka(K1_POSR_AMD_CREATE_CTX, sizeof k);
    memcpy(s, &k, sizeof k);
}
static void amd_zgloszenie(uint32_t ctx, uint32_t res)
{
    struct k1_posr_amd_cs_submit c = { .ctx_id = ctx, .num_chunks = 2, .ring_idx = 1 };
    struct k1_posr_amd_opis o[2] = { { K1_POSR_AMD_CHUNK_BO, sizeof(struct k1_posr_amd_bo) / 4, 0 },
                                     { K1_POSR_AMD_CHUNK_IB, sizeof(struct k1_posr_amd_ib) / 4, 8 } };
    struct k1_posr_amd_bo b = { res, 0 };
    struct k1_posr_amd_ib i = { .va_start = 0x800001000ull, .ib_bytes = 256 };
    c.h = glowka(K1_POSR_AMD_CS_SUBMIT, sizeof c + sizeof o + sizeof b + sizeof i);
    memcpy(s, &c, sizeof c), memcpy(s + sizeof c, o, sizeof o);
    memcpy(s + sizeof c + sizeof o, &b, sizeof b), memcpy(s + sizeof c + sizeof o + sizeof b, &i, sizeof i);
}

/* A family's requests: a new buffer named `blob`, a new context (its id in the reply at `id`), a submission of context
 * ctx that uses resource res, on timeline `os`; the errno of the card when a context of its hung it; where `ret` is in a
 * reply and its sign (i915: errno, amdgpu: −errno). */
struct proba {
    void (*bufor)(uint32_t blob, uint64_t rozmiar);
    void (*kontekst)(void);
    void (*zgloszenie)(uint32_t ctx, uint32_t res);
    uint32_t id, ret_kontekstu, ret_zgloszenia, os;
    int zawieszenie, znak;
};
static const struct proba proba_I915 = { i915_bufor, i915_kontekst, i915_zgloszenie, 12, 8, 4, 1, EIO, 1 };
static const struct proba proba_AMDGPU = { amd_bufor, amd_kontekst, amd_zgloszenie, 8, 4, 4, 1, ECANCELED, -1 };
#define X_PROBA_MOST(n) &proba_##n
#define X_PROBA_BEZ(n) NULL
#define X_PROBA(n, nr, sterownik, producent, pci, most, ...) [nr] = X_PROBA_##most(n),
static const struct proba *const PROBY[K1_POSR_RODZINA_MAKS + 1] = { K1_RODZINY_KART(X_PROBA) };

/* --- the course ------------------------------------------------------------------------------------------------------ */
static const struct proba *pr;

static int32_t slij(uint32_t g, int32_t *zrobione)
{
    *zrobione = 0;
    return posr_prosby(s, dl, g, zrobione);
}
static uint32_t odp32(uint32_t g, uint32_t o)
{
    return posr_czytaj32(wspolna[g] + rodzina->naglowek + o);
}
/* The guest's `len` of its reply's place (the broker writes at most that much). */
static void miejsce(uint32_t g, uint32_t n)
{
    posr_zapisz32(wspolna[g] + rodzina->naglowek, n);
}

static void nowa_wspolna(uint32_t g)
{
    int fd = memfd_create("wspolna", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    EXPECT(ftruncate(fd, WSPOLNA) == 0);
    EXPECT(posr_wspolna(g, fd, WSPOLNA) == K1_POSR_BLAD_OKNO); /* not sealed: it could shrink under the broker */
    EXPECT(fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) == 0);
    EXPECT(posr_wspolna(g, fd, WSPOLNA) == 0 && posr_wspolna(g, fd, WSPOLNA) == K1_POSR_BLAD_OKNO); /* once */
    close(fd);
    EXPECT(posr_czytaj32(wspolna[g] + K1_POSR_WSPOLNA_ODP) == rodzina->naglowek);
}

static uint32_t nowy_kontekst(uint32_t g)
{
    int32_t n;
    pr->kontekst();
    miejsce(g, 64);
    EXPECT(slij(g, &n) == 0 && n == 1 && odp32(g, pr->ret_kontekstu) == 0);
    EXPECT(posr_czytaj32(wspolna[g] + K1_POSR_WSPOLNA_SEQNO) == seqno);
    return odp32(g, pr->id);
}

static void nowy_bufor(uint32_t g, uint32_t blob, uint32_t res)
{
    int32_t n;
    pr->bufor(blob, 1 << 20);
    EXPECT(slij(g, &n) == 0 && n == 1);
    if (res != 0)
        EXPECT(k1_posr_ob_przypnij(&obiekty, g, blob, res, 1 << 20) == 0);
}

/* A submission: what it says in the reply (0 or the card's errno, whatever the family's sign). */
static int zglos(uint32_t g, uint32_t ctx, uint32_t res)
{
    int32_t n;
    pr->zgloszenie(ctx, res);
    miejsce(g, 64);
    EXPECT(slij(g, &n) == 0 && n == 1);
    return pr->znak * (int32_t)odp32(g, pr->ret_zgloszenia);
}

static void plot(uint32_t g, uint64_t nr)
{
    struct pollfd p[K1_POSR_PLOTY_MAKS];
    int n;
    ostatni.typ = 0;
    plot_czekaj(g, pr->os, nr);
    n = plot_deskryptory(p, K1_POSR_PLOTY_MAKS);
    EXPECT(n == 1 && poll(p, (nfds_t)n, 1000) == 1); /* the batch's own fence is waited for */
    plot_gotowe(p, n);
    EXPECT(ostatni.typ == K1_KOM_POSR_PLOT_GOTOWY && k1_kom_u64(ostatni.a, ostatni.b) == nr && (uint32_t)ostatni.c == g);
}

/* A request the check refuses, whatever it holds: answered (the guest never waits for ever), with its number done, and
 * the next one of the stream goes on. Every request of the family, its fields all ones; and no call of the card made. */
static void odmowy(uint32_t g)
{
    unsigned bylo = kf.wywolania;
    for (uint32_t cmd = 1; cmd <= 64; cmd++)
        for (uint32_t len = sizeof(struct k1_posr_naglowek); len <= 256; len += 4) {
            struct k1_posr_naglowek h = { cmd, len, ++seqno, 0 };
            struct k1_posr_prosba_ok ok;
            int32_t n = 0;
            int r;
            memset(s, 0xff, sizeof s);
            memcpy(s, &h, sizeof h);
            dl = len;
            r = rodzina->sprawdz(s, dl, WSPOLNA - rodzina->naglowek, &ok);
            EXPECT(r != 0 && r >= K1_POSR_BLAD_MIN && (ok.len == 0 || ok.len == len));
            miejsce(g, 512);
            EXPECT(slij(g, &n) == r && n == 0);
            if (ok.len == 0)
                continue;
            EXPECT(posr_czytaj32(wspolna[g] + K1_POSR_WSPOLNA_SEQNO) == seqno);
            if (ok.odp != 0) { /* EINVAL in the reply, with the family's sign */
                uint32_t odp = posr_czytaj32(wspolna[g] + rodzina->naglowek);
                EXPECT(odp >= 8 && odp <= 16 && abs((int32_t)odp32(g, odp - 4)) == EINVAL);
            }
        }
    EXPECT(kf.wywolania == bylo);
}

static void nowa_karta(int nr)
{
    memset(&kf, 0, sizeof kf);
    memset(&obiekty, 0, sizeof obiekty);
    kf.rodzina = nr;
    kf.pliki = k1_rodzina_kart(nr)->pliki_na_goscia ? (2u << K1_POSR_GOSCIE) - 1 : 1;
    zawieszona = 0;
}

static void odpowiedz_karty(int nr)
{
    const struct k1_rodzina_kart *w = k1_rodzina_kart(nr);
    struct posr_karta k = posr_karta(1);
    EXPECT(k.stan == K1_POSR_KARTA_UMIE && k.powod == 0 && k.pci > 0 && k.pci <= 0xffff && k.wersja > 0);
    EXPECT(rodzina == posr_rodziny[nr] && rodzina->nr == nr);
    for (int i = w->cechy; i < K1_POSR_CECHY_MAKS; i++)
        EXPECT(k.cechy[i] == 0); /* only as many as the row says */
    if (w->pliki_na_goscia) {
        kf.pliki &= ~(1u << 7); /* guest context 7's file is missing: a zone's broker does not start */
        k = posr_karta(1);
        EXPECT(k.stan == K1_POSR_KARTA_NIE && k.powod == K1_POSR_NIE_PLIKI);
        kf.pliki = 1;
        EXPECT(posr_karta(0).stan == K1_POSR_KARTA_UMIE); /* the question at boot has one file */
        nowa_karta(nr);
    }
    kf.pliki = 0;
    EXPECT(posr_karta(1).stan == K1_POSR_KARTA_BRAK); /* /dev/null */
    nowa_karta(nr);
    EXPECT(posr_karta(1).stan == K1_POSR_KARTA_UMIE);
}

/* 0.32.3 (ADR 0130): Radeons before GCN 3 show the desktop, but no zone draws with them. */
static void stare_radeony(void)
{
    static const uint32_t bez[] = { AMDGPU_FAMILY_SI, AMDGPU_FAMILY_CI, AMDGPU_FAMILY_KV }, z[] = { AMDGPU_FAMILY_VI, AMDGPU_FAMILY_CZ };
    nowa_karta(K1_POSR_RODZINA_AMDGPU);
    for (size_t i = 0; i < sizeof bez / sizeof bez[0]; i++) {
        struct posr_karta k;
        kf.generacja = bez[i];
        k = posr_karta(1);
        EXPECT(k.stan == K1_POSR_KARTA_NIE && k.powod == K1_POSR_NIE_MOST);
    }
    for (size_t i = 0; i < sizeof z / sizeof z[0]; i++) {
        kf.generacja = z[i];
        EXPECT(posr_karta(1).stan == K1_POSR_KARTA_UMIE);
    }
}

static void przebieg(int nr)
{
    uint32_t c1, c2;
    int32_t n;
    pr = PROBY[nr];
    nowa_karta(nr);
    odpowiedz_karty(nr);
    nowa_wspolna(1), nowa_wspolna(2);
    c1 = nowy_kontekst(1), c2 = nowy_kontekst(2);
    nowy_bufor(1, 1, 10), nowy_bufor(1, 2, 11), nowy_bufor(2, 1, 20);
    nowy_bufor(2, 9, 0); /* never given a resource number: goes with its guest context */
    EXPECT(zglos(1, c1, 10) == 0 && kf.zgloszenia == 1);
    plot(1, 77);
    EXPECT(posr_bufor(10) == 0 && ostatni.typ == K1_KOM_POSR_DMABUF && ostatni.obiekt == 10); /* to the VMM */
    EXPECT(zglos(2, c2, 10) == 0 && zglos(1, c1, 10) == 0); /* guest context 2 draws from the buffer of 1 */
    plot(2, 5), plot(1, 78);
    EXPECT(zglos(1, c1, 12) == EINVAL && kf.zgloszenia == 3); /* an unknown resource: refused, the card not asked */
    odmowy(1);
    kf.brak_pamieci = ENOMEM; /* the card has no memory: the stream stops with an answer, nothing stays behind */
    pr->bufor(5, 1 << 20);
    EXPECT(slij(1, &n) == K1_POSR_BLAD_KARTA && n == 0);
    kf.brak_pamieci = 0;
    pr->bufor(6, K1_POSR_PAMIEC); /* T14: over the zone's limit — the card is not asked */
    EXPECT(slij(1, &n) < 0 && n == 0);
    posr_gosc_koniec(1); /* a process ended: its buffers live on in the other one */
    EXPECT(zglos(2, c2, 10) == 0 && posr_bufor(11) == 0);
    nowa_wspolna(1);
    c1 = nowy_kontekst(1);
    EXPECT(zglos(1, c1, 20) == 0);
    EXPECT(zawieszona == 0);
    kf.odmowa = pr->zawieszenie, kf.zawiesza = 1; /* T15, S39: a context of the zone hangs the card */
    EXPECT(zglos(1, c1, 20) == pr->zawieszenie && zawieszona == 1);
    zawieszona = 0;
    posr_gosc_koniec(1), posr_gosc_koniec(2);
    EXPECT(posr_zwolnij(10) == 0 && posr_zwolnij(11) == 0 && posr_zwolnij(20) == 0 && posr_zwolnij(10) == K1_POSR_BLAD_ZASOB);
    EXPECT(kf_otwarte() == 0 && obiekty.pamiec == 0); /* nothing of the zone is left on the card */
    EXPECT(kf.zle_uchwyty == 0); /* no handle of another file, none twice */
    EXPECT(kf.spoza_listy == 0); /* its sandbox lets every call through */
}

/* --- the table -------------------------------------------------------------------------------------------------------- */
static void tabela(void)
{
    int mostow = 0;
    for (int nr = 1; nr <= K1_POSR_RODZINA_MAKS; nr++) {
        const struct k1_rodzina_kart *w = k1_rodzina_kart(nr);
        const struct rodzina *r = posr_rodziny[nr];
        EXPECT(w->nr == nr && w->sterownik[0] && k1_rodzina_sterownika(w->sterownik) == w && k1_producent_kart(w->pci));
        EXPECT((r != NULL) == (w->most != 0) && (PROBY[nr] != NULL) == (w->most != 0));
        for (int i = 1; i < nr; i++)
            EXPECT(strcmp(k1_rodzina_kart(i)->sterownik, w->sterownik) != 0);
        if (!w->most) /* nothing of the bridge is promised */
            EXPECT(w->kontekst == 0 && w->filmy == K1_DROGA_PROCESOR);
        if (r == NULL)
            continue;
        mostow++;
        EXPECT(r->nr == nr && r->naglowek >= 8 && r->naglowek % 8 == 0 && r->naglowek < K1_POSR_WSPOLNA_MIN / 2);
        EXPECT(r->karta && r->sprawdz && r->wykonaj && r->odmowa && r->gosc_koniec && r->winny && r->zawieszony);
    }
    EXPECT(mostow >= 2);
    EXPECT(k1_rodzina_kart(0)->nr == 0 && k1_rodzina_kart(-1)->nr == 0 && k1_rodzina_kart(K1_POSR_RODZINA_MAKS + 1)->nr == 0);
    EXPECT(k1_rodzina_kart(0)->most == 0 && k1_rodzina_kart(0)->warstwa == 0 && k1_rodzina_kart(0)->sterownik[0] == '?');
    EXPECT(k1_rodzina_sterownika(NULL)->nr == 0 && k1_rodzina_sterownika("")->nr == 0);
    EXPECT(k1_rodzina_sterownika("radeo")->nr == 0 && k1_rodzina_sterownika("i91")->nr == 0);
    EXPECT(k1_rodzina_sterownika("radeon")->nr != 0 && k1_rodzina_sterownika("radeon")->most == 0); /* the picture alone (ADR 0138) */
    EXPECT(k1_producent_kart(0x10de) && k1_producent_kart(0x8086) && !k1_producent_kart(0x1234) && !k1_producent_kart(0));
}

/* A driver without a bridge, an unknown one, a card of i915 that does not keep the zones apart (X230). */
static void karty_bez_mostu(void)
{
    static const struct {
        int cecha, powod;
    } braki[] = { { I915_PARAM_HAS_ALIASING_PPGTT, K1_POSR_NIE_PPGTT },
                  { I915_PARAM_HAS_CONTEXT_ISOLATION, K1_POSR_NIE_IZOLACJA },
                  { I915_PARAM_HAS_EXEC_SOFTPIN, K1_POSR_NIE_SOFTPIN },
                  { I915_PARAM_HAS_EXEC_FENCE, K1_POSR_NIE_PLOTY },
                  { I915_PARAM_CHIPSET_ID, K1_POSR_NIE_WERSJA } };
    for (int nr = 0; nr <= K1_POSR_RODZINA_MAKS; nr++) {
        struct posr_karta k;
        if (posr_rodziny[nr] != NULL)
            continue;
        nowa_karta(nr);
        k = posr_karta(1);
        EXPECT(k.stan == K1_POSR_KARTA_NIE && k.powod == K1_POSR_NIE_WERSJA && k.pci == 0);
    }
    nowa_karta(K1_POSR_RODZINA_I915);
    for (size_t i = 0; i < sizeof braki / sizeof braki[0]; i++) {
        struct posr_karta k;
        kf.cecha = braki[i].cecha;
        k = posr_karta(1);
        EXPECT(k.stan == K1_POSR_KARTA_NIE && k.powod == braki[i].powod);
    }
}

int main(void)
{
    tabela();
    karty_bez_mostu();
    stare_radeony();
    for (int nr = 1; nr <= K1_POSR_RODZINA_MAKS; nr++)
        if (posr_rodziny[nr] != NULL)
            przebieg(nr);
    return K1_TEST_KONIEC("test_rodziny_kart");
}
