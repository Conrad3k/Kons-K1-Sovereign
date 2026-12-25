/* K1 ekran — scrolling that runs on: the speed and the way of one flick (rozped.h). */
#include "rozped.h"

#include "k1_komunikat.h"

static int stoi(const struct rozped *r)
{
    return r->vx * r->vx + r->vy * r->vy < ROZPED_KONIEC * ROZPED_KONIEC;
}

void rozped_start(struct rozped *r, int32_t vx, int32_t vy)
{
    *r = (struct rozped){ 1, (float)vx, (float)vy, 0, 0 };
    r->trwa = !stoi(r);
}

/* One way of the two: what the speed adds to *reszta over dt, its whole units out of it. */
static int32_t droga(float *v, float *reszta, float dt)
{
    float x = dt / ROZPED_TAU, zostaje = 1.0f - x + x * x / 2; /* e^-x for a small x */
    int32_t n;
    *reszta += *v * ROZPED_TAU * (1.0f - zostaje);
    *v *= zostaje;
    n = *reszta > (float)K1_PRZEWIN_MAKS ? K1_PRZEWIN_MAKS : *reszta < -(float)K1_PRZEWIN_MAKS ? -K1_PRZEWIN_MAKS : (int32_t)*reszta;
    *reszta -= (float)n;
    return n;
}

void rozped_krok(struct rozped *r, float dt, int32_t *dx, int32_t *dy)
{
    *dx = *dy = 0;
    if (!r->trwa || !(dt > 0))
        return;
    dt = dt > ROZPED_DT ? ROZPED_DT : dt;
    *dx = droga(&r->vx, &r->rx, dt);
    *dy = droga(&r->vy, &r->ry, dt);
    r->trwa = !stoi(r);
}
