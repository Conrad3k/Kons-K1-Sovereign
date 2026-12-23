/* K1 gui — the applications from the Sklep on the desktop (0.14.0 step 2a, the owner's D2: B — "też na pasku, ale da się
 * ją odpiąć; w menu Start też — jak każda aplikacja"). nadzorca tells us each one's state (fd 5: SKLEP_STAN, after it read what skarbiec holds — sklep_okno.c): its Start-menu line shows only while it is
 * installed; when an install ends it goes onto the bar (once — the user unpins it like any other); when it is gone, off
 * the bar and the desktop. Part of gui (gui.h). */
#include "gui.h"
#include "k1_log.h"

static int32_t stany[K1_STREFY_MAKS + 1];

int sklep_w_menu(int nr)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    return z != NULL && (z->zrodlo != K1_OBRAZ_SKLEP || stany[nr] == K1_SKLEP_ZAINSTALOWANA || stany[nr] == K1_SKLEP_USUWA);
}

/* 0.28.5 (ADR 0104): the zones that take files now — every program asks what opens a file with this set. */
uint32_t sklep_programy(void)
{
    uint32_t zbior = 0;
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (k1_strefa_z_plikami(nr) && sklep_w_menu(nr))
            zbior |= 1u << (nr - 1);
    return zbior;
}

/* The same to ekran, which tells everyone (K1_UST_PROGRAMY). */
static void zglos_programy(void)
{
    int32_t teraz = (int32_t)sklep_programy();
    if (teraz != k.ustawienia[K1_UST_PROGRAMY])
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_PROGRAMY, teraz, 0, 0, 0));
}

void sklep_stan(const struct k1_komunikat *m)
{
    int nr = m->a, bylo = stany[nr]; /* checked: a zone from the Sklep */
    uint32_t klucz = ROZM_STREFA + (uint32_t)nr;
    stany[nr] = m->b;
    if (bylo == K1_SKLEP_POBIERA && m->b == K1_SKLEP_ZAINSTALOWANA && rozm_na_pasku(&rozm, klucz) < 0) {
        rozm_przypnij(&rozm, klucz);
        rozm_zmienione("sklep: zainstalowana aplikacja na pasku");
    } else if (!sklep_w_menu(nr) && (rozm_na_pasku(&rozm, klucz) >= 0 || rozm_ikona(&rozm, klucz) >= 0)) {
        rozm_odepnij(&rozm, klucz);
        rozm_usun_ikone(&rozm, klucz);
        rozm_zmienione("sklep: aplikacji nie ma, zdjęta z paska i pulpitu");
    }
    zglos_programy();
    menu.brudna = 1;
}
