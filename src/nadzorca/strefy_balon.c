/* K1 nadzorca — the zones' balloons and the computer's memory for everyone (ADR 0044 T3, T6, 0137, 0139; the owner's D3;
 * docs/komponenty/pamiec.md).
 * What each VMM says of its guest's memory (STREFA_PAMIEC, at most once a second) and of how much its zone matters now
 * (STREFA_WAZNOSC, when it changes) — hints, never the truth: the twarda granica is its sandbox's memory.max — and what K1 asks
 * of the balloon (STREFA_BALON).
 * The rozdzielacz (pamiec_stref.c, pure) once a second, and at once when a session opens — its share is there before its guest
 * starts —, another window gets the focus (gui: STREFA_FOKUS), a zone appears, hides or runs short, or the kernel says that
 * programs wait for memory (PSI): everybody what it needs, then by importance. A balloon that does not move for 5 s broke its
 * word: the rest of its target is given up and taken from others.
 * When no balloon can take more, gui shows "Mało pamięci" with the sessions (MALO_PAMIECI, D3 (2)); when it is critical, K1
 * asks the least important session to close — it saves its session — and ends it only when that takes too long or the memory
 * runs out (D3 (3)). Zasoby gets every session's share (STREFA_PRZYDZIAL). The kernel's OOM killer picks a VMM before a K1
 * service (oom_score_adj). A test's zone (test mode 1..9) keeps the balloon its test asks for (test.c). Part of nadzorca. */
#include "nadzorca.h"
#include "pamiec_stref.h"

#define OOM_FOKUS 500 /* oom_score_adj of the focused VMM: after the others (OOM_TLO), still before any K1 service (0) */
#define OKIENKO_CO 120.0 /* "Mało pamięci" at most this often (s) */
#define ZARAZ_CO 0.2     /* "at once" at most this often */
#define NACISK_MIB 256   /* programs wait for memory: K1 keeps this much more for a while (the kernel's page cache thrashes) */
#define NACISK_S 5.0
#define PROSBA_S 15.0    /* a session asked to close for the memory has this long */
#define START_S 45.0     /* a session opens for so long: its share is not below its memory at the start */
#define NAUKA_S 120.0    /* …and what it needed in this time it gets at once when it opens again */

static struct {
    struct k1_komunikat pamiec; /* the last STREFA_PAMIEC (typ 0: none) */
    double ostatni;             /* when it came (the VMM may send once a second) */
    unsigned long za_czesto;    /* dropped: too often */
    uint32_t granica, start;
    int32_t cel;      /* the balloon's target K1 sent */
    int rozdzielacz;  /* 1: the rozdzielacz decides its balloon; 0: a test's zone */
    int zamknieta;    /* K1 closed it for the computer's memory (D3 (3)) */
    int waznosc;      /* K1_WAZNOSC_*, its VMM's word */
    int32_t nacisk;   /* ms of a second its programs wait for memory, its guest's word */
    double waznosc_log; /* when its importance was last in the log */
    struct pamiec_obietnica obietnica;
    double prosba_do; /* asked to close for the memory: until then it may save its session; 0: not asked */
    double od;        /* when it was started */
    struct pamiec_trend trend;
    int32_t przyrost; /* …what it says: MiB a second */
    double bolalo;    /* when its programs last waited (pamiec_boli) */
    int32_t najwiecej; /* the most its programs needed in its first NAUKA_S */
} st[K1_STREFY_MAKS + 1];
static int32_t nauczona[K1_STREFY_MAKS + 1]; /* what its programs needed when it opened the last time, 0: not known */
static int fokus;                     /* the zone whose window has the focus (gui), 0: none */
static int malo_s, krytycznie_s;      /* how many seconds in a row */
static double okienko_t = -OKIENKO_CO;
static double nastepny, ostatni;      /* the rozdzielacz: its next run, its last one */
static double nacisk_do;              /* programs of K1 or the zones waited for memory: until then K1 keeps more */
int nacisk_fd = -1;                   /* the kernel's PSI: POLLPRI when they wait (main.c) */

static pid_t pid_strefy(int nr)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    struct usluga *u = z != NULL ? usluga_profilu(z->profil) : NULL;
    return u != NULL ? u->pid : 0;
}

/* The kernel's choice when the whole computer runs out: a VMM, the background ones first (every one starts as one:
 * profile.c) — never a K1 service. */
