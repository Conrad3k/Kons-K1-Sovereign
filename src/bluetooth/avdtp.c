/* K1 bluetooth — AVDTP: the source's side (avdtp.h). */
#include "avdtp.h"

#include <string.h>

/* the commands (table 8.4.5) */
enum { DISCOVER = 1, GET_CAPABILITIES = 2, SET_CONFIGURATION = 3, GET_CONFIGURATION = 4, RECONFIGURE = 5, OPEN = 6, START = 7,
       CLOSE = 8, SUSPEND = 9, ABORT = 10, GET_ALL = 12, DELAY = 13 };
enum { ROZKAZ = 0, NIEZNANY = 1, ZGODA = 2, ODMOWA = 3 }; /* the message type: bits 0–1 of the first byte */
/* what goes with an end (8.21) */
enum { TRANSPORT = 1, KODEK = 7 };
#define NASZ_NUMER 1
#define SBC_CZEST_48 0x10
#define SBC_LACZONE 0x01 /* joint stereo */
#define SBC_16_BLOKOW 0x10
#define SBC_8_PASM 0x04
#define SBC_GLOSNOSC 0x01
#define PULA_MIN 2
/* errors (8.20.6) */
enum { ZLA_DLUGOSC = 0x11, ZLY_NUMER = 0x12, ZAJETY = 0x13, NIE_UZYWANY = 0x14, ZLE_USTAWIENIE = 0x29, ZLY_STAN = 0x31 };

void avdtp_start(struct avdtp *a)
{
    memset(a, 0, sizeof *a);
}

void avdtp_prowadz(struct avdtp *a)
{
    if (a->stan != AVDTP_WOLNY)
        return;
    a->stan = AVDTP_PYTA;
    a->prowadzi = 1;
}

void avdtp_graj(struct avdtp *a, int gra)
{
    a->chce_grac = gra;
}

void avdtp_kanal_jest(struct avdtp *a)
{
    if (a->stan == AVDTP_OTWIERA)
        a->stan = AVDTP_STOI;
}

/* Our end's transport and SBC, as we can (`pula_maks` the most) — also as we set it: one bit of each kind. */
static size_t nasze(uint8_t *b, int pula_maks)
{
    static const uint8_t wzor[] = { TRANSPORT, 0, KODEK, 6, 0, 0, SBC_CZEST_48 | SBC_LACZONE,
                                    SBC_16_BLOKOW | SBC_8_PASM | SBC_GLOSNOSC, PULA_MIN };
    memcpy(b, wzor, sizeof wzor);
    b[sizeof wzor] = (uint8_t)pula_maks;
    return sizeof wzor + 1;
}

static size_t rozkaz(struct avdtp *a, uint8_t *b, uint8_t co)
{
    a->etykieta = (a->etykieta + 1) & 15;
    a->czeka_na = co;
    b[0] = (uint8_t)(a->etykieta << 4 | ROZKAZ);
    b[1] = co;
    b[2] = (uint8_t)(a->cel << 2);
    return co == DISCOVER ? 2 : 3;
}

size_t avdtp_wyslij(struct avdtp *a, uint8_t b[AVDTP_PAKIET_MAKS])
{
    if (a->czeka_na != 0)
        return 0;
    if (a->stan == AVDTP_PYTA) {
        if (a->n_ich == 0 && a->cel == 0)
            return rozkaz(a, b, DISCOVER);
        if (a->pula == 0)
            return rozkaz(a, b, GET_CAPABILITIES);
        rozkaz(a, b, SET_CONFIGURATION);
        b[3] = NASZ_NUMER << 2;
        return 4 + nasze(b + 4, a->pula);
    }
    if (a->stan == AVDTP_USTAWIONY && a->prowadzi)
        return rozkaz(a, b, OPEN);
    if (a->stan == AVDTP_STOI && a->chce_grac)
        return rozkaz(a, b, START);
    if (a->stan == AVDTP_GRA && !a->chce_grac)
        return rozkaz(a, b, SUSPEND);
    return 0;
}

