/* Only consecutive, complete restart runs can share a vertex fetch. */
#include <assert.h>
#include <stddef.h>
#include "impact-limits.h"

int
main(void)
{
    uint16_t lengths[IMPACT_STRIPS], idx[IMPACT_STRIP_INDICES];
    unsigned n = 0, pos = 0, runs = 0;
    for (unsigned i = 0; i < IMPACT_STRIPS; ++i) {
        if (i)
            idx[n++] = UINT16_MAX;
        /* Alternate odd lengths, exactly filling both limits. */
        for (unsigned j = 0; j < (i & 1 ? 17u : 15u); ++j)
            idx[n++] = pos++;
    }
    assert(n == IMPACT_STRIP_INDICES && pos == IMPACT_STRIP_VERTICES);
    assert(impact_strip_lengths(idx, n, pos - 1, lengths, &runs) == pos);
    assert(runs == IMPACT_STRIPS);
    for (unsigned i = 0; i < runs; ++i)
        assert(lengths[i] == (i & 1 ? 17 : 15));

    assert(!impact_strip_lengths(NULL, 3, 2, lengths, &runs));
    assert(!impact_strip_lengths(idx, n + 1, pos - 1, lengths, &runs));
    assert(!impact_strip_lengths(idx, n, pos, lengths, &runs));
    assert(!impact_strip_lengths(idx, n, pos - 2, lengths, &runs));
    assert(!impact_strip_lengths(idx, 0, 0, lengths, &runs));
    assert(!impact_strip_lengths(idx, 16, 14, lengths, &runs)); /* trailing */
    assert(!impact_strip_lengths(idx, 18, 16, lengths, &runs)); /* short */
    idx[2] = 1;
    assert(!impact_strip_lengths(idx, n, pos - 1, lengths, &runs));
    idx[2] = 2;
    idx[0] = UINT16_MAX;
    assert(!impact_strip_lengths(idx, n, pos - 1, lengths, &runs));

    n = pos = 0;
    for (unsigned i = 0; i <= IMPACT_STRIPS; ++i) {
        if (i)
            idx[n++] = UINT16_MAX;
        for (unsigned j = 0; j < 3; ++j)
            idx[n++] = pos++;
    }
    assert(!impact_strip_lengths(idx, n, pos - 1, lengths, &runs));
    return 0;
}
