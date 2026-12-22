/* K1 kompozytor — the guest's display (kompozytor.h): the zone kernel's virtio-gpu through kms.c (shared with gosc). */
#include <stdarg.h>
#include <stdio.h>

#include "kms.h"
#include "kompozytor.h"

struct wyswietlacz ekran;

void kms_log(const char *fmt, ...)
{
    char b[160];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    kloguj("%s", b);
}

int ekran_start(void)
{
    struct kms k;
    if (kms_start(&k) != 0)
        return -1;
    ekran = (struct wyswietlacz){ k.px, (int32_t)k.szer, (int32_t)k.wys, (int32_t)k.krok, (int32_t)k.hz };
    return 0;
}

int ekran_zmiany_fd(void)
{
    return kms_zmiany_fd();
}

int ekran_zmiana(void)
{
    struct kms k = { ekran.px, (uint32_t)ekran.szer, (uint32_t)ekran.wys, (uint32_t)ekran.krok, (uint32_t)ekran.hz };
    int z = kms_zmiana(&k);
    if (z != KMS_ROZMIAR) {
        ekran.hz = (int32_t)k.hz;
        return z;
    }
    ekran = (struct wyswietlacz){ k.px, (int32_t)k.szer, (int32_t)k.wys, (int32_t)k.krok, (int32_t)k.hz };
    scena_zmiana(0, 0, ekran.szer, ekran.wys);
    return z;
}

void ekran_pokaz(int32_t x, int32_t y, int32_t w, int32_t h)
{
    kms_pokaz((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h);
}

int ekran_pokaz_bufor(int dmabuf, int32_t w, int32_t h, int32_t krok, int32_t przes)
{
    return kms_pokaz_bufor(dmabuf, (uint32_t)w, (uint32_t)h, (uint32_t)krok, (uint32_t)przes);
}

int ekran_pokaz_swoj(void)
{
    return kms_pokaz_swoj();
}

void ekran_zapomnij(int dmabuf)
{
    kms_zapomnij(dmabuf);
}

int ekran_flip_czeka(void)
{
    return kms_flip_czeka();
}

int ekran_flip_fd(void)
{
    return kms_flip_fd();
}

void ekran_flip_zdarzenia(void)
{
    kms_flip_zdarzenia();
}
