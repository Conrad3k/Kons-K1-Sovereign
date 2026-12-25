/* K1 ekran — the touchpad (0.30.0, ADR 0115). Part of ekran (ekran.h).
 *
 * wejscie says what the fingers do (k1_zdarzenie.h, always the same); here it becomes what the user set in Ustawienia →
 * Mysz (K1_UST_GLADZIK): the pointer's speed, whether a tap clicks, which way the content goes, whether scrolling runs on
 * and whether three fingers work.
 *   Scrolling that runs on: two fingers let go while they scroll — the window they scrolled gets smaller and smaller steps
 *     (K1_KOM_PRZEWIN, as from the fingers) until they are nothing, a finger touches the pad again, a key or a button goes
 *     down, or the pointer is not over that window any more. Every window has it the same way, a zone's too.
 *   A pinch goes to the window under the pointer where it started (K1_KOM_SZCZYPANIE), until the fingers go up.
 *   Three fingers are the shell's (K1_KOM_GEST) — never a window's, as Alt+Tab. */
#include "ekran.h"
#include "k1_log.h"
#include "k1_zdarzenie.h"
#include "rozped.h"

#define ROZPED_KROK 0.007  /* s between steps, about 125 a second — as often as a pad's own frames */

_Static_assert(K1_ZD_SKALA_JEDEN == K1_SZCZYP_JEDEN && K1_ZD_SKALA_MIN == K1_SZCZYP_MIN && K1_ZD_SKALA_MAX == K1_SZCZYP_MAKS &&
               (int)K1_ZD_SZCZYP_KONIEC == (int)K1_SZCZYP_KONIEC && (int)K1_ZD_GEST_PRAWO == (int)K1_GEST_PRAWO,
               "gladzik: K1_ZD_* and K1_KOM_* say the same with the same numbers");

struct cel { /* a surface: still there, still the same one */
    int i, kl;
    uint32_t id;
};
static struct cel przewijane = { -1, 0, 0 }, szczypane = { -1, 0, 0 };
static struct rozped rozped;
static double rozped_t; /* its last step */

static int flaga(int f)
{
    return (s.ust[K1_UST_GLADZIK] & f) != 0;
}

static struct cel ten(int i)
{
    return i < 0 ? (struct cel){ -1, 0, 0 } : (struct cel){ i, s.p[i].kl, s.p[i].id };
}

static int jest(const struct cel *c)
{
    return c->i >= 0 && s.p[c->i].uzyta && s.p[c->i].kl == c->kl && s.p[c->i].id == c->id;
}

float gladzik_predkosc(void)
{
    static const float p[] = { 1.0f, 0.6f, 1.0f, 1.6f }; /* K1_GLADZIK_PREDKOSC: slow, medium, fast */
    return p[s.ust[K1_UST_GLADZIK] & K1_GLADZIK_PREDKOSC] / (float)K1_ZD_CZESC;
}

int gladzik_klika(void)
{
    return !flaga(K1_GLADZIK_BEZ_STUKNIEC);
}

int gladzik_kierunek(void)
{
    return flaga(K1_GLADZIK_ODWROTNIE) ? -1 : 1;
}

void gladzik_przewija(int i)
{
    przewijane = ten(i);
}

void gladzik_stop(void)
{
    rozped.trwa = 0;
}

void gladzik_palce(const struct k1_zdarzenie *z)
{
    gladzik_stop();
    if (z->wartosc != 0 || flaga(K1_GLADZIK_BEZ_ROZPEDU) || s.chwyt >= 0 || !jest(&przewijane))
        return;
    rozped_start(&rozped, z->dx * gladzik_kierunek(), z->dy * gladzik_kierunek());
    rozped_t = k1_teraz();
}

void gladzik_krok(void)
{
    double t = k1_teraz();
    int32_t dx, dy;
    int ramka;
    if (!rozped.trwa || t - rozped_t < ROZPED_KROK)
        return;
    if (!jest(&przewijane) || pod_kursorem(&ramka) != przewijane.i || ramka != 0) {
        gladzik_stop();
        return;
    }
    rozped_krok(&rozped, (float)(t - rozped_t), &dx, &dy);
    rozped_t = t;
    if (dx != 0 || dy != 0) {
        const struct pow *p = &s.p[przewijane.i];
        wyslij(p->kl, k1_komunikat_nowy(K1_KOM_PRZEWIN, p->id, s.x - p->x, s.y - p->y, dx, dy, K1_PRZEWIN_TOUCHPAD));
    }
}

int gladzik_czas_ms(void)
{
    double zostalo = rozped_t + ROZPED_KROK - k1_teraz();
    return !rozped.trwa ? -1 : zostalo > 0 ? (int)(zostalo * 1000.0) + 1 : 0;
}

void gladzik_szczypanie(const struct k1_zdarzenie *z)
{
    const struct pow *p;
    if (z->kod == K1_ZD_SZCZYP_START) {
        int ramka, i = s.chwyt >= 0 ? -1 : pod_kursorem(&ramka);
        gladzik_stop();
        szczypane = ten(i >= 0 && ramka == 0 && s.p[i].rodzaj == K1_POW_OKNO ? i : -1);
    }
    if (!jest(&szczypane))
        return;
    p = &s.p[szczypane.i];
    wyslij(p->kl, k1_komunikat_nowy(K1_KOM_SZCZYPANIE, p->id, s.x - p->x, s.y - p->y, z->kod, z->wartosc, 0));
    if (z->kod == K1_ZD_SZCZYP_KONIEC)
        szczypane = ten(-1);
}

void gladzik_gest(const struct k1_zdarzenie *z)
{
    int sh = powloka();
    if (flaga(K1_GLADZIK_BEZ_GESTOW) || sh < 0 || logowanie() >= 0 || kurtyna_zablokowane() || zabezpieczenia() >= 0 ||
        s.chwyt >= 0 || s.przelaczanie)
        return;
    gladzik_stop();
    pelny_koniec("gest trzema palcami"); /* what the shell shows is never under the full screen */
    k1_log(TAG, "gładzik: gest %d do powłoki", z->kod);
    wyslij(sh, k1_komunikat_nowy(K1_KOM_GEST, 0, z->kod, 0, 0, 0, 0));
}
