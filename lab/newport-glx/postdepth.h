/* Private data exchanged between the matching softpipe and Xorg lab modules. */
#ifndef XIRI_NEWPORT_POSTDEPTH_H
#define XIRI_NEWPORT_POSTDEPTH_H
#include <stdint.h>

struct newport_span {
    uint16_t x, end, y; /* drawable coordinates, end exclusive */
    int32_t rgb[3], dx[3]; /* channel units with 11 fractional bits */
};

struct newport_row {
    uint32_t xy, last; /* inclusive (x << 16) | y, relative to the drawable */
    uint32_t color;    /* undithered BGR888 for COLORI */
    uint32_t pattern;  /* first pixel at bit 31, transparent zero bits */
};

struct newport_frame {
    struct newport_span *spans;
    unsigned count, capacity, skipped, projective, state, runs;
    unsigned recent[2]; /* Most recent command on each of the two setup rows, plus one. */
    int cleared, overflow;
    uint32_t clear_rgb;
    unsigned other_shader, late_depth;
    /* Version 3. Older modules may only inspect the preceding fields. */
    unsigned rows, stats, pixels, passed, uniform, alpha;
    struct newport_row *commands;
    unsigned queued, allocated, masked, fifo;
    unsigned intervals, compressed, compose, kept;
};
#endif
