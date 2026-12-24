/* K1 ekran — is the picture back after sleep? See sen_obraz.h. */
#include "sen_obraz.h"

void sen_obraz_chce(struct sen_obraz *o, double t)
{
    o->czeka = 1;
    o->proby = 0;
    o->od = o->kiedy = t;
}

enum sen_obraz_co sen_obraz_krok(const struct sen_obraz *o, double t)
{
    if (!o->czeka || t < o->kiedy)
        return SEN_OBRAZ_NIC;
    return o->proby >= SEN_OBRAZ_PROBY && t - o->od >= SEN_OBRAZ_MAKS_S ? SEN_OBRAZ_KONIEC : SEN_OBRAZ_WLACZ;
}

void sen_obraz_proba(struct sen_obraz *o, int przyjety, double t)
{
    o->proby++;
    o->kiedy = t + (przyjety ? SEN_OBRAZ_KLATKA_S : SEN_OBRAZ_ODMOWA_S);
}

int sen_obraz_klatka(struct sen_obraz *o)
{
    if (!o->czeka || o->proby == 0)
        return 0;
    o->czeka = 0;
    return o->proby;
}

int sen_obraz_ms(const struct sen_obraz *o, double t)
{
    if (!o->czeka)
        return -1;
    return o->kiedy > t ? (int)((o->kiedy - t) * 1000.0) + 1 : 0;
}
