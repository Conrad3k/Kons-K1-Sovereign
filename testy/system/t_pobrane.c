/* K1 — in-system test: the scenario of scripts/test-pobrane.sh (0.11.0 step 2, ADR 0052: files from a zone into Pliki).
 * The script adds a small disk with the serial number "k1-test-pobranych"; this program starts the test zone in its
 * honest mode (gosc/pobrane.c: four files; the script clicks the windows of gui — "Zostaw w przeglądarce" for the third,
 * which this program saves a while later, as "Zapisz w Plikach" of the window's panel does, "Zapisz w Pobranych" for the others), then in its hostile mode, saying "Zapisz" itself (POBRANIE_DECYZJA) to every
 * file the zone tells of. At the end it reads Pobrane as Pliki would (a channel to skarbiec, the owner Pliki): exactly
 * the four saved files with the test zone's origin and its profile as their maker — names (one repaired by K1), sizes,
 * types, the content of the big one byte by byte — and nothing of the hostile mode. The script reads the log. */
#include "k1_memfd.h"
#include "k1_test.h"

#define POB_DUZY (2u * 1048576u + 4321u) /* src/strefa/gosc/pobrane.c: the same */

static uint8_t wzor(uint64_t i) /* pobrane_wzor() of gosc/pobrane.c */
{
    return (uint8_t)((i * 7 + (i >> 9) + 13) & 255);
}

/* The next checked message from skarbiec (what else comes is skipped) of type `typ` (or DOK_WYNIK — a refusal), with
 * its fd: 1 when it was `typ`, else 0. */
static int od_skarbca(int fd, int typ, struct k1_komunikat *m, int *mfd)
{
    for (int i = 0; i < 1000; i++) {
        struct k1_odebrane o;
        enum k1_kanal_wynik r = k1_kanal_odbierz(fd, &o);
        if (r == K1_KANAL_PUSTO) {
            msleep(10);
            continue;
        }
        if (r != K1_KANAL_KOMUNIKAT || !o.ma_nadawce || o.uid != K1_UID_SKARBIEC ||
            k1_komunikat_sprawdz(o.dane, o.dlugosc, K1_KIER_OD_SKARBCA, m) != 0 || (m->typ != typ && m->typ != K1_KOM_DOK_WYNIK)) {
            if (o.fd >= 0)
                close(o.fd);
            continue;
        }
        *mfd = o.fd;
        return m->typ == typ;
    }
    return 0;
}

/* The content of file `w` equals the pattern (piece after piece). */
static int tresc_wzoru(int fd, const struct k1_dok_wpis *w)
{
    static uint8_t b[K1_DOK_KAWALEK];
    uint64_t od = 0;
    for (uint32_t k = 0; od < w->rozmiar; k++) {
        struct k1_komunikat m;
        int mfd = -1, ok;
        m = k1_komunikat_nowy(K1_KOM_DOK_CZYTAJ, w->id, (int32_t)K1_DOK_KAWALEK, (int32_t)k, 0, 0, 0);
        if (k1_kanal_wyslij(fd, &m, sizeof m, -1) != 0 || !od_skarbca(fd, K1_KOM_DOK_TRESC, &m, &mfd))
            return 0;
        ok = mfd >= 0 && m.a > 0 && pread(mfd, b, (size_t)m.a, 0) == m.a;
        for (int32_t i = 0; ok && i < m.a; i++)
            ok = b[i] == wzor(od + (uint64_t)i);
        if (mfd >= 0)
            close(mfd);
        if (!ok)
            return 0;
        od += (uint64_t)m.a;
    }
    return od == w->rozmiar;
}

static struct k1_dok_wpis wpisy[K1_DOK_MAKS];

/* Every file and folder of the vault into wpisy[], as Pliki; *skarb: its channel (the caller closes it). Their number, or
 * -1 (no channel: *skarb -1). */
