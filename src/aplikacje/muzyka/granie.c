/* K1 Muzyka — playing (0.17.5, ADR 0084).
 *
 * The music decoder gives the track's samples in parts (DEKM_PROBKI: float stereo at the file's own rate where K1 plays it,
 * else 48 kHz — 0.30.0, ADR 0118; every frame counted here is one of that rate, graj_hz; each a sealed memfd — checked:
 * its size exactly what the part says, its seals; mapped read only, then closed); the first part comes after 2 s of
 * music, so the track starts while the rest is decoded. Muzyka copies them as they are into its ring to the sound service
 * (format F32 at that rate — nothing rounded on the way: a 24-bit file reaches the card whole where the card takes 24 bits;
 * the service says what rate the card plays at, and why when it is another: graj_karta) and writes
 * more as the service takes them (DZWIEK_ODTWORZONO). One stream: pause and seeking end it at once (DZWIEK_ZAMKNIJ
 * OD_RAZU) and the next starts where it stopped, once the service said the last ended; the end of the track ends it after
 * what was written played (PO_ODEGRANIU) — then the next track of the library. The position is what the service took. The
 * parts of a track are freed before the next is decoded (their memory counts in the decoder's limit). Part of Muzyka
 * (muzyka.h). */
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "k1_dzwiek.h"
#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "k1_uslugi.h"
#include "muzyka.h"

_Static_assert(K1_MUZ_RAMKA == K1_DZW_RAMKA_MAKS, "the decoder's frame is the ring's F32 frame");
_Static_assert(K1_MUZ_CZESTOTLIWOSC == K1_DZW_CZESTOTLIWOSC, "the decoder gives the service's rate");

#define CO_ILE_MS 250 /* the progress bar while it plays */

int g_stan;
uint32_t g_id;

static struct czesc {
    const float *p;
    uint64_t od;
    uint32_t ramki;
} czesci[K1_MUZ_CZESCI_MAKS];
static uint32_t n_czesci;
static uint64_t zdekodowane;
static int wszystkie;
static uint32_t hz = K1_MUZ_CZESTOTLIWOSC; /* the rate of the samples (the first part says it) */
static uint32_t karta_hz;                  /* the rate the card plays them at, 0: it has not said */
static int powod_hz;                       /* K1_DZW_HZ_*: why it is not theirs */
static struct k1_muz_opis opis;
static int ma_opis;

enum { S_NIC = 0, S_GRA, S_ZAMYKA, S_KONCZY }; /* the stream: none, open, ending at once, ending after what was written */
static int dzw = -1, karta = K1_DZW_KARTA_SZUKA, strumien;
static int pierscien_fd = -1;
static float *pierscien;
static uint32_t pierscien_ramek;           /* its frames: by the rate (k1_dzw_pierscien_ramek) */
static uint64_t start, zapis, pobrane, poz; /* the stream's first frame, the next to write, taken; the position without one */
static uint32_t w_pierscieniu, wolne;       /* written in this stream (its place in the ring); room */
static int64_t chce_od = -1;                /* a stream from this frame, once none is open */

static void do_dzwieku(int typ, int32_t a, int32_t b, int32_t c, int fd)
{
    struct k1_komunikat m = k1_komunikat_nowy((enum k1_komunikat_typ)typ, 0, a, b, c, 0, 0);
    if (dzw >= 0 && k1_kanal_wyslij(dzw, &m, sizeof m, fd) != 0)
        k1_log(TAG, "dźwięk: wysłanie nieudane");
}

uint32_t graj_hz(void)
{
    return hz;
}

uint32_t graj_karta(int *powod)
{
    *powod = powod_hz;
    return strumien == S_GRA || strumien == S_KONCZY ? karta_hz : 0;
}

uint64_t graj_pozycja(void)
{
    if (chce_od >= 0)
        return (uint64_t)chce_od;
    return strumien != S_NIC ? start + pobrane : poz;
}

