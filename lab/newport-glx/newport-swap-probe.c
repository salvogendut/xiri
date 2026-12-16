/* Lab-only entry point invoked synchronously by the indirect GLX swap path.
 * No GL client receives the DDX's device mapping. */
#include "config.h"
#include "newport.h"
#include "windowstr.h"
#include "regionstr.h"
#include "display-table.h"
#include "presentation.h"
#include <unistd.h>
#include <string.h>
#include <time.h>

enum { CARD_WIDTH = 256,
       CARD_HEIGHT = 96 };

void
NewportTableAddress(NewportRegsPtr r, unsigned addr)
{
    NewportBfwait(r);
    NewportVc2Set(r, VC2_IREG_RADDR, addr);
    NewportBfwait(r);
    r->set.dcbmode = NPORT_DMODE_AVC2 | VC2_REGADDR_RAM |
        NPORT_DMODE_W2 | VC2_PROTOCOL;
}

void
NewportWriteTable(NewportRegsPtr r, const uint16_t *words, size_t count)
{
    NewportTableAddress(r, TABLE_BASE);
    for (size_t i = 0; i < count; i++) {
        NewportBfwait(r);
        r->set.dcbdata0.hwords.s1 = words[i];
    }
    NewportBfwait(r);
}

static void
mark_phase(const char *phase)
{
    /* Only the explicitly enabled lab X server pauses for scanout sampling. */
    ErrorF("Newport swap probe: %s\n", phase);
    sleep(3);
}

struct rgb { int r, g, b; };

static struct rgb
unpack(const char *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return (struct rgb){(v >> 16) & 255, (v >> 8) & 255, v & 255};
}

static unsigned
slope(int delta)
{
    /* REX3 accepts signed-magnitude increments with 11 fractional bits. */
    return delta < 0 ? 0x80000000u | (unsigned)-delta : (unsigned)delta;
}

static void
submit_span(NewportRegsPtr r, int x, int end, int y, struct rgb c, struct rgb step,
    unsigned *slots)
{
    if (slots) {
        /* Use XAA's conservative 30-slot limit. Reserve space for all
         * eight register writes including the GO that starts this span. */
        while (*slots < 8) {
            unsigned used = (r->cset.stat & NPORT_STAT_GLMSK) >> 7;
            *slots = used < 30 ? 30 - used : 0;
        }
        *slots -= 8;
    } else {
        NewportWait(r);
    }
    r->set.colorred = c.r;
    r->set.colorgrn = c.g;
    r->set.colorblue = c.b;
    r->set.slopered = slope(step.r);
    r->set.slopegrn = slope(step.g);
    r->set.slopeblue = slope(step.b);
    r->set.xystarti = ((unsigned)x << 16) | y;
    r->go.xyendi = ((unsigned)(end - 1) << 16) | y;
}

void
NewportSpanMode(NewportRegsPtr r)
{
    NewportWait(r);
    r->set.drawmode0 = NPORT_DMODE0_DRAW | NPORT_DMODE0_SPAN |
        NPORT_DMODE0_STOPX | NPORT_DMODE0_SHADE;
    r->set.drawmode1 = DM1_RGBPLANES | NPORT_DMODE1_DD12 |
        NPORT_DMODE1_RGBMD | NPORT_DMODE1_LOSRC |
        NPORT_DMODE1_CCLT | NPORT_DMODE1_CCEQ | NPORT_DMODE1_CCGT;
}

/* Convert each visible run of pixels with constant RGB increments to a REX3
 * shaded span. This swap-time experiment still pays Mesa's raster cost. */
