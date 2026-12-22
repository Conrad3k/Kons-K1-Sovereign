/* K1 — host test of the pipeline of requests to the graphics broker (ADR 0099, src/strefa/gpu_potok.c): random streams
 * sent and answered in order — no place in the window ever overlaps one still on its way or leaves the window, an empty
 * pipeline always has room, the longest stream too, the answers come back in the order of sending. ASan/UBSan. */
#include <stdlib.h>
#include <string.h>

#include "gpu_potok.h"
#include "k1_test_host.h"

#define OKNO (256u << 10)

static uint8_t okno[OKNO]; /* who has each byte (0: free) */
static struct potok k;

static uint32_t zajete(uint32_t od, uint32_t dl)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < dl; i++)
        n += okno[od + i] != 0;
    return n;
}

static void t_losowo(void)
{
    unsigned ziarno = 11;
    uint32_t wyslane = 0, odebrane = 0, najwiecej = 0;
    unsigned long zle = 0, brak = 0;
    for (int i = 0; i < 60000; i++) {
        uint32_t dl = rand_r(&ziarno) % 50 == 0 ? OKNO - (uint32_t)rand_r(&ziarno) % 100
                                                : 1 + (uint32_t)rand_r(&ziarno) % (rand_r(&ziarno) % 8 == 0 ? 60000 : 900);
        int64_t od = potok_miejsce(&k, dl, OKNO);
        if (od >= 0 && rand_r(&ziarno) % 3 != 0) {
            struct potok_prosba *p;
            zle += od % POTOK_WYROWNANIE != 0 || (uint64_t)od + dl > OKNO || zajete((uint32_t)od, dl) != 0;
            memset(okno + od, 1, dl);
            p = potok_dodaj(&k, (uint32_t)od, dl);
            zle += p->czeka != -1;
            p->gosc = wyslane++;
        } else {
            struct potok_prosba p;
            brak += od < 0;
            if (potok_zdejmij(&k, &p)) {
                zle += p.gosc != odebrane++;
                memset(okno + p.od, 0, p.dl);
            } else {
                zle += od < 0; /* empty: there is room for every stream */
            }
        }
        najwiecej = k.n > najwiecej ? k.n : najwiecej;
    }
    printf("test_gpu_potok: wysłane %u, odebrane %u, naraz do %u, bez miejsca %lu razy\n", wyslane, odebrane, najwiecej, brak);
    EXPECT(zle == 0 && brak > 100 && najwiecej > 8 && wyslane - odebrane == k.n);
}

static void t_granice(void)
{
    struct potok_prosba p;
    memset(&k, 0, sizeof k);
    EXPECT(!potok_zdejmij(&k, &p)); /* an answer nobody waits for */
    EXPECT(potok_miejsce(&k, 0, OKNO) == -1 && potok_miejsce(&k, OKNO + 1, OKNO) == -1 && potok_miejsce(&k, OKNO, OKNO) == 0);
    potok_dodaj(&k, 0, OKNO); /* the whole window: nothing else until it is answered */
    EXPECT(potok_miejsce(&k, 1, OKNO) == -1);
    EXPECT(potok_zdejmij(&k, &p) && p.dl == OKNO && potok_miejsce(&k, 1, OKNO) == 0);
    for (uint32_t i = 0; i < POTOK_MAKS; i++) {
        int64_t od = potok_miejsce(&k, 24, OKNO);
        EXPECT(od == (int64_t)i * POTOK_WYROWNANIE);
        potok_dodaj(&k, (uint32_t)od, 24);
    }
    EXPECT(potok_miejsce(&k, 24, OKNO) == -1); /* as many as there may be */
    EXPECT(potok_zdejmij(&k, &p) && p.od == 0 && potok_miejsce(&k, 24, OKNO) == (int64_t)POTOK_MAKS * POTOK_WYROWNANIE);
}

int main(void)
{
    t_losowo();
    t_granice();
    return K1_TEST_KONIEC("test_gpu_potok");
}
