/* SGI Indy and Octane video and movie applications present ABGR frames to a front
 * buffer. Present that raster with Xlib on the desktop's TrueColor
 * visual. An indirect Mesa context costs much of a 256 MB Indy's memory.
 * The local launchers select this adapter for known vendor binaries. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

/* SGI libc exports the IRIX n32 dynamic loader interface. */
extern void *dlopen(const char *, int);
enum { IRIX_RTLD_LAZY = 1 };

enum { ABGR_EXT = 0x8000, UNSIGNED_BYTE = 0x1401, COLOR_BUFFER_BIT = 0x4000 };
static Display *display;
static Window window;
static XVisualInfo visual;
static GC gc;
static XImage *image;
enum { MODELVIEW = 0x1700, PROJECTION = 0x1701 };
struct transform { double sx, sy, tx, ty; };
struct context {
    XVisualInfo visual;
    int viewport[4];
    unsigned mode;
    struct transform model, projection;
};
static struct context *current;
static int raster_x, raster_y;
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

/* libmovie opens its ports after creating shared-address capture workers.
 * Load them locally before the shared-address workers start. SGI rld keys each
 * dlopen on the exact spelling used by libmovie, including the slashes. */
static void
load_movie_ports(void)
{
    static int loaded;
    if (loaded)
        return;
    const char *client = getenv("XIRI_RECORDER_MOVIE_PORTS");
    if (!client)
        return;
    loaded = 1;
    /* A fresh standalone player first decodes RPZA after starting its audio
     * worker. The recorder already has this codec open after an export. */
    if (strcmp(client, "player") == 0)
        (void)dlopen("/usr/lib32/dmedia/imageconverters/libqtvideo.so", IRIX_RTLD_LAZY);
    (void)dlopen("//usr/lib32/dmedia/movie//mvaudio.so", IRIX_RTLD_LAZY);
    (void)dlopen("//usr/lib32/dmedia/movie//mvrenderGL.so", IRIX_RTLD_LAZY);
    (void)dlopen("//usr/lib32/dmedia/movie//mvopenglx.so", IRIX_RTLD_LAZY);
}

XVisualInfo *
glXChooseVisual(Display *dpy, int screen, int *attributes)
{
    XVisualInfo target = { .screen = screen,
        .visualid = XVisualIDFromVisual(DefaultVisual(dpy, screen)) };
    int count;
    (void)attributes;
    load_movie_ports();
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
    return (const unsigned char *)(name == 0x1f03 ? "GL_EXT_abgr" : "");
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
    struct context *ctx = calloc(1, sizeof(*ctx));
    if (!ctx)
        return NULL;
    ctx->visual = *info;
    ctx->mode = MODELVIEW;
    ctx->model = ctx->projection = (struct transform){ 1, 1, 0, 0 };
    return ctx;
}

void *glXGetCurrentContext(void) { return current; }
XID glXGetCurrentDrawable(void) { return window; }
Bool glXIsDirect(Display *dpy, void *ctx)
{
    (void)dpy; (void)ctx;
    return False;
}

static void
use_visual(XVisualInfo info)
{
    visual = info;
    component_table(red, visual.red_mask);
    component_table(green, visual.green_mask);
    component_table(blue, visual.blue_mask);
}

Bool
glXMakeCurrent(Display *dpy, XID drawable, void *context)
{
    if ((!drawable) != (!context))
        return False;
    if (gc) {
        XFreeGC(display, gc);
        gc = NULL;
    }
    current = NULL;
    window = None;
    if (!drawable && !context)
        return True;
    display = dpy;
    window = drawable;
    gc = XCreateGC(display, window, 0, NULL);
    if (gc) {
        current = context;
        use_visual(current->visual);
    }
    return gc != NULL;
}

/* Live preview uses window coordinates. Movie playback positions its image
 * about the centre, then uses a zero-size bitmap to move the raster origin. */
static struct transform *
matrix(void)
{
    return current->mode == PROJECTION ? &current->projection : &current->model;
}

void glLoadIdentity(void)
{
    if (current)
        *matrix() = (struct transform){ 1, 1, 0, 0 };
}
void glMatrixMode(unsigned mode)
{
    if (current && (mode == MODELVIEW || mode == PROJECTION))
        current->mode = mode;
}
void gluOrtho2D(double left, double right, double bottom, double top)
{
    if (!current || left == right || bottom == top)
        return;
    struct transform *m = matrix();
    m->tx -= m->sx * (right + left) / (right - left);
    m->ty -= m->sy * (top + bottom) / (top - bottom);
    m->sx *= 2 / (right - left);
    m->sy *= 2 / (top - bottom);
}
void glScalef(float x, float y, float z)
{
    (void)z;
    if (current) { matrix()->sx *= x; matrix()->sy *= y; }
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
    if (context && context == current)
        (void)glXMakeCurrent(dpy, None, NULL);
    free(context);
}
void glOrtho(double l, double r, double b, double t, double n, double f)
{
    (void)n; (void)f;
    gluOrtho2D(l, r, b, t);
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
    if (!current || width < 0 || height < 0)
        return;
    int *v = current->viewport;
    v[0] = x; v[1] = y; v[2] = width; v[3] = height;
}

void glGetIntegerv(unsigned name, int *out)
{
    if (!current)
        return;
    switch (name) {
    case 0x0ba2: memcpy(out, current->viewport, sizeof(current->viewport)); break;
    case 0x0ba0: *out = current->mode; break;
    case 0x0be1: *out = 1; break; /* default blend source */
    default: *out = 0; break; /* blend destination, texture binding */
    }
}

void glGetBooleanv(unsigned name, unsigned char *out)
{
    (void)name;
    *out = False;  /* this front-buffer raster has no blend or interlace */
}

void glRasterPos2d(double x, double y)
{
    if (!current)
        return;
    struct transform *m = &current->model, *p = &current->projection;
    int *v = current->viewport;
    x = p->sx * (m->sx * x + m->tx) + p->tx;
    y = p->sy * (m->sy * y + m->ty) + p->ty;
    raster_x = (int)(v[0] + (x + 1) * v[2] / 2 + 0.5);
    raster_y = (int)(v[1] + (y + 1) * v[3] / 2 + 0.5);
}
void glRasterPos2i(int x, int y) { glRasterPos2d(x, y); }
void glRasterPos2f(float x, float y) { glRasterPos2d(x, y); }
void glBitmap(int width, int height, float xo, float yo, float dx, float dy,
    const unsigned char *bitmap)
{
    (void)xo; (void)yo; (void)bitmap;
    if (!width && !height) { raster_x += (int)dx; raster_y += (int)dy; }
}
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
        width <= 0 || width > 720 || height <= 0 || height > 486 ||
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
        current->viewport[3] - raster_y - (zoom_y > 0 ? h : 0), w, h);
    XFlush(display);
}
