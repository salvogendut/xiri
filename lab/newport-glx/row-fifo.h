/* Included by newport-present.c. The standard fully visible window and
 * RGB888 mask checks have already run. Validate the entire list before
 * the first write. Unrecorded writes must fall back to the mapped image.
 */
#include "row-replay.h"

static Bool
row_validate(const struct newport_frame *f, DrawablePtr d,
             const uint32_t *image, unsigned pitch)
{
    if (!row_payload_valid(f, d->width, d->height))
        return FALSE;
    if (!image || !getenv("XIRI_NEWPORT_ROW_AUDIT"))
        return TRUE;

    /* Compare the complete RGB888 shadow, outside timed runs. */
    unsigned width = d->width, height = d->height;
    uint32_t *pixels = malloc(width * height * sizeof(*pixels));
    if (!pixels) return FALSE;
    row_replay(pixels, width, height, row_clear_color(f), f->commands, f->queued);
    unsigned differences = 0;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x)
            if (pixels[y*width+x] != (image[y*pitch+x] & 0xffffff))
                ++differences;
    ErrorF("Newport row audit: %u commands, %u masked, %u differing pixels\n",
           f->queued, f->masked, differences);
    free(pixels);
    return differences == 0;
}

static inline void
row_reserve(NewportRegsPtr r, unsigned *available, unsigned n)
{
    while (*available < n) {
        unsigned used = (r->cset.stat & NPORT_STAT_GLMSK) >> 7;
        *available = used < 30 ? 30 - used : 0;
    }
    *available -= n;
}

static void
row_submit(NewportRegsPtr r, const BoxRec *b, const struct newport_frame *f, unsigned mask)
{
    const unsigned origin = ((unsigned)b->x1 << 16) | b->y1;
    unsigned slots = 0;
    NewportWait(r);
    const unsigned pattern = f->masked ? r->set.zpattern : 0;
    const unsigned bits = mask == 0xffffff ? NPORT_DMODE1_DD24 : NPORT_DMODE1_DD12;
    const unsigned channels = mask == 0xffffff ? 0xffffff : 0xf0f0f0;
    r->set.drawmode1 = DM1_RGBPLANES | bits | NPORT_DMODE1_RGBMD |
        NPORT_DMODE1_LOSRC | NPORT_DMODE1_CCLT | NPORT_DMODE1_CCEQ | NPORT_DMODE1_CCGT;
    r->set.wrmask = mask;
    r->set.drawmode0 = NPORT_DMODE0_DRAW | NPORT_DMODE0_BLOCK |
        NPORT_DMODE0_STOPX | NPORT_DMODE0_STOPY | NPORT_DMODE0_DOSETUP;
    unsigned color = row_clear_color(f) & channels;
    r->set.colori = color;
    r->set.xystarti = origin;
    r->go.xyendi = ((unsigned)(b->x2 - 1) << 16) | (b->y2 - 1);
    const unsigned span = NPORT_DMODE0_DRAW | NPORT_DMODE0_SPAN |
        NPORT_DMODE0_STOPX | NPORT_DMODE0_DOSETUP;
    r->set.drawmode0 = span;
    /* Enable ZPATTERN only for partial spans. Most rows are solid even
     * when another part of the window contains a small visibility gap. */
    Bool partial = FALSE;
    for (unsigned i = 0; i < f->queued; ++i) {
        const struct newport_row *s = &f->commands[i];
        Bool masked = s->pattern != UINT32_MAX;
        /* Two coordinates, a possible color change, and up to two
         * extra writes for pattern mode and the pattern itself. */
        row_reserve(r, &slots, 3 + masked + (partial != masked));
        if (partial != masked)
            r->set.drawmode0 = span | (masked ? NPORT_DMODE0_ZPENAB : 0);
        if (masked)
            r->set.zpattern = s->pattern;
        partial = masked;
        if (color != (s->color & channels)) {
            color = s->color & channels;
            r->set.colori = color;
        }
        r->set.xystarti = s->xy + origin;
        r->go.xyendi = s->last + origin;
    }
    /* Restore the pattern in FIFO order after the last span. The caller
     * can retain RGB888 commands while the rasterizer drains. Both paths
     * wait in NewportRestoreDrawing before the XMAP flip or X11 access. */
    if (f->masked) {
        row_reserve(r, &slots, 1);
        r->set.zpattern = pattern;
    }
}
