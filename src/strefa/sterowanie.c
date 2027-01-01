/* K1 strefa — the lines of the guest's control channel (vsock port 1; split from vsock.c in 0.11.0 step 2, readability
 * rule 7): what each line means and the counters' line (0.10.1 step 1, S13). vsock.c keeps the connection, its credit
 * and the line being read; here only lines that are whole. Under mz.zamek (vsock_liczniki, vsock_podsumowanie: the
 * main thread). The lines themselves are listed in vsock.c's header. */
#include <stdio.h>
#include <string.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "filmy_lacze.h"
#include "linia.h"
#include "okno.h"
#include "polaczenia.h"
#include "pomiar.h"
#include "rysowanie.h"
#include "sterowanie.h"
#include "strefa.h"

/* The counters (0.10.1 step 1, S13): the guest's numbers from "liczniki" and ours, one line every LICZNIKI_ODSTEP s
 * (the main thread: vsock_liczniki — whatever the guest sends, or does not) and once more at the machine's end
 * (vsock_podsumowanie). */
#define LICZNIKI_ODSTEP 5.0
static struct {
    uint32_t g[3];   /* the guest's: available MiB, zram MiB, OOM kills */
    int sa;          /* the guest sent them at least once */
    double t;        /* the last line (k1_teraz) */
} lz;

static void liczniki_loguj(const char *kiedy)
{
    unsigned zasoby, mib;
    struct balon_stan b;
    char g[80];
    int czeka;
    unsigned long odrzucone;
    vsock_kolejka(&czeka, &odrzucone);
    gpu_liczniki(&zasoby, &mib);
    balon_stan(&b); /* 0.10.1 step 2: what K1 holds of the guest's memory, the balloon */
    if (lz.sa)
        snprintf(g, sizeof g, "dostępna %u MiB, zram %u MiB, zabite %u", lz.g[0], lz.g[1], lz.g[2]);
    else
        snprintf(g, sizeof g, "brak");
    k1_log(TAG, "liczniki%s: gość — %s; pamięć w K1 %u MiB, oddane %u MiB, balon %u MiB; grafika: zasoby %u, %u MiB; "
                "połączenia %u; vsock czeka %d, odrzucone %lu", kiedy, g, b.w_k1_mib, b.oddane_mib, b.balon_mib, zasoby,
           mib, pol_zajete(), czeka, odrzucone);
}

/* The main thread, once a second (main.c): the counters' line every LICZNIKI_ODSTEP s — also when the guest sends no
 * numbers of its own (a guest that is busy, a hostile one). */
void vsock_liczniki(void)
{
    if (k1_teraz() - lz.t < LICZNIKI_ODSTEP)
        return;
    lz.t = k1_teraz();
    liczniki_loguj("");
}

void vsock_podsumowanie(void)
{
    liczniki_loguj(" przy końcu");
}

/* "kto <1 the program|2 compositor> <code> <rule>" (0.10.1 step 1, S15): who of the guest's programs ended by itself —
 * numbers only, logged once (the first one counts, as "koniec"). 0.14.0 step 3: the program of the session is the browser
 * or an application from the Sklep — "program strefy". */
static void kto(const uint32_t *w)
{
    static int byl;
    if (byl || w[0] < 1 || w[0] > 2)
        return;
    byl = 1;
    if (w[2] > 0)
        k1_log(TAG, "gość: %s zakończony (kod %u) — kompozytor odrzucił program strefy (reguła %u)",
               w[0] == 1 ? "program strefy" : "kompozytor", w[1], w[2]);
    else
        k1_log(TAG, "gość: %s zakończony (kod %u)", w[0] == 1 ? "program strefy" : "kompozytor", w[1]);
}

/* "dzwiek <output> <microphone>" (0.20.18, gosc/pulse.c): what the application's PulseAudio server has — numbers only,
 * logged once. Output 1: the zone's card, 2: silent (the card's did not start), 3: silent (the zone has no card);
 * microphone 0: none, 1: the card's input, 2: the card's input did not start. */
