/* Time guest indirect GLX rendering and presentation separately on an Indy. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <GL/glx.h>
#include <X11/Xutil.h>
#include <X11/extensions/XTest.h>

static double
now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static unsigned int
channel(unsigned long pixel, unsigned long mask)
{
    if (!mask)
        return 0;
    while ((mask & 1) == 0) {
        mask >>= 1;
        pixel >>= 1;
    }
    return ((pixel & mask) * 255 + mask / 2) / mask;
}

static int
scene(Display *d, XVisualInfo *v, GLXContext ctx, int w, int h)
{
    Window root = RootWindow(d, v->screen);
    XSetWindowAttributes attr = {0};
    attr.colormap = XCreateColormap(d, root, v->visual, AllocNone);
    attr.override_redirect = True;
    Window win = XCreateWindow(d, root, 5, 5, w, h, 0, v->depth, InputOutput,
        v->visual, CWColormap | CWOverrideRedirect, &attr);
    XMapRaised(d, win);
    XSync(d, False);
    if (!glXMakeCurrent(d, win, ctx)) {
        fprintf(stderr, "Cannot bind the indirect context to the window\n");
        return 1;
    }
    printf("%dx%d renderer=%s direct=%d\n", w, h, glGetString(GL_RENDERER),
        glXIsDirect(d, ctx));
    glViewport(0, 0, w, h);
    glEnable(GL_DEPTH_TEST);
    unsigned char back[4] = {0};
    double clear = 0, draw = 0, swap = 0;
    for (int i = 0; i < 6; i++) {
        double start = now();
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glFinish();
        double cleared = now();
        glBegin(GL_TRIANGLES);
        glColor3f(1, 0, 0); glVertex3f(-1, -1, 0);
        glColor3f(0, 1, 0); glVertex3f(1, -1, 0);
        glColor3f(0, 0, 1); glVertex3f(0, 1, 0);
        glEnd();
        glFinish();
        double drawn = now();
        if (i == 0) {
            glReadBuffer(GL_BACK);
            glReadPixels(w/2, h/2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, back);
        }
        glXSwapBuffers(d, win);
        glFinish();
        XSync(d, False);
        double swapped = now();
        if (i > 0) {
            clear += cleared - start;
            draw += drawn - cleared;
            swap += swapped - drawn;
        }
    }
    XImage *image = XGetImage(d, win, w/2, h/2, 1, 1, AllPlanes, ZPixmap);
    if (!image)
        return 1;
    unsigned long pixel = XGetPixel(image, 0, 0);
    unsigned int red = channel(pixel, v->red_mask);
    unsigned int green = channel(pixel, v->green_mask);
    unsigned int blue = channel(pixel, v->blue_mask);
    XDestroyImage(image);
    printf("mean of 5 (ms): clear %.1f triangle %.1f swap %.1f\n",
        clear * 200, draw * 200, swap * 200);
    printf("center RGB: GL back %u %u %u, X window %u %u %u\n",
        back[0], back[1], back[2], red, green, blue);
    /* At the center, barycentric weights are approximately 1/4, 1/4, 1/2. */
    int failed = glGetError() != GL_NO_ERROR || abs(back[0] - 64) > 8 ||
        abs(back[1] - 64) > 8 || abs(back[2] - 128) > 8 ||
        abs((int)red - back[0]) > 8 || abs((int)green - back[1]) > 8 ||
        abs((int)blue - back[2]) > 8;
    glXMakeCurrent(d, None, NULL);
    XDestroyWindow(d, win);
    XFreeColormap(d, attr.colormap);
    return failed;
}

/* Sample a thin band during a reproducible left-button drag in a mapped Maze.
 * Counts distinguish visible changes; this is not a swap counter. */
static int
drag(Display *d, Window win, int width)
{
    int height = width == 900 ? 700 : 358;
    XResizeWindow(d, win, width, height);
    XRaiseWindow(d, win);
    XSync(d, False);
    sleep(3);
    XWindowAttributes attr;
    if (!XGetWindowAttributes(d, win, &attr) || attr.map_state != IsViewable)
        return 1;
    int x, y;
    Window child;
    XTranslateCoordinates(d, win, DefaultRootWindow(d), attr.width/2,
        attr.height/2, &x, &y, &child);
    XTestFakeMotionEvent(d, DefaultScreen(d), x, y, 0);
    XTestFakeButtonEvent(d, 1, True, 0);
    XSync(d, False);
    unsigned long previous = 0;
    int samples = 0, changes = 0;
    double start = now();
    while (now() - start < 8.0) {
        int step = samples % 24;
        XTestFakeMotionEvent(d, DefaultScreen(d), x + (step < 12 ? step : 24-step)*5,
            y + (step % 8)*3, 0);
        XImage *image = XGetImage(d, win, attr.width/4, attr.height/2,
            attr.width/2, 1, AllPlanes, ZPixmap);
        if (!image)
            break;
        unsigned long hash = 5381;
        for (int i = 0; i < image->width; i++)
            hash = hash * 33 + XGetPixel(image, i, 0);
        XDestroyImage(image);
        if (samples && hash != previous)
            changes++;
        samples++;
        previous = hash;
        usleep(100000);
    }
    XTestFakeButtonEvent(d, 1, False, 0);
    XSync(d, False);
    printf("Maze %dx%d: %d changed scanlines in %d reads over %.2fs\n",
        attr.width, attr.height, changes, samples, now() - start);
    return !samples;
}

int
main(int argc, char **argv)
{
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "Cannot open the X display\n");
        return 1;
    }
    if (argc == 3)
        return drag(d, strtoul(argv[1], NULL, 0), atoi(argv[2]));
    if (argc != 1)
        return 1;
    int attrs[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *visual = glXChooseVisual(d, DefaultScreen(d), attrs);
    if (!visual) {
        fprintf(stderr, "No double-buffered RGBA visual with a depth buffer\n");
        return 1;
    }
    GLXContext ctx = glXCreateContext(d, visual, NULL, False);
    if (!ctx) {
        fprintf(stderr, "Cannot create an indirect GLX context\n");
        return 1;
    }
    int rc = scene(d, visual, ctx, 900, 700);
    rc |= scene(d, visual, ctx, 446, 358);
    glXDestroyContext(d, ctx);
    XFree(visual);
    XCloseDisplay(d);
    return rc;
}