static int spis(int *skarb)
{
    static uint8_t lista[K1_DOK_LISTA_MAKS];
    struct k1_komunikat m;
    int fd = -1, mfd = -1, n;
    uint32_t kosz;
    *skarb = -1;
    if (zapytaj(k1_komunikat_nowy(K1_KOM_TEST_SKARB, 0, K1_PROFIL_PLIKI, 0, 0, 0, 0), &fd, 10) != 0 || fd < 0)
        return -1;
    *skarb = fd;
    m = k1_komunikat_nowy(K1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0);
    n = k1_kanal_wyslij(fd, &m, sizeof m, -1) == 0 && od_skarbca(fd, K1_KOM_DOK_LISTA, &m, &mfd) && mfd >= 0 &&
                pread(mfd, lista, (size_t)m.a, 0) == m.a
            ? k1_dok_lista_czytaj(lista, (size_t)m.a, wpisy, K1_DOK_MAKS, &kosz)
            : -1;
    if (mfd >= 0)
        close(mfd);
    return n;
}

/* The file left in the zone (the VMM's number 3): once the other three are in Pobrane, 5 s later — the script sees
 * meanwhile that the zone sends nothing —, saved after all. */
static void zostawiony(void)
{
    for (int i = 0; i < 1200 && find_process("strefa") > 0; i++, msleep(500)) {
        int fd, n = spis(&fd), ile = 0;
        for (int j = 0; j < n; j++)
            ile += wpisy[j].rodzic == K1_FOLDER_POBRANE;
        if (fd >= 0)
            close(fd);
        if (ile < 3)
            continue;
        msleep(5000);
        k1_log(TAG, "pobrane: zostawiony plik — jednak zapisz");
        zapytaj(k1_komunikat_nowy(K1_KOM_POBRANIE_DECYZJA, K1_STREFA_PROBNA, 3, 1, 0, 0, 0), NULL, 10);
        return;
    }
}

static void sprawdz_pobrane(void)
{
    const struct k1_dok_wpis *w = wpisy;
    int fd, n = spis(&fd), z_strefy = 0, duzy = 0, pdf = 0, pusty = 0, zostaw = 0, tworca = 1;
    if (fd < 0) {
        k1_log(TAG, "pobrane: sprawdzenie BŁĄD (brak kanału do skarbca)");
        return;
    }
    for (int i = 0; i < n; i++) {
        if (w[i].rodzic != K1_FOLDER_POBRANE || k1_poch_strefy(w[i].pochodzenie) != K1_STREFA_PROBNA)
            continue;
        z_strefy++;
        tworca &= w[i].tworca == k1_strefa(K1_STREFA_PROBNA)->profil;
        if (strcmp(w[i].nazwa, "raport (test).txt") == 0)
            duzy = w[i].rozmiar == POB_DUZY && tresc_wzoru(fd, &w[i]);
        else if (strcmp(w[i].nazwa, "zły_plik_.pdf") == 0)
            pdf = w[i].rozmiar == 300 && w[i].typ == K1_TYP_PDF;
        else if (strcmp(w[i].nazwa, "pusty.txt") == 0)
            pusty = w[i].rozmiar == 0;
        else if (strcmp(w[i].nazwa, "zostaw.bin") == 0)
            zostaw = w[i].rozmiar == 1000 && tresc_wzoru(fd, &w[i]);
    }
    close(fd);
    k1_log(TAG, "pobrane: w Pobranych ze strefy %d (duży %d, pdf %d, pusty %d, zostawiony %d, twórca %d, pochodzenie „%s”)",
           z_strefy, duzy, pdf, pusty, zostaw, tworca, k1_poch_nazwa(K1_POCH_STREFA_OD + K1_STREFA_PROBNA));
    k1_log(TAG, "pobrane: sprawdzenie %s", z_strefy == 4 && duzy && pdf && pusty && zostaw && tworca ? "OK" : "BŁĄD");
}

/* ---- 0.11.0 step 3: files to the zone ("Wyślij do…", "Otwórz w…") and their changed versions back — into the original,
 * without a question, one version of before in Kosz; never over what K1 has meanwhile (0.28.5, ADR 0104) ---- */

#define A_ROZMIAR ((3u << 20) / 2) /* two pieces */

static uint8_t wzor_do(uint64_t i) /* odbior_wzor() of gosc/odbior.c */
{
    return (uint8_t)((i * 13 + 5) & 255);
}