static void oom(int nr)
{
    char sciezka[64], v[8];
    pid_t pid = pid_strefy(nr);
    int fd, n;
    if (pid <= 0)
        return;
    snprintf(sciezka, sizeof sciezka, "/rdzen/jadro/proc/%d/oom_score_adj", (int)pid);
    n = snprintf(v, sizeof v, "%d", nr == fokus ? OOM_FOKUS : OOM_TLO);
    fd = open(sciezka, O_WRONLY | O_CLOEXEC);
    if (fd < 0 || write(fd, v, (size_t)n) != n)
        k1_log(TAG, "strefa %d: oom_score_adj: %s", nr, strerror(errno));
    if (fd >= 0)
        close(fd);
}

/* Something changed: the rozdzielacz works now, not in a second. */
static void zaraz(void)
{
    if (nastepny > ostatni + ZARAZ_CO)
        nastepny = ostatni + ZARAZ_CO;
}

void strefa_pamiec_start(int nr, uint32_t granica, uint32_t start, int rozdzielacz)
{
    if (nr < 1 || nr > K1_STREFY_MAKS)
        return;
    memset(&st[nr], 0, sizeof st[nr]);
    st[nr].granica = granica, st[nr].start = start, st[nr].rozdzielacz = rozdzielacz, st[nr].od = k1_teraz();
    zaraz(); /* its share, before its guest takes anything; the others make room */
}

double strefy_rozdziel_kiedy(void)
{
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (st[z].rozdzielacz && pid_strefy(z) > 0)
            return nastepny;
    return -1;
}

void strefa_waznosc(int nr, const struct k1_komunikat *k)
{
    static const char *const opis[] = { "ukryta", "gra w tle", "widoczna" };
    if (nr < 1 || nr > K1_STREFY_MAKS)
        return;
    if (k->a != st[nr].waznosc && k1_teraz() - st[nr].waznosc_log >= 0.5) { /* a hostile VMM does not fill the log */
        k1_log(TAG, "strefa %d: %s", nr, opis[k->a]);
        st[nr].waznosc_log = k1_teraz();
    }
    st[nr].waznosc = k->a;
    st[nr].nacisk = k->b;
    zaraz();
}

/* The kernel counts how long programs wait for memory (the root cgroup: all of them); it wakes us when it is 100 ms of a
 * second. Called before klatka_nadzorcy: without CAP_SYS_RESOURCE the kernel takes only windows of 2 s and more. */
void nacisk_start(void)
{
    static const char prog[] = "some 100000 1000000";
    nacisk_fd = open(K1_CGROUP "/memory.pressure", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (nacisk_fd >= 0 && write(nacisk_fd, prog, sizeof prog) == (ssize_t)sizeof prog) {
        k1_log(TAG, "nacisk na pamięć: jądro da znać");
        return;
    }
    k1_log(TAG, "nacisk na pamięć: jądro go nie zgłasza (%s) — mierzę co sekundę", strerror(errno));
    if (nacisk_fd >= 0)
        close(nacisk_fd);
    nacisk_fd = -1;
}

void obsluz_nacisk(void)
{
    double t = k1_teraz();
    if (t >= nacisk_do) /* once, until it is over */
        k1_log(TAG, "programy czekają na pamięć — rezerwa większa o %d MiB%s", NACISK_MIB,
               strefy_rozdziel_kiedy() >= 0 ? ", rozdzielacz od razu" : "");
    nacisk_do = t + NACISK_S;
    zaraz();
}

void strefa_pamiec(int nr, const struct k1_komunikat *k)
{
    double t = k1_teraz();
    if (nr < 1 || nr > K1_STREFY_MAKS)
        return;
    if (t - st[nr].ostatni < 0.5) { /* a flood: kept out, the last numbers stay */
        if (st[nr].za_czesto++ == 0)
            k1_log(TAG, "strefa %d: VMM podaje pamięć za często — odrzucam nadmiar", nr);
        return;
    }
    st[nr].ostatni = t;
    st[nr].pamiec = *k;
    if (k->b >= 0) { /* what its programs need, how fast it grows */
        int32_t p = (int32_t)st[nr].granica - k->c - k->b;
        st[nr].przyrost = pamiec_trend(&st[nr].trend, p > 0 ? p : 0, t);
        if (t - st[nr].od < NAUKA_S && st[nr].rozdzielacz && p > st[nr].najwiecej)
            st[nr].najwiecej = p;
    }
}

int strefa_pamiec_koniec(int nr)
{
    const struct k1_komunikat *k = nr >= 1 && nr <= K1_STREFY_MAKS ? &st[nr].pamiec : NULL;
    int zamknieta;
    if (k == NULL)
        return 0;
    if (k->typ != 0)
        k1_log(TAG, "strefa %d: pamięć na końcu — w K1 %d MiB, wolne w gościu %d MiB, balon %d MiB (cel %d), oddane %d MiB%s",
               nr, k->a, k->b, k->c, k->d, k->e, st[nr].za_czesto ? " (VMM podawał pamięć za często)" : "");
    zamknieta = st[nr].zamknieta;
    if (st[nr].rozdzielacz && st[nr].najwiecej > 0)
        nauczona[nr] = st[nr].najwiecej;
    memset(&st[nr], 0, sizeof st[nr]);
    if (fokus == nr)
        fokus = 0;
    return zamknieta;
}

static int wyslij_balon(int nr, int32_t mib)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_BALON, (uint32_t)nr, mib, 0, 0, 0, 0);
    if (nr < 1 || nr > K1_STREFY_MAKS || strefa_kanal[nr] < 0 || mib < 0 || mib > K1_STREFA_PAMIEC_MAKS)
        return -1;
    if (k1_kanal_wyslij(strefa_kanal[nr], &k, sizeof k, -1) != 0) {
        k1_log(TAG, "strefa %d: balon: %s", nr, strerror(errno));
        return -1;
    }
    st[nr].cel = mib;
    return 0;
}