uint64_t graj_zdekodowane(void)
{
    return zdekodowane;
}

uint64_t graj_dlugosc(void)
{
    uint64_t z_opisu = ma_opis ? (uint64_t)opis.ms * hz / 1000 : 0;
    return wszystkie || z_opisu < zdekodowane ? zdekodowane : z_opisu;
}

const struct k1_muz_opis *graj_opis(void)
{
    return g_id != 0 && ma_opis ? &opis : NULL;
}

static void zwolnij(void)
{
    for (uint32_t i = 0; i < n_czesci; i++)
        munmap((void *)czesci[i].p, (size_t)czesci[i].ramki * K1_MUZ_RAMKA);
    n_czesci = 0;
    zdekodowane = 0;
    wszystkie = 0;
    ma_opis = 0;
    hz = K1_MUZ_CZESTOTLIWOSC;
    karta_hz = 0;
    powod_hz = K1_DZW_HZ_PELNA;
}

/* The ring for the rate of the track: the one there is, or a new one (no stream uses it now). */
static int zrob_pierscien(void)
{
    size_t n = k1_dzw_pierscien_bajty(K1_DZW_FORMAT_F32, (int)hz);
    void *m;
    if (pierscien != NULL && pierscien_ramek == k1_dzw_pierscien_ramek((int)hz))
        return 0;
    if (pierscien != NULL)
        munmap(pierscien, (size_t)pierscien_ramek * K1_MUZ_RAMKA);
    pierscien = NULL;
    if (pierscien_fd >= 0)
        close(pierscien_fd);
    pierscien_fd = k1_memfd_nowy("k1-muzyka");
    if (pierscien_fd < 0 || ftruncate(pierscien_fd, (off_t)n) != 0 ||
        fcntl(pierscien_fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL) != 0)
        return -1;
    m = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_SHARED, pierscien_fd, 0);
    if (m == MAP_FAILED)
        return -1;
    pierscien = m;
    pierscien_ramek = k1_dzw_pierscien_ramek((int)hz);
    return 0;
}

/* The samples decoded into the ring as far as it has room; after the last of them: the end of the stream. */
static void dopisz(void)
{
    uint32_t c = 0;
    if (strumien != S_GRA)
        return;
    while (wolne > 0 && zapis < zdekodowane) {
        uint32_t w = w_pierscieniu % pierscien_ramek, n = wolne;
        uint64_t w_czesci;
        while (c + 1 < n_czesci && czesci[c + 1].od <= zapis)
            c++;
        w_czesci = czesci[c].od + czesci[c].ramki - zapis;
        if (n > pierscien_ramek - w)
            n = pierscien_ramek - w;
        if (n > w_czesci)
            n = (uint32_t)w_czesci;
        memcpy(pierscien + (size_t)w * 2, czesci[c].p + (zapis - czesci[c].od) * 2, (size_t)n * K1_MUZ_RAMKA);
        zapis += n;
        w_pierscieniu += n;
        wolne -= n;
        do_dzwieku(K1_KOM_DZWIEK_ZAPISANO, (int32_t)n, 0, 0, -1);
    }
    if (wszystkie && zapis >= zdekodowane) {
        do_dzwieku(K1_KOM_DZWIEK_ZAMKNIJ, K1_DZW_PO_ODEGRANIU, K1_DZW_KIER_GRA, 0, -1);
        strumien = S_KONCZY;
    }
}

/* A stream from frame `od` (a card and no stream: else it starts once they are there). */
static void otworz(uint64_t od)
{
    chce_od = (int64_t)od;
    if (dzw < 0 || karta != K1_DZW_KARTA_JEST || strumien != S_NIC || g_stan != G_GRA)
        return;
    if (zrob_pierscien() != 0) {
        k1_log(TAG, "dźwięk: pierścień nieudany");
        return;
    }
    do_dzwieku(K1_KOM_DZWIEK_OTWORZ, K1_DZW_FORMAT_F32, K1_DZW_KIER_GRA, (int32_t)hz, pierscien_fd);
    strumien = S_GRA;
    start = zapis = od;
    pobrane = 0;
    w_pierscieniu = 0;
    wolne = pierscien_ramek;
    chce_od = -1;
    dopisz();
}