/* A new file in `folder` as Pliki (its pattern, pieces of K1_DOK_KAWALEK): its number, or 0. */
static uint32_t plik_w_folderze(int fd, uint32_t folder, const char *nazwa, uint32_t rozmiar)
{
    static uint8_t b[K1_DOK_NAZWA + K1_DOK_KAWALEK];
    size_t nl = strlen(nazwa);
    uint32_t od = 0, id = 0;
    struct k1_komunikat m;
    memcpy(b, nazwa, nl);
    do {
        uint32_t ile = rozmiar - od < K1_DOK_KAWALEK ? rozmiar - od : K1_DOK_KAWALEK;
        int pierwszy = od == 0, mfd, dalej = od + ile < rozmiar;
        uint8_t *d = pierwszy ? b + nl : b;
        for (uint32_t i = 0; i < ile; i++)
            d[i] = wzor_do(od + i);
        mfd = k1_memfd_z_danymi("k1-test", b, (pierwszy ? nl : 0) + ile);
        m = pierwszy ? k1_komunikat_nowy(K1_KOM_DOK_NOWY, folder, K1_DOK_PLIK, (int32_t)nl, (int32_t)ile, 0, dalej)
                     : k1_komunikat_nowy(K1_KOM_DOK_KAWALEK, 0, (int32_t)ile, 0, 0, 0, 0);
        if (mfd < 0 || k1_kanal_wyslij(fd, &m, sizeof m, mfd) != 0 || !od_skarbca(fd, K1_KOM_DOK_WYNIK, &m, &mfd) || m.b != 0)
            return 0;
        id = (uint32_t)m.c;
        od += ile;
        if (!dalej && !pierwszy) {
            m = k1_komunikat_nowy(K1_KOM_DOK_KONIEC, 0, 0, 0, 0, 0, 0);
            if (k1_kanal_wyslij(fd, &m, sizeof m, -1) != 0 || !od_skarbca(fd, K1_KOM_DOK_WYNIK, &m, &mfd) || m.b != 0)
                return 0;
            id = (uint32_t)m.c;
        }
    } while (od < rozmiar);
    return id;
}

/* The list as Pliki sees it (count, or -1). */
static int lista_plikow(int fd, struct k1_dok_wpis *w)
{
    static uint8_t lista[K1_DOK_LISTA_MAKS];
    struct k1_komunikat m = k1_komunikat_nowy(K1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0);
    uint32_t kosz;
    int mfd = -1, n = -1;
    if (k1_kanal_wyslij(fd, &m, sizeof m, -1) == 0 && od_skarbca(fd, K1_KOM_DOK_LISTA, &m, &mfd) && mfd >= 0 &&
        pread(mfd, lista, (size_t)m.a, 0) == m.a)
        n = k1_dok_lista_czytaj(lista, (size_t)m.a, w, K1_DOK_MAKS, &kosz);
    if (mfd >= 0)
        close(mfd);
    return n;
}

#define ZMIENIONY 777 /* bytes of a changed version, 778 of the second one (gosc/odbior.c) */
#define W_K1 1200     /* file b as K1 changed it meanwhile */

struct do_strefy {
    uint32_t id[3], b2; /* a, b, c; "b-do-strefy (2).bin" */
    int fd, fn;         /* skarbiec as Pliki, as Notatki */
    int oryginal, konflikt;
};

/* The entry `id` (0: the zone's file `nazwa` outside Kosz) of the n in w, or NULL. */
static const struct k1_dok_wpis *znajdz_wpis(const struct k1_dok_wpis *w, int n, uint32_t id, const char *nazwa)
{
    for (int i = 0; i < n; i++)
        if (id != 0 ? w[i].id == id : w[i].kosz == 0 && strcmp(w[i].nazwa, nazwa) == 0 &&
                                          k1_poch_strefy(w[i].pochodzenie) == K1_STREFA_PROBNA)
            return &w[i];
    return NULL;
}

