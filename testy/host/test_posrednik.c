/* K1 — host test: what the families of the graphics broker share (0.10.9 step 5, ADR 0049 pkt 7): the buffers' table and
 * the zone's memory limit (src/wspolne/k1_posrednik.c), the messages of its channel (k1_kom_posrednik.c). The requests of
 * each family: test_posrednik_i915.c, test_posrednik_amdgpu.c; the broker itself with a fake card: test_rodziny_kart.c. */
#include <string.h>

#include "k1_komunikat.h"
#include "k1_posrednik.h"
#include "k1_test_host.h"

#define K(t, o, a, b, c, d, e) k1_komunikat_nowy(t, o, a, b, c, d, e)

static struct k1_posr_obiekty t;

static void t_obiekty(void)
{
    memset(&t, 0, sizeof t);
    EXPECT(k1_posr_ob_moze(&t, 1, 0, 4096) == K1_POSR_BLAD_ZASOB);
    EXPECT(k1_posr_ob_moze(&t, 0, 5, 4096) == K1_POSR_BLAD_ZASOB);                   /* no guest context 0 */
    EXPECT(k1_posr_ob_moze(&t, K1_POSR_GOSCIE + 1, 5, 4096) == K1_POSR_BLAD_ZASOB);
    EXPECT(k1_posr_ob_dodaj(&t, 1, 5, 11, 4096, K1_POSR_MAPA_CACHED) == 0 && t.pamiec == 4096);
    EXPECT(k1_posr_ob_moze(&t, 1, 5, 4096) == K1_POSR_BLAD_ZASOB); /* the blob number is taken */
    EXPECT(k1_posr_ob_moze(&t, 2, 5, 4096) == 0);                  /* …in context 1 only: each counts its own */
    EXPECT(k1_posr_ob(&t, 3) == NULL);
    EXPECT(k1_posr_ob_przypnij(&t, 1, 5, 3, 8192) == K1_POSR_BLAD_ZASOB); /* the guest's size differs */
    EXPECT(k1_posr_ob_przypnij(&t, 1, 6, 3, 4096) == K1_POSR_BLAD_ZASOB); /* no such blob */
    EXPECT(k1_posr_ob_przypnij(&t, 2, 5, 3, 4096) == K1_POSR_BLAD_ZASOB); /* not that context's blob */
    EXPECT(k1_posr_ob_przypnij(&t, 1, 5, 0, 4096) == K1_POSR_BLAD_ZASOB);
    EXPECT(k1_posr_ob_przypnij(&t, 1, 5, K1_POSR_ZASOBY_MAKS, 4096) == K1_POSR_BLAD_ZASOB);
    EXPECT(k1_posr_ob_przypnij(&t, 1, 5, 3, 4096) == 0 && k1_posr_ob(&t, 3) != NULL && k1_posr_ob(&t, 3)->uchwyt == 11);
    EXPECT(k1_posr_ob_moze(&t, 1, 5, 4096) == 0); /* the blob number is free again */
    EXPECT(k1_posr_ob_dodaj(&t, 1, 5, 12, 4096, K1_POSR_MAPA_WC) == 0);
    EXPECT(k1_posr_ob_przypnij(&t, 1, 5, 3, 4096) == K1_POSR_BLAD_ZASOB); /* resource 3 is taken */
    EXPECT(k1_posr_ob_usun(&t, 3) == 11 && k1_posr_ob(&t, 3) == NULL && t.pamiec == 4096);
    EXPECT(k1_posr_ob_usun(&t, 3) == 0);
    /* a guest context ends: its unnamed buffers go (handles to close), the others' stay */
    EXPECT(k1_posr_ob_dodaj(&t, 2, 5, 13, 4096, K1_POSR_MAPA_WC) == 0 && t.pamiec == 8192);
    EXPECT(k1_posr_ob_usun_czekajacy(&t, 1, NULL) == 12 && k1_posr_ob_usun_czekajacy(&t, 1, NULL) == 0 && t.pamiec == 4096);
    EXPECT(k1_posr_ob_przypnij(&t, 2, 5, 4, 4096) == 0 && k1_posr_ob_usun_czekajacy(&t, 2, NULL) == 0);
    EXPECT(k1_posr_ob_usun(&t, 4) == 13 && t.pamiec == 0);
    /* T14: the memory of every buffer together */
    EXPECT(k1_posr_ob_moze(&t, 1, 7, K1_POSR_PAMIEC + 1) == K1_POSR_BLAD_PAMIEC);
    EXPECT(k1_posr_ob_moze(&t, 1, 7, K1_POSR_PAMIEC) == 0);
    EXPECT(k1_posr_ob_dodaj(&t, 1, 8, 14, 4096, 1) == 0);
    EXPECT(k1_posr_ob_moze(&t, 1, 7, K1_POSR_PAMIEC) == K1_POSR_BLAD_PAMIEC);
    EXPECT(k1_posr_ob_moze(&t, 1, 7, K1_POSR_PAMIEC - 4096) == 0);
    EXPECT(k1_posr_ob_moze(&t, 1, 7, UINT64_MAX) == K1_POSR_BLAD_PAMIEC);
    /* 0.20.0 (G2): the zone's limit from the computer — a quarter of its memory, from 768 MiB to 4 GiB */
    EXPECT(k1_posr_pamiec(0) == K1_POSR_PAMIEC && k1_posr_pamiec(2ull << 30) == K1_POSR_PAMIEC);
    EXPECT(k1_posr_pamiec(8ull << 30) == 2ull << 30 && k1_posr_pamiec(16ull << 30) == 4ull << 30);
    EXPECT(k1_posr_pamiec(64ull << 30) == K1_POSR_PAMIEC_MAKS && k1_posr_pamiec(UINT64_MAX) == K1_POSR_PAMIEC_MAKS);
    EXPECT(k1_posr_pamiec((6ull << 30) + 12345) == 1536ull << 20); /* whole MiB */
    t.limit = 2ull << 30;
    EXPECT(k1_posr_ob_moze(&t, 1, 7, K1_POSR_PAMIEC) == 0); /* more than the default fits now */
    EXPECT(k1_posr_ob_moze(&t, 1, 7, (2ull << 30) - 4096) == 0);
    EXPECT(k1_posr_ob_moze(&t, 1, 7, 2ull << 30) == K1_POSR_BLAD_PAMIEC);
    t.limit = 0;
    EXPECT(k1_posr_ob_dodaj(&t, 1, 7, 0, 4096, 1) == K1_POSR_BLAD_KARTA); /* no handle */
    /* 0.25.10: creator-file handle ownership (gdzie) survives przypnij and is returned on usun_czekajacy_w */
    {
        uint8_t gdzie = 99;
        memset(&t, 0, sizeof t);
        EXPECT(k1_posr_ob_dodaj_w(&t, 2, 1, 21, 4096, K1_POSR_MAPA_WC, K1_POSR_GOSCIE + 1) == K1_POSR_BLAD_KARTA);
        EXPECT(k1_posr_ob_dodaj_w(&t, 2, 1, 21, 4096, K1_POSR_MAPA_WC, 2) == 0);
        EXPECT(k1_posr_ob_dodaj_w(&t, 2, 2, 22, 4096, K1_POSR_MAPA_WC, 2) == 0);
        EXPECT(k1_posr_ob_przypnij(&t, 2, 1, 5, 4096) == 0 && k1_posr_ob(&t, 5) != NULL &&
               k1_posr_ob(&t, 5)->uchwyt == 21 && k1_posr_ob(&t, 5)->gdzie == 2);
        EXPECT(k1_posr_ob_usun_czekajacy(&t, 2, &gdzie) == 22 && gdzie == 2);
        EXPECT(k1_posr_ob_usun(&t, 5) == 21 && t.pamiec == 0);
    }
    /* the waiting ones are limited (all guest contexts together) */
    memset(&t, 0, sizeof t);
    for (uint32_t i = 0; i < K1_POSR_CZEKAJACE_MAKS; i++)
        EXPECT(k1_posr_ob_dodaj(&t, 1 + i % K1_POSR_GOSCIE, 100 + i, 1 + i, 4096, 1) == 0);
    EXPECT(k1_posr_ob_moze(&t, 1, 99, 4096) == K1_POSR_BLAD_LIMIT);
}

