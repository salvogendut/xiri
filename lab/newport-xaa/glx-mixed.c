/* Capture Mesa's color and depth readback for mixed fixed-function drawing. */
#include <stdio.h>
#include <stdlib.h>
#include <GL/glx.h>
#include <X11/Xutil.h>

enum { W = 157, H = 119 };

static void
triangle(float z)
{
    glBegin(GL_TRIANGLES);
    glVertex3f(-0.88f, -0.75f, z);
    glVertex3f(0.94f, -0.6f, z);
    glVertex3f(-0.07f, 0.9f, z);
    glEnd();
}

static int
save(const char *file, const void *buf, size_t size)
{
    FILE *f = fopen(file, "wb");
    if (!f)
        return 0;
    int ok = fwrite(buf, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

/* Both Newport's native red-low visual and the older red-high visual
 * use eight bits per channel. Compare logical RGB rather than X pixel words. */
static unsigned char
component(unsigned long pixel, unsigned long mask)
{
    return (pixel & mask) / (mask & -mask);
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    int attrs[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), attrs);
    if (!v)
        return 1;
    Window root = RootWindow(d, v->screen);
    XSetWindowAttributes a = {.override_redirect = True};
    a.colormap = XCreateColormap(d, root, v->visual, AllocNone);
    Window win = XCreateWindow(d, root, 3, 5, W, H, 0, v->depth, InputOutput,
        v->visual, CWColormap | CWOverrideRedirect, &a);
    XMapRaised(d, win);
    XSync(d, False);
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || !glXMakeCurrent(d, win, ctx) || glXIsDirect(d, ctx))
        return 1;

    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0.05f, 0.12f, 0.42f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3ub(157, 108, 29);
    triangle(0.1f);
    glColor3ub(0, 255, 0);
    triangle(0.5f);  /* rejected */
    glEnable(GL_SCISSOR_TEST);
    glScissor(13, 11, 99, 32);
    glColor3ub(132, 45, 205);
    triangle(0.1f);  /* equal depth passes */
    glDisable(GL_SCISSOR_TEST);

    /* A lit constant face and a smooth perspective-correct gradient. */
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glNormal3f(0, 0, 1);
    glPushMatrix();
    glTranslatef(0.58f, -0.22f, -0.4f);
    glScalef(0.42f, 0.34f, 1);
    triangle(0);
    glPopMatrix();
    glDisable(GL_LIGHTING);
    glBegin(GL_TRIANGLES);
    glColor3ub(255, 20, 12); glVertex4f(-0.95f, 0.32f, -0.4f, 1);
    glColor3ub(32, 255, 1); glVertex4f(0.02f, 0.38f, -0.2f, 0.5f);
    glColor3ub(4, 17, 255); glVertex4f(-0.26f, -0.2f, -0.4f, 1);
    glEnd();

    /* Cover a stale input cache or wrongly bypassed texture shader. */
    GLubyte texture[] = {255, 0, 23, 255, 0, 255, 44, 255};
    glEnable(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, texture);
    glColor3ub(255, 255, 255);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(-0.9f, -0.97f, -0.8f);
    glTexCoord2f(1, 0); glVertex3f(0.9f, -0.97f, -0.8f);
    glTexCoord2f(1, 1); glVertex3f(0.9f, -0.8f, -0.8f);
    glTexCoord2f(0, 1); glVertex3f(-0.9f, -0.8f, -0.8f);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    static GLubyte rgba[H][W][4];
    static GLuint depth[H][W];
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glReadPixels(0, 0, W, H, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, depth);
    int ok = save("back.rgba", rgba, sizeof(rgba)) && save("back.z", depth, sizeof(depth));
    glXSwapBuffers(d, win);
    glFinish();
    XImage *image = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!image)
        return 1;
    static unsigned char pixels[H][W][3];
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            unsigned long pixel = XGetPixel(image, x, y);
            pixels[y][x][0] = component(pixel, v->red_mask);
            pixels[y][x][1] = component(pixel, v->green_mask);
            pixels[y][x][2] = component(pixel, v->blue_mask);
        }
    }
    ok = ok && save("screen.rgb", pixels, sizeof(pixels)) && glGetError() == GL_NO_ERROR;
    XDestroyImage(image);
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XDestroyWindow(d, win);
    XFreeColormap(d, a.colormap);
    XFree(v);
    XCloseDisplay(d);
    return !ok;
}
