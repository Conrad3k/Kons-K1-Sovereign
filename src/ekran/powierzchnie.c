/* K1 ekran — the surfaces of the clients (split out of okna.c in 0.9.0 step 9, before the frame of the zones in 0.10):
 * the memory a client may take, a new surface from a sealed memfd (checked: size, seals, the client's budget) and where
 * it goes, committing a damaged part. Part of ekran (ekran.h). */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ekran.h"
#include "k1_log.h"

/* The shell's panels at 100 % (the bars, the Start menu, the window switcher, the popovers: about 0.8 Mpx of interface
 * px whatever the screen) fit in this many pixels. */
#define PANELE_PX (1280u * 800u)
#define WZORCE_W 1280 /* the screen of the reference screenshots at 100 %: on a smaller one a new window is moved into */
#define WZORCE_H 800  /* the work area (0.30.2: at 1366 × 768 the bottom bar covered the player of Muzyka) */

/* The memory a client's surfaces (each double-buffered) may take: two full screens; the password screen one. The shell
 * has its desktop layer (the screen) and its panels, of a size of their own in interface px: room for them as on a
 * 1280 x 800 screen at least, growing with the scale as its square (0.21.0 step 8: at 125 % on 1280 x 800, and at 100 %
 * on 1024 x 768 when it made its panels again, its last panel no longer fit in two screens). */
static size_t budzet_klienta(const struct klient *k)
{
    size_t ekran = (size_t)s.W * (size_t)s.H * 4u * 2u, skala = (size_t)s.ust[K1_UST_SKALA_EKRANU], panele;
    if (k->rola == K1_ROLA_LOGOWANIE)
        return ekran;
    if (k->rola != K1_ROLA_POWLOKA)
        return 2u * ekran;
    skala = skala < 100 ? 100 : skala;
    panele = ekran > (size_t)PANELE_PX * 8u ? ekran : (size_t)PANELE_PX * 8u;
    return ekran + panele * skala * skala / 10000u;
}

static int ma_rodzaj(int kl, int rodzaj)
{
    int i;
    for (i = 0; i < MAKS_POW; i++)
        if (s.p[i].uzyta && s.p[i].kl == kl && s.p[i].rodzaj == rodzaj)
            return 1;
    return 0;
}

/* Why the client may not have one more surface of `rozmiar` bytes (NULL: it may); *wolny = a free slot. */
/* k1: napis do logu */
static const char *miejsce_na_pow(int kl, const struct k1_komunikat *m, size_t rozmiar, int *wolny)
{
    const struct klient *k = &s.kl[kl];
    size_t zajete = 0;
    int i, okien = 0;
    if (znajdz_pow(kl, m->obiekt) >= 0 && !(m->c == K1_POW_OKNO && m->e == 1))
        return "powierzchnia o tym numerze już istnieje";
    if (m->c == K1_POW_PULPIT && (k->rola != K1_ROLA_POWLOKA || ma_rodzaj(kl, K1_POW_PULPIT)))
        return k->rola != K1_ROLA_POWLOKA ? "pulpit tylko dla powłoki" : "drugi pulpit";
    if (m->c == K1_POW_ZABEZPIECZENIA && (k->rola != K1_ROLA_POWLOKA || ma_rodzaj(kl, K1_POW_ZABEZPIECZENIA)))
        return k->rola != K1_ROLA_POWLOKA ? "ekran zabezpieczeń tylko dla powłoki" : "drugi ekran zabezpieczeń";
    if (m->c == K1_POW_OKNO && m->d == K1_POW_SRODEK && k->uid != K1_UID_INSTALACJA) /* 0.28.0 (ADR 0101) */
        return "okno pośrodku ekranu tylko dla Instalatora";
    if (m->c != K1_POW_PULPIT && m->c != K1_POW_ZABEZPIECZENIA && (m->c == K1_POW_PANEL) != panele(k))
        return m->c == K1_POW_PANEL ? "panele tylko dla powłoki" : "okna tylko dla aplikacji";
    i = znajdz_pow(kl, m->obiekt);
    if (m->a > s.W || m->b > s.H ||
        (m->c == K1_POW_OKNO && m->b > s.H - na_ekran(K1_PASEK_GORNY) && !(m->e == 1 && i >= 0 && pelny_jest(&s.p[i]))))
        return "powierzchnia większa niż ekran"; /* 0.11.0 step 1: a zone's window in full screen — the whole screen */
    *wolny = -1;
    for (i = 0; i < MAKS_POW; i++) {
        if (!s.p[i].uzyta && *wolny < 0)
            *wolny = i;
        if (s.p[i].uzyta && s.p[i].kl == kl && !(m->e == 1 && s.p[i].id == m->obiekt)) { /* a replaced one: not */
            okien++;
            if (s.p[i].rodzaj != K1_POW_ZABEZPIECZENIA)
                zajete += s.p[i].rozmiar;
        }
    }
    if (*wolny < 0 || okien >= (panele(k) ? K1_POW_MAKS : k->rola == K1_ROLA_STREFA ? 1 : MAKS_OKIEN_KLIENTA))
        return "za dużo powierzchni";
    /* Every mapped surface costs ekran memory when it is composed: at most what two full-screen
     * windows need per client (budzet_klienta), so that clients cannot exhaust ekran's cgroup. */
    /* 0.13.0 step 6: the security screen outside the budget — one, never larger than the screen, and it must always show */
    if (m->c != K1_POW_ZABEZPIECZENIA && zajete + rozmiar > budzet_klienta(k))
        return "przekroczony limit pamięci powierzchni";
    return NULL;
}

