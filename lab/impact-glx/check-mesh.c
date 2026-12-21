/* Exercise the exact shared-position hints used by the Mesa driver. */
#include <assert.h>
#include <stdint.h>
#include <string.h>

/* Mesa's float-to-word helper, without the Gallium headers. */
static inline uint32_t
fui(float v)
{
    uint32_t u;
    memcpy(&u, &v, sizeof(u));
    return u;
}

#include "impact-mesh.h"

static struct impact_mesh mesh;

static void
check_replacement(void)
{
    float data[] = {
        1, 2, 3,  1, 0, 0,
        1, 2, 3, -1, 0, 0,
        4, 5, 6,  0, 1, 0,
        4, 5, 6,  0, 1, 0
    };
    bool hit;
    assert(!impact_links(NULL, data, 4, &hit) && !hit);
    assert(!impact_links(&mesh, data, 0, &hit) && !hit);
    assert(!impact_links(&mesh, data, 4097, &hit) && !hit);
    assert(!impact_previous(NULL, data, 1));

    const uint16_t *links = impact_links(&mesh, data, 4, &hit);
    assert(links && !hit);
    assert(!impact_previous(links, data, 0));
    assert(impact_previous(links, data, 1) == 1);  /* crease */
    assert(impact_previous(links, data, 3) == 3);
    /* Change both members of the first pair and split the second.
     * A link always refers to the current draw, even with a cache hit. */
    data[2] = data[8] = 9;
    data[18] = 7;
    assert(impact_links(&mesh, data, 4, &hit) == links && hit);
    assert(impact_previous(links, data, 1) == 1);
    assert(!impact_previous(links, data, 3));
    data[7] = 0;
    assert(!impact_previous(links, data, 1));
    assert(impact_links(&mesh, data, 2, &hit) && !hit);

    /* A hash collision must never identify unequal words as a match. */
    data[7] = data[1] = 0;
    data[8] = 0;
    data[2] = -0.0f;
    assert(impact_hash3(data) == impact_hash3(data + 6));
    assert(!impact_previous(links, data, 1));
    uint32_t nan = 0x7fc00001;
    memcpy(data + 2, &nan, sizeof(nan));
    memcpy(data + 8, &nan, sizeof(nan));
    assert(impact_previous(links, data, 1) == 1);
    ++nan;
    memcpy(data + 8, &nan, sizeof(nan));
    assert(!impact_previous(links, data, 1));
}

static void
check_eviction(void)
{
    static float records[6 * 4096];
    /* Use both layouts. Fill the fixed pool several times and check
     * every predicted source after changing the input in place. */
    for (unsigned k = 0; k < 240; ++k) {
        float *pos = records + (k & 1 ? 3 : 0);
        unsigned count = 4096 - k;
        for (unsigned i = 0; i < count; ++i)
            for (unsigned j = 0; j < 3; ++j)
                pos[6*i + j] = (float)((i / 2 + j + k) % 257);
        bool hit;
        const uint16_t *links = impact_links(&mesh, pos, count, &hit);
        assert(links && !hit);
        assert(impact_links(&mesh, pos, count, &hit) == links && hit);
        for (unsigned i = 1; i < count; i += 2)
            assert(impact_previous(links, pos, i));
        for (unsigned i = 0; i < count; ++i) {
            if (i % 7 == 0)
                pos[6*i] += 1;
            unsigned src = impact_previous(links, pos, i);
            assert(src <= i);
            if (src)
                assert(!memcmp(pos + 6*i, pos + 6*(src - 1), 3*sizeof(float)));
        }
    }
}

int
main(void)
{
    check_replacement();
    check_eviction();
    return 0;
}
