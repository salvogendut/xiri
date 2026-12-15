#include "config.h"
#include "newport.h"
#include "windowstr.h"
#include "regionstr.h"
#include "damage.h"
#include "display-table.h"
#include "presentation.h"
#include <string.h>
#include "row-fifo.h"

/* Only a completely visible GL window can own the two physical RGB444 planes.
 * Retain RGB888 images or lossless commands for release. Overlapping XAA
 * operations and tree changes must first see the exact current front. */
static struct {
    NewportPtr owner;
    XID window;
    BoxRec box;
    unsigned did, mode, addr, front, flips;
    size_t words;
    uint16_t saved[TABLE_WORDS];
    uint32_t *image[2];
    Bool valid[2];
    unsigned queued, masked;
    uint32_t clear_rgb;
} presentation;



struct rex_state
NewportSaveDrawing(NewportRegsPtr r)
{
    NewportWait(r);
    return (struct rex_state){r->set.drawmode0, r->set.drawmode1, r->set.wrmask,
        r->cset.clipmode, r->set.xystarti, r->set.xyendi, r->set.xsave,
        r->set.colori, r->set.colorred, r->set.colorgrn, r->set.colorblue,
        r->set.slopered, r->set.slopegrn, r->set.slopeblue};
}

void
NewportRestoreDrawing(NewportRegsPtr r, const struct rex_state *s)
{
    NewportWait(r);
    r->set.drawmode0 = s->dm0; r->set.drawmode1 = s->dm1;
    r->set.wrmask = s->mask; r->cset.clipmode = s->clip;
    r->set.xystarti = s->xy; r->set.xyendi = s->end; r->set.xsave = s->xsave;
    r->set.colori = s->color;
    r->set.colorred = s->red; r->set.colorgrn = s->green; r->set.colorblue = s->blue;
    r->set.slopered = s->dr; r->set.slopegrn = s->dg; r->set.slopeblue = s->db;
}

/* HOSTRW takes red in the low byte. Legacy span diagnostics use a
 * red-high source. The native GLX color surface needs no conversion. */
static void
upload(NewportRegsPtr r, const BoxRec *b, const uint32_t *src, unsigned pitch, Bool swap_rb)
{
    r->set.xystarti = ((unsigned)b->x1 << 16) | b->y1;
    r->set.xyendi = ((unsigned)(b->x2-1) << 16) | (b->y2-1);
    r->set._setup = 1;
    NewportWait(r);
    for (int y = b->y1; y < b->y2; y++, src += pitch)
        for (int x = 0; x < b->x2-b->x1; x++) {
            uint32_t v = src[x];
            r->go.hostrw0 = swap_rb ?
                ((v >> 16) & 255) | (v & 0xff00) | ((v & 255) << 16) : v;
        }
}

static void
host_mode(NewportPtr p, unsigned mask, Bool rgb444)
{
    NewportRegsPtr r = p->pNewportRegs;
    r->set.drawmode0 = NPORT_DMODE0_DRAW | NPORT_DMODE0_BLOCK |
        NPORT_DMODE0_CHOST | NPORT_DMODE0_DOSETUP;
    r->set.drawmode1 = (p->drawmode1 & ~NPORT_DMODE1_DDMASK) |
        (rgb444 ? NPORT_DMODE1_DD12 : NPORT_DMODE1_DD24);
    r->set.wrmask = mask;
    r->cset.clipmode = 0xf << 9;
}

