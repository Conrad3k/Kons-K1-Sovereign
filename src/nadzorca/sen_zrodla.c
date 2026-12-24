/* K1 nadzorca — what woke the computer up (0.29.8, ADR 0109). Part of nadzorca (sen.c).
 *
 * The kernel counts the events of every device that may wake the computer (/sys/class/wakeup): the power button, the lid,
 * the alarm of the clock, a keyboard, a network card. The counts are read just before the sleep and right after it; the ones
 * that grew say who it was. The button counts even when the kernel reports no key: a press that only woke the computer up is
 * no KEY_POWER. Names of devices only, for the log and the report — a computer that will not stay asleep names the culprit. */
#include "nadzorca.h"

#include "sen_zasady.h"

#define ZRODLA SYS "/class/wakeup"
#define ZRODLA_MAKS 128
#define NAZWANE 4 /* names in the log line */

static struct zrodlo {
    int nr; /* wakeupN: the same device before and after */
    unsigned long zdarzenia;
} przed[ZRODLA_MAKS];
static int n_przed;

static int zdarzenia(int nr, unsigned long *ile)
{
    char p[96], b[32];
    snprintf(p, sizeof p, ZRODLA "/wakeup%d/event_count", nr);
    if (energia_czytaj_sys(p, b, sizeof b) != 0)
        return -1;
    *ile = strtoul(b, NULL, 10);
    return 0;
}

/* Calls `co` for every wakeup source; at most ZRODLA_MAKS. */
static void kazde(void (*co)(int nr, unsigned long ile, void *d), void *d)
{
    DIR *k = opendir(ZRODLA);
    struct dirent *de;
    int n = 0;
    while (k != NULL && n < ZRODLA_MAKS && (de = readdir(k)) != NULL) {
        unsigned long ile;
        int nr;
        if (strncmp(de->d_name, "wakeup", 6) != 0 || de->d_name[6] < '0' || de->d_name[6] > '9')
            continue;
        nr = atoi(de->d_name + 6);
        if (zdarzenia(nr, &ile) == 0) {
            co(nr, ile, d);
            n++;
        }
    }
    if (k != NULL)
        closedir(k);
}

static void zapamietaj(int nr, unsigned long ile, void *d)
{
    (void)d;
    przed[n_przed++] = (struct zrodlo){ nr, ile };
}

void sen_zrodla_przed(void)
{
    n_przed = 0;
    kazde(zapamietaj, NULL);
}

struct wynik {
    char *kto;
    size_t n, dl;
    int ile, przycisk;
};

static void porownaj(int nr, unsigned long ile, void *d)
{
    struct wynik *w = d;
    char p[96], nazwa[40];
    int i = 0;
    while (i < n_przed && przed[i].nr != nr)
        i++;
    if (i < n_przed ? przed[i].zdarzenia == ile : ile == 0)
        return;
    snprintf(p, sizeof p, ZRODLA "/wakeup%d/name", nr);
    energia_czytaj_sys(p, nazwa, sizeof nazwa);
    nazwa[strcspn(nazwa, "\n")] = '\0';
    for (char *c = nazwa; *c != '\0'; c++)
        if ((unsigned char)*c <= 0x20 || (unsigned char)*c >= 0x7f)
            *c = '?';
    w->przycisk |= sen_zrodlo_przycisk(nazwa);
    if (nazwa[0] != '\0' && w->ile++ < NAZWANE && w->dl < w->n)
        w->dl += (size_t)snprintf(w->kto + w->dl, w->n - w->dl, "%s%s", w->ile > 1 ? ", " : "", nazwa);
}

/* Their names into `kto` ("nieznane": none counted anything); 1: the power button is among them. */
int sen_zrodla_po(char *kto, size_t n)
{
    struct wynik w = { kto, n, 0, 0, 0 };
    kto[0] = '\0';
    kazde(porownaj, &w);
    if (w.ile == 0)
        snprintf(kto, n, "nieznane");
    return w.przycisk;
}
