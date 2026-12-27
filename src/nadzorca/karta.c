/* K1 nadzorca — the services of the graphics card (0.10.9, ADR 0049 pkt 2): what the film decoder (filmy.c, step 2) and
 * the graphics broker (posrednik.c, step 5) share. The render node of the card is opened here and given only to them —
 * never to ekran (it keeps the card node, DRM master), an application or a VMM. Which card: K1_RODZINY_KART
 * (k1_rodziny_kart.h) — the film decoder the one whose films it decodes, the broker one whose family it serves
 * (k1_karta_grafiki; ADR 0080: the card of the screen first, then the stronger one; 0.31.5: a card that said it cannot
 * is passed over). Another card, a virtual machine: "no card", nothing starts.
 * Each of them runs once at boot (the question: what the card can do) and once per zone (its own profile, UID and cgroup:
 * the zone's row + the service's base profile), with fd 3 = a new channel to its client, fd 4 = the render node or
 * /dev/null (a zone's broker of a family with a file per guest context: fd 5 and on the same node again). */
#include "nadzorca.h"

#include <libgen.h>

#include "k1_karty.h"

#define WEZEL_PIERWSZY 128 /* renderD128 */
#define WEZLY 8            /* the render nodes K1 looks at: renderD128..135 */

static unsigned odmowily; /* bit i: the card of renderD<128 + i> said it cannot keep the zones apart (karta_odmowila) */

/* The name of renderD<nr>'s driver into s; 0, or -1: no such node. */
static int sterownik(int nr, char *s, size_t dl)
{
    char sc[96], cel[96];
    ssize_t n;
    snprintf(sc, sizeof sc, SYS "/class/drm/renderD%d/device/driver", nr);
    n = readlink(sc, cel, sizeof cel - 1);
    if (n <= 0)
        return -1;
    cel[n] = '\0';
    snprintf(s, dl, "%s", basename(cel));
    return 0;
}

/* The card's own memory (amdgpu: mem_info_vram_total, bytes); 0 when its driver does not say. */
static unsigned long long pamiec(int nr)
{
    char s[96];
    long long b;
    snprintf(s, sizeof s, SYS "/class/drm/renderD%d/device/mem_info_vram_total", nr);
    b = cgroup_liczba(s, NULL);
    return b > 0 ? (unsigned long long)b : 0;
}

/* The PCI address of a drm node's device (the last part of its "device" link: "0000:03:00.0") into s; 0, or -1. A card
 * node (cardN) and a render node (renderD<N>) of one card share it. */
static int urzadzenie(const char *wezel, char *s, size_t dl)
{
    char sc[96], cel[160];
    ssize_t n;
    snprintf(sc, sizeof sc, SYS "/class/drm/%s/device", wezel);
    n = readlink(sc, cel, sizeof cel - 1);
    if (n <= 0)
        return -1;
    cel[n] = '\0';
    snprintf(s, dl, "%s", basename(cel));
    return 0;
}

/* 1: renderD<nr> is a node of the card of the screen (karta_ekranu_nr; 0.15.5, ADR 0080). */
static int ekranu(int nr)
{
    char r[32], k[32], a[64], b[64];
    snprintf(r, sizeof r, "renderD%d", nr);
    snprintf(k, sizeof k, "card%d", karta_ekranu_nr);
    return karta_ekranu_nr >= 0 && urzadzenie(r, a, sizeof a) == 0 && urzadzenie(k, b, sizeof b) == 0 && strcmp(a, b) == 0;
}

int karta_nr_dla_render(int nr)
{
    char r[32], k[32], a[64], b[64];
    snprintf(r, sizeof r, "renderD%d", nr);
    if (urzadzenie(r, a, sizeof a) != 0)
        return -1;
    for (int i = 0; i < 16; i++) {
        snprintf(k, sizeof k, "card%d", i);
        if (urzadzenie(k, b, sizeof b) == 0 && strcmp(a, b) == 0)
            return i;
    }
    return -1;
}

int karta_otworz(int nr)
{
    char s[64];
    snprintf(s, sizeof s, DEV "/dri/renderD%d", nr);
    return open(s, O_RDWR | O_CLOEXEC | O_NOFOLLOW);
}

int karta_render(void)
{
    char s[64];
    for (int i = WEZEL_PIERWSZY; i < WEZEL_PIERWSZY + WEZLY; i++)
        if (sterownik(i, s, sizeof s) == 0 && k1_rodzina_sterownika(s)->filmy == K1_DROGA_DEKODER)
            return karta_otworz(i);
    return -1;
}