/* The test program's request (test-strefa, step 2): from now on the test decides this zone's balloon. */
void strefa_balon(int nr, int32_t mib)
{
    if (nr >= 1 && nr <= K1_STREFY_MAKS)
        st[nr].rozdzielacz = 0;
    if (wyslij_balon(nr, mib) != 0)
        k1_log(TAG, "strefa %d: balon — strefa nie działa", nr);
    else
        k1_log(TAG, "strefa %d: cel balonu %d MiB", nr, mib);
}

/* gui: the window with the focus is zone nr's (0: none) — the rozdzielacz's order and the kernel's. */
void strefa_fokus(int nr)
{
    int stary = fokus;
    if (nr == fokus)
        return;
    fokus = nr;
    k1_log(TAG, "fokus: %s%.0d", nr ? "strefa " : "żadna strefa", nr);
    oom(stary);
    oom(nr);
    zaraz();
}

/* What K1 has free now (free + the page cache it can drop; tmpfs and the zones' memory stay used), MiB; ram: all. */
static int64_t dostepna_k1(uint64_t *ram)
{
    struct sysinfo si;
    long long uz;
    if (sysinfo(&si) != 0 || si.mem_unit == 0)
        return -1;
    *ram = ((uint64_t)si.totalram * si.mem_unit) >> 20;
    uz = pamiec_uzyta(&si);
    return (int64_t)*ram - (uz >> 20);
}

/* What the kernel counts of zone nr's VMM beyond what it says of its guest (`w_k1`), MiB: its sandbox's own memory without
 * the page cache of its images. The choice of the zone to close must not rest on the word of the one that is chosen. */
static int32_t ponad_mib(int nr, int32_t w_k1)
{
    char nazwa[16];
    long long suma;
    snprintf(nazwa, sizeof nazwa, "strefa-%d", nr);
    suma = (grupa_uzyta(nazwa) >> 20) - w_k1;
    return suma <= 0 ? 0 : suma > K1_STREFA_PAMIEC_MAKS ? K1_STREFA_PAMIEC_MAKS : (int32_t)suma;
}

static int klasa(int z)
{
    static const int ze_slow[] = { [K1_WAZNOSC_UKRYTA] = PAMIEC_UKRYTA, [K1_WAZNOSC_GRA] = PAMIEC_GRA,
                                   [K1_WAZNOSC_WIDOCZNA] = PAMIEC_WIDOCZNA };
    return z == fokus ? PAMIEC_FOKUS : ze_slow[st[z].waznosc];
}

/* A session that opens: what it starts with, or what it needed the last time (a browser with a dozen pages), up to twice that. */
static uint32_t na_start(int z)
{
    uint32_t n = (uint32_t)nauczona[z];
    return n <= st[z].start ? st[z].start : n < 2 * st[z].start ? n : 2 * st[z].start;
}

