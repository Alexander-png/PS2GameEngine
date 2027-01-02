/* gcc -std=c99 -O2 -frounding-math -DGM_REAL_FLOAT -Iengine/include tools/gmltest/test_real.c -lm -o /tmp/test_real */
#include <assert.h>
#include <fenv.h>
#include "gml/gml.h"

int main(void)
{
    assert(fesetround(FE_TOWARDZERO) == 0);
    volatile gm_real_t step = 0.05f;
    gm_val timer = gm_real(0);
    for (int i = 1; i <= 150; ++i) {
        timer = gm_add(timer, gm_real(step));
        assert(gm_rcmp(timer.u.r, 5.5) == ((i > 110) - (i < 110)));
        assert(gm_rcmp(timer.u.r, 7) == ((i > 140) - (i < 140)));
    }
    assert(gm_rcmp(0, 0.0001f) < 0);
    assert(gm_rcmp(100000, 100001) < 0);
    return 0;
}
