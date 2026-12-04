/* SGI Video In and Media Recorder on the 6.5.22f Indy present ABGR frames to a front
 * buffer. Present that raster with Xlib on the Newport screen's TrueColor
 * visual. An indirect Mesa context costs much of a 256 MB Indy's memory.
 * This adapter is selected only by the launcher for this vendor binary. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdlib.h>

enum { ABGR_EXT = 0x8000, UNSIGNED_BYTE = 0x1401, COLOR_BUFFER_BIT = 0x4000 };
static Display *display;
static Window window;
static XVisualInfo visual;
static GC gc;
static XImage *image;
static int viewport_height, raster_x, raster_y;
static int row_length, skip_rows, skip_pixels;
static float zoom_x = 1, zoom_y = 1;
static unsigned red[256], green[256], blue[256];

static void
component_table(unsigned table[256], unsigned mask)
{
    unsigned low = mask & (0U - mask);
    for (unsigned i = 0; i < 256; i++)
        table[i] = low ? (((mask / low) * i + 127) / 255) * low : 0;
}

XVisualInfo *
glXChooseVisual(Display *dpy, int screen, int *attributes)
{
    XVisualInfo target = { .screen = screen,
        .visualid = XVisualIDFromVisual(DefaultVisual(dpy, screen)) };
    int count;
    (void)attributes;
    return XGetVisualInfo(dpy, VisualIDMask | VisualScreenMask, &target, &count);
}

const char *
glXQueryExtensionsString(Display *dpy, int screen)
{
    (void)dpy;
    (void)screen;
    return "";  /* Select memory-to-screen capture. */
}

const unsigned char *
glGetString(unsigned name)
{
    (void)name;
    return (const unsigned char *)"";  /* Progressive raster, no interlace extension. */
}

int
glXGetConfig(Display *dpy, XVisualInfo *info, int attribute, int *value)
{
    (void)dpy;
    switch (attribute) {
    case 1: case 4: *value = info->class == TrueColor; break; /* USE_GL, RGBA */
    case 2: *value = info->depth; break; /* BUFFER_SIZE */
    case 3: case 5: case 6: *value = 0; break; /* LEVEL, DOUBLEBUFFER, STEREO */
    default: return 2; /* GLX_BAD_ATTRIBUTE */
    }
    return 0;
}

void *
glXCreateContext(Display *dpy, XVisualInfo *info, void *share, Bool direct)
{
    (void)dpy;
    (void)direct;
    if (share || !info || info->class != TrueColor)
        return NULL;
    visual = *info;
    component_table(red, visual.red_mask);
    component_table(green, visual.green_mask);
    component_table(blue, visual.blue_mask);
    return &visual;
}

Bool
glXMakeCurrent(Display *dpy, XID drawable, void *context)
{
    if (gc) {
        XFreeGC(display, gc);
        gc = NULL;
    }
    window = None;
    if (!drawable && !context)
        return True;
    if (!drawable || context != &visual)
        return False;
    display = dpy;
    window = drawable;
    gc = XCreateGC(display, window, 0, NULL);
    return gc != NULL;
}

/* The client establishes an orthographic projection in window pixels, clears
 * to black and always draws to its single front buffer. */
void glLoadIdentity(void) {}
void glMatrixMode(unsigned mode) { (void)mode; }
void gluOrtho2D(double left, double right, double bottom, double top)
{
    (void)left; (void)right; (void)bottom; (void)top;
}
void glXWaitGL(void) { if (display) XFlush(display); }
void glXWaitX(void) { if (display) XSync(display, False); }
void glXSwapBuffers(Display *dpy, XID drawable)
{
    (void)drawable;
    XFlush(dpy);
}
void glXDestroyContext(Display *dpy, void *context)
{
    if (context == &visual)
        (void)glXMakeCurrent(dpy, None, NULL);
}
void glOrtho(double l, double r, double b, double t, double n, double f)
{
    (void)l; (void)r; (void)b; (void)t; (void)n; (void)f;
}
void glClearColor(float r, float g, float b, float a)
{
    (void)r; (void)g; (void)b; (void)a;
}
void glDrawBuffer(unsigned buffer) { (void)buffer; }

