/* Lab-only entry point invoked synchronously by the indirect GLX swap path.
 * No GL client receives the DDX's device mapping. */
#include "config.h"
#include "newport.h"
#include "windowstr.h"
#include "regionstr.h"
#include "display-table.h"
#include <unistd.h>
#include <string.h>

enum { TABLE_BASE = 0x1800, TABLE_WORDS = 0x800, CARD_WIDTH = 256,
       CARD_HEIGHT = 96 };

static void
ram_address(NewportRegsPtr r, unsigned addr)
{
    NewportBfwait(r);
    NewportVc2Set(r, VC2_IREG_RADDR, addr);
    NewportBfwait(r);
    r->set.dcbmode = NPORT_DMODE_AVC2 | VC2_REGADDR_RAM |
        NPORT_DMODE_W2 | VC2_PROTOCOL;
}

static void
write_table(NewportRegsPtr r, const uint16_t *words, size_t count)
{
    ram_address(r, TABLE_BASE);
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
    return delta < 0 ? 0x80000000u | ((unsigned)-delta << 11) :
        (unsigned)delta << 11;
}

static void
submit_span(NewportRegsPtr r, int x, int end, int y, struct rgb c, struct rgb step)
{
    NewportWait(r);
    r->set.colorred = c.r << 11;
    r->set.colorgrn = c.g << 11;
    r->set.colorblue = c.b << 11;
    r->set.slopered = slope(step.r);
    r->set.slopegrn = slope(step.g);
    r->set.slopeblue = slope(step.b);
    r->set.xystarti = ((unsigned)x << 16) | y;
    r->go.xyendi = ((unsigned)(end - 1) << 16) | y;
}

/* Convert each visible run of pixels with constant RGB increments to a REX3
 * shaded span. This swap-time experiment still pays Mesa's raster cost. */
static void
draw_buffer(NewportRegsPtr r, DrawablePtr d, BoxPtr boxes, int n, const char *image)
{
    NewportWait(r);
    r->set.drawmode0 = NPORT_DMODE0_DRAW | NPORT_DMODE0_SPAN |
        NPORT_DMODE0_STOPX | NPORT_DMODE0_SHADE;
    r->set.drawmode1 = DM1_RGBPLANES | NPORT_DMODE1_DD12 |
        NPORT_DMODE1_RGBMD | NPORT_DMODE1_LOSRC |
        NPORT_DMODE1_CCLT | NPORT_DMODE1_CCEQ | NPORT_DMODE1_CCGT;
    r->set.wrmask = image ? 0xfff000 : 0x000fff;
    for (int i = 0; i < n; i++) {
        const BoxRec b = boxes[i];
        for (int y = b.y1; y < b.y2; y++) {
            if (!image) {
                submit_span(r, b.x1, b.x2, y, (struct rgb){255,0,0}, (struct rgb){0,0,0});
                continue;
            }
            const char *row = image + 4 * ((y - d->y) * d->width + b.x1 - d->x);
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
                submit_span(r, x, end, y, first, step);
                row += 4 * (end - x);
                x = end;
            }
        }
    }
    NewportWait(r);
}

_X_EXPORT void
NewportProbeSwap(DrawablePtr d, RegionPtr clip, const char *image,
    unsigned red, unsigned green, unsigned blue)
{
    ScreenPtr screen = d->pScreen;
    ScrnInfoPtr s = xf86Screens[screen->myNum];
    uint16_t table[TABLE_WORDS], old_data[TABLE_WORDS];
    struct did_box bounds[32];
    BoxPtr boxes = REGION_RECTS(clip);
    int n = REGION_NUM_RECTS(clip);
    static Bool done;
    ErrorF("Newport swap probe: drawable %ux%u, depth %u/%u, %s %dx%d, %d boxes\n",
        d->width, d->height, d->depth, d->bitsPerPixel, s->driverName, s->virtualX, s->virtualY, n);
    if (done || !s->vtSema || strcmp(s->driverName, "newport") ||
        d->type != DRAWABLE_WINDOW || d->depth != 24 || d->bitsPerPixel != 32 ||
        d->width != CARD_WIDTH || d->height != CARD_HEIGHT || n < 1 || n > 32 ||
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
    ram_address(r, TABLE_BASE);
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
    unsigned dm0 = r->set.drawmode0, dm1 = r->set.drawmode1;
    unsigned wrmask = r->set.wrmask, cm = r->cset.clipmode;
    unsigned colori = r->set.colori;
    unsigned red_dda = r->set.colorred, green_dda = r->set.colorgrn, blue_dda = r->set.colorblue;
    unsigned dr = r->set.slopered, dg = r->set.slopegrn, db = r->set.slopeblue;
    done = TRUE;
    ErrorF("Newport swap probe: %d visible boxes, %u VC2 words\n", n, (unsigned)used);
    write_table(r, table, used);
    r->cset.clipmode = 0xf << 9; /* Xorg supplied the intersected boxes. */
    draw_buffer(r, d, boxes, n, NULL);
    NewportXmap9SetModeRegister(r, 1, rgb444);
    NewportVc2Set(r, VC2_IREG_DENTRY, TABLE_BASE);
    mark_phase("A visible");
    draw_buffer(r, d, boxes, n, image);
    mark_phase("B drawn behind A");
    NewportXmap9SetModeRegister(r, 1, rgb444 | XM9_MREG_BUF_SEL);
    mark_phase("B visible");
    NewportXmap9SetModeRegister(r, 1, rgb444);
    mark_phase("A visible again");
    NewportVc2Set(r, VC2_IREG_DENTRY, old_did);
    NewportXmap9SetModeRegister(r, 1, old_mode);
    write_table(r, old_data, used);
    NewportVc2Set(r, VC2_IREG_RADDR, old_addr);
    r->cset.clipmode = cm;
    r->set.drawmode0 = dm0;
    r->set.drawmode1 = dm1;
    r->set.wrmask = wrmask;
    r->set.colori = colori;
    r->set.colorred = red_dda;
    r->set.colorgrn = green_dda;
    r->set.colorblue = blue_dda;
    r->set.slopered = dr;
    r->set.slopegrn = dg;
    r->set.slopeblue = db;
    /* The original swrast PutImage now repaints the drawable in RGB888. */
    ErrorF("Newport swap probe: RGB888 restored\n");
}