/* The stream ends at once (`od` ≥ 0: then another from there). */
static void przerwij(int64_t od)
{
    if (strumien == S_GRA || strumien == S_KONCZY) {
        do_dzwieku(K1_KOM_DZWIEK_ZAMKNIJ, K1_DZW_OD_RAZU, K1_DZW_KIER_GRA, 0, -1);
        poz = start + pobrane;
        strumien = S_ZAMYKA;
    }
    chce_od = od;
    if (strumien == S_NIC && od >= 0)
        otworz((uint64_t)od);
}

void graj_stop(void)
{
    przerwij(-1);
    zwolnij();
    dekoder_przerwij();
    g_id = 0;
    g_stan = G_NIC;
    poz = 0;
}

void graj(uint32_t id)
{
    const struct utwor *u = utwor(id);
    const char *jakosc;
    if (u == NULL)
        return;
    przerwij(-1);
    zwolnij(); /* before the next is decoded: its memory is the decoder's */
    dekoder_przerwij();
    g_id = id;
    poz = 0;
    komunikat = NULL;
    g_stan = G_LADUJE;
    jakosc = u->stan == U_OPISANY ? k1_muz_jakosc_nazwa(k1_muz_jakosc(&u->o)) : NULL;
    k1_log(TAG, "gra: utwór %d z %d (%s%s%s)", pozycja_utworu(id) + 1, n_utworow, k1_typ_nazwa(u->typ),
           jakosc != NULL ? ", " : "", jakosc != NULL ? jakosc : "");
    if (u->rozmiar > K1_MUZ_MAKS_BAJTY) {
        granie_blad(id, K1_MUZ_BLAD_PAMIEC);
        return;
    }
    if (dekoder_zadaj(u, K1_MUZ_TRYB_GRAJ) != 0)
        granie_blad(id, K1_MUZ_BLAD_USZKODZONY);
    chce_od = 0;
}

void graj_pauza(void)
{
    if (g_stan == G_GRA) {
        g_stan = G_PAUZA;
        przerwij(-1);
        k1_log(TAG, "pauza");
    } else if (g_stan == G_PAUZA) {
        g_stan = G_GRA;
        k1_log(TAG, "gra dalej");
        if (strumien == S_NIC)
            otworz(poz);
        else
            chce_od = (int64_t)poz;
    } else if (g_stan != G_LADUJE && n_utworow > 0) {
        graj(g_id != 0 && utwor(g_id) != NULL ? g_id : utwory[kolejnosc[0]].id);
    }
}

void graj_krok(int krok)
{
    int p = pozycja_utworu(g_id);
    if (krok < 0 && g_id != 0 && graj_pozycja() > (uint64_t)3 * hz && g_stan != G_BLAD) {
        graj_przewin(0); /* the start of this one first, as in other players */
        return;
    }
    if (p >= 0 && p + krok >= 0 && p + krok < n_utworow) {
        graj(utwory[kolejnosc[p + krok]].id);
    } else if (krok > 0 && g_stan != G_BLAD) { /* the end of the library: it stops at the start of the last */
        przerwij(-1);
        chce_od = 0;
        poz = 0;
        if (g_stan == G_GRA)
            g_stan = G_PAUZA;
        k1_log(TAG, "koniec biblioteki");
    }
}

void graj_przewin(uint64_t ramka)
{
    if (g_stan != G_GRA && g_stan != G_PAUZA)
        return;
    if (ramka >= zdekodowane) {
        if (wszystkie) {
            graj_krok(1);
            return;
        }
        ramka = zdekodowane; /* not decoded yet: as far as it is */
    }
    if (g_stan == G_PAUZA) {
        poz = ramka;
        if (strumien != S_NIC)
            chce_od = (int64_t)ramka;
    } else {
        przerwij((int64_t)ramka);
    }
}

