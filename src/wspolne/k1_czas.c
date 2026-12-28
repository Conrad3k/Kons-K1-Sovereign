#include "k1_czas.h"
#include "k1_jezyk.h"

#include <stdio.h>
#include <string.h>

/* Days since 1970-01-01 → civil date (H. Hinnant, "chrono-Compatible Low-Level Date Algorithms"). */
static void z_dni(int64_t z, int *r, int *m, int *d)
{
    int64_t era, doe, yoe, doy, mp;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *r = (int)(yoe + era * 400 + (*m <= 2));
}

static int64_t do_dni(int r, int m, int d)
{
    int64_t y = r - (m <= 2), era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static int64_t dzielenie(int64_t a, int64_t b, int64_t *reszta)
{
    int64_t q = a / b, r = a % b;
    if (r < 0) {
        r += b;
        q--;
    }
    *reszta = r;
    return q;
}

/* The day (days since the epoch) of Sunday n (1, 2…) of month m of year r, or of its last Sunday (n = 0). */
static int64_t niedziela(int r, int m, int n)
{
    int64_t reszta, dni;
    if (n == 0) {
        dni = m == 12 ? do_dni(r + 1, 1, 1) - 1 : do_dni(r, m + 1, 1) - 1; /* the month's last day */
        dzielenie(dni + 4, 7, &reszta); /* 1970-01-01 was a Thursday (4); 0 = Sunday */
        return dni - reszta;
    }
    dni = do_dni(r, m, 1);
    dzielenie(dni + 4, 7, &reszta); /* 0 = Sunday */
    return dni + (7 - reszta) % 7 + 7 * (n - 1);
}

/* The moment (UTC) of a switch: Sunday n of month m of year r at `godzina` o'clock local, `odstep` minutes east of UTC. */
static int64_t zmiana(int r, int m, int n, int godzina, int odstep)
{
    return niedziela(r, m, n) * 86400 + godzina * 3600 - odstep * 60;
}

/* 1: summer time at utc under rule `letni` for a place `odstep` minutes east of UTC (standard time) in year r. */
static int letni_czas(enum k1_letni letni, int64_t utc, int r, int odstep)
{
    switch (letni) {
    case K1_LETNI_UE: /* the last Sunday of March and of October, 01:00 UTC */
        return utc >= zmiana(r, 3, 0, 1, 0) && utc < zmiana(r, 10, 0, 1, 0);
    case K1_LETNI_USA: /* the second Sunday of March 2:00 to the first Sunday of November 2:00 (summer time) */
        return utc >= zmiana(r, 3, 2, 2, odstep) && utc < zmiana(r, 11, 1, 2, odstep + 60);
    case K1_LETNI_AUSTRALIA: /* New South Wales: the first Sunday of October 2:00 to the first Sunday of April 3:00 */
        return utc >= zmiana(r, 10, 1, 2, odstep) || utc < zmiana(r, 4, 1, 3, odstep + 60);
    case K1_LETNI_NZ: /* the last Sunday of September 2:00 to the first Sunday of April 3:00 */
        return utc >= zmiana(r, 9, 0, 2, odstep) || utc < zmiana(r, 4, 1, 3, odstep + 60);
    default:
        return 0;
    }
}

/* Local time at utc for a place `odstep` minutes east of UTC with rule `letni`; its offset in minutes. */
static int czas_w(int64_t utc, int odstep, enum k1_letni letni, struct k1_data *d)
{
    int r, m, dz;
    int64_t dni, sek;
    z_dni(dzielenie(utc + odstep * 60, 86400, &sek), &r, &m, &dz); /* the year of the switches: the local one */
    d->letni = letni_czas(letni, utc, r, odstep);
    odstep += d->letni ? 60 : 0;
    dni = dzielenie(utc + odstep * 60, 86400, &sek);
    z_dni(dni, &d->rok, &d->miesiac, &d->dzien);
    d->godzina = (int)(sek / 3600);
    d->minuta = (int)(sek / 60 % 60);
    d->sekunda = (int)(sek % 60);
    d->dzien_tygodnia = (int)(((dni % 7) + 11) % 7);
    return odstep;
}

void k1_czas_warszawa(int64_t utc, struct k1_data *d)
{
    czas_w(utc, 60, K1_LETNI_UE, d);
}

#define X_MIASTO(k, n, nr, o, l, iana, posix) { k, n, nr, o, K1_LETNI_##l, iana, posix },
const struct k1_miasto k1_miasta[] = { K1_MIASTA(X_MIASTO) };
#undef X_MIASTO
const int k1_miasta_n = (int)(sizeof k1_miasta / sizeof k1_miasta[0]);
_Static_assert((int)(sizeof k1_miasta / sizeof k1_miasta[0]) == K1_STREFY_CZASU_MAKS + 1, "k1_czas: K1_STREFY_CZASU_MAKS");

static int strefa_nr;
static int strefa_indeks = -1;

int k1_strefa_czasu_indeks(int nr)
{
    int domyslny = 0;
    for (int i = 0; i < k1_miasta_n; i++) {
        if (k1_miasta[i].nr == nr)
            return i;
        if (k1_miasta[i].nr == 0)
            domyslny = i;
    }
    return domyslny;
}

static int indeks_teraz(void)
{
    if (strefa_indeks < 0)
        strefa_indeks = k1_strefa_czasu_indeks(strefa_nr);
    return strefa_indeks;
}

void k1_strefa_czasu_ustaw(int nr)
{
    strefa_nr = k1_strefa_czasu_jest(nr) ? nr : 0;
    strefa_indeks = k1_strefa_czasu_indeks(strefa_nr);
}

int k1_strefa_czasu(void)
{
    return strefa_nr;
}

const struct k1_miasto *k1_strefa_czasu_opis(void)
{
    return &k1_miasta[indeks_teraz()];
}

int k1_czas_miasta(int m, int64_t utc, struct k1_data *d)
{
    if (m < 0 || m >= k1_miasta_n)
        m = 0;
    return czas_w(utc, k1_miasta[m].odstep, k1_miasta[m].letni, d);
}

int k1_czas_lokalny(int64_t utc, struct k1_data *d)
{
    return k1_czas_miasta(indeks_teraz(), utc, d);
}

int64_t k1_czas_na_utc(int64_t lokalny)
{
    const struct k1_miasto *st = k1_strefa_czasu_opis();
    struct k1_data d;
    int64_t u;
    int odstep;
    if (lokalny <= 0)
        return 0;
    odstep = k1_czas_lokalny(lokalny - (int64_t)st->odstep * 60, &d);
    u = lokalny - (int64_t)odstep * 60;
    return u < 0 ? 0 : u;
}

int k1_miasto_klucz(const char *k, size_t n)
{
    for (int i = 0; i < k1_miasta_n; i++)
        if (strlen(k1_miasta[i].klucz) == n && memcmp(k1_miasta[i].klucz, k, n) == 0)
            return i;
    return -1;
}

/* Signed hour[:min] delta without "UTC" prefix, using Unicode minus U+2212. */
static void odstep_tekst(int odstep, char *buf, size_t n)
{
    int a = odstep < 0 ? -odstep : odstep;
    if (a % 60 != 0)
        snprintf(buf, n, "%s%d:%02d", odstep < 0 ? "−" : "+", a / 60, a % 60);
    else
        snprintf(buf, n, "%s%d", odstep < 0 ? "−" : "+", a / 60);
}

void k1_strefa_utc_tekst(int odstep, char *buf, size_t n)
{
    char delta[16];
    if (odstep == 0) {
        snprintf(buf, n, "UTC");
        return;
    }
    odstep_tekst(odstep, delta, sizeof delta);
    snprintf(buf, n, "UTC%s", delta);
}

void k1_strefa_zakres_tekst(int m, char *buf, size_t n)
{
    char zima[20], lato[16];
    if (m < 0 || m >= k1_miasta_n || n == 0) {
        if (n > 0)
            buf[0] = '\0';
        return;
    }
    if (strcmp(k1_miasta[m].klucz, "utc") == 0) {
        buf[0] = '\0';
        return;
    }
    if (k1_miasta[m].letni == K1_LETNI_BRAK) {
        k1_strefa_utc_tekst(k1_miasta[m].odstep, buf, n);
        return;
    }
    k1_strefa_utc_tekst(k1_miasta[m].odstep, zima, sizeof zima);
    if (k1_miasta[m].odstep + 60 == 0)
        snprintf(buf, n, "%s / UTC", zima);
    else {
        odstep_tekst(k1_miasta[m].odstep + 60, lato, sizeof lato);
        snprintf(buf, n, "%s / %s", zima, lato);
    }
}

const char *k1_dzien_tygodnia(int dt)
{
    static const char *const n[] = { TS("niedziela"), TS("poniedziałek"), TS("wtorek"), TS("środa"), TS("czwartek"), TS("piątek"), TS("sobota") };
    return dt >= 0 && dt < 7 ? n[dt] : "?";
}

const char *k1_dzien_skrot(int dt)
{
    static const char *const n[] = { TS("niedz."), TS("pon."), TS("wt."), TS("śr."), TS("czw."), TS("pt."), TS("sob.") };
    return dt >= 0 && dt < 7 ? n[dt] : "?";
}

const char *k1_miesiac_dopelniacz(int m)
{
    static const char *const n[] = { TS("stycznia"), TS("lutego"), TS("marca"), TS("kwietnia"), TS("maja"), TS("czerwca"), TS("lipca"),
                                     TS("sierpnia"), TS("września"), TS("października"), TS("listopada"), TS("grudnia") };
    return m >= 1 && m <= 12 ? n[m - 1] : "?";
}

const char *k1_miesiac_skrot(int m)
{
    static const char *const n[] = { TS("sty"), TS("lut"), TS("mar"), TS("kwi"), TS("maj"), TS("cze"), TS("lip"), TS("sie"), TS("wrz"), TS("paź"), TS("lis"), TS("gru") };
    return m >= 1 && m <= 12 ? n[m - 1] : "?";
}
