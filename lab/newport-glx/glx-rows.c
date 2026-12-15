/* Capture logical color, depth and the restored X window across swaps.
 * Use the same indirect client against reference and candidate servers.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <GL/glx.h>
#include <X11/Xutil.h>

enum { W = 193, H = 117 };

static void
triangle(float z, float slope, int gradient)
{
    const float x[3] = {-.96f, .97f, -.26f}, y[3] = {-.87f, -.55f, .95f};
    const float weight[3] = {1, 1.0625f, .9375f};
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 3; ++i) {
        float w = weight[i];
        if (gradient)
            glColor3f(i == 0 ? 1 : .35f, .25f + i*.27f, i == 2 ? .72f : .03f);
        glVertex4f(w*x[i], w*y[i], w*(z + slope*x[i]), w);
    }
    glEnd();
}

static int
capture(FILE *out)
{
    uint8_t rgba[H][W][4];
    uint32_t z[H][W];
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glReadPixels(0, 0, W, H, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, z);
    return glGetError() == GL_NO_ERROR && fwrite(rgba, 1, sizeof(rgba), out) == sizeof(rgba)
        && fwrite(z, 1, sizeof(z), out) == sizeof(z);
}

static int
window(FILE *out, Display *d, Window win, XVisualInfo *v)
{
    XImage *image = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!image) return 0;
    const unsigned long masks[] = {v->red_mask, v->green_mask, v->blue_mask};
    for (unsigned y = 0; y < H; ++y)
        for (unsigned x = 0; x < W; ++x) {
            unsigned long pixel = XGetPixel(image, x, y);
            for (unsigned k = 0; k < 3; ++k)
                putc((pixel & masks[k]) / (masks[k] & -masks[k]), out);
        }
    XDestroyImage(image);
    return !ferror(out);
}

/* Sample texel centers with no filtering. Exercise a first binding, a
 * partial edge tile, rebinding and an update across both tile boundaries. */
static int
textures(void)
{
    GLuint names[2];
    GLubyte data[2][64*64][4], readback[64*64][4];
    const unsigned size[] = {64, 16};
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glGenTextures(2, names);
    for (unsigned step = 0; step < 4; ++step) {
        unsigned id = step == 1, n = size[id];
        GLubyte (*pixels)[4] = data[id];
        glBindTexture(GL_TEXTURE_2D, names[id]);
        if (step < 2) {
            for (unsigned i = 0; i < n*n; ++i) {
                pixels[i][0] = (GLubyte)(i * 13 + id);
                pixels[i][1] = (GLubyte)(i / n * 7);
                pixels[i][2] = (GLubyte)(i % n * 11);
                pixels[i][3] = 255;
            }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, n, n, 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, pixels);
        } else if (step == 3) {
            GLubyte patch[3][5][4];
            memset(patch, 255, sizeof(patch));
            glTexSubImage2D(GL_TEXTURE_2D, 0, 30, 31, 5, 3,
                            GL_RGBA, GL_UNSIGNED_BYTE, patch);
            for (unsigned i = 0; i < 3; ++i)
                memcpy(pixels[(31+i)*n+30], patch[i], sizeof(patch[i]));
        }
        glViewport(0, 0, n, n);
        glBegin(GL_TRIANGLE_STRIP);
        glTexCoord2f(0, 0); glVertex2f(-1, -1);
        glTexCoord2f(1, 0); glVertex2f( 1, -1);
        glTexCoord2f(0, 1); glVertex2f(-1,  1);
        glTexCoord2f(1, 1); glVertex2f( 1,  1);
        glEnd();
        glReadPixels(0, 0, n, n, GL_RGBA, GL_UNSIGNED_BYTE, readback);
        if (glGetError() || memcmp(pixels, readback, n*n*4)) {
            fprintf(stderr, "Texture readback failed at step %u\n", step);
            return 0;
        }
    }
    glDeleteTextures(2, names);
    puts("Texture bind, rebind and subimage readbacks passed");
    return 1;
}

