/* K1 nadzorca — a file from Pliki to a zone (0.11.0 step 3, ADR 0052; the owner's D4: A). The user chose "Wyślij do…" or
 * "Otwórz w…" a session in Pliki or on the desktop (K1's menu: the gesture); skarbiec let our channel K1_WL_DO_STREF read
 * that file and says so (SKARB_DO_STREFY, with the file's entry). A session that is closed is opened (D4: A); its VMM gets
 * STREFA_DO_PLIK (the name, the size, "otworz") and then, each time it asks (STREFA_DO_ODP DALEJ), the next piece read from
 * skarbiec (DOK_CZYTAJ → DOK_TRESC → STREFA_DO_KAWALEK, the memfd passed on as it is). One file at a time in each zone; its
 * others wait in order, and no zone waits for another one's (0.28.8: before, a file of a zone that never started stopped
 * the files of all). A session that is just closing opens again for the file when its old machine ended; one whose machine
 * ended by itself with the file on its way opens again for it once; a file whose zone does not run is given up after
 * BEZ_STREFY_S. What K1 sent stays bound to the session (zone, K1's number → the file) until the zone
 * ends: its changed version (strefy_pliki.c: STREFA_PLIK with d = that number) goes back into the original — opening it
 * there was the consent (0.28.5, ADR 0104). A place the user picked in "Zapisz jako" of the zone's program is bound the
 * same way (ADR 0105, strefy_okno.c), only nothing is sent. A file opened on a USB stick (0.30.0, ADR 0116) goes the same
 * way, only its content comes from the stick's czytnik and its changed version is saved as a new file in Pobrane (the stick
 * is not written). The log: numbers only. */
#include "nadzorca.h"

#include "k1_memfd.h"

#define KOLEJKA 16 /* files on their way to the zones; Pliki open 8 at once (K1_MENU_OTWORZ_NARAZ) */
#define BEZ_STREFY_S 60.0 /* a zone that did not start: "Mało pamięci" may still open it, after the user closed another */
#define POWIAZAN 128 /* files and places given to the zones that run (skarbiec gives K1_DOK_DOSTEP_APL to the channel) */

static struct powiazanie powiazania[POWIAZAN];
static struct wysylka {
    int strefa, otworz;
    int pendrive;        /* the stick the file is on (its content from there), 0: in skarbiec */
    uint32_t nr, id;
    uint64_t rozmiar;
    uint32_t kawalek;    /* the next piece to read */
    int czyta, wyslana;  /* a DOK_CZYTAJ without its answer; DO_PLIK went to the VMM */
    int znowu;           /* 1: its zone ended under it — to be opened again for it; 2: that was done */
    double bez_strefy;   /* since when its zone neither runs nor opens; 0: it does */
} kol[KOLEJKA];
static int n_kol;
static uint32_t nastepny_nr;
int do_skarb = -1; /* our channel to skarbiec (owner K1_WL_DO_STREF) */

struct powiazanie *strefa_powiazanie(int strefa, uint32_t nr)
{
    for (int i = 0; i < POWIAZAN; i++)
        if (powiazania[i].strefa == strefa && powiazania[i].nr == nr)
            return &powiazania[i];
    return NULL;
}

int kanal_do_stref(void)
{
    if (do_skarb < 0)
        do_skarb = kanal_do_skarbca(K1_WL_DO_STREF, 0);
    return do_skarb;
}

static void do_vmm(int strefa, struct k1_komunikat k, int fd)
{
    if (strefa_kanal[strefa] < 0 || k1_kanal_wyslij(strefa_kanal[strefa], &k, sizeof k, fd) != 0)
        k1_log(TAG, "strefa %d: plik do VMM nieudany", strefa);
}

static void usun(int i)
{
    memmove(&kol[i], &kol[i + 1], (size_t)(n_kol - 1 - i) * sizeof kol[0]);
    n_kol--;
}

/* The file whose turn it is in zone `strefa`: the first one of the queue for it, or NULL. */
static struct wysylka *pierwszy(int strefa)
{
    for (int i = 0; i < n_kol; i++)
        if (kol[i].strefa == strefa)
            return &kol[i];
    return NULL;
}

static int zamyka_sie(int strefa)
{
    return strefy_zamykane() >> (strefa - 1) & 1;
}

/* A zone that starts now has a file to open: its program gets it as an argument (0.28.7, gosc/aplikacja_pliki.c). */
int strefa_do_czeka(int strefa)
{
    for (int i = 0; i < n_kol; i++)
        if (kol[i].strefa == strefa && kol[i].otworz == K1_PS_TRYB_OTWORZ)
            return 1;
    return 0;
}

/* File `w` to its zone's VMM, when it is its turn and the zone runs (it was opened for it) — not to one that closes: its
 * machine would take the file with it. */
