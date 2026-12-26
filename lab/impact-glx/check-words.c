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

static bool
impact_unsampled(float a, float b, float c)
{
    int lo, hi;
    return !impact_sample_bounds(impact_subpixel(a), impact_subpixel(b),
                                 impact_subpixel(c), &lo, &hi);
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

static int
offset(uint32_t *seed, unsigned radius)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (int)((*seed >> 8) % (2 * radius + 1)) - (int)radius;
}

static void
check_triangles(void)
{
    /* Both axes straddle 0.5. Only the diagonal edge separates the
     * triangle from that pixel. Reversing the winding changes nothing. */
    const float a[] = {0, 0}, b[] = {.875f, 0}, c[] = {0, .875f};
    const float d[] = {0, 1.125f}, e[] = {1, 0}, f[] = {0, 1};
    const float far[] = {1280, 1024};
    assert(impact_misses_samples(a, b, c));
    assert(impact_misses_samples(b, a, c));
    assert(!impact_misses_samples(a, e, f));
    assert(!impact_misses_samples(a, b, d));
    assert(!impact_misses_samples(far, b, c));

    /* Place a sample at the centroid, on an edge or at a vertex, then
     * perturb every coordinate independently by up to 1/32 pixel.
     * Include thin slivers and both windings. */
    uint32_t seed = 0xa0185u;
    for (unsigned i = 0; i < 100000; ++i) {
        float p[3][2];
        for (int k = 0; k < 2; ++k) {
            float centre = 5.5f + (i % (k ? 1014 : 1270));
            int x = offset(&seed, 2048), y = offset(&seed, 2048);
            int z = i % 3 == 0 ? -x - y : i % 3 == 1 ? -x : 0;
            p[0][k] = centre + (x + offset(&seed, 32)) / 1024.f;
            p[1][k] = centre + (y + offset(&seed, 32)) / 1024.f;
            p[2][k] = centre + (z + offset(&seed, 32)) / 1024.f;
        }
        assert(!impact_misses_samples(p[0], p[1], p[2]));
        assert(!impact_misses_samples(p[1], p[0], p[2]));
    }
}

int
main(void)
{
    check_centres();
    check_triangles();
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