static void dzwiek_aplikacji(const uint32_t *w)
{
    static const char *const wyj[] = { "", "karta strefy", "ciche zastępcze — wyjście karty nie wystartowało",
                                       "ciche zastępcze — strefa bez karty dźwięku" };
    static const char *const mik[] = { "brak", "wejście karty", "nie wystartował" };
    static int byl;
    if (byl || w[0] < 1 || w[1] > 2)
        return;
    byl = 1;
    k1_log(TAG, "gość: dźwięk aplikacji — wyjście: %s; mikrofon: %s", wyj[w[0]], mik[w[1]]);
}

/* 0.25.1: a session with fast graphics on that still draws with the processor (rysowanie.c) — said once: to the log
 * with the numbers behind it and to nadzorca, which tells gui (the user sees why). w: the "pomiar" numbers (w[1] buffers
 * of the card, w[2] of memory, both ≤ 1 << 24 — linia.c). */
static void rysowanie(const uint32_t *w)
{
    static const char *const opis[] = { "", "pośrednik grafiki się zakończył",
                                        "program w strefie nie otworzył kontekstu karty",
                                        "program w strefie zamknął konteksty karty",
                                        "program w strefie ma kontekst karty, a obraz wypełnia sam",
                                        "pośrednik grafiki nie dał mostu przy starcie" };
    static struct rysowanie r;
    struct rysowanie_karta karta;
    struct k1_komunikat k;
    uint32_t utw, zywe;
    int p;
    if (!gpu_lacze_karta(&karta)) /* fast graphics off: the user chose the processor */
        return;
    p = rysowanie_ocen(&r, w[1], w[2], &karta);
    if (p < 1 || p > K1_STREFA_PROC_MAKS)
        return;
    utw = karta.utworzone > K1_STREFA_PROC_LICZBA_MAKS ? K1_STREFA_PROC_LICZBA_MAKS : karta.utworzone;
    zywe = karta.zywe > utw ? utw : karta.zywe;
    k1_log(TAG, "szybka grafika: sesja rysuje procesorem — powód %d: %s; bufory w 10 s: karty %u, pamięci %u; "
                "konteksty karty gościa: teraz %u, od startu %u; zgłoszenia karty razem %u", p, opis[p], w[1], w[2],
           zywe, utw, karta.zgloszenia);
    k = k1_komunikat_nowy(K1_KOM_STREFA_PROCESOR, 0, p, (int32_t)w[1], (int32_t)w[2], (int32_t)zywe, (int32_t)utw);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        mz.nieznane++;
}

/* 0.25.5 (the owner: "wciąż nie wiadomo, czy ta akceleracja działa"): what the session really draws with — every
 * measurement of its compositor, the work sent to the card since the one before (draw and film submissions) and the
 * buffers shown, to nadzorca for Zasoby. Numbers only, every 10 s at most (the compositor's pace). */
static uint32_t do_liczby(uint32_t n)
{
    return n > K1_STREFA_PROC_LICZBA_MAKS ? K1_STREFA_PROC_LICZBA_MAKS : n;
}

static void karta_pomiar(const uint32_t *w)
{
    static uint32_t poprz_zgl, poprz_filmy;
    struct rysowanie_karta karta;
    struct k1_komunikat k;
    uint32_t filmy;
    if (!gpu_lacze_karta(&karta)) /* fast graphics off: Zasoby do not list the session */
        return;
    filmy = gpu_lacze_filmy() + filmy_lacze_klatki();
    k = k1_komunikat_nowy(K1_KOM_STREFA_KARTA, 0, (int32_t)do_liczby(karta.zgloszenia - poprz_zgl),
                          (int32_t)do_liczby(filmy - poprz_filmy), (int32_t)w[1], (int32_t)w[2],
                          (karta.most ? K1_STREFA_KARTA_FL_MOST : 0) | (karta.padl ? K1_STREFA_KARTA_FL_PADL : 0));
    poprz_zgl = karta.zgloszenia, poprz_filmy = filmy;
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        mz.nieznane++;
}

