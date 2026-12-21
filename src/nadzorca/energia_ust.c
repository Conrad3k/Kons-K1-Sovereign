/* K1 nadzorca — power plan and GPU sleep policy persisted in skarbiec (0.25.12, #123):
 * owner K1_WL_SYSTEM, object K1_OB_ENERGIA (6), 12 bytes little-endian "K1E1" + u32 plan + u32 gpu_sen.
 * Separate object: does not alter K1U5 or existing objects, so Main (0.25.11) ignores it cleanly (ADR 0090 Z1). */
#include "nadzorca.h"

#include "k1_energia.h"

#define K1_OB_ENERGIA 6 /* nadzorca (K1_WL_SYSTEM): power plan and GPU sleep policy */

static int kanal = -1, wczytane, czyta;
static int zalegly_plan = -1, zalegly_gpu = -1;

static void rozlacz(void)
{
    if (kanal >= 0)
        close(kanal);
    kanal = -1;
    czyta = 0;
}

static void wyslij_zapis(int plan, int gpu_sen)
{
    uint8_t b[K1_ENERGIA_ZAPIS_BAJTY];
    if (k1_energia_zapis_koduj(b, plan, gpu_sen) != 0)
        return;
    if (kanal < 0 || k1_skarb_zapisz(kanal, K1_OB_ENERGIA, b, sizeof b) != 0) {
        zalegly_plan = plan;
        zalegly_gpu = gpu_sen;
        k1_log(TAG, "energia: zapis planu zasilania w skarbcu niemożliwy teraz");
    } else {
        zalegly_plan = -1;
        zalegly_gpu = -1;
    }
}

void energia_ust_zapisz(int plan, int gpu_sen)
{
    if (stan_skarbca != K1_SKARB_TRWALY || skarbiec()->pid <= 0)
        return;
    wyslij_zapis(plan, gpu_sen);
}

static void odbierz(void)
{
    for (int i = 0; i < 8 && kanal >= 0; i++) {
        struct k1_komunikat k;
        uint8_t b[K1_ENERGIA_ZAPIS_BAJTY];
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(kanal, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            rozlacz();
            return;
        }
        if (w == K1_ODB_JEST && k.obiekt == K1_OB_ENERGIA && czyta && k.typ == K1_KOM_SKARB_DANE) {
            int plan = K1_PLAN_AUTO, gpu = K1_GPU_SEN_AUTO;
            czyta = 0;
            wczytane = 1;
            if (k.a == (int32_t)sizeof b && k1_memfd_czytaj(fd, b, sizeof b) == 0 &&
                k1_energia_zapis_dekoduj(b, sizeof b, &plan, &gpu) == 0)
                energia_wczytano(plan, gpu);
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && k.a == K1_KOM_SKARB_CZYTAJ && czyta) {
            czyta = 0;
            wczytane = 1;
        }
        if (fd >= 0)
            close(fd);
    }
}

void energia_ust_okresowe(void)
{
    if (stan_skarbca != K1_SKARB_TRWALY || skarbiec()->pid <= 0) {
        if (kanal >= 0)
            rozlacz();
    } else if (kanal < 0) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_CZYTAJ, K1_OB_ENERGIA, 0, 0, 0, 0, 0);
        kanal = kanal_do_skarbca(K1_WL_SYSTEM, 0);
        if (kanal < 0 || fcntl(kanal, F_SETFL, O_NONBLOCK) != 0 ||
            (!wczytane && k1_kanal_wyslij(kanal, &k, sizeof k, -1) != 0))
            rozlacz();
        else
            czyta = !wczytane;
    }
    odbierz();
    if (kanal >= 0 && !czyta && zalegly_plan >= 0 && zalegly_gpu >= 0)
        wyslij_zapis(zalegly_plan, zalegly_gpu);
}
