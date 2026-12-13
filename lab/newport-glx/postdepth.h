/* Private data exchanged between the matching softpipe and Xorg lab modules. */
#ifndef XIRI_NEWPORT_POSTDEPTH_H
#define XIRI_NEWPORT_POSTDEPTH_H
#include <stdint.h>

struct newport_span {
    uint16_t x, end, y; /* drawable coordinates, end exclusive */
    int32_t rgb[3], dx[3]; /* channel units with 11 fractional bits */
};

struct newport_frame {
    struct newport_span *spans;
    unsigned count, capacity, skipped, projective, state, runs;
    unsigned recent[2]; /* Most recent command on each of the two setup rows, plus one. */
    int cleared, overflow;
    uint32_t clear_rgb;
    unsigned other_shader, late_depth;
};
#endif
