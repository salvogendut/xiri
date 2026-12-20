/* Indirect GLX regression for packed depth, stencil and thin lines.
 * The host checks GE use. Compare both displayed RGB and the complete
 * Mesa back buffer against the ordinary Xorg renderer. */
#include <stdio.h>
#include <stdlib.h>
#include <GL/glx.h>
#include <X11/Xutil.h>

enum { W = 240, H = 184 };

static void
rect(float x0, float x1, float z)
{
    glBegin(GL_QUADS);
    glVertex3f(x0, -1, z);
    glVertex3f(x1, -1, z);
    glVertex3f(x1, 1, z);
    glVertex3f(x0, 1, z);
    glEnd();
}

static void
scene(void)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3f(0, 1, 0);
    rect(-.5f, .5f, 0);

    /* A line behind the rectangle, then sloping lines in front. */
    glBegin(GL_LINES);
    glColor3f(1, 0, 0);
    glVertex3f(-.9f, -.75f, .5f);
    glVertex3f(.9f, -.75f, .5f);
    /* Equal depth distinguishes the two supported comparisons. */
    glVertex3f(-.4f, -.6f, 0);
    glVertex3f(.4f, -.6f, 0);
    glColor3f(0, 0, 1);
    glVertex3f(-.9f, -.4f, -.5f);
    glVertex3f(.8f, .7f, -.5f);
    glVertex3f(.1f, .9f, -.5f);
    glVertex3f(-.2f, -.5f, -.5f);
    glEnd();
    glDepthMask(GL_FALSE);
    glColor3f(1, 1, 0);
    glBegin(GL_LINES);
    glVertex3f(.9f, .85f, -.75f);
    glVertex3f(-.9f, .85f, -.75f);
    glEnd();
    glDepthMask(GL_TRUE);
}

static void
compare(Display *d, Window win, FILE *out, int test)
{
    static GLubyte color[H][W][4], stencil[H][W];
    static GLuint depth[H][W], screen[H][W];
    glXSwapBuffers(d, win);
    glFinish();
    XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        exit(1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, color);
    glReadPixels(0, 0, W, H, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, depth);
    glReadPixels(0, 0, W, H, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, stencil);
    if (glGetError() != GL_NO_ERROR)
        exit(1);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            unsigned rgb = XGetPixel(img, x, H-1-y) & 0xffffff;
            screen[y][x] = rgb;
            const GLubyte *c = color[y][x];
            unsigned expected = c[0] * 65536u + c[1] * 256u + c[2];
            unsigned st = x < W/2 ? 0xa7 : 0x53;
            if (test == 2 && x >= W/2)
                st = 0x19;
            if (rgb != expected || stencil[y][x] != st) {
                fprintf(stderr, "packed scene %d (%d,%d) RGB %06x/%06x stencil %02x/%02x\n",
                        test, x, y, rgb, expected, stencil[y][x], st);
                exit(1);
            }
        }
    }
    XDestroyImage(img);
    if (!fwrite(screen, sizeof(screen), 1, out) || !fwrite(color, sizeof(color), 1, out) ||
        !fwrite(depth, sizeof(depth), 1, out) || !fwrite(stencil, sizeof(stencil), 1, out))
        exit(1);
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    int attr[] = { GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 24,
                   GLX_STENCIL_SIZE, 8, None };
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), attr);
    if (!v || v->red_mask != 0xff0000 || v->green_mask != 0xff00 || v->blue_mask != 0xff)
        return 1;
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || glXIsDirect(d, ctx))
        return 1;
    Window root = RootWindow(d, v->screen);
    Colormap map = XCreateColormap(d, root, v->visual, AllocNone);
    XSetWindowAttributes a = { .override_redirect = True, .colormap = map };
    FILE *out = fopen("packed.bin", "wb");
    if (!out)
        return 1;

    /* Each readback can relinquish the private DRI mapping. */
    for (int test = 0; test < 5; ++test) {
        Window win = XCreateWindow(d, root, 83, 91, W, H, 0, v->depth, InputOutput,
                                   v->visual, CWColormap | CWOverrideRedirect, &a);
        XMapRaised(d, win);
        if (!glXMakeCurrent(d, win, ctx))
            return 1;
        GLint bits, st;
        glGetIntegerv(GL_DEPTH_BITS, &bits);
        glGetIntegerv(GL_STENCIL_BITS, &st);
        if (bits != 24 || st != 8)
            return 1;
        glViewport(0, 0, W, H);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(test == 1 ? GL_LESS : GL_LEQUAL);
        glClearStencil(0x53);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        glEnable(GL_STENCIL_TEST);
        glStencilFunc(GL_ALWAYS, 0xa7, 0xff);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        rect(-1, 0, -.5f);
        glDisable(GL_STENCIL_TEST);
        scene();
        if (test == 0) {
            /* Next frame discards geometry but has to keep both stencil values. */
            glXSwapBuffers(d, win);
            scene();
        } else if (test == 2) {
            /* A stencil write must resolve earlier geometry. */
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(GL_ALWAYS, 0x19, 0xff);
            glColor3f(1, 0, 1);
            rect(0, 1, -.9f);
            glDisable(GL_STENCIL_TEST);
        } else if (test == 3) {
            /* Clearing depth alone retains the lines and their colours. */
            glClear(GL_DEPTH_BUFFER_BIT);
        } else if (test == 4) {
            /* Run past the 32,768-triangle budget in the middle of a line.
             * Check the resolved prefix and remaining software pixels. */
            glColor3f(1, 0, 1);
            glBegin(GL_LINES);
            for (int i = 0; i < 160; ++i) {
                float y = i / 128.f - .5f;
                glVertex3f(-.9f, y, -.875f);
                glVertex3f(.9f, y, -.875f);
            }
            glEnd();
        }
        compare(d, win, out, test);
        glXMakeCurrent(d, None, NULL);
        XDestroyWindow(d, win);
    }
    glXDestroyContext(d, ctx);
    XFreeColormap(d, map);
    XFree(v);
    XCloseDisplay(d);
    return fclose(out) != 0;
}