/* The zones the rozdzielacz decides: their numbers in nr[], the state in s[] (one that has said nothing yet: it opens). */
static int zbierz(struct pamiec_strefy *s, int *nr)
{
    double t = k1_teraz();
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS && n < PAMIEC_STREF_MAKS; z++) {
        const struct k1_komunikat *k = &st[z].pamiec;
        int startuje = t - st[z].od < START_S;
        if (!st[z].rozdzielacz || pid_strefy(z) <= 0)
            continue;
        s[n] = (struct pamiec_strefy){ .klasa = klasa(z), .granica = st[z].granica, .start = startuje ? na_start(z) : st[z].start,
                                       .w_k1 = k->a, .dostepna = k->typ != 0 ? k->b : -1, .balon = k->c, .cel = st[z].cel,
                                       .nacisk = st[z].nacisk, .boli = pamiec_boli(&st[z].bolalo, st[z].nacisk, t),
                                       .przyrost = st[z].przyrost, .startuje = startuje,
                                       .nie_oddaje = st[z].obietnica.zla_do > t };
        s[n].filmy = filmy_pamiec_mib(z) /* T8 */ + posrednik_pamiec_mib(z) /* T14 */ + ponad_mib(z, k->a);
        nr[n++] = z;
    }
    return n;
}

/* What a session that opens now can count on (strefy.c), MiB; `dostepna`: what K1 has. */
int64_t strefy_na_nowa(int64_t dostepna)
{
    struct pamiec_strefy s[PAMIEC_STREF_MAKS];
    int nr[PAMIEC_STREF_MAKS];
    return pamiec_na_nowa(dostepna, s, zbierz(s, nr));
}

/* Every running zone's share: to Zasoby once a second, to gui before the window. What it takes is everything it costs the
 * computer: its guest, its VMM, its pictures and films — so that the sessions and K1 add up to "used". */
void strefy_przydzial(int fd)
{
    for (int z = 1; z <= K1_STREFY_MAKS && fd >= 0; z++) {
        const struct k1_komunikat *p = &st[z].pamiec;
        int32_t moze = (int32_t)st[z].granica - st[z].cel, razem, pliki;
        struct k1_komunikat k;
        if (p->typ == 0 || pid_strefy(z) <= 0)
            continue;
        razem = p->a + filmy_pamiec_mib(z) + posrednik_pamiec_mib(z) + ponad_mib(z, p->a);
        razem = razem > K1_STREFA_PAMIEC_MAKS ? K1_STREFA_PAMIEC_MAKS : razem;
        pliki = p->b < 0 ? 0 : p->a - ((int32_t)st[z].granica - p->c - p->b); /* held, but not needed: its page cache */
        pliki = pliki < 0 ? 0 : pliki > p->a ? p->a : pliki;
        k = k1_komunikat_nowy(K1_KOM_STREFA_PRZYDZIAL, (uint32_t)z, razem, moze > 0 ? moze : 0, z == fokus, pliki, 0);
        k1_kanal_wyslij(fd, &k, sizeof k, -1);
    }
}

/* D3 (2): the window "Mało pamięci" with the sessions. */
static void okienko(int64_t dostepna, uint32_t rezerwa, const struct pamiec_strefy *s, const int *nr, int n)
{
    int32_t bity = 0;
    struct k1_komunikat k;
    char buf[160] = "";
    size_t d = 0;
    for (int i = 0; i < n; i++) {
        bity |= 1 << (nr[i] - 1);
        if (d < sizeof buf - 48) /* numbers only: what K1 holds, the guest's free memory by its balloon, the target */
            d += (size_t)snprintf(buf + d, sizeof buf - d, "%sstrefa %d: w K1 %d, wolne %d, cel %d", i ? "; " : "", nr[i],
                                  s[i].w_k1, s[i].dostepna, s[i].cel);
    }
    k = k1_komunikat_nowy(K1_KOM_MALO_PAMIECI, 0, (int32_t)(dostepna > 0 ? dostepna : 0), bity, 0, 0, 0);
    strefy_przydzial(bateria_kanal);
    if (k1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1) == 0)
        k1_log(TAG, "mało pamięci: K1 ma %lld MiB (rezerwa %u), balony nie mogą wziąć więcej — okienko (%s)",
               (long long)dostepna, rezerwa, buf);
}

static void zamknij_teraz(int z, int64_t dostepna)
{
    k1_log(TAG, "brak pamięci: K1 ma %lld MiB — zamykam strefę %d (w tle, %d MiB)", (long long)dostepna, z, st[z].pamiec.a);
    st[z].zamknieta = 1;
    st[z].prosba_do = 0;
    kill(pid_strefy(z), SIGKILL);
    krytycznie_s = 0;
}

/* D3 (3), ADR 0137: the chosen session is asked to close as the user would — the browser saves its tabs, a document its
 * recovery copy. It is ended when it does not in time, or when the memory would run out before. */