static void
draw_buffer(NewportRegsPtr r, DrawablePtr d, BoxPtr boxes, int n, const char *image, unsigned pitch)
{
    NewportSpanMode(r);
    r->set.wrmask = image ? 0xfff000 : 0x000fff;
    for (int i = 0; i < n; i++) {
        const BoxRec b = boxes[i];
        for (int y = b.y1; y < b.y2; y++) {
            if (!image) {
                submit_span(r, b.x1, b.x2, y, (struct rgb){255 << 11,0,0}, (struct rgb){0,0,0}, NULL);
                continue;
            }
            const char *row = image + 4 * ((y - d->y) * (size_t)pitch + b.x1 - d->x);
            for (int x = b.x1; x < b.x2;) {
                struct rgb first = unpack(row), last = first, step = {0,0,0};
                int end = x + 1;
                for (; end < b.x2; end++) {
                    struct rgb c = unpack(row + 4 * (end - x));
                    struct rgb delta = {c.r - last.r, c.g - last.g, c.b - last.b};
                    if (end == x + 1)
                        step = delta;
                    else if (delta.r != step.r || delta.g != step.g || delta.b != step.b)
                        break;
                    last = c;
                }
                submit_span(r, x, end, y,
                    (struct rgb){first.r * 2048, first.g * 2048, first.b * 2048},
                    (struct rgb){step.r * 2048, step.g * 2048, step.b * 2048}, NULL);
                row += 4 * (end - x);
                x = end;
            }
        }
    }
    NewportWait(r);
}

/* Verify the complete attachment against Mesa before any hardware writes.
 * This also catches unrecorded blits, clears and precision differences. */
Bool
NewportMatchesFrame(const struct newport_frame *f, DrawablePtr d, const char *image, unsigned pitch, Bool red_low, const char *audit)
{
    if (!f || !f->cleared || (!audit && f->skipped) || f->overflow || !f->count)
        return FALSE;
    unsigned *pixels = malloc(d->width * d->height * sizeof(*pixels));
    if (!pixels)
        return FALSE;
    Bool ok = TRUE;
    for (unsigned i = 0; i < d->width * d->height; i++)
        pixels[i] = f->clear_rgb & 0xf0f0f0;
    for (unsigned i = 0; ok && i < f->count; i++) {
        const struct newport_span *run = &f->spans[i];
        if (run->end > d->width || run->x >= run->end || run->y >= d->height) {
            ok = FALSE;
            break;
        }
        for (int x = run->x; x < run->end; x++) {
            unsigned pixel = 0;
            for (int c = 0; c < 3; c++) {
                int64_t v = run->rgb[c] + (int64_t)(x - run->x) * run->dx[c];
                if (v < 0 || v >= 256 * 2048) {
                    ok = FALSE;
                    break;
                }
                pixel = (pixel << 8) | ((v >> 11) & 0xf0);
            }
            pixels[run->y * d->width + x] = pixel;
        }
    }
    unsigned differences = 0;
    for (unsigned y = 0; ok && y < d->height; y++) {
        const char *row = image + 4*(size_t)pitch*y;
        for (unsigned x = 0; x < d->width; x++) {
            uint32_t v;
            memcpy(&v, row + 4*x, 4);
            if (red_low) v = (v >> 16 & 255) | (v & 0xff00) | ((v & 255) << 16);
            if (pixels[y*d->width + x] != (v & 0xf0f0f0)) {
                differences++;
                if (!audit) break;
            }
        }
        if (differences && !audit) break;
    }
    if (audit)
        ErrorF("Newport %s audit: valid=%d differing_pixels=%u total=%u\n",
            audit, ok, differences, d->width * d->height);
    free(pixels);
    return ok && !differences;
}

static void
submit_frame(NewportRegsPtr r, DrawablePtr d, BoxPtr boxes, int n,
    const struct newport_frame *f, unsigned mask, Bool queued)
{
    unsigned available = 0;
    unsigned *slots = queued ? &available : NULL;
    r->set.wrmask = mask;
    struct rgb clear = {(int)((f->clear_rgb >> 16) & 255) << 11,
        (int)((f->clear_rgb >> 8) & 255) << 11, (int)(f->clear_rgb & 255) << 11};
    for (int b = 0; b < n; b++) {
        for (int y = boxes[b].y1; y < boxes[b].y2; y++)
            submit_span(r, boxes[b].x1, boxes[b].x2, y, clear, (struct rgb){0,0,0}, slots);
        for (unsigned i = 0; i < f->count; i++) {
            const struct newport_span *run = &f->spans[i];
            int y = d->y + run->y;
            if (y < boxes[b].y1 || y >= boxes[b].y2)
                continue;
            int origin = d->x + run->x;
            int left = max(origin, boxes[b].x1);
            int right = min(d->x + run->end, boxes[b].x2);
            if (left >= right)
                continue;
            int skip = left - origin;
            struct rgb start = {run->rgb[0] + skip * run->dx[0],
                run->rgb[1] + skip * run->dx[1], run->rgb[2] + skip * run->dx[2]};
            submit_span(r, left, right, y, start,
                (struct rgb){run->dx[0], run->dx[1], run->dx[2]}, slots);
        }
    }
    NewportWait(r);
}