/* Only a sealed memfd of exactly the right size: it can never shrink under our mapping. NULL = good. */
/* k1: napis do logu */
static const char *sprawdz_memfd(int fd, size_t rozmiar)
{
    const int wszystkie = F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL;
    struct stat st;
    int uszczelnienia = fcntl(fd, F_GET_SEALS);
    if (uszczelnienia < 0)
        return "deskryptor nie jest memfd";
    if ((uszczelnienia & wszystkie) != wszystkie)
        return "memfd bez pieczęci SHRINK/GROW/SEAL";
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != (off_t)rozmiar)
        return "zły rozmiar memfd";
    return NULL;
}

/* The place of window p with a picture of w x h: in the middle, cascaded by the window's number. */
void miejsce_okna(const struct pow *p, int32_t w, int32_t h, int32_t *x, int32_t *y)
{
    int32_t nr = (int32_t)((p->okno - 1) % 6), gora = na_ekran(K1_PASEK_GORNY) + (okno_strefy(p) ? strefa_nad() : 0);
    *x = (s.W - w) / 2 + na_ekran(nr * 28 - 70);
    *y = gora + (s.H - gora - na_ekran(80) - h) / 2 + na_ekran(nr * 28 - 40); /* a zone's frame: strefy.c */
    *x = *x < 0 ? 0 : *x;
    *y = *y < gora + na_ekran(8) ? gora + na_ekran(8) : *y;
}

/* Where a new surface appears: a panel where the shell says, a window in the middle, cascaded (0.21.0 step 6: the bars
 * and the steps in interface px; at a scale other than 100 % and on a small screen nowa_pow then moves a window into the
 * work area where it would reach under the bottom bar or past the edge — at 100 % from 1280 × 800 windows stand as before
 * 0.21, which the reference screenshots hold). */
static void polozenie_nowej(struct pow *p, const struct k1_komunikat *m)
{
    if (p->rodzaj == K1_POW_PANEL || p->rodzaj == K1_POW_ZABEZPIECZENIA) {
        p->x = m->d;
        p->y = m->e;
    } else if (p->rodzaj == K1_POW_PULPIT) {
        p->x = p->y = 0;
    } else if (p->srodek) { /* 0.28.0 (ADR 0101): exactly over the card of the welcome screen */
        p->okno = ++s.nastepne_okno;
        p->x = (s.W - p->w) / 2;
        p->y = (s.H - p->h) / 2;
    } else {
        p->okno = ++s.nastepne_okno;
        miejsce_okna(p, p->w, p->h, &p->x, &p->y);
    }
}

/* 0.10.5 step 4 (T12): a window's surface in the size ekran asked for (ROZMIAR) in place of the old one — shown from
 * its first commit; any other size, or no request, is refused (the old picture stays). 0.21.0 step 3: after a new
 * scale an application's window once in any size (skala.c). NULL: taken. */
/* k1: napis do logu */
static const char *zamiana(int kl, const struct k1_komunikat *m, int fd)
{
    int i = znajdz_pow(kl, m->obiekt);
    size_t rozmiar = (size_t)m->a * (size_t)m->b * 4u * 2u;
    const char *powod;
    int wolny;
    void *mem;
    struct pow *p;
    if (i < 0 || s.p[i].rodzaj != K1_POW_OKNO)
        powod = "zamiana nieznanej powierzchni";
    else if (!s.p[i].po_skali && (s.p[i].zadany_w == 0 || m->a != s.p[i].zadany_w || m->b != s.p[i].zadany_h))
        powod = "rozmiar inny niż ten, o który prosił ekran";
    else if ((powod = miejsce_na_pow(kl, m, rozmiar, &wolny)) == NULL)
        powod = sprawdz_memfd(fd, rozmiar);
    if (powod != NULL) {
        close(fd);
        return powod;
    }
    mem = mmap(NULL, rozmiar, PROT_READ, MAP_SHARED, fd, 0);
    close(fd);
    if (mem == MAP_FAILED)
        return "mmap powierzchni nieudany";
    p = &s.p[i];
    if (p->nowa_mem != NULL) /* a newer size came before the last one was shown */
        munmap((void *)(uintptr_t)p->nowa_mem, p->nowa_rozmiar);
    p->nowa_mem = mem;
    p->nowa_rozmiar = rozmiar;
    p->nowa_w = m->a;
    p->nowa_h = m->b;
    p->po_skali = 0;
    return NULL;
}