void
NewportEndPresentation(NewportPtr p)
{
    if (!p || !p->presenting || p != presentation.owner)
        return;
    p->presenting = FALSE;
    NewportRegsPtr r = p->pNewportRegs;
    struct rex_state saved = NewportSaveDrawing(r);
    NewportVc2Set(r, VC2_IREG_DENTRY, presentation.did);
    NewportXmap9SetModeRegister(r, 1, presentation.mode);
    NewportWriteTable(r, presentation.saved, presentation.words);
    NewportVc2Set(r, VC2_IREG_RADDR, presentation.addr);
    uint32_t *front = presentation.image[presentation.front];
    if (presentation.queued) {
        /* Replay exactly the validated commands, this time in RGB888.
         * No framebuffer-wide CPU expansion or HOSTRW upload is needed. */
        struct newport_frame replay = {
            .commands = (struct newport_row *)front, .queued = presentation.queued,
            .masked = presentation.masked, .clear_rgb = presentation.clear_rgb
        };
        r->cset.clipmode = 0xf << 9;
        row_submit(r, &presentation.box, &replay, 0xffffff);
    } else {
        host_mode(p, 0xffffff, FALSE);
        unsigned width = presentation.box.x2 - presentation.box.x1;
        upload(r, &presentation.box, front, width, FALSE);
    }
    NewportRestoreDrawing(r, &saved);
    free(presentation.image[0]);
    free(presentation.image[1]);
    if (getenv("XIRI_NEWPORT_TIMING"))
        ErrorF("Newport continuous: released after %u flips\n", presentation.flips);
    memset(&presentation, 0, sizeof(presentation));
}

void
NewportCheckArea(NewportPtr p, int x, int y, int width, int height)
{
    const BoxRec *b = &presentation.box;
    /* Reject out-of-range extents before arithmetic. Some XAA callbacks
     * turn a zero dimension into a one-pixel operation. */
    if ((unsigned)x >= 1280 || (unsigned)y >= 1024 ||
        width <= 0 || height <= 0 || width > 1280 - x || height > 1024 - y ||
        (x < b->x2 && x + width > b->x1 && y < b->y2 && y + height > b->y1))
        NewportEndPresentation(p);
}

void
NewportCheckClipped(NewportPtr p, int x, int y, int width, int height)
{
    const BoxRec *b = &presentation.box;
    struct did_box box = {b->x1, b->y1, b->x2, b->y2};
    if (!newport_mask_excludes(p->pNewportRegs->cset.clipmode,
                                p->shadow_smask0x, p->shadow_smask0y, box))
        NewportCheckArea(p, x, y, width, height);
}

static int
present_validate_tree(WindowPtr parent, WindowPtr child, VTKind kind)
{
    ScreenPtr screen = parent->drawable.pScreen;
    NewportPtr p = NEWPORTPTR(xf86Screens[screen->myNum]);
    NewportEndPresentation(p);
    screen->ValidateTree = p->savedValidateTree;
    int result = screen->ValidateTree(parent, child, kind);
    p->savedValidateTree = screen->ValidateTree;
    screen->ValidateTree = present_validate_tree;
    return result;
}

void
NewportInstallPresentation(ScreenPtr screen)
{
    NewportPtr p = NEWPORTPTR(xf86Screens[screen->myNum]);
    const char *mode = getenv("XIRI_NEWPORT_CONTINUOUS");
    if (mode && (!strcmp(mode, "spans") || !strcmp(mode, "tiles") || !strcmp(mode, "fifo"))) {
        p->savedValidateTree = screen->ValidateTree;
        screen->ValidateTree = present_validate_tree;
    }
}