/* The SBC of a list of what goes with an end: 1 when it takes ours (*pula: the most bits both take), 0 when not, -1 when
 * the list is cut off. `ustawienie`: a setting — exactly our bits. */
static int sbc_zgodne(const uint8_t *b, size_t n, int ustawienie, int *pula)
{
    int zgodne = 0;
    while (n >= 2) {
        size_t dl = b[1];
        if (dl > n - 2)
            return -1;
        if (b[0] == KODEK && dl >= 6 && b[2] >> 4 == 0 && b[3] == 0) {
            const uint8_t *k = b + 4;
            int maks = k[3] < AVDTP_PULA ? k[3] : AVDTP_PULA;
            int tak = ustawienie ? k[0] == (SBC_CZEST_48 | SBC_LACZONE) && k[1] == (SBC_16_BLOKOW | SBC_8_PASM | SBC_GLOSNOSC) :
                      (k[0] & SBC_CZEST_48) && (k[0] & SBC_LACZONE) && (k[1] & SBC_16_BLOKOW) && (k[1] & SBC_8_PASM) &&
                      (k[1] & SBC_GLOSNOSC);
            zgodne = tak && maks >= PULA_MIN && k[2] <= maks;
            *pula = maks;
        }
        b += 2 + dl;
        n -= 2 + dl;
    }
    return n != 0 ? -1 : zgodne;
}

/* K1 leads and the end it asked about is no good: the next one, or no way to play. */
static void nastepny(struct avdtp *a)
{
    a->pula = 0;
    if (a->n_ich == 0)
        a->stan = AVDTP_ZLE;
    else
        a->cel = a->ich[--a->n_ich];
}

/* Their ends: 2 bytes each (the number and "taken", the kind). */
static void ich_konce(struct avdtp *a, const uint8_t *b, size_t n)
{
    for (; n >= 2; b += 2, n -= 2)
        if (!(b[0] & 2) && b[0] >> 2 != 0 && b[1] >> 4 == 0 && (b[1] & 8) && a->n_ich < (int)sizeof a->ich)
            a->ich[a->n_ich++] = b[0] >> 2;
    nastepny(a);
}

/* The answer to our last command. */
static void odpowiedz(struct avdtp *a, uint8_t co, int zgoda, const uint8_t *b, size_t n)
{
    a->czeka_na = 0;
    switch (co) {
    case DISCOVER:
        if (a->stan == AVDTP_PYTA && zgoda)
            ich_konce(a, b, n);
        else if (a->stan == AVDTP_PYTA)
            a->stan = AVDTP_ZLE;
        break;
    case GET_CAPABILITIES:
        if (a->stan == AVDTP_PYTA && (!zgoda || sbc_zgodne(b, n, 0, &a->pula) != 1))
            nastepny(a);
        break;
    case SET_CONFIGURATION:
        if (a->stan == AVDTP_PYTA) {
            if (zgoda)
                a->stan = AVDTP_USTAWIONY;
            else
                nastepny(a);
        }
        break;
    case OPEN:
        if (a->stan == AVDTP_USTAWIONY)
            a->stan = zgoda ? AVDTP_OTWIERA : AVDTP_ZLE;
        break;
    case START:
        if (a->stan == AVDTP_STOI && zgoda)
            a->stan = AVDTP_GRA;
        else if (a->stan == AVDTP_STOI)
            a->stan = AVDTP_ZLE;
        break;
    case SUSPEND:
        if (a->stan == AVDTP_GRA)
            a->stan = zgoda ? AVDTP_STOI : AVDTP_ZLE;
        break;
    default:
        break;
    }
}

/* SET_CONFIGURATION of theirs: they lead. The error, 0: agreed. */
static int ich_ustawienie(struct avdtp *a, const uint8_t *b, size_t n)
{
    int pula = 0;
    if (a->stan != AVDTP_WOLNY && a->stan != AVDTP_PYTA)
        return ZAJETY;
    if (n < 2 || sbc_zgodne(b + 2, n - 2, 1, &pula) != 1)
        return ZLE_USTAWIENIE;
    a->cel = b[1] >> 2;
    a->pula = pula;
    a->prowadzi = 0;
    a->czeka_na = 0; /* what we asked meanwhile no longer matters */
    a->stan = AVDTP_USTAWIONY;
    return 0;
}

