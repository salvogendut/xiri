/* The Xorg consumer and host tests use the same command bounds and
 * RGB888 replay. REX3 receives no commands before validation succeeds. */
#ifndef XIRI_NEWPORT_ROW_REPLAY_H
#define XIRI_NEWPORT_ROW_REPLAY_H
#include "postdepth.h"
#include <stdbool.h>

static unsigned
row_clear_color(const struct newport_frame *f)
{
    return (f->clear_rgb >> 16) | (f->clear_rgb & 0xff00) | ((f->clear_rgb & 255) << 16);
}

/* Independent RGB888 reference for the optional audit. */
static void
row_replay(uint32_t *pixels, unsigned width, unsigned height, uint32_t clear,
           const struct newport_row *commands, unsigned count)
{
    for (unsigned i = 0; i < width * height; ++i)
        pixels[i] = clear;
    for (unsigned i = 0; i < count; ++i) {
        const struct newport_row *s = &commands[i];
        unsigned row = width * (s->xy & 65535);
        unsigned first = s->xy >> 16;
        for (unsigned x = first; x <= s->last >> 16; ++x)
            if (s->pattern & (0x80000000u >> ((x - first) & 31)))
                pixels[row + x] = s->color;
    }
}

static bool
row_payload_valid(const struct newport_frame *f, unsigned width, unsigned height)
{
    if (!f || !f->fifo || f->clear_rgb > 0xffffffu ||
        !f->cleared || f->skipped || f->overflow ||
        !f->commands || !f->queued || f->queued > f->allocated || f->allocated > 65536)
        return false;
    for (unsigned i = 0; i < f->queued; ++i) {
        const struct newport_row *s = &f->commands[i];
        if (s->color > 0xffffffu || s->xy > s->last || (s->last >> 16) >= width ||
            (s->xy & 65535) >= height || ((s->xy ^ s->last) & 65535) ||
            (s->pattern != UINT32_MAX && (!f->masked ||
             (s->last >> 16) - (s->xy >> 16) >= 32)))
            return false;
    }
    return true;
}
#endif
