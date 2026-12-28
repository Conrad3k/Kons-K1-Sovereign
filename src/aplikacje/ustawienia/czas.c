/* K1 Ustawienia — Data i czas (0.32.12): clock seconds toggle, system time zone selector (k1_lista populated from
 * K1_MIASTA), static DST/zone hints, and network clock status. Offset labels in the list are season-independent
 * (k1_strefa_zakres_tekst) so reference screenshots stay stable year-round. Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "k1_czas.h"
#include "k1_jezyk.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "ustawienia.h"

#define POLE_W 360
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + K1_LISTA_POLE_H + 22)

static struct k1_lista lista;
static int hover_seg = -1;

static int32_t blok_y(void)
{
    return seg_y() + SEG_H + 24;
}

static void lista_odswiez(void)
{
    int32_t y = blok_y() + POLE_Y;
    if (lista.nazwa == NULL)
        k1_lista_zacznij(&lista, T("Strefa czasowa"), TRESC_X, y, POLE_W);
    lista.nazwa = T("Strefa czasowa");
    lista.x = TRESC_X;
    lista.y = y;
    lista.szer = POLE_W;
    k1_lista_wiersze(&lista);
    for (int i = 0; i < k1_miasta_n; i++) {
        struct k1_lista_poz *p = k1_lista_dodaj(&lista, k1_t(k1_miasta[i].nazwa), k1_miasta[i].nr);
        k1_strefa_zakres_tekst(i, p->dopisek, sizeof p->dopisek);
    }
    k1_lista_wybierz(&lista, apl.k.ustawienia[K1_UST_STREFA_CZASU]);
}

void czas_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const tak_nie[] = { TS("Bez sekund"), TS("Z sekundami") };
    const struct k1_miasto *st = k1_strefa_czasu_opis();
    int32_t by = blok_y(), wy = by + WSKAZOWKA_Y, zy = wy + 48;
    char zegar[96];

    naglowek(o, m, T("Data i czas"));
    k1_segment(o, m, TRESC_X, seg_y(), SEG_W + 40, SEG_H, tak_nie, 2, apl.k.ustawienia[K1_UST_SEKUNDY], hover_seg);
    lista_odswiez();
    k1_tekst(o, K1_CZ_MALA, TRESC_X, by + PODPIS_Y, lista.nazwa, k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &lista);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, wy,
             st->letni != K1_LETNI_BRAK ? T("Czas letni ustawia się sam.") : T("W tej strefie nie ma czasu letniego."),
             k1_kolor(m->tekst3, 255), 0);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, wy + 20, T("Przeglądarka i aplikacje ze Sklepu przyjmą nową strefę po otwarciu."),
             k1_kolor(m->tekst3, 255), 0);
    siec_zegar_tekst(zegar, sizeof zegar);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, zy, zegar, k1_kolor(m->tekst3, 255), 0);
    zmienne("Zegar", zy - 16, 24);
    k1_lista_panel(o, m, &lista, apl.wys); /* last: over hints and clock status */
}

void czas_loguj(void)
{
    const struct k1_miasto *st = k1_strefa_czasu_opis();
    k1_log(TAG, "strefa czasowa: %s (%d)", st->klucz, st->nr);
}

int czas_otwarta(void)
{
    return sekcja == S_CZAS && lista.otwarta;
}

int czas_najechanie(int32_t x, int32_t y)
{
    int r = 0, seg;
    if (sekcja != S_CZAS || lista.nazwa == NULL)
        return 0;
    seg = x < 0 || lista.otwarta ? -1 : k1_segment_trafienie(TRESC_X, seg_y(), SEG_W + 40, SEG_H, 2, x, y);
    if (seg != hover_seg) {
        hover_seg = seg;
        r = 1;
    }
    r |= k1_lista_najechanie(&lista, x, y, apl.wys) != K1_LW_NIC;
    return r;
}

int czas_klik(int32_t x, int32_t y)
{
    int w = 0, seg;
    if (sekcja != S_CZAS || lista.nazwa == NULL)
        return 0;
    if (lista.otwarta) {
        enum k1_lista_wynik r = k1_lista_klik(&lista, x, y, apl.wys, &w);
        if (r == K1_LW_WYBRANA && w != apl.k.ustawienia[K1_UST_STREFA_CZASU]) {
            k1_log(TAG, "strefa czasowa: %s (%d)", k1_miasta[k1_strefa_czasu_indeks(w)].klucz, w);
            k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_STREFA_CZASU, w, 0, 0, 0));
        }
        k1_apl_odswiez(&apl);
        return 1;
    }
    if (k1_lista_klik(&lista, x, y, apl.wys, &w) != K1_LW_NIC) {
        k1_log(TAG, "lista „%s” otwarta", lista.nazwa);
        k1_apl_odswiez(&apl);
        return 1;
    }
    seg = k1_segment_trafienie(TRESC_X, seg_y(), SEG_W + 40, SEG_H, 2, x, y);
    if (seg >= 0) {
        k1_log(TAG, "zmiana ustawienia %d → %d", K1_UST_SEKUNDY, seg);
        k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_SEKUNDY, seg, 0, 0, 0));
        return 1;
    }
    return 0;
}

int czas_przewin(int32_t x, int32_t y, int wiersze)
{
    if (!czas_otwarta())
        return 0;
    k1_lista_przewin(&lista, x, y, wiersze, apl.wys);
    return 1;
}

int czas_zamknij(void)
{
    hover_seg = -1;
    return k1_lista_zamknij(&lista) != K1_LW_NIC;
}
