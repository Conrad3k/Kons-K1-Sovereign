/* K1 Zegar — native application: an analog dial and the time and date in the active time zone (ADR 0008); under it
 * (0.20.5) the second clock — the time in a city the user chooses, information only (drugi.c).
 * Sandbox: UID 200, seccomp (base + memfd_create, ftruncate), Landlock without any path; its channel to skarbiec
 * (fd 4) keeps only the city of the second clock. Documentation: docs/komponenty/aplikacje.md. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "k1_czas.h"
#include "k1_jezyk.h"
#include "k1_uslugi.h"
#include "zegar.h"

struct k1_apl apl;
static time_t ostatnia;

static void wskazowka(struct k1_obraz *o, float cx, float cy, float kat, float dl, float ogon, float g, uint32_t kolor)
{
    float s = sinf(kat), c = cosf(kat);
    k1_kreska(o, cx - s * ogon, cy + c * ogon, cx + s * dl, cy - c * dl, g, kolor);
}

static void rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct timespec t;
    struct k1_data d;
    const struct k1_miasto *st = k1_strefa_czasu_opis();
    char buf[64], utc_t[16], strefa[96];
    const float cx = 140, cy = 44 + 128, r = 92, pi = 3.14159265f;
    int i, odstep;
    int32_t x = 272;

    clock_gettime(CLOCK_REALTIME, &t);
    odstep = k1_czas_lokalny((int64_t)t.tv_sec, &d);
    /* dial: the one rich element of the window */
    k1_kolo(o, cx, cy, r, k1_kolor(m->pole, 255));
    k1_okrag(o, cx, cy, r, 1.0f, k1_kolor(m->tekst, 30));
    for (i = 0; i < 60; i++) {
        float a = (float)i * pi / 30.0f, dl = i % 15 == 0 ? 12.0f : (i % 5 == 0 ? 8.0f : 3.0f);
        float g = i % 5 == 0 ? 2.0f : 1.0f;
        k1_kreska(o, cx + sinf(a) * (r - 8 - dl), cy - cosf(a) * (r - 8 - dl), cx + sinf(a) * (r - 8),
                  cy - cosf(a) * (r - 8), g, k1_kolor(i % 5 == 0 ? m->tekst2 : m->tekst3, 255));
    }
    wskazowka(o, cx, cy, ((float)(d.godzina % 12) + (float)d.minuta / 60.0f) * pi / 6.0f, 46, 8, 5, k1_kolor(m->tekst, 255));
    wskazowka(o, cx, cy, ((float)d.minuta + (float)d.sekunda / 60.0f) * pi / 30.0f, 70, 10, 3.5f, k1_kolor(m->tekst, 255));
    wskazowka(o, cx, cy, (float)d.sekunda * pi / 30.0f, 78, 16, 1.5f, k1_kolor(m->akcent, 255));
    k1_kolo(o, cx, cy, 4.5f, k1_kolor(m->akcent, 255));

    snprintf(buf, sizeof buf, "%d:%02d", d.godzina, d.minuta);
    x += k1_tekst(o, K1_CZ_ZEGAR, x, 44 + 118, buf, k1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, ":%02d", d.sekunda);
    k1_tekst(o, K1_CZ_TYTUL, x + 4, 44 + 118, buf, k1_kolor(m->tekst3, 255), 0);
    snprintf(buf, sizeof buf, "%s, %d %s %d", k1_t(k1_dzien_tygodnia(d.dzien_tygodnia)), d.dzien, k1_t(k1_miesiac_dopelniacz(d.miesiac)),
             d.rok);
    k1_tekst(o, K1_CZ_TEKST, 274, 44 + 156, buf, k1_kolor(m->tekst2, 255), 0);
    k1_strefa_utc_tekst(odstep, utc_t, sizeof utc_t);
    if (st->letni != K1_LETNI_BRAK)
        snprintf(strefa, sizeof strefa, d.letni ? T("%s, czas letni (%s)") : T("%s, czas zimowy (%s)"), k1_t(st->nazwa), utc_t);
    else if (strcmp(st->klucz, "utc") == 0)
        snprintf(strefa, sizeof strefa, "%s", k1_t(st->nazwa));
    else
        snprintf(strefa, sizeof strefa, "%s (%s)", k1_t(st->nazwa), utc_t);
    k1_tekst(o, K1_CZ_MALA, 274, 44 + 180, strefa, k1_kolor(m->tekst3, 255), apl.szer - 274 - 20);
    drugi_rysuj(o, m, (int64_t)t.tv_sec);
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    if (drugi_wskaznik(rodzaj, x, y, przycisk))
        k1_apl_odswiez(&apl);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    (void)mody;
    if (drugi_klawisz(kod, wartosc))
        k1_apl_odswiez(&apl);
}

static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    (void)dx;
    if (drugi_przewin(x, y, dy))
        k1_apl_odswiez(&apl);
}

/* Every second a new picture; a choice of the second clock is saved a moment after the last change. */
static int zegar(void)
{
    struct timespec t;
    int zapis = drugi_zegar(), ms;
    clock_gettime(CLOCK_REALTIME, &t);
    if (t.tv_sec != ostatnia) {
        ostatnia = t.tv_sec;
        k1_apl_odswiez(&apl);
    }
    ms = (int)(1000 - t.tv_nsec / 1000000) + 2;
    return zapis >= 0 && zapis < ms ? zapis : ms;
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = K1_APL_ZEGAR;
    apl.szer = 540;
    apl.wys = 396; /* 0.20.5: 316 + the second clock */
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.zegar = zegar;
    apl.zamykanie = drugi_zapisz;
    drugi_wczytaj();
    apl.kanaly[0].fd = FD_SKARBIEC;
    apl.kanaly[0].dane = drugi_skarb;
    k1_apl_uruchom(&apl);
}