static void zacznij(struct wysylka *w)
{
    struct powiazanie *p;
    int fd;
    if (w->wyslana || w != pierwszy(w->strefa) || strefa_kanal[w->strefa] < 0 || zamyka_sie(w->strefa) ||
        (p = strefa_powiazanie(w->strefa, w->nr)) == NULL)
        return;
    if ((fd = k1_memfd_z_danymi("k1-nazwa", p->nazwa, strlen(p->nazwa))) < 0)
        return;
    do_vmm(w->strefa, k1_komunikat_nowy(K1_KOM_STREFA_DO_PLIK, w->nr, k1_kom_niskie(w->rozmiar), k1_kom_wysokie(w->rozmiar),
                                        (int32_t)strlen(p->nazwa), w->otworz, 0), fd);
    close(fd);
    w->wyslana = 1;
}

/* A new number of K1 for file `id` of zone `strefa` (id 0: not there yet) in `folder`. */
static struct powiazanie *powiaz(int strefa, uint32_t id, uint32_t folder, uint32_t gen, int typ, const char *nazwa)
{
    struct powiazanie *p = NULL;
    for (int i = 0; i < POWIAZAN && p == NULL; i++)
        if (powiazania[i].strefa == 0)
            p = &powiazania[i];
    if (p == NULL)
        p = &powiazania[(nastepny_nr) % POWIAZAN]; /* the oldest is forgotten (its changes go back as new files) */
    nastepny_nr = nastepny_nr >= K1_PS_NR_MAKS ? 1 : nastepny_nr + 1;
    *p = (struct powiazanie){ strefa, nastepny_nr, id, folder, gen, 0, typ, { 0 } };
    snprintf(p->nazwa, sizeof p->nazwa, "%s", nazwa);
    return p;
}

/* SKARB_ZAPIS_STREFY: the program of zone k->a saves a new file into folder k->obiekt, under the name in the memfd. */
void strefa_do_zapis(const struct k1_komunikat *k, int fd)
{
    char nazwa[K1_DOK_NAZWA] = { 0 };
    uint32_t nr;
    if (fd < 0 || k1_memfd_czytaj(fd, nazwa, (size_t)k->b) != 0 || !k1_dok_nazwa_poprawna(nazwa, (size_t)k->b) ||
        (nr = strefa_okno_wybrane(k->a, K1_OKNO_ZAPISZ)) == 0)
        return;
    k1_log(TAG, "strefa %d: miejsce na nowy plik (nr %u)", k->a, nastepny_nr + 1);
    strefa_okno_miejsce(nr, powiaz(k->a, 0, k->obiekt, 0, 0, nazwa));
}

/* The user gave zone `strefa` file `wpis` (powiaz: just done for it) — from skarbiec or from a USB stick. */
static void do_kolejki(int strefa, int tryb, int pendrive, const struct k1_dok_wpis *wpis)
{
    kol[n_kol++] = (struct wysylka){ .strefa = strefa, .otworz = tryb, .pendrive = pendrive, .nr = nastepny_nr, .id = wpis->id,
                                     .rozmiar = wpis->rozmiar };
    k1_log(TAG, "plik %u%s do strefy %d (nr %u, %llu B)%s", wpis->id, pendrive ? " z pendrive'a" : "", strefa, nastepny_nr,
           (unsigned long long)wpis->rozmiar,
           tryb == K1_PS_TRYB_OTWORZ ? " — otworzyć" : tryb == K1_PS_TRYB_UPUSC ? " — upuszczony na okno" :
           tryb == K1_PS_TRYB_OKNO ? " — dla programu" : "");
    if (tryb == K1_PS_TRYB_OTWORZ && bateria_kanal >= 0) { /* its window, when it has one */
        struct k1_komunikat p = k1_komunikat_nowy(K1_KOM_STREFA_POKAZ, (uint32_t)strefa, 0, 0, 0, 0, 0);
        k1_kanal_wyslij(bateria_kanal, &p, sizeof p, -1);
    }
    if (!strefa_otwarta(strefa) || zamyka_sie(strefa))
        strefa_uruchom(strefa, 0, 0); /* D4: A — a closed session is opened for it, a closing one when it ended */
    strefy_do_okresowe();
}

/* PENDRIVE_PLIK (pendrive.c). Bound as a file that is not in Pliki yet: what the program saves makes it there. */
void strefa_do_z_pendrive(int strefa, int pendrive, int tryb, const struct k1_dok_wpis *wpis)
{
    if (n_kol == KOLEJKA || pendrive_kanal(pendrive) < 0) {
        k1_log(TAG, "plik z pendrive'a do strefy %d odrzucony (%s)", strefa, n_kol == KOLEJKA ? "za dużo czeka" : "nie ma czytnika");
        return;
    }
    powiaz(strefa, 0, K1_FOLDER_POBRANE, 0, wpis->typ, wpis->nazwa);
    do_kolejki(strefa, tryb, pendrive, wpis);
}

