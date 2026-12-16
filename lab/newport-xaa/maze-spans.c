/*
 * Compare visible Newport solid spans with staging those spans in an X pixmap.
 * The guest CPU clips a trapezoid and applies LEQUAL against a software Z buffer.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

static double
now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static int
occluded(int x, int y, int w, int h)
{
    return y >= h/3 && y < 2*h/3 && x >= w/3 && x < 2*w/3;
}

static void
reset_depth(uint32_t *z, int w, int h)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            z[y*w+x] = occluded(x, y, w, h) ? 0x300000 : 0xffffff;
}

/* Return the runs which pass LEQUAL. The rectangular occluder can split a
 * scanline into at most two runs. Keep depth in guest memory for both targets. */
static int
spans(XRectangle *rects, uint32_t *z, int w, int h)
{
    int n = 0;
    for (int y = 2; y < h-2; y++) {
        int begin = w/8-y/4, end = 7*w/8+y/4;
        if (begin < 2) begin = 2;
        if (end > w-2) end = w-2;
        int run = begin;
        for (int x = begin; x < end; x++) {
            uint32_t depth = 0x300000U + x - w/2;
            if (depth <= z[y*w+x]) {
                z[y*w+x] = depth;
            } else {
                if (x > run)
                    rects[n++] = (XRectangle){run, y, x-run, 1};
                run = x+1;
            }
        }
        if (end > run)
            rects[n++] = (XRectangle){run, y, end-run, 1};
    }
    return n;
}

static int
check(Display *d, Drawable target, int w, int h, unsigned long bg,
    unsigned long gold, int expect_shape)
{
    XImage *im = XGetImage(d, target, 0, 0, w, h, AllPlanes, ZPixmap);
    if (!im)
        return 1;
    int bad = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int inside = x >= 2 && x < w-2 && y >= 2 && y < h-2 &&
                x >= w/8-y/4 && x < 7*w/8+y/4;
            int visible = !occluded(x, y, w, h) || x <= w/2;
            unsigned long expected = expect_shape && inside && visible ? gold : bg;
            bad += XGetPixel(im, x, y) != expected;
        }
    }
    XDestroyImage(im);
    return bad;
}

static int
measure(Display *d, int w, int h, unsigned long bg, unsigned long gold)
{
    int screen = DefaultScreen(d);
    Window win = XCreateSimpleWindow(d, DefaultRootWindow(d), 20, 20, w, h, 0, bg, bg);
    XMapRaised(d, win);
    Pixmap back = XCreatePixmap(d, win, w, h, DefaultDepth(d, screen));
    GC gc = XCreateGC(d, win, 0, NULL);
    XSetGraphicsExposures(d, gc, False);
    uint32_t *z = calloc((size_t)w*h, sizeof(*z));
    XRectangle *rects = calloc((size_t)h*2, sizeof(*rects));
    if (!z || !rects)
        exit(1);
    int bad = 0;
    for (int staged = 0; staged <= 1; staged++) {
        Drawable dest = staged ? back : win;
        double mask = 0, fill = 0, present = 0;
        int runs = 0;
        for (int i = 0; i < 6; i++) {
            reset_depth(z, w, h);
            XSetForeground(d, gc, bg);
            XFillRectangle(d, win, gc, 0, 0, w, h);
            XFillRectangle(d, back, gc, 0, 0, w, h);
            XSetForeground(d, gc, gold);
            XSync(d, False);
            double a = now();
            runs = spans(rects, z, w, h);
            double b = now();
            XFillRectangles(d, dest, gc, rects, runs);
            XSync(d, False);
            double c = now();
            if (i == 0) {
                bad += check(d, dest, w, h, bg, gold, 1);
                if (staged)
                    bad += check(d, win, w, h, bg, gold, 0);
            }
            if (staged) {
                XCopyArea(d, back, win, gc, 0, 0, w, h, 0, 0);
                XSync(d, False);
            }
            double e = now();
            if (i == 0)
                bad += check(d, win, w, h, bg, gold, 1);
            else {
                mask += b-a;
                fill += c-b;
                present += e-c;
            }
        }
        printf("%dx%d %s %d runs: depth/clip %.1f fill %.1f present %.1f ms\n",
            w, h, staged ? "pixmap" : "window", runs,
            mask*200, fill*200, present*200);
    }
    printf("%dx%d mismatched pixels: %d\n", w, h, bad);
    free(rects);
    free(z);
    XFreeGC(d, gc);
    XFreePixmap(d, back);
    XDestroyWindow(d, win);
    return bad != 0;
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    Colormap cmap = DefaultColormap(d, DefaultScreen(d));
    XColor gold = {.red = 157*257, .green = 108*257, .blue = 29*257};
    XColor bg = {.red = 12*257, .green = 22*257, .blue = 30*257};
    if (!XAllocColor(d, cmap, &gold) || !XAllocColor(d, cmap, &bg))
        return 1;
    int bad = measure(d, 900, 700, bg.pixel, gold.pixel);
    bad |= measure(d, 446, 358, bg.pixel, gold.pixel);
    XCloseDisplay(d);
    return bad;
}