static void zamknij(int z, int64_t dostepna, uint32_t rezerwa, double t)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_ZAMKNIJ, (uint32_t)z, 0, 0, 0, 0, 0);
    if (dostepna < (int64_t)rezerwa / 8 || strefa_kanal[z] < 0 || k1_kanal_wyslij(strefa_kanal[z], &k, sizeof k, -1) != 0) {
        zamknij_teraz(z, dostepna);
        return;
    }
    k1_log(TAG, "brak pamięci: K1 ma %lld MiB — proszę strefę %d o zamknięcie (w tle, %d MiB; ma %.0f s)", (long long)dostepna,
           z, st[z].pamiec.a, PROSBA_S);
    st[z].zamknieta = 1;
    st[z].prosba_do = t + PROSBA_S;
    krytycznie_s = 0;
}

/* The sessions asked to close: 1 while one of them still saves. */
static int zamykane(int64_t dostepna, uint32_t rezerwa, double t)
{
    int trwa = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++) {
        if (st[z].prosba_do <= 0)
            continue;
        if (pid_strefy(z) <= 0)
            st[z].prosba_do = 0;
        else if (t >= st[z].prosba_do || dostepna < (int64_t)rezerwa / 8)
            zamknij_teraz(z, dostepna);
        else
            trwa = 1;
    }
    return trwa;
}

static void brak(int stan, int64_t dostepna, uint32_t rezerwa, const struct pamiec_strefy *s, const int *nr, int n,
                 int ktora, double t)
{
    static double poprz; /* counted once a second, however often the rozdzielacz runs */
    int sekunda = t - poprz >= 0.9;
    malo_s = stan == PAMIEC_DOBRZE ? 0 : malo_s + sekunda;
    krytycznie_s = stan != PAMIEC_KRYTYCZNIE ? 0 : krytycznie_s + sekunda;
    poprz = sekunda ? t : poprz;
    if (malo_s >= 2 && t - okienko_t >= OKIENKO_CO && bateria_kanal >= 0) {
        okienko(dostepna, rezerwa, s, nr, n);
        okienko_t = t;
    }
    if (zamykane(dostepna, rezerwa, t))
        return;
    if (krytycznie_s >= 3 && ktora >= 0 && pid_strefy(nr[ktora]) > 0)
        zamknij(nr[ktora], dostepna, rezerwa, t);
}

/* A balloon that does not move: what it has is its target now, the rest is taken from the others. */
static void obietnice(double t)
{
    for (int z = 1; z <= K1_STREFY_MAKS; z++) {
        const struct k1_komunikat *k = &st[z].pamiec;
        if (!st[z].rozdzielacz || k->typ == 0 || pid_strefy(z) <= 0 || !pamiec_obietnica(&st[z].obietnica, st[z].cel, k->c, t))
            continue;
        k1_log(TAG, "strefa %d: balon stoi na %d z %d MiB — nie liczę na resztę", z, k->c, st[z].cel);
        wyslij_balon(z, k->c);
    }
}

/* Once a second while a zone the rozdzielacz decides runs, sooner when something changed (main.c). */
void strefy_rozdziel(void)
{
    struct pamiec_strefy s[PAMIEC_STREF_MAKS];
    int nr[PAMIEC_STREF_MAKS], n, i, ktora, stan, zmiana = 0;
    double t = k1_teraz();
    uint64_t ram = 0;
    int64_t dostepna;
    uint32_t rezerwa;
    char buf[160];
    size_t d = 0;
    if (t < nastepny)
        return;
    nastepny = t + 1.0, ostatni = t;
    obietnice(t);
    n = zbierz(s, nr);
    if (n == 0 || (dostepna = dostepna_k1(&ram)) < 0) {
        malo_s = krytycznie_s = 0;
        return;
    }
    rezerwa = pamiec_rezerwa_k1(ram) + (t < nacisk_do ? NACISK_MIB : 0);
    stan = pamiec_rozdziel(dostepna, rezerwa, s, n, &ktora);
    for (i = 0; i < n; i++)
        if (s[i].cel != st[nr[i]].cel && wyslij_balon(nr[i], s[i].cel) == 0 && d < sizeof buf - 32) {
            d += (size_t)snprintf(buf + d, sizeof buf - d, "%sstrefa %d %d MiB", zmiana++ ? ", " : "", nr[i], s[i].cel);
        }
    if (zmiana) /* numbers only (invariant 8); a few lines a second at most (ZARAZ_CO) */
        k1_log(TAG, "rozdzielacz: K1 ma %lld MiB (rezerwa %u); cel balonu: %s", (long long)dostepna, rezerwa, buf);
    brak(stan, dostepna, rezerwa, s, nr, n, ktora, t);
}
