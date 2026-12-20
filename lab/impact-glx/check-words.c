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

int
main(void)
{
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
