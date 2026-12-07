/* K1 przybornik — local time for Poland (Europe/Warsaw) without a time zone database (ADR 0008).
 * The hardware clock is read as UTC (kernel RTC_HCTOSYS); CET = UTC+1, CEST = UTC+2 from the last
 * Sunday of March 01:00 UTC to the last Sunday of October 01:00 UTC (EU rule). Pure functions.
 * 0.20.5: the same for the cities of Zegar's second clock (K1_MIASTA) — a fixed offset and one of a few summer time
 * rules each; K1 itself (dates of files, the bar) always shows the time of Poland. */
#ifndef K1_CZAS_H
#define K1_CZAS_H

#include <stddef.h>
#include <stdint.h>

struct k1_data {
    int rok, miesiac, dzien;      /* miesiac 1..12 */
    int godzina, minuta, sekunda;
    int dzien_tygodnia;           /* 0 = niedziela */
    int letni;                    /* 1 = CEST */
};

void k1_czas_warszawa(int64_t utc, struct k1_data *d);

/* The summer time rules of K1_MIASTA (each switch at the legal hour of its country). */
enum k1_letni { K1_LETNI_BRAK = 0, K1_LETNI_UE, K1_LETNI_USA, K1_LETNI_AUSTRALIA, K1_LETNI_NZ };
/* The cities of the second clock, west to east: X(key — kept in skarbiec, never changes; the name shown; the standard
 * offset from UTC in minutes; K1_LETNI_*). A new city is one row (only letters the interface's font has). */
#define K1_MIASTA(X)                                         \
    X("honolulu", "Honolulu", -600, BRAK)                    \
    X("los-angeles", "Los Angeles", -480, USA)               \
    X("denver", "Denver", -420, USA)                         \
    X("chicago", "Chicago", -360, USA)                       \
    X("nowy-jork", "Nowy Jork", -300, USA)                   \
    X("rio", "Rio de Janeiro", -180, BRAK)                   \
    X("utc", "Czas uniwersalny (UTC)", 0, BRAK)              \
    X("londyn", "Londyn", 0, UE)                             \
    X("kijow", "Kijów", 120, UE)                             \
    X("stambul", "Stambuł", 180, BRAK)                       \
    X("moskwa", "Moskwa", 180, BRAK)                         \
    X("dubaj", "Dubaj", 240, BRAK)                           \
    X("delhi", "Nowe Delhi", 330, BRAK)                      \
    X("bangkok", "Bangkok", 420, BRAK)                       \
    X("pekin", "Pekin", 480, BRAK)                           \
    X("tokio", "Tokio", 540, BRAK)                           \
    X("sydney", "Sydney", 600, AUSTRALIA)                    \
    X("auckland", "Auckland", 720, NZ)
struct k1_miasto {
    const char *klucz, *nazwa;
    int odstep; /* minutes east of UTC, without summer time */
    enum k1_letni letni;
};
extern const struct k1_miasto k1_miasta[];
extern const int k1_miasta_n;
/* Local time in city m (0..k1_miasta_n - 1) at utc; returns its offset from UTC in minutes (summer time included). */
int k1_czas_miasta(int m, int64_t utc, struct k1_data *d);
/* The city with key k (n bytes, not NUL-terminated), or -1. */
int k1_miasto_klucz(const char *k, size_t n);
const char *k1_dzien_tygodnia(int dt);   /* "poniedziałek" */
const char *k1_dzien_skrot(int dt);      /* "pon." */
const char *k1_miesiac_dopelniacz(int m); /* "listopada" */
const char *k1_miesiac_skrot(int m);     /* "lis" */
/* "10.11.2026 14:03" (local time) — the date of a file (Pliki, Podgląd). */
void k1_data_tekst(int64_t utc, char *buf, size_t n);

#endif
