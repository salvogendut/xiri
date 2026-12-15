/* Time guest indirect GLX rendering and presentation separately on an Indy. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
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

/* A face with Maze's first diffuse material and directional light. */
static void
face(float z)
{
    glBegin(GL_QUADS);
    glNormal3f(0, 0, 1);
    glVertex3f(-1, -0.5f, z);
    glVertex3f(1, -0.5f, z);
    glVertex3f(1, 0.5f, z);
    glVertex3f(-1, 0.5f, z);
    glEnd();
}

static int
scene(Display *d, XVisualInfo *v, GLXContext ctx, int w, int h, int maze_face)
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
    const GLfloat gold[] = {0.6f, 0.4f, 20.0f/255, 1};
    const GLfloat far_color[] = {0, 1, 0, 1};
    if (maze_face) {
        const GLfloat light[] = {-0.2f, 0.2f, 0.98f, 0};
        glLightfv(GL_LIGHT0, GL_POSITION, light);
        glEnable(GL_LIGHT0);
        glEnable(GL_LIGHTING);
        glEnable(GL_NORMALIZE);
        glDepthFunc(GL_LEQUAL);
        glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, gold);
    }
    unsigned char back[4] = {0};
    double clear = 0, draw = 0, swap = 0;
    for (int i = 0; i < 6; i++) {
        double start = now();
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glFinish();
        double cleared = now();
        if (maze_face) {
            face(0);
            if (i == 0) {
                /* The farther green face must leave the gold pixel visible. */
                glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, far_color);
                face(0.5f);
                glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, gold);
            }
        } else {
            glBegin(GL_TRIANGLES);
            glColor3f(1, 0, 0); glVertex3f(-1, -1, 0);
            glColor3f(0, 1, 0); glVertex3f(1, -1, 0);
            glColor3f(0, 0, 1); glVertex3f(0, 1, 0);
            glEnd();
        }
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
    printf("mean of 5 (ms): clear %.1f %s %.1f swap %.1f\n",
        clear * 200, maze_face ? "lit quad" : "triangle", draw * 200, swap * 200);
    printf("center RGB: GL back %u %u %u, X window %u %u %u\n",
        back[0], back[1], back[2], red, green, blue);
    /* Gold receives global ambient plus diffuse from the normalized light.
     * The triangle center has barycentric weights near 1/4, 1/4, 1/2. */
    const int expected[3] = {maze_face ? 157 : 64, maze_face ? 108 : 64,
        maze_face ? 29 : 128};
    int failed = glGetError() != GL_NO_ERROR || abs(back[0] - expected[0]) > 8 ||
        abs(back[1] - expected[1]) > 8 || abs(back[2] - expected[2]) > 8 ||
        abs((int)red - back[0]) > 8 || abs((int)green - back[1]) > 8 ||
        abs((int)blue - back[2]) > 8;
    glXMakeCurrent(d, None, NULL);
    XDestroyWindow(d, win);
    XFreeColormap(d, attr.colormap);
    return failed;
}

static int
trace_offset(const char *path, const char *event)
{
    struct stat st;
    if (path == NULL)
        return 0;
    if (stat(path, &st) < 0) {
        perror(path);
        return -1;
    }
    printf("%s %lld\n", event, (long long)st.st_size);
    fflush(stdout);
    return 0;
}

/* Drag the mapped Maze window, optionally sampling a band with XGetImage. */
static int
drag(Display *d, Window win, int width, const char *trace, int sample, int fast,
    int live)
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
    if (trace)
        XSync(d, False);
    if (trace_offset(trace, "drag_begin") < 0)
        return 1;
    XTestFakeButtonEvent(d, 1, True, 0);
    XSync(d, False);
    unsigned long previous = 0;
    int samples = 0, changes = 0;
    double start = now();
    while (now() - start < (trace ? 30.0 : 8.0)) {
        int step = samples % 24;
        XTestFakeMotionEvent(d, DefaultScreen(d), x + (step < 12 ? step : 24-step)*5,
            y + (step % 8)*3, 0);
        if (!sample) {
            /* A physical mouse does not wait for a server round trip after
             * each motion. Synchronize at the button transitions instead. */
            if (live)
                XFlush(d);
            else
                XSync(d, False);
            samples++;
            /* A 100 ms delay can starve an event-driven renderer at 20 FPS.
             * Keep the original pacing available for historical comparisons. */
            usleep(fast || live ? 10000 : 100000);
            continue;
        }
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
    int marked = trace_offset(trace, "drag_end");
    XTestFakeButtonEvent(d, 1, False, 0);
    XSync(d, False);
    if (live)
        printf("Maze input delay: 10 ms after XFlush\n");
    else if (fast)
        printf("Maze input delay: 10 ms after XSync\n");
    if (!sample)
        printf("Maze %dx%d: %d input events over %.2fs\n", width, height, samples, now()-start);
    else
        printf("Maze %dx%d: %d changed scanlines in %d reads over %.2fs\n",
            attr.width, attr.height, changes, samples, now() - start);
    return !samples || marked < 0;
}

int
main(int argc, char **argv)
{
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "Cannot open the X display\n");
        return 1;
    }
    int fast = argc == 5 && !strcmp(argv[4], "--input-fast");
    int live = argc == 5 && !strcmp(argv[4], "--input-live");
    if (argc == 3 || argc == 4 || fast || live ||
        (argc == 5 && !strcmp(argv[4], "--input-only")))
        return drag(d, strtoul(argv[1], NULL, 0), atoi(argv[2]),
            argc >= 4 ? argv[3] : NULL, argc != 5, fast, live);
    int maze_face = argc == 2 && strcmp(argv[1], "--maze-face") == 0;
    if (argc != 1 && !maze_face)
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
    int rc = scene(d, visual, ctx, 900, 700, maze_face);
    rc |= scene(d, visual, ctx, 446, 358, maze_face);
    glXDestroyContext(d, ctx);
    XFree(visual);
    XCloseDisplay(d);
    return rc;
}