void granie_opis(uint32_t id, const struct k1_muz_opis *o)
{
    if (id != g_id)
        return;
    opis = *o;
    ma_opis = 1;
}

void granie_czesc(uint32_t id, uint32_t ramki, uint32_t nr, int ostatnia, uint32_t w_hz, int fd)
{
    size_t bajty = (size_t)ramki * K1_MUZ_RAMKA;
    void *p;
    if (id != g_id || nr != n_czesci || (nr > 0 && w_hz != hz) || zdekodowane + ramki > K1_MUZ_MAKS_RAMEK ||
        k1_memfd_sprawdz(fd, bajty) != 0 ||
        (p = mmap(NULL, bajty, PROT_READ, MAP_SHARED, fd, 0)) == MAP_FAILED) {
        close(fd);
        if (id == g_id)
            granie_blad(id, K1_MUZ_BLAD_USZKODZONY);
        return;
    }
    close(fd);
    czesci[n_czesci++] = (struct czesc){ p, zdekodowane, ramki };
    zdekodowane += ramki;
    hz = w_hz; /* one of K1_DZW_CZESTOTLIWOSCI (k1_kom_muzyka.c), the same for every part */
    wszystkie = ostatnia;
    if (ostatnia)
        k1_log(TAG, "zdekodowano: %u s w %u częściach, %u Hz", (unsigned)(zdekodowane / hz), n_czesci, hz);
    if (g_stan == G_LADUJE) {
        g_stan = G_GRA;
        k1_log(TAG, "gra: start");
    }
    if (strumien == S_NIC && chce_od >= 0)
        otworz((uint64_t)chce_od);
    dopisz();
}

static const char *opis_bledu(int kod)
{
    switch (kod) {
    case K1_MUZ_BLAD_FORMAT: return T("Tego pliku nie da się odtworzyć: K1 nie zna takiej muzyki.");
    case K1_MUZ_BLAD_DLUGI: return T("Ten utwór jest za długi. Muzyka odtwarza utwory do 20 minut.");
    case K1_MUZ_BLAD_PAMIEC: return T("Ten utwór jest za duży dla Muzyki.");
    default: return T("Ten plik jest uszkodzony albo niepełny.");
    }
}

void granie_blad(uint32_t id, int kod)
{
    if (id != g_id)
        return;
    k1_log(TAG, "błąd utworu (%d)", kod);
    komunikat = opis_bledu(kod);
    if (n_czesci > 0 && kod != K1_MUZ_BLAD_DLUGI) { /* its start plays: what came, no more */
        wszystkie = 1;
        dopisz();
        return;
    }
    przerwij(-1);
    zwolnij();
    g_stan = G_BLAD;
    biblioteka_blad(id, kod == K1_MUZ_BLAD_FORMAT || kod == K1_MUZ_BLAD_USZKODZONY);
}

/* ---- the sound service ---- */

static void stan_dzwieku(const struct k1_komunikat *m)
{
    int byla = karta;
    karta = m->a;
    if (karta != byla)
        k1_log(TAG, "dźwięk: karta %d", karta);
    if (karta == K1_DZW_KARTA_JEST && g_stan == G_GRA && strumien == S_NIC)
        otworz(chce_od >= 0 ? (uint64_t)chce_od : poz);
    if (karta == K1_DZW_KARTA_BRAK || karta == K1_DZW_KARTA_BLAD)
        komunikat = T("Nie słychać muzyki: K1 nie ma karty dźwiękowej, której może użyć.");
}