void
glClear(unsigned mask)
{
    if (window && (mask & COLOR_BUFFER_BIT))
        XClearWindow(display, window);
}

void
glViewport(int x, int y, int width, int height)
{
    (void)x; (void)y; (void)width;
    viewport_height = height;
}

void glRasterPos2i(int x, int y) { raster_x = x; raster_y = y; }
void glRasterPos2d(double x, double y) { raster_x = (int)x; raster_y = (int)y; }
void glPixelStorei(unsigned parameter, int value)
{
    enum { UNPACK_ROW_LENGTH = 0xcf2, UNPACK_SKIP_ROWS, UNPACK_SKIP_PIXELS };
    if (value < 0)
        return;
    switch (parameter) {
    case UNPACK_ROW_LENGTH: row_length = value; break;
    case UNPACK_SKIP_ROWS: skip_rows = value; break;
    case UNPACK_SKIP_PIXELS: skip_pixels = value; break;
    }
}
void glPixelZoom(float x, float y) { zoom_x = x; zoom_y = y; }

static int
prepare_image(int width, int height)
{
    if (image && image->width == width && image->height == height)
        return 1;
    if (image)
        XDestroyImage(image);
    image = XCreateImage(display, visual.visual, visual.depth, ZPixmap, 0,
        NULL, width, height, 32, 0);
    if (!image)
        return 0;
    /* Width and height are bounded to the NTSC client's largest (2x) view. */
    image->data = malloc((unsigned)image->bytes_per_line * height);
    if (!image->data) {
        XDestroyImage(image);
        image = NULL;
        return 0;
    }
    image->byte_order = MSBFirst; /* n32 CPU order */
    return 1;
}

void
glDrawPixels(int width, int height, unsigned format, unsigned type,
    const unsigned *pixels)
{
    if (!gc || !pixels || format != ABGR_EXT || type != UNSIGNED_BYTE ||
        width <= 0 || width > 640 || height <= 0 || height > 480 ||
        !(zoom_x > 0 && zoom_x <= 2 && zoom_y >= -2 && zoom_y <= 2 && zoom_y != 0))
        return;
    int stride = row_length ? row_length : width;
    if (stride > 4096 || skip_rows > 4096 || skip_pixels > stride - width)
        return;
    int w = (int)(width * zoom_x);
    int h = (int)(height * (zoom_y < 0 ? -zoom_y : zoom_y));
    if (!w || !h || !prepare_image(w, h))
        return;
    int native_abgr = image->bits_per_pixel == 32 && visual.red_mask == 0xff &&
        visual.green_mask == 0xff00 && visual.blue_mask == 0xff0000;
    for (int y = 0; y < h; y++) {
        int src_y = zoom_y < 0 ? y : h - 1 - y;
        const unsigned *row = pixels + (skip_rows + src_y * height / h) * stride + skip_pixels;
        unsigned *dst = (void *)(image->data + image->bytes_per_line * y);
        if (native_abgr && w == width) {
            for (int x = 0; x < w; x++)
                dst[x] = row[x] & 0x00ffffff;
        } else {
            for (int x = 0; x < w; x++) {
                unsigned p = row[x * width / w];
                unsigned rgb = red[p & 255] | green[(p >> 8) & 255] |
                    blue[(p >> 16) & 255];
                if (image->bits_per_pixel == 32)
                    dst[x] = rgb;
                else
                    XPutPixel(image, x, y, rgb);
            }
        }
    }
    XPutImage(display, window, gc, image, 0, 0, raster_x,
        viewport_height - raster_y - (zoom_y > 0 ? h : 0), w, h);
    XFlush(display);
}