int sterowanie_linia(const char *l)
{
    uint32_t w[POMIAR_GOSC_LICZB];
    if (linia_liczby(l, "pomiar", w, POMIAR_GOSC_LICZB, 1u << 24)) { /* 0.10.11 step 1: the compositor's links */
        pomiar_gosc(w);
        rysowanie(w);
        karta_pomiar(w);
    } else if (linia_liczby(l, "liczniki", w, 3, 1u << 24)) {
        memcpy(lz.g, w, sizeof lz.g);
        lz.sa = 1;
    } else if (linia_liczby(l, "nacisk", w, 1, K1_STREFA_NACISK_MAKS)) /* ADR 0137: its programs wait for memory */
        waznosc_nacisk(w[0]);
    else if (linia_liczby(l, "kto", w, 3, 999))
        kto(w);
    else if (linia_liczby(l, "etap pobieranie", w, 1, 100)) /* 0.14.0 step 3: an application's package (ADR 0070) */
        okno_pobieranie((int)w[0]);
    else if (strcmp(l, "etap bez-sieci") == 0) {
        okno_etap(OKNO_ETAP_BEZ_SIECI);
        k1_log(TAG, "gość: aplikacja bez pakietu i bez sieci — czeka na internet");
    } else if (strcmp(l, "gotowa") == 0)
        k1_log(TAG, "gość gotowy (kanał sterujący) po %.1f s", k1_teraz() - mz.start_t);
    else if (strcmp(l, "etap start") == 0) { /* 0.10.2 step 1: the start screen stays until "etap okno" */
        okno_etap(OKNO_ETAP_START);
        k1_log(TAG, "gość: program strefy startuje — ekran startu do jego okna");
    } else if (strcmp(l, "pelny 1") == 0 || strcmp(l, "pelny 0") == 0) { /* 0.11.0 step 1: full screen */
        okno_pelny(l[6] == '1');
    } else if (strcmp(l, "etap okno") == 0) { /* S30: how long the browser takes to start */
        okno_etap(OKNO_ETAP_OKNO);
        k1_log(TAG, "gość: okno przeglądarki po %.1f s od startu maszyny", k1_teraz() - mz.start_t);
    }
    else if (strcmp(l, "pyta") == 0)
        mz.pyta = 1;
    else if (strcmp(l, "nie odpowiada") == 0) /* the main thread closes it within a second (petla) */
        mz.nie_odpowiada = mz.pyta;
    else if (strcmp(l, "zamykam") == 0)
        k1_log(TAG, "gość się zamyka");
    else if (linia_liczby(l, "dzwiek", w, 2, 3)) /* 0.20.18: an application's PulseAudio server (gosc/pulse.c) */
        dzwiek_aplikacji(w);
    else if (strcmp(l, "grafika bez") == 0) /* 0.20.17 (#19): the application showed no window with fast graphics */
        k1_log(TAG, "gość: aplikacja nie pokazała okna z szybką grafiką — uruchomiona od nowa bez niej");
    else if (strcmp(l, "zamykanie gotowe") == 0 || strcmp(l, "zamykanie sygnal") == 0 ||
             strcmp(l, "zamykanie po czasie") == 0)
        k1_log(TAG, "gość: przeglądarka %s po %.1f s",
               l[10] == 'g' ? "zamknęła się sama (dane sesji zapisane)" :
               l[10] == 's' ? "zamknięta sygnałem (bez zapisu danych sesji)" : "nie zamknęła się w czasie — zatrzymana",
               mz.zamykana_t > 0 ? k1_teraz() - mz.zamykana_t : 0.0);
    else if (strcmp(l, "koniec pamiec") == 0 || strcmp(l, "koniec awaria") == 0 ||
             strcmp(l, "koniec sam") == 0) {
        int kod = l[7] == 'p' ? K1_STREFA_KONIEC_PAMIEC : l[7] == 'a' ? K1_STREFA_KONIEC_AWARIA : 0;
        if (!mz.gosc_powiedzial)
            mz.kod_goscia = kod;
        mz.gosc_powiedzial = 1;
        k1_log(TAG, "gość: program strefy zakończył się sam (%s)",
               kod == K1_STREFA_KONIEC_PAMIEC ? "brak pamięci" : kod == K1_STREFA_KONIEC_AWARIA ? "awaria" : "zamknięty");
    } else if (strcmp(l, "pamiec strona") == 0)
        k1_log(TAG, "gość: strona zakończona — brak pamięci w strefie (%u)", ++mz.strony_bez_pamieci);
    else
        return 0;
    return 1;
}