/* SKARB_DO_STREFY: the user gave zone k->a the file (its entry in the memfd). */
void strefa_do(const struct k1_komunikat *k, int fd)
{
    static uint8_t b[K1_DOK_WPIS_BAJTY];
    struct k1_dok_wpis wpis;
    uint32_t okno = 0;
    int strefa = k->a;
    if (fd < 0 || k1_memfd_czytaj(fd, b, sizeof b) != 0 || k1_dok_wpis_czytaj(b, &wpis) != 0 || wpis.id != k->obiekt ||
        n_kol == KOLEJKA) {
        k1_log(TAG, "plik do strefy %d odrzucony (%s)", strefa, n_kol == KOLEJKA ? "za dużo czeka" : "zły wpis");
        return;
    }
    if (k->b >= K1_PS_TRYB_OKNO && /* 0.28.5: only for a program that waits for it */
        (okno = strefa_okno_wybrane(strefa, k->b == K1_PS_TRYB_OKNO ? K1_OKNO_OTWORZ : K1_OKNO_ZAPISZ)) == 0)
        return;
    if (k->b == K1_PS_TRYB_ZAPISZ) {
        k1_log(TAG, "strefa %d: zapis zastąpi plik %u (nr %u)", strefa, wpis.id, nastepny_nr + 1);
        strefa_okno_miejsce(okno, powiaz(strefa, wpis.id, wpis.rodzic, wpis.generacja, wpis.typ, wpis.nazwa));
        return;
    }
    powiaz(strefa, wpis.id, wpis.rodzic, wpis.generacja, wpis.typ, wpis.nazwa);
    do_kolejki(strefa, k->b, 0, &wpis);
}

static void koniec_pliku(struct wysylka *w, const char *jak)
{
    int strefa = w->strefa;
    k1_log(TAG, "plik do strefy %d (nr %u): %s", strefa, w->nr, jak);
    usun((int)(w - kol));
    if ((w = pierwszy(strefa)) != NULL)
        zacznij(w);
}

/* STREFA_DO_ODP from zone nr's VMM (strefy_siec.c). */
void strefa_do_odp(int strefa, const struct k1_komunikat *k)
{
    struct wysylka *w = pierwszy(strefa);
    struct k1_komunikat c;
    int zrodlo;
    if (w == NULL || !w->wyslana || w->nr != k->obiekt)
        return;
    if (k->a == K1_PLIK_GOTOWE) {
        koniec_pliku(w, k->b == 0 ? "w strefie" : "nieodebrany");
        return;
    }
    zrodlo = w->pendrive ? pendrive_kanal(w->pendrive) : kanal_do_stref();
    if (w->czyta || (uint64_t)w->kawalek * K1_DOK_KAWALEK >= w->rozmiar || zrodlo < 0)
        return;
    c = k1_komunikat_nowy(K1_KOM_DOK_CZYTAJ, w->id, (int32_t)K1_DOK_KAWALEK, (int32_t)w->kawalek, 0, 0, 0);
    if (k1_kanal_wyslij(zrodlo, &c, sizeof c, -1) == 0)
        w->czyta = 1;
}

/* DOK_TRESC (or DOK_WYNIK of a DOK_CZYTAJ: refused) for a file being sent. The same file may go to two zones at once: its
 * piece goes to the one that asked for that piece (two that asked for the same one get it one after the other).
 * `pendrive`: the stick it came from, 0: skarbiec. */
static void strefa_do_tresc(int pendrive, const struct k1_komunikat *k, int fd)
{
    struct wysylka *w = NULL;
    int tresc = k->typ == K1_KOM_DOK_TRESC && fd >= 0 && k->a > 0, pasuje = 0;
    for (int i = 0; i < n_kol && !pasuje; i++)
        if (kol[i].czyta && kol[i].pendrive == pendrive && kol[i].id == k->obiekt) {
            pasuje = tresc && k->b == (int32_t)kol[i].kawalek;
            w = pasuje || w == NULL ? &kol[i] : w;
        }
    if (w == NULL)
        return;
    w->czyta = 0;
    if (!pasuje) {
        koniec_pliku(w, "nie da się przeczytać"); /* the VMM's time limit ends it there */
        return;
    }
    do_vmm(w->strefa, k1_komunikat_nowy(K1_KOM_STREFA_DO_KAWALEK, w->nr, k->a, (int32_t)w->kawalek, 0, 0, 0), fd);
    w->kawalek++;
}

static int w_kolejce(const struct powiazanie *p)
{
    for (int i = 0; i < n_kol; i++)
        if (kol[i].strefa == p->strefa && kol[i].nr == p->nr)
            return 1;
    return 0;
}

