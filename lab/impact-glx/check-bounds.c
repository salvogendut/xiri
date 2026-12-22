/* Check the same clip and strip test used by the private driver.
 * Run on the host without Mesa headers, a GPU or a vendor disk. */
#include <assert.h>
#include <stdint.h>
#include "impact-bounds.h"

static float
unit(void)
{
    static uint32_t seq = 7;

    seq = seq * 1664525u + 1013904223u;
    return (seq >> 8) * 0x1p-24f;
}

static void
compare(const struct impact_box *box, const float m[4][4], float low, float high)
{
    assert(low >= -1 && low <= high && high <= 1);
    /* Include every corner as well as an arbitrary point inside. */
    for (unsigned i = 0; i <= 8; ++i) {
        float p[3], h[4];
        for (unsigned j = 0; j < 3; ++j) {
            float a = box->low[j], b = box->high[j];
            p[j] = i == 8 ? a + unit() * (b - a) : i & (1u << j) ? a : b;
        }
        for (unsigned j = 0; j < 4; ++j)
            h[j] = p[0] * m[0][j] + p[1] * m[1][j] + p[2] * m[2][j] + m[3][j];
        assert(h[3] > 0);
        for (unsigned j = 0; j < 3; ++j)
            assert(fabsf(h[j]) <= h[3]);
        assert(h[1] / h[3] >= low && h[1] / h[3] <= high);
    }
}

int
main(void)
{
    const struct impact_box cube = {{-1, -1, -1}, {1, 1, 1}};
    float m[4][4] = {{1}, {0, 1}, {0, 0, 1}, {0, 0, 0, 1}};
    float low, high;
    assert(impact_clip_box(&cube, m, &low, &high));
    compare(&cube, m, low, high);
    for (unsigned axis = 0; axis < 3; ++axis) {
        for (int sign = -1; sign <= 1; sign += 2) {
            m[3][axis] = sign * 0x1p-21f;
            assert(!impact_clip_box(&cube, m, &low, &high));
        }
        m[3][axis] = 0;
    }
    m[2][3] = 1;
    assert(!impact_clip_box(&cube, m, &low, &high));
    m[3][3] = 2;
    m[3][2] = 1.999f;  /* Z and W both depend on depth. */
    assert(impact_clip_box(&cube, m, &low, &high));
    compare(&cube, m, low, high);
    m[3][2] = 2.001f;
    assert(!impact_clip_box(&cube, m, &low, &high));

    unsigned accepted = 0;
    for (unsigned i = 0; i < 20000; ++i) {
        struct impact_box box;
        for (unsigned j = 0; j < 3; ++j) {
            box.low[j] = 2 * unit() - 1;
            box.high[j] = box.low[j] + unit();
        }
        for (unsigned j = 0; j < 4; ++j)
            for (unsigned k = 0; k < 4; ++k)
                m[j][k] = 2 * unit() - 1;
        m[3][3] += 4 * unit();
        if (impact_clip_box(&box, m, &low, &high)) {
            ++accepted;
            compare(&box, m, low, high);
        }
    }
    assert(accepted > 1000 && accepted < 19000);
    return 0;
}