void
NewportSubmitFrame(NewportRegsPtr r, DrawablePtr d, BoxPtr boxes, int n,
    const struct newport_frame *f, unsigned mask)
{
    submit_frame(r, d, boxes, n, f, mask, FALSE);
}

/* Isolate the cost of a complete, already audited board in the hidden
 * plane. Include the clear and final drain. These are not GL frame times. */
static void
submit_board(NewportRegsPtr r, DrawablePtr d, BoxPtr boxes, int n,
    const struct newport_frame *frame)
{
    const char *trial = getenv("XIRI_NEWPORT_BOARD_TIMING");
    Bool queued = trial && !strcmp(trial, "fifo");
    submit_frame(r, d, boxes, n, frame, 0xfff000, queued);
    if (!queued && (!trial || strcmp(trial, "idle"))) return;

    unsigned long us[10];
    for (unsigned i = 0; i < 10; i++) {
        struct timespec start, end;
        if (clock_gettime(CLOCK_MONOTONIC, &start)) return;
        submit_frame(r, d, boxes, n, frame, 0xfff000, queued);
        if (clock_gettime(CLOCK_MONOTONIC, &end)) return;
        us[i] = ((int64_t)(end.tv_sec - start.tv_sec) * 1000000000 +
            end.tv_nsec - start.tv_nsec) / 1000;
    }
    for (unsigned i = 0; i < 10; i++)
        ErrorF("Newport board replay: %s %u %u %lu us\n", trial, i+1, frame->count, us[i]);
}

/* Test software visibility masks on the GL card, independently of Mesa's
 * depth calculation. Zero bits must leave the previous gradient intact.
 * The last row is short and the others cross two 32-bit boundaries. */
static void
probe_zpattern(NewportRegsPtr r, DrawablePtr d, BoxPtr boxes, int n)
{
    static const uint32_t patterns[] = {
        0, 0x80000000, 1, 0x43869bc2, 0xaaaaaaaa, 0xffffffff, 0x81cc783f
    };
    const int rows = sizeof(patterns) / sizeof(patterns[0]);
    const int x = d->x + 7, y = d->y + 3;
    for (int i = 0; i < n; i++) {
        if (x < boxes[i].x1 || x + 65 > boxes[i].x2 ||
            y < boxes[i].y1 || y + rows > boxes[i].y2)
            continue;
        /* NewportSubmitFrame has drained REX3 and selected buffer B. */
        unsigned dm0 = r->set.drawmode0, pattern = r->set.zpattern;
        r->set.drawmode0 = dm0 | NPORT_DMODE0_ZPENAB | NPORT_DMODE0_DOSETUP;
        for (int row = 0; row < rows; row++) {
            NewportWait(r);
            r->set.zpattern = patterns[row];
            submit_span(r, x, x + (row == rows - 1 ? 27 : 65), y + row,
                (struct rgb){16 << 11, 224 << 11, 240 << 11},
                (struct rgb){3 << 11, -(3 << 11), 0}, NULL);
        }
        NewportWait(r);
        r->set.zpattern = pattern;
        r->set.drawmode0 = dm0;
        NewportWait(r);
        ErrorF("Newport ZPATTERN: %d masked spans\n", rows);
        return;
    }
}