static int zrob(int fd, struct k1_komunikat m, int plik)
{
    int mfd = -1;
    int ok = k1_kanal_wyslij(fd, &m, sizeof m, plik) == 0 && od_skarbca(fd, K1_KOM_DOK_WYNIK, &m, &mfd) && m.b == 0;
    if (plik >= 0)
        close(plik);
    return ok;
}

/* The zone saves a twice (gosc waits then): the original has the second version. Now K1 changes b (as Notatki) and puts c
 * into Kosz — the zone's versions of both must land next to them, over nothing. */
static void w_trakcie(struct do_strefy *d, struct k1_dok_wpis *w)
{
    static uint8_t b[W_K1];
    const struct k1_dok_wpis *a = NULL, *o = NULL, *x;
    int n = 0;
    for (int i = 0; i < 1500 && (a == NULL || a->rozmiar != ZMIENIONY + 1); i++, msleep(200))
        n = lista_plikow(d->fd, w), a = znajdz_wpis(w, n, d->id[0], NULL);
    d->oryginal = a != NULL && a->rozmiar == ZMIENIONY + 1 && a->kosz == 0;
    memset(b, 'K', sizeof b);
    k1_log(TAG, "pobrane: w międzyczasie K1 zmienia b: %d, c do Kosza: %d",
           zrob(d->fn, k1_komunikat_nowy(K1_KOM_DOK_ZAPISZ, d->id[1], W_K1, 0, 0, 0, 0), k1_memfd_z_danymi("k1-test", b, W_K1)),
           zrob(d->fd, k1_komunikat_nowy(K1_KOM_DOK_KOSZ, d->id[2], 0, 0, 0, 0, 0), -1));
    for (int i = 0; i < 1500 && o == NULL; i++, msleep(200))
        n = lista_plikow(d->fd, w), o = znajdz_wpis(w, n, 0, "b-do-strefy (2).bin");
    x = znajdz_wpis(w, n, d->id[1], NULL);
    d->konflikt = o != NULL && x != NULL && x->rozmiar == W_K1 && x->kosz == 0 && o->rozmiar == ZMIENIONY && o->rodzic == x->rodzic;
    d->b2 = o != NULL ? o->id : 0;
    /* out of Notatki's folder: later the script types into an empty note */
    if (o == NULL || !zrob(d->fd, k1_komunikat_nowy(K1_KOM_DOK_PRZENIES, d->id[1], K1_FOLDER_DOKUMENTY, 0, 0, 0, 0), -1) ||
        !zrob(d->fd, k1_komunikat_nowy(K1_KOM_DOK_PRZENIES, d->b2, K1_FOLDER_DOKUMENTY, 0, 0, 0, 0), -1))
        k1_log(TAG, "pobrane: przeniesienie b nieudane");
}

/* At the end: a — one version of before the opening in Kosz (its size then), c — in Kosz as it was, the zone's next to its
 * place; nothing else in Kosz. */
static void sprawdz_do_strefy(const struct do_strefy *d, struct k1_dok_wpis *w)
{
    int n = lista_plikow(d->fd, w), w_koszu = 0, stara_a = 0, c_kosz = 0;
    const struct k1_dok_wpis *c = znajdz_wpis(w, n, 0, "c-do-strefy.bin");
    for (int i = 0; i < n; i++) {
        w_koszu += w[i].kosz != 0;
        stara_a += w[i].kosz != 0 && w[i].id != d->id[0] && strcmp(w[i].nazwa, "a-do-strefy.bin") == 0 && w[i].rozmiar == A_ROZMIAR;
        c_kosz |= w[i].id == d->id[2] && w[i].kosz != 0 && w[i].rozmiar == 300;
    }
    int c_obok = c != NULL && c->rozmiar == ZMIENIONY && c->rodzic == K1_FOLDER_DOKUMENTY;
    k1_log(TAG, "pobrane: zmiany z powrotem — a: w oryginale %d, wersja sprzed otwarcia w Koszu %d; b: zmieniony w K1 cały, "
                "nowy obok %d; c: w Koszu %d, nowy na jego miejscu %d; w Koszu razem %d",
           d->oryginal, stara_a, d->konflikt, c_kosz, c_obok, w_koszu);
    k1_log(TAG, "pobrane: do strefy %s", d->oryginal && stara_a == 1 && d->konflikt && c_kosz && c_obok && w_koszu == 2 ? "OK" : "BŁĄD");
}