/* The machine of file `w` (sent, not taken yet) ended: when the user closed the session, the file ends with it; when the
 * program ended by itself as the file came, the session opens again for it — once (strefy_do_okresowe). */
static void strefa_znikla(struct wysylka *w)
{
    if (zamyka_sie(w->strefa) || w->otworz != K1_PS_TRYB_OTWORZ || w->znowu) {
        koniec_pliku(w, "strefa skończyła się");
        return;
    }
    w->wyslana = w->czyta = 0;
    w->kawalek = 0;
    w->znowu = 1;
}

/* Zone nr ended: a file being sent to it ends, the consent to write the files it had too (0.28.5) — the ones still
 * waiting for its next start keep theirs. */
void strefa_do_koniec(int strefa)
{
    struct wysylka *w = pierwszy(strefa);
    if (w != NULL && w->wyslana)
        strefa_znikla(w);
    for (int i = 0; i < POWIAZAN; i++)
        if (powiazania[i].strefa == strefa && !w_kolejce(&powiazania[i]))
            powiazania[i].strefa = 0;
    strefa_okno_koniec(strefa);
    strefa_powiad_koniec(strefa);
}

/* skarbiec's answers on our channel: content for a zone (DOK_TRESC), results of a changed version's writing. */
void obsluz_do_skarb(void)
{
    for (int i = 0; i < 16 && do_skarb >= 0; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(do_skarb, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (w == K1_ODB_JEST && (k.typ == K1_KOM_DOK_TRESC || (k.typ == K1_KOM_DOK_WYNIK && k.a == K1_KOM_DOK_CZYTAJ)))
            strefa_do_tresc(0, &k, fd);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_DOK_WYNIK)
            pobranie_wynik_skarbca(&k); /* strefy_pliki.c: a changed version */
        if (fd >= 0)
            close(fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(do_skarb);
            do_skarb = -1;
            for (int j = n_kol - 1; j >= 0; j--)
                if (kol[j].czyta && !kol[j].pendrive)
                    koniec_pliku(&kol[j], "skarbiec skończył się");
            pobranie_skarb_koniec(); /* strefy_pliki.c */
            return;
        }
    }
}

/* Content of files on the USB sticks, from their czytniki. */
void obsluz_pen_tresc(void)
{
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++)
        for (int i = 0; i < 16 && pen_tresc[nr] >= 0; i++) {
            struct k1_komunikat k;
            int fd = -1;
            enum k1_odbior_wynik w = k1_odbierz_komunikat(pen_tresc[nr], K1_UID_CZYTNIK, K1_KIER_OD_SKARBCA, &k, &fd);
            if (w == K1_ODB_JEST && (k.typ == K1_KOM_DOK_TRESC || k.typ == K1_KOM_DOK_WYNIK))
                strefa_do_tresc(nr, &k, fd);
            if (fd >= 0)
                close(fd);
            if (w == K1_ODB_PUSTO)
                break;
            if (w == K1_ODB_KONIEC)
                pendrive_koniec(nr);
        }
}

/* Stick `pendrive` or its czytnik went away: the files on their way from it end. */
void strefa_do_bez_pendrive(int pendrive)
{
    for (int i = n_kol - 1; i >= 0; i--)
        if (i < n_kol && kol[i].pendrive == pendrive)
            koniec_pliku(&kol[i], "pendrive odłączony");
}

/* Our channel to a czytnik is closed when no file waits for it: a czytnik without clients is stopped. */
static void zwolnij_pendrive(void)
{
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++) {
        int i;
        for (i = 0; i < n_kol && kol[i].pendrive != nr; i++)
            ;
        if (i == n_kol && pen_tresc[nr] >= 0) {
            close(pen_tresc[nr]);
            pen_tresc[nr] = -1;
        }
    }
}

/* Every loop: a queued file whose zone is ready now (its VMM's channel); one whose zone is gone. */
void strefy_do_okresowe(void)
{
    strefy_okno_okresowe();
    for (int i = n_kol - 1; i >= 0; i--) {
        struct wysylka *w = &kol[i];
        if (w->znowu == 1 && !strefa_otwarta(w->strefa)) {
            w->znowu = 2;
            k1_log(TAG, "strefa %d skończyła się, zanim dostała plik nr %u — otwieram ją dla niego", w->strefa, w->nr);
            strefa_uruchom(w->strefa, 0, 0);
        }
        if (strefa_otwarta(w->strefa))
            w->bez_strefy = 0;
        else if (w->bez_strefy == 0)
            w->bez_strefy = k1_teraz();
        else if (k1_teraz() - w->bez_strefy > BEZ_STREFY_S) {
            koniec_pliku(w, "strefa się nie otworzyła");
            continue;
        }
        zacznij(w);
    }
    zwolnij_pendrive();
}