_X_EXPORT void
NewportProbeSwapPitched(DrawablePtr d, RegionPtr clip, const char *image, unsigned pitch,
    unsigned red, unsigned green, unsigned blue, const struct newport_frame *frame, Bool postdepth)
{
    ScreenPtr screen = d->pScreen;
    ScrnInfoPtr s = xf86Screens[screen->myNum];
    uint16_t table[TABLE_WORDS], old_data[TABLE_WORDS];
    struct did_box bounds[32];
    static Bool done, audited;
    static unsigned gear_frames, gear_shown;
    static XID gear_window;
    Bool gears = postdepth && d->width == 300 && d->height == 300;
    Bool board = postdepth && d->width == 896 && d->height == 696;
    if (done || !clip || d->type != DRAWABLE_WINDOW ||
        (!gears && !board && (d->width != CARD_WIDTH || d->height != CARD_HEIGHT)))
        return;
    if (board && (audited || !frame || !frame->count))
        return;
    if (gears) {
        const char *mode = getenv("XIRI_NEWPORT_GEARS_AUDIT");
        if (!mode || (strcmp(mode, "1") && strcmp(mode, "capture")) ||
            gear_frames >= 12 || gear_shown >= 8 ||
            (gear_window && gear_window != d->id))
            return;
        gear_window = d->id;
    }
    BoxPtr boxes = REGION_RECTS(clip);
    int n = REGION_NUM_RECTS(clip);
    ErrorF("Newport swap probe: drawable %ux%u, depth %u/%u, %s %dx%d, %d boxes\n",
        d->width, d->height, d->depth, d->bitsPerPixel, s->driverName, s->virtualX, s->virtualY, n);
    if (!s->vtSema || strcmp(s->driverName, "newport") ||
        d->depth != 24 || d->bitsPerPixel != 32 || n < 1 || n > 32 ||
        s->virtualX != 1280 || s->virtualY != 1024 ||
        screen->GetWindowPixmap((WindowPtr)d) != screen->GetScreenPixmap(screen))
        return;
    for (int i = 0; i < n; i++) {
        BoxRec b = boxes[i];
        if (b.x1 < d->x || b.x2 > d->x + d->width ||
            b.y1 < d->y || b.y2 > d->y + d->height)
            return;
        bounds[i] = (struct did_box){b.x1, b.y1, b.x2, b.y2};
    }
    size_t used = build_display_table(table, TABLE_WORDS, TABLE_BASE,
        s->virtualX, s->virtualY, bounds, n);
    if (!used)
        return;
    if (red != 0xff0000 || green != 0xff00 || blue != 0xff) {
        ErrorF("Newport swap probe: unsupported GLX masks %#x %#x %#x\n", red, green, blue);
        return;
    }
    if (board) {
        audited = TRUE;
        const char *enable = getenv("XIRI_NEWPORT_BOARD_SWAP");
        if (!NewportMatchesFrame(frame, d, image, pitch, FALSE, "board") || frame->skipped ||
            !enable || strcmp(enable, "1"))
            return;
    } else if (gears) {
        Bool match = NewportMatchesFrame(frame, d, image, pitch, FALSE, "gears");
        ErrorF("Newport gears frame %u: matched=%d skipped=%u spans=%u pitch=%u\n",
            ++gear_frames, match, frame ? frame->skipped : 0, frame ? frame->count : 0, pitch);
        if (!match || frame->skipped || strcmp(getenv("XIRI_NEWPORT_GEARS_AUDIT"), "capture"))
            return;
    } else if (postdepth && !NewportMatchesFrame(frame, d, image, pitch, FALSE, NULL))
        return;
    NewportRegsPtr r = NEWPORTREGSPTR(s);
    NewportWait(r);
    unsigned old_did = NewportVc2Get(r, VC2_IREG_DENTRY);
    unsigned old_addr = NewportVc2Get(r, VC2_IREG_RADDR);
    ErrorF("Newport swap probe: DID %#x video %#x cursor %#x control %#x\n", old_did,
        NewportVc2Get(r, VC2_IREG_VENTRY), NewportVc2Get(r, VC2_IREG_CENTRY),
        NewportVc2Get(r, VC2_IREG_CONTROL));
    /* Restrict the SRAM reservation to the tested PROM layout. */
    if (old_did != 0x600 || NewportVc2Get(r, VC2_IREG_VENTRY) != 0x400 ||
        NewportVc2Get(r, VC2_IREG_CENTRY) != 0x500 ||
        !(NewportVc2Get(r, VC2_IREG_CONTROL) & 8))
        return;
    NewportTableAddress(r, TABLE_BASE);
    for (size_t i = 0; i < used; i++) {
        NewportBfwait(r);
        old_data[i] = r->set.dcbdata0.hwords.s1;
        if (old_data[i] != 0) {
            ErrorF("Newport swap probe: occupied SRAM at %#x (%#x)\n", (unsigned)(TABLE_BASE+i), old_data[i]);
            NewportVc2Set(r, VC2_IREG_RADDR, old_addr);
            return;
        }
    }
    unsigned old_mode = NewportXmap9GetModeRegister(r, 0, 1);
    if (old_mode != NewportXmap9GetModeRegister(r, 1, 1)) {
        NewportVc2Set(r, VC2_IREG_RADDR, old_addr);
        return;
    }
    const unsigned rgb444 = XM9_MREG_PIX_MODE_RGB2 |
        XM9_MREG_PIX_SIZE_12BPP | XM9_MREG_GAMMA_BYPASS;
    struct rex_state saved = NewportSaveDrawing(r);
    if (board || gears) {
        /* Hash the quantized GL back buffer in each visible box. The host
         * compares the independent IRIS monitor PNG to these exact colors. */
        for (int i = 0; i < n; i++) {
            const BoxRec b = boxes[i];
            uint32_t hash = 2166136261u;
            for (int y = b.y1; y < b.y2; y++)
                for (int x = b.x1; x < b.x2; x++) {
                    struct rgb c = unpack(image + 4*((y - d->y)*(size_t)pitch + x - d->x));
                    unsigned rgb = ((c.r >> 4) << 8) | ((c.g >> 4) << 4) | (c.b >> 4);
                    hash = (hash ^ rgb) * 16777619u;
                }
            if (gears)
                ErrorF("Newport gears box %u: %d %d %d %d %08x\n", gear_shown + 1,
                    b.x1, b.y1, b.x2, b.y2, hash);
            else
                ErrorF("Newport board box: %d %d %d %d %08x\n", b.x1, b.y1, b.x2, b.y2, hash);
        }
    }
    done = !gears;
    ErrorF("Newport swap probe: %d visible boxes, %u VC2 words\n", n, (unsigned)used);
    NewportWriteTable(r, table, used);
    r->cset.clipmode = 0xf << 9; /* Xorg supplied the intersected boxes. */
    if (gears) {
        NewportSpanMode(r);
        NewportXmap9SetModeRegister(r, 1, rgb444);
        NewportVc2Set(r, VC2_IREG_DENTRY, TABLE_BASE);
        NewportSubmitFrame(r, d, boxes, n, frame, 0xfff000);
        NewportXmap9SetModeRegister(r, 1, rgb444 | XM9_MREG_BUF_SEL);
        ErrorF("Newport gears: frame %u visible\n", ++gear_shown);
        sleep(2);
    } else {
        draw_buffer(r, d, boxes, n, NULL, pitch);
        NewportXmap9SetModeRegister(r, 1, rgb444);
        NewportVc2Set(r, VC2_IREG_DENTRY, TABLE_BASE);
        mark_phase("A visible");
        if (postdepth) {
            if (board)
                submit_board(r, d, boxes, n, frame);
            else {
                NewportSubmitFrame(r, d, boxes, n, frame, 0xfff000);
                const char *test = getenv("XIRI_NEWPORT_ZPATTERN");
                if (test && !strcmp(test, "1"))
                    probe_zpattern(r, d, boxes, n);
            }
            ErrorF("Newport post-depth: submitted %u Mesa spans to REX3\n", frame->count);
        } else {
            draw_buffer(r, d, boxes, n, image, pitch);
        }
        mark_phase("B drawn behind A");
        NewportXmap9SetModeRegister(r, 1, rgb444 | XM9_MREG_BUF_SEL);
        mark_phase("B visible");
        NewportXmap9SetModeRegister(r, 1, rgb444);
        mark_phase("A visible again");
    }
    NewportVc2Set(r, VC2_IREG_DENTRY, old_did);
    NewportXmap9SetModeRegister(r, 1, old_mode);
    NewportWriteTable(r, old_data, used);
    NewportVc2Set(r, VC2_IREG_RADDR, old_addr);
    NewportRestoreDrawing(r, &saved);
    /* The original swrast PutImage now repaints the drawable in RGB888. */
    ErrorF("Newport swap probe: RGB888 restored\n");
}