/* The stream ended: as we wanted (paused, moved), after the last sample (the next track), or refused. */
static void strumien_koniec(void)
{
    int byl = strumien;
    strumien = S_NIC;
    if (byl == S_KONCZY) {
        k1_log(TAG, "koniec utworu");
        poz = 0;
        graj_krok(1);
        return;
    }
    if (byl == S_GRA) {
        poz = start + pobrane;
        g_stan = G_PAUZA;
        komunikat = T("Usługa dźwięku nie przyjęła muzyki.");
        k1_log(TAG, "dźwięk: strumień odrzucony");
        return;
    }
    if (chce_od < 0) /* paused: what it took up to its end */
        poz = start + pobrane;
    if (g_stan == G_GRA)
        otworz(chce_od >= 0 ? (uint64_t)chce_od : poz);
    else if (g_stan == G_PAUZA && chce_od >= 0)
        poz = (uint64_t)chce_od, chce_od = -1;
}

/* What the service took moves only the progress bar (granie_zegar); the rest shows at once. */
static void dzwiek_odbierz(void)
{
    int widac = 0;
    for (int i = 0; i < 32 && dzw >= 0; i++) {
        struct k1_komunikat m;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(dzw, K1_UID_DZWIEK, K1_KIER_OD_DZWIEKU, &m, NULL);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) { /* the service ended: nadzorca gives a channel to the new one */
            close(dzw);
            dzw = -1;
            apl.kanaly[KANAL_DZWIEK].fd = -1;
            if (strumien != S_NIC)
                poz = start + pobrane;
            if (g_stan == G_GRA)
                chce_od = (int64_t)poz;
            strumien = S_NIC;
            widac = 1;
            break;
        }
        if (w != K1_ODB_JEST)
            continue;
        if (m.typ == K1_KOM_DZWIEK_STAN) {
            stan_dzwieku(&m);
            widac = 1;
        } else if (m.typ == K1_KOM_DZWIEK_ODTWORZONO && strumien != S_NIC) {
            pobrane += (uint32_t)m.a;
            wolne += (uint32_t)m.a;
            if (m.c != 0 && ((uint32_t)m.c != karta_hz || m.d != powod_hz)) {
                karta_hz = (uint32_t)m.c;
                powod_hz = m.d;
                widac = 1;
                k1_log(TAG, "utwór %u Hz, karta %u Hz%s", hz, karta_hz, karta_hz == hz ? " — bez przeliczania" : "");
            }
            if (m.b) {
                strumien_koniec();
                widac = 1;
            } else {
                dopisz();
            }
        }
    }
    if (widac)
        k1_apl_odswiez(&apl);
}

void granie_nadzorca_dzwiek(int fd)
{
    int nowy = fcntl(fd, F_DUPFD_CLOEXEC, 0);
    if (nowy < 0 || fcntl(nowy, F_SETFL, O_NONBLOCK) != 0) {
        if (nowy >= 0)
            close(nowy);
        return;
    }
    if (dzw >= 0)
        close(dzw);
    dzw = nowy;
    apl.kanaly[KANAL_DZWIEK].fd = dzw;
    if (strumien != S_NIC)
        poz = start + pobrane;
    strumien = S_NIC;
    k1_log(TAG, "dźwięk: kanał do usługi dźwięku");
    if (g_stan == G_GRA)
        otworz(chce_od >= 0 ? (uint64_t)chce_od : poz);
}

void granie_koniec(void)
{
    przerwij(-1);
}

/* The progress bar: a frame every CO_ILE_MS while a stream plays, not at every turn of the loop — each frame shown wakes
 * it, so the window drew without a break (0.30.0). Without a card nothing moves. */
int granie_zegar(void)
{
    static double nastepna;
    double t = k1_teraz();
    if (g_stan != G_GRA || strumien == S_NIC)
        return -1;
    if (t >= nastepna) {
        nastepna = t + CO_ILE_MS / 1000.0;
        k1_apl_odswiez(&apl);
    }
    return (int)((nastepna - t) * 1000.0) + 1;
}

void granie_start(void)
{
    apl.kanaly[KANAL_DZWIEK].fd = -1;
    apl.kanaly[KANAL_DZWIEK].dane = dzwiek_odbierz;
}
