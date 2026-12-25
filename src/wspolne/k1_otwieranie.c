/* K1 — what opens a file (split from k1_dokument.c in 0.28.5, ADR 0104): the applications of K1 (K1_OTWIERANIE) and the
 * programs in the zones (K1_OTWIERANIE_STREF) for every type. See k1_dokument.h. */
#include "k1_dokument.h"

#define X_PARA(apl_, typ_) { K1_APL_##apl_, K1_TYP_##typ_ },
#define X_STREFA(strefa_, typ_) { K1_PROGRAM_STREFY + K1_STREFA_##strefa_, K1_TYP_##typ_ },
static const struct {
    int program, typ;
} otwieranie[] = { K1_OTWIERANIE(X_PARA) K1_OTWIERANIE_STREF(X_STREFA) K1_OTWIERANIE_W_OSTATECZNOSCI(X_PARA) };
#undef X_PARA
#undef X_STREFA
#define PAR (sizeof otwieranie / sizeof otwieranie[0])
_Static_assert((int)K1_APL_MAKS <= K1_PROGRAM_STREFY, "program: aplikacja i strefa pod jednym numerem");

static int dostepny(int program, uint32_t strefy)
{
    int z = k1_program_strefy(program);
    return z == 0 || (strefy >> (z - 1) & 1);
}

int k1_dok_otwiera(int program, int typ)
{
    if (typ < 1 || typ > K1_TYPY_MAKS)
        return 0;
    if (program == K1_APL_PLIKI)
        return 1;
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].program == program && otwieranie[i].typ == typ)
            return 1;
    return 0;
}

int32_t k1_dok_maska(int typ)
{
    int32_t m = 0;
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].typ == typ && otwieranie[i].program <= K1_APL_MAKS)
            m |= 1 << (otwieranie[i].program - 1);
    return m;
}

int k1_dok_aplikacja(int apl)
{
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].program == apl)
            return apl <= K1_APL_MAKS;
    return 0;
}

int k1_dok_domyslna(int typ)
{
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].typ == typ)
            return otwieranie[i].program;
    return K1_APL_PLIKI;
}

int k1_dok_programy(int typ, uint32_t strefy, int *program)
{
    int n = 0;
    for (size_t i = 0; i < PAR && n < K1_PROGRAMOW_MAKS; i++)
        if (otwieranie[i].typ == typ && dostepny(otwieranie[i].program, strefy))
            program[n++] = otwieranie[i].program;
    return n;
}

int k1_dok_czym_otworzyc(int typ, int ustawienie, uint32_t strefy)
{
    int p[K1_PROGRAMOW_MAKS];
    if (ustawienie != K1_APL_PLIKI && k1_dok_otwiera(ustawienie, typ) && dostepny(ustawienie, strefy))
        return ustawienie;
    return k1_dok_programy(typ, strefy, p) > 0 ? p[0] : 0;
}

int k1_dok_ze_sklepu(int typ)
{
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].typ == typ && k1_strefa_ze_sklepu(k1_program_strefy(otwieranie[i].program)))
            return k1_program_strefy(otwieranie[i].program);
    return 0;
}
