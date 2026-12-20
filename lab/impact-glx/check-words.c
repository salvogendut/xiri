/* Check the word operations against the previous float and byte paths. */
#include <assert.h>
#include <math.h>
#include <string.h>

#include "impact-words.h"

static uint32_t
bits(float value)
{
    uint32_t u;
    memcpy(&u, &value, sizeof(u));
    return u;
}

static void
check(uint32_t word)
{
    float v;
    memcpy(&v, &word, sizeof(v));
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t c[] = {0, bits(0.5f), bits(1.0f), bits(0.25f)};
        c[i] = word;
        bool ok = impact_rgba_words(c);
        assert(ok == !!isfinite(v));
        if (ok)
            assert(c[i] == bits(v > 0 ? (v < 1 ? v : 1) : 0));
    }

    bool ok = impact_clip_word(&word, bits(1.00001f));
    assert(ok == (v >= -1.00001f && v <= 1.00001f));
    if (ok)
        assert(word == bits(v < -1 ? -1 : (v > 1 ? 1 : v)));
}

static void
check_centres(void)
{
    /* Exercise every half-integer and both neighbours on the GE grid.
     * Moving any vertex to the other side must keep the triangle. */
    for (int k = 0; k < 1280; ++k) {
        const float h = k + .5f;
        const float l = h - .25f, r = h + .25f;
        assert(impact_unsampled(l, l, l) && impact_unsampled(r, r, r));
        assert(impact_unsampled(k, l, l - .125f));
        assert(!impact_unsampled(r, l, l) && !impact_unsampled(l, r, r));
        for (int j = -8; j <= 8; ++j) {
            const float edge = h + j / 256.f;
            assert(!impact_unsampled(edge, l, l));
            assert(!impact_unsampled(r, edge, r));
            assert(!impact_unsampled(edge, edge, edge));
        }
    }
    /* The helper can keep extra geometry, but every rejected interval
     * must stay in one cell even after expanding it by 1/32 pixel. */
    uint32_t seed = 0x135e8bu;
    for (int i = 0; i < 200000; ++i) {
        float a[3];
        int low = 1281, high = 0;
        for (int j = 0; j < 3; ++j) {
            seed = seed * 1664525u + 1013904223u;
            a[j] = (float)(i % 1279) + (float)(seed >> 17) / 16384.f;
            int lo = (int)(a[j] + .46875f);
            int hi = (int)(a[j] + .53125f);
            if (lo < low) low = lo;
            if (hi > high) high = hi;
        }
        assert(!impact_unsampled(a[0], a[1], a[2]) || low == high);
    }
}

int
main(void)
{
    check_centres();
    for (unsigned p = 0; p < 65536; ++p) {
        unsigned r = (p >> 8 & 15) * 17, g = (p >> 4 & 15) * 17, b = (p & 15) * 17;
        assert(impact_expand_rgb444(p) == (r << 24 | g << 16 | b << 8 | 255));
    }
    assert(bits(1.0f) == IMPACT_ONE);
    /* Both signs, all exponents, denormals, invalid values and the
     * immediate neighbours of both clip thresholds. */
    for (unsigned e = 0; e < 512; ++e) {
        check(e << 23);
        check((e << 23) + 1);
        check((e << 23) + 0x7fffff);
    }
    for (int i = -4; i <= 4; ++i) {
        check(bits(1.00001f) + i);
        check(bits(-1.00001f) + i);
    }
    uint32_t seed = 0x83244de7u;
    for (unsigned i = 0; i < 100000; ++i) {
        seed = seed * 1664525u + 1013904223u;
        check(seed);
    }
}