/* A command of theirs about our end: what it changes; the error, 0: agreed. */
static int ich_rozkaz(struct avdtp *a, uint8_t co, const uint8_t *b, size_t n)
{
    if (n < 1)
        return ZLA_DLUGOSC;
    if (b[0] >> 2 != NASZ_NUMER)
        return ZLY_NUMER;
    switch (co) {
    case SET_CONFIGURATION:
        return ich_ustawienie(a, b, n);
    case OPEN:
        if (a->stan != AVDTP_USTAWIONY)
            return ZLY_STAN;
        a->prowadzi = 0;
        a->stan = AVDTP_OTWIERA;
        return 0;
    case START:
        if (a->stan != AVDTP_STOI && a->stan != AVDTP_OTWIERA)
            return ZLY_STAN;
        a->stan = AVDTP_GRA;
        return 0;
    case SUSPEND:
        if (a->stan != AVDTP_GRA)
            return ZLY_STAN;
        a->stan = AVDTP_STOI;
        return 0;
    case CLOSE:
    case ABORT:
        if (a->stan < AVDTP_USTAWIONY && co == CLOSE)
            return ZLY_STAN;
        avdtp_start(a);
        return 0;
    case GET_CAPABILITIES:
    case GET_ALL:
    case DELAY:
        return 0;
    case GET_CONFIGURATION:
        return a->stan >= AVDTP_USTAWIONY && a->stan != AVDTP_ZLE ? 0 : NIE_UZYWANY;
    default:
        return ZLY_STAN; /* RECONFIGURE: one setting is all K1 has */
    }
}

int avdtp_odbierz(struct avdtp *a, const uint8_t *b, size_t n, uint8_t odp[AVDTP_PAKIET_MAKS], size_t *n_odp)
{
    uint8_t rodzaj, co;
    int blad;
    *n_odp = 0;
    if (n < 2)
        return -1;
    rodzaj = b[0] & 3;
    co = b[1] & 0x3F;
    if ((b[0] >> 2 & 3) != 0) /* a packet in parts: nothing K1 needs is that long */
        return rodzaj == ROZKAZ ? 0 : -1;
    if (rodzaj != ROZKAZ) {
        if (a->czeka_na != 0 && b[0] >> 4 == a->etykieta && (rodzaj == NIEZNANY || co == a->czeka_na))
            odpowiedz(a, a->czeka_na, rodzaj == ZGODA, b + 2, n - 2);
        return 0; /* late: to a question that no longer matters */
    }
    odp[0] = (uint8_t)((b[0] & 0xF0) | ZGODA);
    odp[1] = co;
    *n_odp = 2;
    if (co == DISCOVER) {
        odp[2] = (uint8_t)(NASZ_NUMER << 2 | (a->stan >= AVDTP_USTAWIONY && a->stan != AVDTP_ZLE ? 2 : 0));
        odp[3] = 0; /* sound, a source */
        *n_odp = 4;
        return 0;
    }
    if (co == 0 || co > DELAY || co == 11) { /* not a command K1 knows */
        odp[0] = (uint8_t)((b[0] & 0xF0) | NIEZNANY);
        return 0;
    }
    blad = ich_rozkaz(a, co, b + 2, n - 2);
    if (blad != 0) {
        odp[0] = (uint8_t)((b[0] & 0xF0) | ODMOWA);
        if (co == SET_CONFIGURATION || co == RECONFIGURE || co == START || co == SUSPEND) /* what it is about, first */
            odp[(*n_odp)++] = co == SET_CONFIGURATION || co == RECONFIGURE ? KODEK : NASZ_NUMER << 2;
        odp[(*n_odp)++] = (uint8_t)blad;
    } else if (co == GET_CAPABILITIES || co == GET_ALL || co == GET_CONFIGURATION) {
        *n_odp += nasze(odp + 2, co == GET_CONFIGURATION ? a->pula : AVDTP_PULA);
    }
    return 0;
}