void nowa_pow(int kl, const struct k1_komunikat *m, int fd)
{
    size_t rozmiar = (size_t)m->a * (size_t)m->b * 4u * 2u;
    const char *powod;
    int wolny = -1;
    void *mem;
    struct pow *p;

    if (fd < 0) {
        odrzuc(kl, "powierzchnia bez deskryptora");
        return;
    }
    if (m->c == K1_POW_OKNO && m->e == 1) {
        if ((powod = zamiana(kl, m, fd)) != NULL)
            odrzuc(kl, powod);
        return;
    }
    powod = miejsce_na_pow(kl, m, rozmiar, &wolny);
    if (powod == NULL)
        powod = sprawdz_memfd(fd, rozmiar);
    if (powod != NULL) {
        close(fd);
        odrzuc(kl, powod);
        return;
    }
    mem = mmap(NULL, rozmiar, PROT_READ, MAP_SHARED, fd, 0);
    close(fd);
    if (mem == MAP_FAILED) {
        odrzuc(kl, "mmap powierzchni nieudany");
        return;
    }
    p = &s.p[wolny];
    memset(p, 0, sizeof *p);
    p->uzyta = 1;
    p->kl = kl;
    p->id = m->obiekt;
    p->rodzaj = m->c;
    p->w = m->a;
    p->h = m->b;
    p->mem = mem;
    p->rozmiar = rozmiar;
    p->polowa = -1;
    p->pokaz = 1;
    p->z = ++s.z_licznik;
    p->srodek = p->rodzaj == K1_POW_OKNO && m->d == K1_POW_SRODEK;
    polozenie_nowej(p, m);
    if (p->rodzaj == K1_POW_OKNO && !p->srodek && (s.ust[K1_UST_SKALA_EKRANU] != 100 || s.W < WZORCE_W || s.H < WZORCE_H))
        rozmiar_dopasuj(wolny);
}

void zatwierdz(int kl, const struct k1_komunikat *m)
{
    int i = znajdz_pow(kl, m->obiekt);
    struct pow *p;
    if (i < 0)
        { odrzuc(kl, "zatwierdzenie nieznanej powierzchni"); return; }
    p = &s.p[i];
    if (p->nowa_mem != NULL) { /* the first commit of the new size: it replaces the old surface now */
        uszkodz_pow(p);
        munmap((void *)(uintptr_t)p->mem, p->rozmiar);
        p->mem = p->nowa_mem;
        p->rozmiar = p->nowa_rozmiar;
        p->w = p->nowa_w;
        p->h = p->nowa_h;
        p->nowa_mem = NULL;
        p->polowa = m->a;
        uszkodz_pow(p);
        k1_log(TAG, "okno %u: powierzchnia %dx%d w %d,%d", p->okno, (int)p->w, (int)p->h, (int)p->x, (int)p->y);
        if (!okno_strefy(p)) /* an application's window is replaced only at a new scale (zamiana) */
            rozmiar_dopasuj(i);
    }
    p->polowa = m->a;
    p->czeka_ramka = 1;
    if (okno_strefy(p))
        strefy_kolor_klatka(i); /* 0.20.0 (ADR 0086): the bar may take a new colour */
    if (p->bufor != 0) { /* 0.10.11 step 2: its own pixels again, not a buffer of the card */
        p->bufor = 0;
        uszkodz_pow(p);
    }
    if (!p->widoczna) {
        p->widoczna = p->pokaz;
        uszkodz_pow(p);
        if (s.kl[kl].rola == K1_ROLA_LOGOWANIE)
            kurtyna_panel(); /* 0.29.0 (ADR 0110): it comes up over the curtain */
        if (p->rodzaj == K1_POW_OKNO) {
            struct klient *k = &s.kl[kl];
            k1_log(TAG, "okno %u (%s) %dx%d w %d,%d", p->okno, nazwa_roli(k), (int)p->w, (int)p->h, (int)p->x,
                   (int)p->y);
            zglos_okno(p, K1_OKNO_NOWE);
            na_wierzch(i);
            if (okno_strefy(p))
                rozmiar_nowe_okno(i); /* 0.10.5 step 4: the size its session had */
            animacja_wejscie(i); /* 0.30.0 (ADR 0113) */
            /* Focus stealing protection: a new window gets the keyboard only if nothing else has
             * it, the focused window is the client's own, or it is the first window of a client
             * that has just been started (by the user, through the shell). Otherwise it opens
             * just below the focused window, so what is on top is always what receives the keys. */
            if (s.fokus < 0 || s.p[s.fokus].kl == kl || (!k->mial_okno && k1_teraz() - k->od < CZAS_PIERWSZEGO_OKNA)) {
                ustaw_fokus(i);
            } else {
                k1_log(TAG, "okno %u bez fokusu (ochrona klawiatury)", p->okno);
                na_wierzch(s.fokus);
                zglos_okno(p, K1_OKNO_NIEAKTYWNE);
            }
            k->mial_okno = 1;
        }
        return;
    }
    {
        /* Damage only inside the surface itself. */
        struct prost r = { 0, 0, p->w, p->h }, d = { m->b, m->c, m->d, m->e };
        if (m->d > 0 && m->e > 0 && !przetnij(&d, &r))
            return;
        if (m->d > 0 && m->e > 0)
            r = d;
        uszkodz(p->x + r.x, p->y + r.y, r.w, r.h);
    }
}
