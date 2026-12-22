/* This file is linked into wsfb_drv.so. Never expose the device fd to GLX
 * clients. The kernel keeps this exact XRGB mapping coherent on access.
 */
#include "config.h"
#include <sys/ioctl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "xf86.h"
#include "xf86_OSproc.h"
#include "xf86cmap.h"
#include "wsfb.h"
#include "windowstr.h"
#include "pixmapstr.h"
#include "damage.h"
#include "hq4io.h"

/* The Octane DAC acts on the final RGB values, independently of window
 * colormaps. Use the complete per-channel ramp from the server. Installing
 * the visual's palette instead loses the upper half on this Xorg build. */
void
WsfbImpactGamma(ScrnInfoPtr s, int count, int *indices, LOCO *colors, VisualPtr visual)
{
    unsigned short r[256], g[256], b[256];
    unsigned char red[256], green[256], blue[256];
    struct wsdisplay_cmap map = {
        .index = 0, .count = 256, .red = red, .green = green, .blue = blue
    };
    if (!s->pScreen || xf86GetGammaRampSize(s->pScreen) != 256 ||
        xf86GetGammaRamp(s->pScreen, 256, r, g, b) != Success)
        return;
    for (unsigned i = 0; i < 256; ++i) {
        red[i] = r[i] >> 8;
        green[i] = g[i] >> 8;
        blue[i] = b[i] >> 8;
    }
    if (ioctl(WSFBPTR(s)->fd, WSDISPLAYIO_PUTCMAP, &map) == -1)
        ErrorF("IMPACT: cannot load gamma ramp (%d)\n", errno);
}

/* A new DRI module can be used with an older DDX or kernel.
 * Query once per back buffer, before selecting a rendering path. */
_X_EXPORT uint32_t
WsfbImpactCaps(int index)
{
    uint32_t caps = 0;
    if (index < 0 || index >= screenInfo.numScreens)
        return 0;
    ScrnInfoPtr s = xf86Screens[index];
    if (!s || !s->driverName || strcmp(s->driverName, "wsfb") ||
        !WSFBPTR(s) || ioctl(WSFBPTR(s)->fd, HQ4IO_CAPS, &caps))
        return 0;
    return caps;
}

/* Older DDX builds can pass through kernel capability bits they
 * cannot submit. Publish a distinct entry for the strip protocol. */
_X_EXPORT uint32_t
WsfbImpactStripCaps(int index)
{
    return WsfbImpactCaps(index);
}

_X_EXPORT Bool
WsfbImpactSwap2(DrawablePtr d, RegionPtr clip, struct hq4_frame *src)
{
    ScreenPtr screen = d->pScreen;
    ScrnInfoPtr s = xf86Screens[screen->myNum];
    if (!s || strcmp(s->driverName, "wsfb") || !s->vtSema ||
        s->virtualX != 1280 || s->virtualY != 1024 ||
        d->type != DRAWABLE_WINDOW || d->depth != 24 || d->bitsPerPixel != 32 ||
        !clip || REGION_NUM_RECTS(clip) != 1)
        return FALSE;
    WsfbPtr p = WSFBPTR(s);
    PixmapPtr pixels = screen->GetScreenPixmap(screen);
    if (!p || p->shadowFB || p->rotate || !pixels || !p->fbstart ||
        pixels->devPrivate.ptr != p->fbstart || pixels->devKind != 1280 * 4 ||
        screen->GetWindowPixmap((WindowPtr)d) != pixels)
        return FALSE;

    BoxRec b = *REGION_RECTS(clip);
    if (b.x1 != d->x || b.y1 != d->y || b.x2 != d->x + d->width ||
        b.y2 != d->y + d->height || b.x1 < 0 || b.y1 < 0 ||
        b.x2 > 1280 || b.y2 > 1024 ||
        src->width != d->width || src->height != d->height)
        return FALSE;

    /* The fixed-size ioctl payloads have the same frame prefix.
     * Copy only the version advertised by the provider. */
    union {
        struct hq4_frame frame;
        struct hq4_material_frame materials;
        struct hq4_scene scene;
        struct hq4_lit_scene lit;
        struct hq4_list_scene lists;
        struct hq4_strip_scene strips;
    } draw;
    unsigned long request;
    switch (src->version) {
    case HQ4_FRAME_VERSION:
        request = HQ4IO_PRESENT;
        break;
    case HQ4_MATERIAL_VERSION:
        request = HQ4IO_MATERIALS;
        break;
    case HQ4_STRIP_VERSION:
        request = HQ4IO_STRIPS;
        break;
    case HQ4_LIST_VERSION:
        request = HQ4IO_LISTS;
        break;
    case HQ4_LIT_VERSION:
        request = HQ4IO_LIT;
        break;
    case HQ4_SCENE_VERSION:
        request = HQ4IO_SCENE;
        break;
    default:
        return FALSE;
    }
    memcpy(&draw, src, IOCPARM_LEN(request));
    draw.frame.x = b.x1;
    draw.frame.y = b.y1;
    /* In particular, take down a software cursor intersecting the draw
     * before changing its saved pixels, as the ordinary PutImage would. */
    RegionRec changed;
    REGION_INIT(screen, &changed, &b, 1);
    DamageRegionAppend(d, &changed);
    /* A complete opaque swap can replace an unread frame. CPU access
     * (including a software cursor save) still sees the latest pixels.
     * Older kernels reject unknown version bits before touching hardware. */
    static int defer = -1;
    if (defer == -1) {
        const char *eager = getenv("XIRI_IMPACT_EAGER");
        defer = !(eager && !strcmp(eager, "1"));
    }
    if (defer)
        draw.frame.version |= HQ4_FRAME_DEFER;
    int rc = ioctl(p->fd, request, &draw);
    Bool compiled = request == HQ4IO_LISTS || request == HQ4IO_STRIPS;
    if (rc && compiled && errno == ESTALE) {
        draw.lists.compiled = 0;
        rc = ioctl(p->fd, request, &draw);
    }
    if (rc && defer && errno == EINVAL && !compiled) {
        draw.frame.version &= ~HQ4_FRAME_DEFER;
        rc = ioctl(p->fd, request, &draw);
        if (!rc)
            defer = 0;
    }
    if (compiled) {
        struct hq4_list_scene *scene = (struct hq4_list_scene *)src;
        if (!rc) {
            scene->compiled = draw.lists.compiled;
            scene->lit.generation = draw.lists.lit.generation;
        } else if (errno == ENOTTY || errno == ENODEV) {
            /* The provider can still offer ordinary scenes on this screen. */
            scene->compiled = UINT64_MAX;
        }
    }
    if (!rc && request == HQ4IO_LIT)
        ((struct hq4_lit_scene *)src)->generation = draw.lit.generation;
    int error = errno;
    DamageRegionProcessPending(d);
    REGION_UNINIT(screen, &changed);
    if (rc && getenv("XIRI_IMPACT_TIMING"))
        ErrorF("IMPACT: frame declined by wsdisplay (%d)\n", error);
    return rc == 0;
}
