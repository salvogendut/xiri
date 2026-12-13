/* One indirect GLX client and an independent X client covering its center. */
#include <GL/glx.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { W = 256, H = 96, X = 100, Y = 120 };
static GLubyte card[H][W][4], back[H][W][4];

int
main(int argc, char **argv)
{
    Bool triangles = argc == 2 && !strcmp(argv[1], "--triangles");
    Bool perspective = argc == 2 && !strcmp(argv[1], "--perspective");
    if (argc != 1 && !triangles && !perspective)
        return 2;
    Display *d = XOpenDisplay(NULL), *other = XOpenDisplay(NULL);
    if (!d || !other)
        return 1;
    int a[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_RED_SIZE, 8,
        GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE, 8, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), a);
    if (!v)
        return 1;
    Window root = RootWindow(d, v->screen);
    XSetWindowAttributes attr = {.override_redirect = True,
        .colormap = XCreateColormap(d, root, v->visual, AllocNone)};
    Window win = XCreateWindow(d, root, X, Y, W, H, 0, v->depth, InputOutput,
        v->visual, CWOverrideRedirect | CWColormap, &attr);
    XMapRaised(d, win);
    XSync(d, False);

    XColor color, exact;
    if (!XAllocNamedColor(other, DefaultColormap(other, v->screen),
        "#0000ff", &color, &exact))
        return 1;
    attr.background_pixel = color.pixel;
    Window cover = XCreateWindow(other, root, X + 80, Y + 20, 72, 48, 0,
        CopyFromParent, InputOutput, CopyFromParent,
        CWOverrideRedirect | CWBackPixel, &attr);
    XMapRaised(other, cover);
    XSync(other, False);
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || !glXMakeCurrent(d, win, ctx) || glXIsDirect(d, ctx))
        return 1;
    glDisable(GL_DITHER);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            /* Left W is 1, right W is 4. At a pixel center t, the red
             * weight is (t/4) / (1-t+t/4). Use an integer reference. */
            unsigned t = 2*x + 1, denom = 8*W - 3*t;
            unsigned red = perspective ? (255*t + denom/2) / denom : (unsigned)x;
            card[y][x][0] = red;
            card[y][x][1] = 255 - red;
            card[y][x][2] = 51;
            card[y][x][3] = 255;
        }
    glDrawBuffer(GL_BACK);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClearDepth(1.0);
    glClearColor(1, 0, 1, 1);
    glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    glScissor(32, 16, 24, 32);
    glClearDepth(0.25);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    if (triangles || perspective) {
        GLfloat w = perspective ? 4.0f : 1.0f;
        glBegin(GL_TRIANGLE_STRIP);
        glColor3ub(0, 255, 51);
        glVertex2f(-1, -1);
        glVertex2f(-1, 1);
        glColor3ub(255, 0, 51);
        glVertex4f(w, -w, 0, w);
        glVertex4f(w, w, 0, w);
        glEnd();
    } else {
        glRasterPos3f(-1, -1, 0);
        glDrawPixels(W, H, GL_RGBA, GL_UNSIGNED_BYTE, card);
    }
    for (int y = 16; y < 48; y++)
        for (int x = 32; x < 56; x++) {
            card[y][x][0] = card[y][x][2] = 255;
            card[y][x][1] = 0;
        }
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, back);
    if (glGetError() != GL_NO_ERROR || memcmp(back, card, sizeof(card))) {
        fprintf(stderr, "GL back-buffer readback failed\n");
        return 1;
    }
    puts("GLX card: before swap");
    fflush(stdout);
    sleep(3);
    glXSwapBuffers(d, win);
    XSync(d, False);
    XImage *img = XGetImage(d, root, X, Y, W, H, AllPlanes, ZPixmap);
    if (!img)
        return 1;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const GLubyte *rgb = card[H-1-y][x];
            unsigned long pixel = x >= 80 && x < 152 && y >= 20 && y < 68 ?
                color.pixel : (v->red_mask / 255 * rgb[0]) |
                (v->green_mask / 255 * rgb[1]) | (v->blue_mask / 255 * rgb[2]);
            if (XGetPixel(img, x, y) != pixel) {
                fprintf(stderr, "restored screen mismatch at %d,%d\n", x, y);
                return 1;
            }
        }
    XDestroyImage(img);
    puts("GLX card: after swap");
    fflush(stdout);
    sleep(3);
    printf("GL back buffer and restored RGB888 window passed, visual %#lx\n",
        v->visualid);
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XFree(v);
    XCloseDisplay(other);
    XCloseDisplay(d);
    return 0;
}