static void do_strefy(void)
{
    static struct k1_dok_wpis w[K1_DOK_MAKS];
    struct do_strefy d = { .fd = -1, .fn = -1 };
    if (zapytaj(k1_komunikat_nowy(K1_KOM_TEST_SKARB, 0, K1_PROFIL_PLIKI, 0, 0, 0, 0), &d.fd, 10) != 0 || d.fd < 0 ||
        zapytaj(k1_komunikat_nowy(K1_KOM_TEST_SKARB, 0, K1_PROFIL_NOTATKI, 0, 0, 0, 0), &d.fn, 10) != 0 || d.fn < 0)
        return;
    d.id[0] = plik_w_folderze(d.fd, K1_FOLDER_DOKUMENTY, "a-do-strefy.bin", A_ROZMIAR);
    d.id[1] = plik_w_folderze(d.fn, K1_FOLDER_DOKUMENTY, "b-do-strefy.bin", 1000); /* into Notatki's folder */
    d.id[2] = plik_w_folderze(d.fd, K1_FOLDER_DOKUMENTY, "c-do-strefy.bin", 300);
    k1_log(TAG, "pobrane: pliki do strefy: %d %d %d", d.id[0] != 0, d.id[1] != 0, d.id[2] != 0);
    /* 0.11.0 step 4: a file on the desktop — the script drags it onto the zone's window */
    k1_log(TAG, "pobrane: plik na pulpicie do upuszczenia: %d",
           plik_w_folderze(d.fd, K1_FOLDER_PULPIT, "d-upusc.bin", 2500) != 0);
    if (strefa_raz_start(K1_STREFA_TRYB_ODBIOR)) {
        for (int i = 0; i < 3; i++) /* "Wyślij do…" twice, then "Otwórz w…" — as Pliki after the user's gesture */
            if (!zrob(d.fd, k1_komunikat_nowy(K1_KOM_DOK_DO_STREFY, d.id[i], K1_STREFA_PROBNA, i == 2, 0, 0, 0), -1))
                k1_log(TAG, "pobrane: plik do strefy — odmowa skarbca");
        w_trakcie(&d, w);
        czekaj_strefa(0, 1500); /* step 4: the script drags a file onto its window at the end */
        k1_log(TAG, "strefy: strefa skończyła się (tryb %d)", K1_STREFA_TRYB_ODBIOR);
    }
    msleep(2000);
    sprawdz_do_strefy(&d, w);
    close(d.fd);
    close(d.fn);
}

int t_pobrane_scenariusz(void)
{
    int i;
    for (i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    msleep(3000);
    k1_log(TAG, "pobrane: tryb testu pobranych");
    if (strefa_raz_start(K1_STREFA_TRYB_POBRANIE)) { /* the script clicks the windows */
        zostawiony();
        czekaj_strefa(0, 1500);
        k1_log(TAG, "strefy: strefa skończyła się (tryb %d)", K1_STREFA_TRYB_POBRANIE);
    }
    if (strefa_raz_start(K1_STREFA_TRYB_POBRANIE_ZLE)) {
        for (i = 0; i < 6000 && find_process("strefa") > 0; i++) { /* "Zapisz" for every file it tells of */
            for (int id = 1; id <= 40 && i % 3 == 0; id++)
                zapytaj(k1_komunikat_nowy(K1_KOM_POBRANIE_DECYZJA, K1_STREFA_PROBNA, id, 1, 0, 0, 0), NULL, 10);
            msleep(100);
        }
        k1_log(TAG, "strefy: strefa skończyła się (tryb %d)", K1_STREFA_TRYB_POBRANIE_ZLE);
    }
    msleep(2000);
    sprawdz_pobrane();
    do_strefy(); /* 0.11.0 step 3 */
    k1_log(TAG, "pobrane: koniec scenariusza");
    for (;;)
        pause();
}