static Bool
begin_presentation(NewportPtr p, DrawablePtr d, BoxRec b)
{
    NewportRegsPtr r = p->pNewportRegs;
    uint16_t table[TABLE_WORDS];
    struct did_box rect = {b.x1, b.y1, b.x2, b.y2};
    size_t words = build_display_table(table, TABLE_WORDS, TABLE_BASE, 1280, 1024, &rect, 1);
    NewportWait(r);
    if (!words || NewportVc2Get(r, VC2_IREG_DENTRY) != 0x600 ||
        NewportVc2Get(r, VC2_IREG_VENTRY) != 0x400 || NewportVc2Get(r, VC2_IREG_CENTRY) != 0x500 ||
        !(NewportVc2Get(r, VC2_IREG_CONTROL) & 8))
        return FALSE;
    presentation.mode = NewportXmap9GetModeRegister(r, 0, 1);
    if (presentation.mode != NewportXmap9GetModeRegister(r, 1, 1)) return FALSE;
    presentation.addr = NewportVc2Get(r, VC2_IREG_RADDR);
    NewportTableAddress(r, TABLE_BASE);
    for (size_t i = 0; i < words; i++) {
        NewportBfwait(r);
        presentation.saved[i] = r->set.dcbdata0.hwords.s1;
        if (presentation.saved[i]) {
            NewportVc2Set(r, VC2_IREG_RADDR, presentation.addr);
            return FALSE;
        }
    }
    NewportVc2Set(r, VC2_IREG_RADDR, presentation.addr);
    for (unsigned i = 0; i < 2; i++) {
        presentation.image[i] = malloc(4u * d->width * d->height);
        if (!presentation.image[i]) {
            if (i) free(presentation.image[0]);
            return FALSE;
        }
    }
    presentation.owner = p; presentation.box = b; presentation.window = d->id;
    presentation.did = 0x600; presentation.words = words;
    NewportWriteTable(r, table, words);
    p->presenting = TRUE;
    return TRUE;
}


static Bool
present(DrawablePtr d, RegionPtr clip, const char *image, unsigned pitch,
    unsigned red, unsigned green, unsigned blue, const struct newport_frame *frame, Bool spans, Bool fifo)
{
    ScreenPtr screen = d->pScreen;
    ScrnInfoPtr s = xf86Screens[screen->myNum];
    if (strcmp(s->driverName, "newport")) return FALSE;
    NewportPtr p = NEWPORTPTR(s);
    if (!p->savedValidateTree || d->type != DRAWABLE_WINDOW || !s->vtSema ||
        p->NoAccel || s->virtualX != 1280 || s->virtualY != 1024 ||
        d->depth != 24 || d->bitsPerPixel != 32 || pitch < d->width ||
        green != 0xff00 || !((red == 0xff && blue == 0xff0000) ||
        (red == 0xff0000 && blue == 0xff)) ||
        screen->GetWindowPixmap((WindowPtr)d) != screen->GetScreenPixmap(screen) ||
        !clip || REGION_NUM_RECTS(clip) != 1)
        goto fallback;
    BoxRec b = *REGION_RECTS(clip);
    if (b.x1 != d->x || b.y1 != d->y || b.x2 != d->x+d->width || b.y2 != d->y+d->height ||
        b.x1 < 0 || b.y1 < 0 || b.x2 > 1280 || b.y2 > 1024) goto fallback;
    if (fifo)
        fifo = red == 0xff && row_validate(frame, d, (const uint32_t *)image, pitch);
    if (!image && (!fifo || frame->queued * sizeof(*frame->commands) >=
                   4u * d->width * d->height)) goto fallback;
    if (spans && !NewportMatchesFrame(frame, d, image, pitch, red == 0xff, NULL)) goto fallback;
    if (presentation.owner && (presentation.owner != p || d->id != presentation.window ||
        memcmp(&b, &presentation.box, sizeof(b)))) NewportEndPresentation(presentation.owner);
    if (!p->presenting && !begin_presentation(p, d, b)) return FALSE;

    unsigned target = !presentation.front;
    unsigned mask = target ? 0xfff000 : 0x000fff;
    NewportRegsPtr r = p->pNewportRegs;
    struct rex_state saved = NewportSaveDrawing(r);
    r->cset.clipmode = 0xf << 9;
    if (fifo) {
        row_submit(r, &b, frame, mask);
        if (image && getenv("XIRI_NEWPORT_TIMING"))
            ErrorF("Newport FIFO: linear %u commands, %u masked\n",
                   frame->queued, frame->masked);
    } else if (spans) {
        NewportSpanMode(r);
        NewportSubmitFrame(r, d, &b, 1, frame, mask);
    } else {
        host_mode(p, mask, TRUE);
    }
    const uint32_t *src = (const uint32_t *)image;
    uint32_t *dst = presentation.image[target];
    BoxRec band = {0, 0, 0, 0};
    /* Keep a compact RGB888 snapshot when it fits in the existing shadow.
     * Always invalidate a compact target before later differential uploads. */
    presentation.queued = 0;
    if (fifo && frame->queued * sizeof(*frame->commands) < 4u * d->width * d->height) {
        presentation.queued = frame->queued;
        presentation.clear_rgb = frame->clear_rgb;
        presentation.masked = frame->masked;
        memcpy(dst, frame->commands, frame->queued * sizeof(*frame->commands));
    }
    for (unsigned y = 0; !presentation.queued && y < d->height; y++) {
        const uint32_t *row = src+y*pitch;
        uint32_t *previous = dst+y*d->width;
        unsigned left = 0, right = d->width;
        if (presentation.valid[target]) {
            if (!memcmp(previous, row, 4*right)) continue;
            /* Skip complete blocks at the unchanged edges. Comparing against
             * the hidden plane matters when an object moves between frames. */
            while (right-left >= 32 && !memcmp(previous+left, row+left, 128))
                left += 32;
            while (right-left >= 32 && !memcmp(previous+right-32, row+right-32, 128))
                right -= 32;
        }
        memcpy(previous+left, row+left, 4*(right-left));
        if (fifo || spans) continue;
        BoxRec next = {b.x1+left, b.y1+y, b.x1+right, b.y1+y+1};
        if (band.y2 > band.y1 && band.y2 == next.y1 &&
            band.x1 == next.x1 && band.x2 == next.x2) {
            band.y2 = next.y2;
            continue;
        }
        if (band.y2 > band.y1)
            upload(r, &band, src+(band.y1-b.y1)*pitch+band.x1-b.x1, pitch, red != 0xff);
        band = next;
    }
    if (band.y2 > band.y1)
        upload(r, &band, src+(band.y1-b.y1)*pitch+band.x1-b.x1, pitch, red != 0xff);
    NewportRestoreDrawing(r, &saved);
    unsigned mode = XM9_MREG_PIX_MODE_RGB2 | XM9_MREG_PIX_SIZE_12BPP | XM9_MREG_GAMMA_BYPASS;
    NewportXmap9SetModeRegister(r, 1, mode | (target ? XM9_MREG_BUF_SEL : 0));
    if (!presentation.flips) NewportVc2Set(r, VC2_IREG_DENTRY, TABLE_BASE);
    presentation.front = target; presentation.valid[target] = !presentation.queued; presentation.flips++;
    DamageDamageRegion(d, clip);
    return TRUE;
fallback:
    NewportEndPresentation(p);
    return FALSE;
}