int main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d) return 1;
    int attr[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 32, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), attr);
    if (!v) return 1;
    Window root = RootWindow(d, v->screen);
    XSetWindowAttributes wa = {.override_redirect = True};
    wa.colormap = XCreateColormap(d, root, v->visual, AllocNone);
    Window win = XCreateWindow(d, root, 31, 51, W, H, 0, v->depth, InputOutput,
                               v->visual, CWColormap | CWOverrideRedirect, &wa);
    XMapRaised(d, win);
    XSync(d, False);
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || !glXMakeCurrent(d, win, ctx) || glXIsDirect(d, ctx)) return 1;
    FILE *out = fopen("rows.bin", "wb");
    if (!out) return 1;

    glViewport(0, 0, W, H);
    glDisable(GL_DITHER);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(.03125f, .09f, .16f, 1);
    /* Leave both attachments private until the first GL read. Exercise
     * a repeated swap, a draw without a clear, loss of display ownership
     * through XGetImage and independent clears of the retained pair. */
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3ub(71, 121, 190);
    triangle(.28f, .04f, 0);
    for (int i = 0; i < 2; ++i) {
        glXSwapBuffers(d, win);
        if (!window(out, d, win, v)) return 1;
    }
    triangle(.2f, .31f, 1);
    glXSwapBuffers(d, win);
    if (!window(out, d, win, v)) return 1;
    glClear(GL_DEPTH_BUFFER_BIT);
    glXSwapBuffers(d, win);
    if (!window(out, d, win, v)) return 1;
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3ub(193, 95, 37);
    triangle(.13f, .26f, 0);
    glXSwapBuffers(d, win);
    glClear(GL_COLOR_BUFFER_BIT);
    glColor3ub(25, 72, 196);
    triangle(.18f, -.3f, 0);
    glXSwapBuffers(d, win);
    if (!window(out, d, win, v) || !capture(out)) return 1;
    for (int phase = 0; phase < 12; ++phase) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glColor3ub(198, 83, 91);
        glEnable(GL_SCISSOR_TEST);
        for (int i = 0; i < W; i += 13) {
            glScissor(i, 3, 5, H-8);
            triangle(-.5f, .03f, 0);
        }
        glDisable(GL_SCISSOR_TEST);
        if (phase == 8) {
            /* Leave gaps in the final image for the 32-bit visibility masks. */
            glXSwapBuffers(d, win);
            if (!window(out, d, win, v) || !capture(out)) return 1;
            continue;
        }
        if (phase == 9) {
            /* Resolve a pending color image before discarding its depth. */
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        if (phase == 10) {
            /* Keep depth from the stripes, discard their pending color. */
            glClear(GL_COLOR_BUFFER_BIT);
        }
        if (phase == 11) {
            /* Polygon stipple rejects fragments before the depth test. */
            GLubyte pattern[128];
            for (int i = 0; i < 128; ++i)
                pattern[i] = i & 4 ? 0x55 : 0xaa;
            glPolygonStipple(pattern);
            glEnable(GL_POLYGON_STIPPLE);
            glColor3ub(79, 212, 34);
            triangle(-.82f, .07f, 0);
            glDisable(GL_POLYGON_STIPPLE);
        }
        glColor3ub(158, 111, 32);
        triangle(.1f, -.27f, phase & 1);
        glColor3ub(153, 212, 35);
        triangle(.1f, .27f, 0);
        if (phase & 2) {
            glEnable(GL_LIGHTING);
            glEnable(GL_LIGHT0);
            glEnable(GL_NORMALIZE);
            glNormal3f(.125f, .25f, 1);
            triangle(-.22f, 0, 0);
            glDisable(GL_LIGHTING);
        }
        if (phase & 4) {
            glColorMask(GL_FALSE, GL_TRUE, GL_TRUE, GL_TRUE);
            glColor3ub(5, 147, 161);
            triangle(-.31f, -.38f, 0);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        }
        if (phase == 0 && !capture(out)) return 1;
        glXSwapBuffers(d, win);
        /* Z survives a color swap. Mix in an ordinary depth test before
         * reading it, then draw again without a depth clear. */
        if (phase & 1) {
            glDepthFunc(GL_LESS);
            glColor3ub(9, 20, 200);
            triangle(-.25f, .31f, 0);
            glDepthFunc(GL_LEQUAL);
        }
        if (!capture(out) || !window(out, d, win, v)) return 1;
        glColor3ub(200, 201, 202);
        triangle(-.47f, 0, 0);
        if (!capture(out)) return 1;
    }
    if (!textures()) return 1;
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XDestroyWindow(d, win);
    XCloseDisplay(d);
    return fclose(out) == 0 ? 0 : 1;
}
