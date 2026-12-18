/* Host-side Xvfb observer for a 1:1 IRIS display, no window manager.
 * Read one strip of the gold Maze away from the simulated pointer
 * or a complete 300x300 glxgears window.
 * Keep hashes and color counts only. No GLX requests go to the guest. */
#define _POSIX_C_SOURCE 200809L
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int64_t
now_us(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) {
        perror("clock_gettime");
        exit(1);
    }
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

static int
number(const char *arg, int max)
{
    char *end;
    errno = 0;
    long n = strtol(arg, &end, 10);
    if (errno || end == arg || *end != '\0' || n < 0 || n > max) {
        fprintf(stderr, "Expected an integer between 0 and %d\n", max);
        exit(2);
    }
    return (int)n;
}

static Window
find_window(Display *d, unsigned long pid, int *offset)
{
    Window root = DefaultRootWindow(d), parent, *windows = NULL, found = None;
    unsigned nr = 0;
    Atom prop = XInternAtom(d, "_NET_WM_PID", False);
    if (!XQueryTree(d, root, &root, &parent, &windows, &nr))
        return None;
    for (unsigned i = 0; i < nr; ++i) {
        XWindowAttributes attr;
        if (!XGetWindowAttributes(d, windows[i], &attr) || attr.map_state != IsViewable)
            continue;
        Atom type;
        int format;
        unsigned long n, after;
        unsigned char *data = NULL;
        if (XGetWindowProperty(d, windows[i], prop, 0, 1, False, XA_CARDINAL,
                               &type, &format, &n, &after, &data) != Success)
            continue;
        if (type == XA_CARDINAL && format == 32 && n == 1) {
            unsigned long owner = *(unsigned long *)data;
            /* The 16-pixel status bar sits below the guest. The current
             * IRIS window may also have a one-pixel margin on each side. */
            if (owner == pid && (attr.width == 1280 || attr.width == 1282)
                    && attr.height == 1040) {
                found = windows[i];
                *offset = (attr.width - 1280) / 2;
            }
        }
        XFree(data);
    }
    XFree(windows);
    return found;
}

int
main(int argc, char **argv)
{
    int gears = argc == 6 && !strcmp(argv[5], "--gears");
    if (argc != 5 && !gears) {
        fprintf(stderr, "usage: %s IRIS_PID X Y SECONDS [--gears]\n", argv[0]);
        return 2;
    }
    int pid = number(argv[1], INT32_MAX), left = number(argv[2], gears ? 980 : 380);
    int top = number(argv[3], gears ? 724 : 324), seconds = number(argv[4], 300);
    if (!pid || !seconds)
        return 2;
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "Cannot open the private Xvfb display\n");
        return 1;
    }
    int offset = 0;
    Window win = find_window(d, pid, &offset);
    if (!win) {
        fprintf(stderr, "No matching IRIS window on this display\n");
        return 1;
    }
    const int width = gears ? 300 : 144, height = gears ? 300 : 544;
    const int period = gears ? 4000 : 8000;
    left += offset + (gears ? 0 : 240);
    top += gears ? 0 : 88;
    int64_t start = now_us(), deadline = start + 1000000LL * seconds;
    puts(gears ? "us hash red green blue" :
         "us hash gold0 gold1 gold2 gold3 gold4 gold5 blue");
    fflush(stdout);
    while (now_us() < deadline) {
        int64_t before = now_us();
        XImage *im = XGetImage(d, win, left, top, width, height, AllPlanes, ZPixmap);
        if (!im || im->red_mask != 0xff0000 || im->green_mask != 0xff00 ||
                im->blue_mask != 0xff) {
            fprintf(stderr, "Expected RGB24 Xvfb image\n");
            return 1;
        }
        int64_t sample = now_us();
        unsigned gold[6] = {0}, red = 0, green = 0, blue = 0;
        uint64_t hash = UINT64_C(14695981039346656037);
        for (int y = 0; y < height; y += 2) {
            for (int x = 0; x < width; x += 2) {
                unsigned pixel = XGetPixel(im, x, y) & 0xffffffu;
                unsigned r = pixel >> 16, g = (pixel >> 8) & 255, b = pixel & 255;
                hash = (hash ^ pixel) * UINT64_C(1099511628211);
                if (gears) {
                    red += r > 80 && r > g && r > b;
                    green += g > 80 && g > r && g > b;
                    blue += b > 80 && b > r && b > g;
                } else {
                    gold[y / 100] += r > 100 && 10*r > 13*b && g > b;
                    blue += b > 100 && 10*b > 13*r && g > r;
                }
            }
        }
        XDestroyImage(im);
        printf("%lld %016llx", (long long)(sample-start), (unsigned long long)hash);
        if (gears)
            printf(" %u %u", red, green);
        else
            for (int i = 0; i < 6; ++i)
                printf(" %u", gold[i]);
        printf(" %u\n", blue);
        int64_t wait = period - (now_us() - before);
        if (wait > 0) {
            struct timespec t = {0, wait * 1000};
            nanosleep(&t, NULL);
        }
    }
    XCloseDisplay(d);
    return 0;
}