_X_EXPORT void
NewportCompleteSwap(DrawablePtr d)
{
    ScrnInfoPtr s = xf86Screens[d->pScreen->myNum];
    if (s->vtSema && !strcmp(s->driverName, "newport")) {
        NewportRegsPtr r = NEWPORTREGSPTR(s);
        while (r->cset.stat & (NPORT_STAT_GLMSK | NPORT_STAT_GBUSY))
            ;
    }
}

_X_EXPORT Bool
NewportPresent(DrawablePtr d, RegionPtr clip, const char *image, unsigned pitch,
    unsigned red, unsigned green, unsigned blue, const struct newport_frame *frame, Bool spans)
{
    return present(d, clip, image, pitch, red, green, blue, frame, spans, FALSE);
}

/* Separate symbol so a v2 loader never passes a shorter frame to this code. */
_X_EXPORT Bool
NewportPresentFIFO(DrawablePtr d, RegionPtr clip, const char *image, unsigned pitch,
    unsigned red, unsigned green, unsigned blue, const struct newport_frame *frame, Bool spans)
{
    return present(d, clip, image, pitch, red, green, blue, frame, FALSE, TRUE);
}

/* A separate symbol prevents older drivers from receiving a null image.
 * The v4 loader verified the native masks and the exact drawable size. */
_X_EXPORT Bool
NewportOfferFIFO(DrawablePtr d, RegionPtr clip, const struct newport_frame *frame)
{
    return present(d, clip, NULL, d->width, 0xff, 0xff00, 0xff0000, frame, FALSE, TRUE);
}
