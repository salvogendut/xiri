/* Compare indirect GLX color interpolation and coverage with stock Mesa. */
#include <stdio.h>
#include <stdlib.h>
#include <GL/glx.h>
#include <X11/Xutil.h>

enum { SIZE = 64 };
static GLubyte rgba[SIZE][SIZE][4];

static void
triangle(void)
{
    /* Screen-space vertices (0,0), (64,0), (0,64), with different W. */
    glBegin(GL_TRIANGLES);
    glColor4f(1, 0, 0, 1);    glVertex4f(-0.5f, -0.5f, 0, 0.5f);
    glColor4f(0, 1, 0, 0.5f); glVertex4f(1, -1, 0, 1);
    glColor4f(0, 0, 1, 0.25f); glVertex4f(-2, 2, 0, 2);
    glEnd();
}

static int
capture(FILE *f)
{
    static GLuint depth[SIZE][SIZE];
    glReadPixels(0, 0, SIZE, SIZE, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glReadPixels(0, 0, SIZE, SIZE, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, depth);
    return glGetError() == GL_NO_ERROR &&
        fwrite(rgba, 1, sizeof(rgba), f) == sizeof(rgba) &&
        fwrite(depth, 1, sizeof(depth), f) == sizeof(depth);
}

static int
gradient(int x, int y)
{
    float b = (x + 0.5f) / SIZE, c = (y + 0.5f) / SIZE;
    float weights[] = {2 * (1 - b - c), b, c / 2};
    float sum = weights[0] + weights[1] + weights[2];
    for (int i = 0; i < 3; i++) {
        int expected = (int)(255 * weights[i] / sum + 0.5f);
        if (abs(rgba[y][x][i] - expected) > 3) {
            fprintf(stderr, "(%d,%d) channel %d: got %u, expected %d\n",
                x, y, i, (unsigned)rgba[y][x][i], expected);
            return 0;
        }
    }
    return 1;
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    int attrs[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8,
        GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), attrs);
    if (!v)
        return 1;
    Window root = RootWindow(d, v->screen);
    XSetWindowAttributes a = {.override_redirect = True};
    a.colormap = XCreateColormap(d, root, v->visual, AllocNone);
    Window win = XCreateWindow(d, root, 0, 0, SIZE, SIZE, 0, v->depth,
        InputOutput, v->visual, CWColormap | CWOverrideRedirect, &a);
    XMapRaised(d, win);
    XSync(d, False);
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || !glXMakeCurrent(d, win, ctx) || glXIsDirect(d, ctx))
        return 1;

    FILE *f = fopen("color-scenes.bin", "wb");
    if (!f)
        return 1;
    glViewport(0, 0, SIZE, SIZE);
    glReadBuffer(GL_BACK);
    glDisable(GL_DITHER);
    glEnable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glShadeModel(GL_SMOOTH);
    triangle();
    int ok = capture(f) && gradient(19, 17) && gradient(48, 4) && gradient(2, 56);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glShadeModel(GL_FLAT);
    triangle();
    ok = capture(f) && rgba[17][19][0] == 0 && rgba[17][19][1] == 0 &&
        rgba[17][19][2] == 255 && ok;

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_SCISSOR_TEST);
    glScissor(19, 17, 1, 1);
    triangle();
    ok = capture(f) && gradient(19, 17) && ok;
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
            if ((x != 19 || y != 17) &&
                (rgba[y][x][0] || rgba[y][x][1] || rgba[y][x][2]))
                ok = 0;

    ok = fclose(f) == 0 && ok;
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XDestroyWindow(d, win);
    XFreeColormap(d, a.colormap);
    XFree(v);
    XCloseDisplay(d);
    return !ok;
}
