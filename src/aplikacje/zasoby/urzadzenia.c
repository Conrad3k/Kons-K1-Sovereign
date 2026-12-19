/* K1 Zasoby — which devices the panels show (0.24.1, the owner's wish of 2026-12-19: "zakładki pokazują modele urządzeń",
 * as the Task Manager of Windows does): the processor's name from its own CPUID (an instruction, no system call, the
 * same in the sandbox), the graphics card's and the network card's from nadzorca's ZASOBY_SPRZET (numbers, checked field
 * by field) and the table of names (modele.c). The title row of every panel: the badge's name on the left, the
 * device's name on the right. Part of Zasoby (zasoby.h). */
#include <cpuid.h>
#include <stdio.h>
#include <string.h>

#include "k1_log.h"
#include "modele.h"
#include "zasoby.h"

static struct {
    int znany;
    int32_t karta_v, karta_d, siec_v, siec_d, flagi;
} sprzet;

void sprzet_dane(const struct k1_komunikat *k)
{
    if (!sprzet.znany || sprzet.karta_v != k->a || sprzet.karta_d != k->b || sprzet.siec_v != k->c ||
        sprzet.siec_d != k->d || sprzet.flagi != k->e) /* once per change: the numbers are no secret, only devices */
        k1_log(TAG, "urządzenia: karta %04x:%04x, sieć %04x:%04x (%d)", (unsigned)k->a, (unsigned)k->b, (unsigned)k->c,
               (unsigned)k->d, (int)k->e);
    sprzet.znany = 1;
    sprzet.karta_v = k->a, sprzet.karta_d = k->b, sprzet.siec_v = k->c, sprzet.siec_d = k->d, sprzet.flagi = k->e;
}

void procesor_model(char *buf, size_t n)
{
    static char nazwa[49];
    static int czytano;
    unsigned int r[12];
    if (!czytano) {
        czytano = 1;
        if (__get_cpuid(0x80000000u, &r[0], &r[1], &r[2], &r[3]) && r[0] >= 0x80000004u) {
            for (unsigned int i = 0; i < 3; i++)
                __get_cpuid(0x80000002u + i, &r[4 * i], &r[4 * i + 1], &r[4 * i + 2], &r[4 * i + 3]);
            memcpy(nazwa, r, 48);
            model_procesora_oczysc(nazwa);
        }
    }
    snprintf(buf, n, "%s", nazwa);
}

void karta_model(char *buf, size_t n)
{
    model_urzadzenia(buf, n, (uint16_t)sprzet.karta_v, (uint16_t)sprzet.karta_d, 0);
}

void siec_model(char *buf, size_t n)
{
    model_urzadzenia(buf, n, (uint16_t)sprzet.siec_v, (uint16_t)sprzet.siec_d, sprzet.flagi & K1_SPRZET_SIEC_USB);
}

/* The title row of a panel at y: the name in the titles' style, the device right-aligned (cut with "…" to fit). */
void tytul_panelu(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *nazwa, const char *model)
{
    int32_t sz = k1_tekst(o, K1_CZ_TYTUL, PANEL_X, y + 26, nazwa, k1_kolor(m->tekst, 255), 0) + 24;
    int32_t w = k1_tekst_szer(K1_CZ_TEKST, model), maks = PANEL_W - sz;
    char el[64];
    snprintf(el, sizeof el, "%s, urządzenie", nazwa); /* the processor differs between the computers of the tests */
    zmienna(PANEL_X + sz, y, maks, TYTUL_H - 12, el);
    k1_prostokat(o, PANEL_X, y + TYTUL_H - 8, PANEL_W, 1, k1_kolor(m->tekst, 20));
    if (model[0] == '\0' || maks < 40)
        return;
    if (w > maks)
        w = maks;
    k1_tekst(o, K1_CZ_TEKST, PANEL_X + PANEL_W - w, y + 26, model, k1_kolor(m->tekst2, 255), maks);
}
