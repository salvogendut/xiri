/* Exercise Z32 comparison, quantization and state changes on an indirect visual. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <GL/glx.h>
#include <X11/Xutil.h>

enum { WIDTH = 11, HEIGHT = 7 };

static void
rectangle(float depth, int red)
{
    glDepthRange(depth, depth);
    glColor3ub(red, 0, 0);
    glRectf(-1, -1, 1, 1);
}

static int
capture(FILE *out, float depth, unsigned char center_red)
{
    unsigned char rgba[HEIGHT][WIDTH][4];
    uint32_t z[HEIGHT][WIDTH];
    glReadPixels(0, 0, WIDTH, HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glReadPixels(0, 0, WIDTH, HEIGHT, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, z);
    GLenum error = glGetError();
    unsigned char actual = rgba[HEIGHT / 2][WIDTH / 2][0];
    if (error != GL_NO_ERROR || actual != center_red) {
        fprintf(stderr, "depth %.9g, expected red %u, read %u, GL error %#x\n",
                depth, center_red, actual, error);
        return 0;
    }
    return fwrite(rgba, sizeof(rgba), 1, out) == 1 && fwrite(z, sizeof(z), 1, out) == 1;
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8, GLX_DEPTH_SIZE, 32, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), attr);
    if (!v) {
        fputs("No double-buffered RGBA visual with a 32-bit depth buffer\n", stderr);
        return 1;
    }
    Window root = RootWindow(d, v->screen);
    XSetWindowAttributes wa = {.override_redirect = True};
    wa.colormap = XCreateColormap(d, root, v->visual, AllocNone);
    Window win = XCreateWindow(d, root, 40, 40, WIDTH, HEIGHT, 0, v->depth, InputOutput,
                               v->visual, CWColormap | CWOverrideRedirect, &wa);
    XMapRaised(d, win);
    XSync(d, False);
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || !glXMakeCurrent(d, win, ctx) || glXIsDirect(d, ctx))
        return 1;
    GLint bits;
    glGetIntegerv(GL_DEPTH_BITS, &bits);
    if (bits != 32)
        return 1;
    FILE *out = fopen("z32-scenes.bin", "wb");
    if (!out)
        return 1;
    glViewport(0, 0, WIDTH, HEIGHT);
    glReadBuffer(GL_BACK);
    glDisable(GL_DITHER);
    glEnable(GL_DEPTH_TEST);
    /* Include zero, one, sub-quantum depths and both adjacent floats at 2^-9. */
    const float depths[] = {0, 0x1p-34f, 0x1p-32f, 0x1.fffffep-10f,
                            0x1p-9f, 0x1.000002p-9f, .25f, .75f, 1};
    for (size_t i = 0; i < sizeof(depths) / sizeof(*depths); ++i) {
        float z = depths[i];
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDepthFunc(GL_LEQUAL);
        rectangle(z, 40);
        glEnable(GL_SCISSOR_TEST);
        glScissor(3, 1, 5, 5);
        rectangle(z, 80);  /* equal depth passes, including partial quads */
        glDisable(GL_SCISSOR_TEST);
        if (!capture(out, z, 80))
            return 1;
        glDepthFunc(GL_LESS);
        rectangle(z, 120); /* equal depth fails */
        if (!capture(out, z, 80))
            return 1;
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        rectangle(0, 160);
        if (!capture(out, z, 160))
            return 1;
        glDepthMask(GL_TRUE);
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_NEVER, 0);
        rectangle(0, 200);
        glDisable(GL_ALPHA_TEST);
        if (!capture(out, z, 160))
            return 1;
    }
    int ok = fclose(out) == 0;
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XDestroyWindow(d, win);
    XFreeColormap(d, wa.colormap);
    XFree(v);
    XCloseDisplay(d);
    return !ok;
}