static int ok_k(struct k1_komunikat k, enum k1_kanal_kierunek kier)
{
    struct k1_komunikat w;
    return k1_komunikat_sprawdz(&k, sizeof k, kier, &w) == 0 && memcmp(&k, &w, sizeof k) == 0;
}

static void t_komunikaty(void)
{
    const enum k1_kanal_kierunek DO = K1_KIER_DO_POSREDNIKA, OD = K1_KIER_OD_POSREDNIKA;
    EXPECT(ok_k(K(K1_KOM_POSR_OKNO, 0, 0, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_OKNO, 0, 0, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_OKNO, 1, 0, 0, 0, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_WSPOLNA, 1, 16384, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_WSPOLNA, 0, 16384, 0, 0, 0, 0), DO)); /* step 6: the guest context 1..K1_POSR_GOSCIE */
    EXPECT(!ok_k(K(K1_KOM_POSR_WSPOLNA, K1_POSR_GOSCIE + 1, 16384, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_WSPOLNA, 1, 16000, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_WSPOLNA, 1, 2 << 20, 0, 0, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_PROSBY, K1_POSR_GOSCIE, 24, 0, 0, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 1, 77, 0, 0), DO)); /* coalesced fence: timeline 0 */
    EXPECT(ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, K1_POSR_PIERSCIENIE, -1, -1, 0), DO)); /* timeline 64, 64-bit fence */
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 77, 0, 0), DO)); /* no fence: c..e must be 0 */
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, -1, 77, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, K1_POSR_PIERSCIENIE + 1, 77, 0, 0), DO));
    /* e: the stream's place in the window — a multiple of 8, the whole stream inside (ADR 0099) */
    EXPECT(ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 1, 77, 0, 64), DO) && ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 0, 0, 8), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 0, 0, (int32_t)K1_POSR_OKNO - 24), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 32, 0, 0, 0, (int32_t)K1_POSR_OKNO - 24), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 0, 0, (int32_t)K1_POSR_OKNO), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 0, 0, INT32_MAX), DO) && !ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 0, 0, -8), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 1, 77, 0, 1), DO) && !ok_k(K(K1_KOM_POSR_PROSBY, 1, 24, 0, 0, 0, 4), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 0, 24, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 12, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, 26, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PROSBY, 1, (int32_t)K1_POSR_PROSBY_BAJTY + 4, 0, 0, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_BLOB, 3, 9, 4096, 0, 1, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_BLOB, 3, 9, 4096, 0, 0, 0), DO)); /* no guest context */
    EXPECT(!ok_k(K(K1_KOM_POSR_BLOB, 3, 9, 4096, 0, 1, 1), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_BLOB, 0, 9, 4096, 0, 1, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_BLOB, 3, 0, 4096, 0, 1, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_BLOB, 3, 9, 0, 0, 1, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_BLOB, 3, 9, 0, 1, 1, 0), DO)); /* 4 GiB: more than one buffer may take */
    EXPECT(ok_k(K(K1_KOM_POSR_BUFOR, 16383, 0, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_ZWOLNIJ, 16384, 0, 0, 0, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_PLOT, 64, 5, 1, 2, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PLOT, 64, 5, 1, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_PLOT, 65, 5, 1, 2, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_GOSC_KONIEC, 3, 0, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_GOSC_KONIEC, 0, 0, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_GOSC_KONIEC, 3, 1, 0, 0, 0, 0), DO));
    EXPECT(!ok_k(K(K1_KOM_POSR_GOSC_KONIEC, 3, 0, 0, 0, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, K1_POSR_RODZINA_I915, 0x1916, 7, 0x010600), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, K1_POSR_RODZINA_AMDGPU, 0x73ef, 0xc1, 0x033f00), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, 0, 0x1916, 7, 0x010600), OD)); /* 0.14.8: no family */
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, K1_POSR_RODZINA_MAKS + 1, 0x1916, 7, 0x010600), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, K1_POSR_RODZINA_I915, 0, 7, 0x010600), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_NIE, K1_POSR_NIE_PLIKI, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_NIE, K1_POSR_NIE_MAKS + 1, 0, 0, 0), OD));
    /* a family without a bridge cannot say UMIE (0.31.5) */
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, K1_POSR_RODZINA_XE, 0x64a0, 4, 0x010100), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_UMIE, 0, 0x1916, 7, 0x010600), OD));
    /* POSR_CECHY — as many numbers as the family has (amdgpu: 1, any), the rest 0; only from the broker */
    EXPECT(ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_AMDGPU, (int32_t)0xffff8000u, 0, 0, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_AMDGPU, 0, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_AMDGPU, 0, 1, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_AMDGPU, 0, 0, 0, 0, 1), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_I915, 0, 0, 0, 0, 0), OD)); /* it has none */
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_NOUVEAU, 0, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, 0, 0, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_MAKS + 1, 0, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_CECHY, K1_POSR_RODZINA_AMDGPU, 0, 0, 0, 0, 0), DO));
    EXPECT(ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_NIE, K1_POSR_NIE_PPGTT, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_NIE, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_NIE, K1_POSR_NIE_PPGTT, 0x166, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_BRAK, 0, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_UMIE, 0, K1_POSR_KARTA_BLAD, 0, 0, 0, 0), OD)); /* nadzorca's state only */
    EXPECT(ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_PROSBY, K1_POSR_BLAD_POLE, 3, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_BLOB, 0, 3, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_PLOT, 0, 0, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_WYNIK, 2, K1_KOM_POSR_GOSC_KONIEC, 0, 0, 0, 0), OD));
    /* 0.25.5: e = video submissions of a PROSBY stream; other answers keep e = 0 */
    EXPECT(ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_PROSBY, 0, 3, 1, 2), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_PROSBY, 0, 3, 1, -1), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_PROSBY, 0, 3, 1, (int32_t)(K1_POSR_PROSBY_BAJTY / 16) + 1), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_WYNIK, 2, K1_KOM_POSR_GOSC_KONIEC, 0, 0, 0, 1), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_WYNIK, 0, K1_KOM_POSR_OKNO, K1_POSR_BLAD_MIN - 1, 0, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_DMABUF, 3, K1_POSR_MAPA_WC, 4096, 0, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_DMABUF, 3, 0, 4096, 0, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_PLOT_GOTOWY, 2, -1, -1, 1, 0, 0), OD));
    EXPECT(!ok_k(K(K1_KOM_POSR_PLOT_GOTOWY, 2, -1, -1, 0, 0, 0), OD));
    EXPECT(ok_k(K(K1_KOM_POSR_KARTA, 0, K1_POSR_KARTA_BLAD, 159, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(!ok_k(K(K1_KOM_POSR_KARTA, 0, K1_POSR_KARTA_BLAD, 256, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(!ok_k(K(K1_KOM_POSR_KARTA, 0, K1_POSR_KARTA_UMIE, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok_k(K(K1_KOM_POSR_KARTA, 0, K1_POSR_KARTA_NIE, K1_POSR_NIE_PPGTT, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok_k(K(K1_KOM_TEST_POSREDNIK, 0, 2, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(!ok_k(K(K1_KOM_TEST_POSREDNIK, 0, 0, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_POSR_OKNO, DO) && k1_komunikat_z_deskryptorem(K1_KOM_POSR_WSPOLNA, DO) &&
           k1_komunikat_z_deskryptorem(K1_KOM_POSR_DMABUF, OD) && !k1_komunikat_z_deskryptorem(K1_KOM_POSR_PROSBY, DO));
}

int main(void)
{
    t_obiekty();
    t_komunikaty();
    return K1_TEST_KONIEC("test_posrednik");
}
