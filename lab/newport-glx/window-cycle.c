/* Exercise window-tree changes and front/back readback while GLX keeps flipping. */
#include <GL/glx.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void
stage(const char *name)
{
    printf("Newport window test: %s\n", name);
    fflush(stdout);
    sleep(2);  /* Host monitor samples this stage while the client is idle. */
}

static void
quad(unsigned r, unsigned g, unsigned b)
{
    glColor3ub(r, g, b);
    glBegin(GL_TRIANGLE_STRIP);
    glVertex2i(-1,-1); glVertex2i(1,-1); glVertex2i(-1,1); glVertex2i(1,1);
    glEnd();
}

static void
frame(Display *d, Window win, unsigned r, unsigned g, unsigned b, Bool patch)
{
    GLubyte out[4];
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    quad(r, g, b);
    if (patch) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(72, 81, 13, 7);
        quad(19, 229, 52);
        glDisable(GL_SCISSOR_TEST);
    }
    if (!getenv("XIRI_WINDOW_STREAM")) {
        glReadBuffer(GL_BACK);
        glReadPixels(10, 10, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, out);
        if (glGetError() || out[0] != r || out[1] != g || out[2] != b) {
            fprintf(stderr, "GL back-buffer read failed\n");
            exit(1);
        }
    }
    glXSwapBuffers(d, win);
    XSync(d, False);
}

static void
check(Display *d, Window w, int x, int y, unsigned long expected)
{
    XImage *im = XGetImage(d, w, x, y, 1, 1, AllPlanes, ZPixmap);
    unsigned long pixel = im ? XGetPixel(im, 0, 0) : ~0UL;
    if (im) XDestroyImage(im);
    if (pixel != expected) {
        fprintf(stderr, "X read at %d,%d: %#lx expected %#lx\n", x, y, pixel, expected);
        exit(1);
    }
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL), *other = XOpenDisplay(NULL);
    if (!d || !other) return 1;
    int a[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), a);
    if (!v) return 1;
    printf("GLX masks: red=%#lx green=%#lx blue=%#lx\n", v->red_mask, v->green_mask, v->blue_mask);
    Window root = RootWindow(d,v->screen);
    XSetWindowBackground(d, root, BlackPixel(d,v->screen));
    XClearWindow(d, root);
    XSetWindowAttributes attr = {.override_redirect=True,
        .colormap=XCreateColormap(d,root,v->visual,AllocNone)};
    Window win = XCreateWindow(d, root, 80, 64, 301, 300, 0, v->depth, InputOutput,
        v->visual, CWOverrideRedirect | CWColormap, &attr);
    XMapWindow(d, win);
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || !glXMakeCurrent(d, win, ctx) || glXIsDirect(d, ctx)) return 1;
    glDisable(GL_DITHER);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glViewport(0,0,301,300);
    frame(d,win,30,70,120,False);
    /* A second client can access the desktop right up to a GL edge. */
    GC gc = XCreateGC(other, root, 0, NULL);
    XSetForeground(other, gc, WhitePixel(other, v->screen));
    XFillRectangle(other, root, gc, 68, 64, 12, 12);
    XCopyArea(other, root, root, gc, 68, 64, 12, 12, 381, 64);
    check(other, root, 381, 64, WhitePixel(other, v->screen));
    XClearArea(other, root, 68, 64, 12, 12, False);
    XClearArea(other, root, 381, 64, 12, 12, False);
    XSync(other, False);
    frame(d,win,98,33,178,False);
    stage("second flip");
    frame(d,win,209,82,37,False);
    stage("third flip");
    frame(d,win,98,33,178,True);
    stage("patch flip");
    frame(d,win,209,82,37,False);
    check(other, win, 7, 7, (v->red_mask/255)*209 + (v->green_mask/255)*82 + (v->blue_mask/255)*37);
    stage("after read");
    frame(d,win,209,82,37,False);
    XCopyArea(other, win, root, gc, 0, 0, 12, 12, 381, 64);
    check(other, root, 381, 64, (v->red_mask/255)*209 + (v->green_mask/255)*82 + (v->blue_mask/255)*37);
    frame(d,win,209,82,37,False);
    XFillRectangle(other, win, gc, 300, 299, 1, 1);
    check(other, win, 300, 299, WhitePixel(other, v->screen));
    XClearArea(other, root, 381, 64, 12, 12, False);
    XFreeGC(other, gc);
    XSync(other, False);
    frame(d,win,209,82,37,False);
    Window cover = XCreateSimpleWindow(other,root,120,100,60,40,0,0,WhitePixel(other,v->screen));
    XMapRaised(other, cover);
    XSync(other, False);
    frame(d,win,49,156,98,False);
    stage("covered");
    check(other, root, 125, 105, WhitePixel(other,v->screen));
    XDestroyWindow(other, cover);
    XSync(other, False);
    frame(d,win,209,82,37,False);
    XMoveWindow(d, win, 480, 364);
    XSync(d, False);
    stage("moved before redraw");
    check(other, root, 90, 90, BlackPixel(other,v->screen));
    check(other, win, 8, 8, (v->red_mask/255)*209 + (v->green_mask/255)*82 + (v->blue_mask/255)*37);
    frame(d,win,49,156,98,False);
    stage("moved flip");
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XDestroyWindow(d, win);
    XSync(d, False);
    stage("closed");
    check(other, root, 490, 380, BlackPixel(other,v->screen));
    XFree(v);
    XCloseDisplay(other);
    XCloseDisplay(d);
    puts("Window movement, cover, close and full-precision readback passed");
    return 0;
}