int karta_grafiki(int *rodzina)
{
    struct k1_wezel_grafiki w[WEZLY];
    char s[64];
    int n = 0, j;
    for (int i = WEZEL_PIERWSZY; i < WEZEL_PIERWSZY + WEZLY; i++)
        if (sterownik(i, s, sizeof s) == 0 && !(odmowily & 1u << (i - WEZEL_PIERWSZY))) {
            w[n].nr = i, w[n].rodzina = k1_rodzina_sterownika(s)->nr, w[n].vram = pamiec(i), w[n].ekranu = ekranu(i);
            n++;
        }
    j = k1_karta_grafiki(w, n);
    if (j < 0)
        return -1;
    *rodzina = w[j].rodzina;
    return w[j].nr;
}

void karta_odmowila(int nr)
{
    if (nr < 0)
        odmowily = 0;
    else if (nr >= WEZEL_PIERWSZY && nr < WEZEL_PIERWSZY + WEZLY)
        odmowily |= 1u << (nr - WEZEL_PIERWSZY);
}

int karta_bez_mostu(void)
{
    char s[64];
    for (int i = WEZEL_PIERWSZY; i < WEZEL_PIERWSZY + WEZLY; i++) /* its driver is here, a bridge not yet */
        if (sterownik(i, s, sizeof s) == 0 && k1_rodzina_sterownika(s)->nr != 0 && !k1_rodzina_sterownika(s)->most)
            return 1;
    return odmowily == 0 && karta_pomiar_znany_producent(); /* no driver at all: the card is on the PCI bus alone */
}

int karta_uruchom_pliki(struct usluga *u, int strefa, int test, const int *karty, int n, int rodzina, uint32_t pamiec_mib)
{
    int para[2], tak = 1, fds[2 + K1_POSR_GOSCIE];
    struct k1_profil p;
    if (u == NULL || u->pid > 0 || n < 0 || n > 1 + K1_POSR_GOSCIE || k1_kanal_utworz(para) != 0)
        return -1;
    fds[0] = para[0];
    fds[1] = zero;
    for (int i = 0; i < n; i++)
        fds[1 + i] = karty[i] >= 0 ? karty[i] : zero;
    snprintf(u->argument, sizeof u->argument, "%d", strefa);
    /* "k" the card; "t" the test engine for the test program (its client: UID 0); "s" (0.10.9 step 6 the broker, 0.13.2
     * step 3 the film decoder too) the test engine for the test zone's VMM (its client: the zone's UID) */
    snprintf(u->argument2, sizeof u->argument2, "%s", test == 2 ? "s" : test ? "t" : "k");
    p = profile[u->profil];
    if (u->profil == K1_PROFIL_POSREDNIK || k1_profil_posrednika(u->profil) != 0)
        klatka_posrednika(&p, rodzina);
    u->argument3[0] = '\0';
    if (pamiec_mib != 0) { /* 0.20.0 (G2): the zone's card memory as the computer allows (k1_posr_pamiec) */
        snprintf(u->argument3, sizeof u->argument3, "%u", pamiec_mib);
        p.pamiec = ((uint64_t)pamiec_mib << 20) + K1_POSR_ZAPAS;
    }
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) != 0 || uruchom(u, &p, fds, n > 1 ? 1 + n : 2) <= 0) {
        close(para[0]);
        close(para[1]);
        return -1;
    }
    close(para[0]);
    k1_log(TAG, "%s (strefa %d%s): pid %d, uid %d", u->nazwa, strefa, test ? ", tryb testowy" : "", (int)u->pid,
           (int)profile[u->profil].uid);
    return para[1];
}

int karta_uruchom(struct usluga *u, int strefa, int test, int karta_fd, int rodzina)
{
    return karta_uruchom_pliki(u, strefa, test, &karta_fd, 1, rodzina, 0);
}

int32_t karta_pamiec_mib(const struct usluga *u)
{
    char s[96];
    long long b;
    if (u == NULL || u->pid <= 0)
        return 0;
    snprintf(s, sizeof s, K1_CGROUP "/%s/memory.current", profile[u->profil].nazwa);
    b = cgroup_liczba(s, NULL);
    return b > 0 ? (int32_t)(b >> 20) : 0;
}

struct usluga *karta_usluga_strefy(int baza, int nr)
{
    return nr >= 1 && nr <= K1_STREFY_MAKS ? usluga_profilu(baza + nr) : NULL;
}
