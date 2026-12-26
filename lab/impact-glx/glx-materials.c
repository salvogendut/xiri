/* Indirect GLX. Check the visible window and the deferred Mesa image separately. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <GL/glx.h>
#include <X11/Xutil.h>

enum { W = 256, H = 192 };

static GLXContext
new_context(Display *d, XVisualInfo *v, GLXContext old)
{
    if (old) {
        if (!glXMakeCurrent(d, None, NULL))
            exit(1);
        glXDestroyContext(d, old);
    }
    GLXContext ctx = glXCreateContext(d, v, NULL, False);
    if (!ctx || glXIsDirect(d, ctx))
        exit(1);
    return ctx;
}

/* Mapping the back buffer to read pixels gives up private storage on
 * that drawable. Use a fresh window so each case can submit work. */
static Window
drawable(Display *d, XVisualInfo *v, GLXContext ctx, Colormap map, Window old)
{
    XSetWindowAttributes a = {.override_redirect = True, .colormap = map};
    Window win = XCreateWindow(d, RootWindow(d, v->screen), 83, 91, W, H, 0,
        v->depth, InputOutput, v->visual, CWColormap | CWOverrideRedirect, &a);
    XMapRaised(d, win);
    if (!glXMakeCurrent(d, win, ctx))
        exit(1);
    if (old)
        XDestroyWindow(d, old);
    XSync(d, False);
    return win;
}

static void
quad(float x0, float x1, float z)
{
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex3f(x0, -1, z);
    glTexCoord2f(1, 0); glVertex3f(x1, -1, z);
    glTexCoord2f(1, 1); glVertex3f(x1, 1, z);
    glTexCoord2f(0, 1); glVertex3f(x0, 1, z);
    glEnd();
}

static void
texture(GLuint id, int filter, int w, int h, const GLubyte *image)
{
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, image);
}

static void
sample(XImage *img, int x, int y, int r, int g, int b)
{
    unsigned long p = XGetPixel(img, x, H-1-y);
    int red = (p >> 16) & 255, green = (p >> 8) & 255, blue = p & 255;
    if (abs(red-r) > 2 || abs(green-g) > 2 || abs(blue-b) > 2) {
        fprintf(stderr, "material (%d,%d) = %d,%d,%d expected %d,%d,%d\n",
            x, y, red, green, blue, r, g, b);
        exit(1);
    }
}

static void
readback(FILE *out)
{
    static GLubyte color[H][W][4];
    static GLuint depth[H][W];
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, color);
    glReadPixels(0, 0, W, H, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, depth);
    if (glGetError() != GL_NO_ERROR || !fwrite(color, sizeof(color), 1, out) ||
        !fwrite(depth, sizeof(depth), 1, out))
        exit(1);
}

/* A wide RGB4 image, a non-nibble luminance, an alpha overlay, then
 * rebinding the first image behind the second one. Retain the same
 * depth buffer and primitive order across all four texture binds. */
static void
large_scene(Display *d, Window win, FILE *out)
{
    static GLubyte slab[128][1024][3];
    GLubyte gray[4][4], blue[4][4][4];
    GLuint ids[3];
    glGenTextures(3, ids);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 1024; ++x) {
            slab[y][x][0] = x < 512 ? 153 : 34;
            slab[y][x][1] = x < 512 ? 85 : 221;
            slab[y][x][2] = x < 512 ? 238 : 68;
        }
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            gray[y][x] = 125;
            blue[y][x][0] = blue[y][x][1] = 0;
            blue[y][x][2] = 255;
            blue[y][x][3] = 128;
        }
    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindTexture(GL_TEXTURE_2D, ids[0]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB4, 1024, 128, 0, GL_RGB, GL_UNSIGNED_BYTE, slab);
    quad(-1, 0, 0);
    glBindTexture(GL_TEXTURE_2D, ids[1]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 4, 4, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, gray);
    quad(0, 1, .25f);
    texture(ids[2], GL_NEAREST, 4, 4, &blue[0][0][0]);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    quad(0, .5f, -.5f);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glBindTexture(GL_TEXTURE_2D, ids[0]);
    quad(.5f, 1, .75f);
    glXSwapBuffers(d, win);
    glFinish();
    XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        exit(1);
    sample(img, 24, 80, 153, 85, 238);
    sample(img, 91, 80, 34, 221, 68);
    sample(img, 150, 80, 62, 62, 190);
    sample(img, 208, 80, 125, 125, 125);
    XDestroyImage(img);
    glDeleteTextures(3, ids);
    readback(out);
}

/* A complete first 4095-vertex block, clipping in the second, then a
 * visible tail. Replaying a prefix would apply its alpha twice. */
static void
triangle_list(FILE *out)
{
    const GLfloat rgba[] = { .9f, .5f, .25f, .5f };
    const GLfloat plain[] = { .8f, .8f, .8f, 1 };
    GLuint list = glGenLists(1);
    if (!list)
        exit(1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthFunc(GL_LEQUAL);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, rgba);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glNewList(list, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 2731; ++i) {
        GLfloat x = (i%64 - 32)/32.f, y = (i/64 - 24)/24.f;
        if (i == 1397)
            x = .99f;
        glNormal3f(.125f, .25f, 1);
        glVertex3f(x, y, 0);
        glVertex3f(x + .03f, y, 0);
        glVertex3f(x, y + .04f, 0);
    }
    glEnd();
    glEndList();
    glCallList(list);
    glDeleteLists(list, 1);
    readback(out);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, plain);
    glDisable(GL_BLEND);
    glDepthFunc(GL_LESS);
}

/* Exercise one directional and one positional light in the same context.
 * Alternate winding, texture generation, material and light position.
 * Attenuation in the last case requires the regular interpreter. */
static void
lighting(FILE *out)
{
    static const GLfloat white[] = {1, 1, 1, 1}, back[] = {.7f, .4f, .2f, .5f};
    static const GLfloat diffuse[] = {.25f, .6f, .45f, 1};
    static const GLubyte data[] = {
        255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255
    };
    GLuint id;
    glGenTextures(1, &id);
    texture(id, GL_NEAREST, 2, 2, data);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, diffuse);
    glLightfv(GL_LIGHT1, GL_SPECULAR, white);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, diffuse);
    glMaterialfv(GL_BACK, GL_DIFFUSE, back);
    glMaterialf(GL_BACK, GL_SHININESS, 13);
    glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
    glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, W, H);
    for (int i = 0; i < 7; ++i) {
        const GLfloat pos[] = {i/8.f, .25f, 1.5f, 1};
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glLightfv(GL_LIGHT1, GL_POSITION, pos);
        glRotatef(11, 0, 1, 0);
        glTranslatef(0, 0, -.2f);
        glMaterialf(GL_FRONT, GL_SHININESS, i+2);
        glMatrixMode(GL_TEXTURE);
        glLoadIdentity();
        if (i == 2 || i == 4)
            glTranslatef(.25f, 0, 0);
        if (i == 1)
            glEnable(GL_TEXTURE_2D);
        if (i == 3) {
            glEnable(GL_TEXTURE_GEN_S);
            glEnable(GL_TEXTURE_GEN_T);
        }
        if (i == 5) {
            glDisable(GL_TEXTURE_2D);
            glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
        }
        if (i == 6)
            glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, .25f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glBegin(GL_TRIANGLES);
        for (int j = 0; j < 2; ++j) {
            glNormal3f(.2f, .15f, j ? -1 : 1);
            if (i == 1 || i == 2)
                glTexCoord2f(0, 0);
            glVertex3f(0, -.8f, .25f);
            if (i == 1 || i == 2)
                glTexCoord2f(1, 0);
            glVertex3f(j ? -.8f : .8f, -.8f, -.25f);
            if (i == 1 || i == 2)
                glTexCoord2f(1, 1);
            glVertex3f(0, .8f, 0);
        }
        glEnd();
        readback(out);
        if (i == 0)
            triangle_list(out);
    }
    glDeleteTextures(1, &id);
}

/* A compiled list keeps adjacent polygons together. Exercise both windings,
 * nonzero starts, an intervening primitive, clipping and list boundaries.
 * The last two calls depend on the provoking vertex or the exterior edges. */
static void
polygons(FILE *out)
{
    const GLfloat back[] = { .3f, .8f, .4f, 1 };
    const GLfloat xy[][2] = {
        { -1, -1 }, { 1, -1 }, { 1, .5f }, { .5f, 1 }, { -1, 1 }
    };
    GLuint list = glGenLists(1);
    if (!list)
        exit(1);
    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    glMaterialfv(GL_BACK, GL_DIFFUSE, back);
    glNewList(list, GL_COMPILE);
    for (int i = 0; i < 17*13; ++i) {
        int n = i == 7 ? 3 : 3 + i % 3;
        glBegin(i == 7 ? GL_TRIANGLES : GL_POLYGON);
        for (int j = 0; j < n; ++j) {
            int k = i & 1 ? n-1-j : j;
            GLfloat z = (i & 1 ? -1.f : 1.f) * (.5f + j/10.f);
            glNormal3f(.25f, .25f, z);
            glVertex3f((i%17 - 8 + .44f * xy[k][0])/8.f,
                       (i/17 - 6 + .44f * xy[k][1])/6.f, j/8.f);
        }
        glEnd();
    }
    glEndList();
    for (int pass = 0; pass < 3; ++pass) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glShadeModel(pass == 1 ? GL_FLAT : GL_SMOOTH);
        glPolygonMode(GL_FRONT_AND_BACK, pass == 2 ? GL_LINE : GL_FILL);
        glCallList(list);
        readback(out);
    }
    glDeleteLists(list, 1);
}

/* Cross both GLX request boundaries and Mesa buffer wraps, then consume
 * the current attributes with no intervening normal or texcoord. Compare
 * colour and depth with the stock server, including a display-list replay. */
static void
stream_scene(FILE *out)
{
    const GLubyte pixels[] = {
        255, 0, 0, 255, 0, 255, 0, 255,
        0, 0, 255, 255, 255, 255, 255, 255
    };
    GLuint id, list = glGenLists(1);
    if (!list)
        exit(1);
    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glGenTextures(1, &id);
    texture(id, GL_NEAREST, 2, 2, pixels);
    glEnable(GL_TEXTURE_2D);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    for (int pass = 0; pass < 2; ++pass) {
        if (pass)
            glNewList(list, GL_COMPILE);
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= 1024; ++i) {
            for (int j = 0; j < 2; ++j) {
                GLfloat s = i / 1024.f, t = j * .75f;
                GLfloat n = (i & 32) ? .5f : 1.f;
                if (i & 64) {
                    glNormal3f(0, 0, n);
                    glTexCoord2f(s, t);
                } else {
                    glTexCoord2f(s, t);
                    glNormal3f(0, 0, n);
                }
                glVertex3f(2 * s - 1, pass + j * .75f - 1, .5f * s);
            }
        }
        glEnd();
        if (pass) {
            glEndList();
            glCallList(list);
        }
        GLfloat normal[3], uv[4];
        glGetFloatv(GL_CURRENT_NORMAL, normal);
        glGetFloatv(GL_CURRENT_TEXTURE_COORDS, uv);
        if (normal[0] || normal[1] || normal[2] != 1 ||
            uv[0] != 1 || uv[1] != .75f || uv[2] || uv[3] != 1)
            exit(1);
        glBegin(GL_TRIANGLES);
        glVertex3f(-.5f, pass - .25f, 0);
        glVertex3f(.5f, pass - .25f, 0);
        glVertex3f(0, pass, 0);
        glEnd();
    }
    readback(out);
    glDeleteLists(list, 1);
    glDeleteTextures(1, &id);
}

/* Compare colour and depth with the stock server before any swap. The
 * first lists alternate windings and include a folded quad whose two
 * triangles need different colours. The last column crosses the clip
 * boundary. Blending makes replaying an already emitted prefix visible. */
static void
faces(FILE *out)
{
    const GLfloat light[] = { .3f, .9f, .5f, 1 }, pos[] = { .1f, 0, 1.5f, 1 };
    const GLfloat front[] = { .9f, .35f, .1f, .6f }, back[] = { .1f, .5f, .9f, .4f };
    const GLfloat xy[4][2] = { {0, 0}, {1, 0}, {1, 1}, {0, 1} };
    GLuint list = glGenLists(3);
    if (!list)
        exit(1);
    glViewport(0, 0, W, H);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_NORMALIZE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glLightfv(GL_LIGHT1, GL_POSITION, pos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, light);
    glLightfv(GL_LIGHT1, GL_SPECULAR, light);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, front);
    glMaterialfv(GL_BACK, GL_DIFFUSE, back);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, light);
    glMaterialf(GL_FRONT, GL_SHININESS, 7);
    glMaterialf(GL_BACK, GL_SHININESS, 13);
    for (int shape = 0; shape < 3; ++shape) {
        glNewList(list + shape, GL_COMPILE);
        if (shape != 2)
            glBegin(shape ? GL_QUADS : GL_TRIANGLES);
        for (int i = 0; i < 288; ++i) {
            if (shape == 2)
                glBegin(GL_POLYGON);
            int n = shape ? 4 : 3;
            for (int j = 0; j < n; ++j) {
                int k = i & 1 ? n-1-j : j;
                if (shape == 1 && i % 11 == 0 && k >= 2)
                    k = 5-k;
                GLfloat x = (i%24 + xy[k][0] - 12) / 12.f;
                GLfloat y = (i/24 + xy[k][1] - 6) / 6.f;
                if (shape && i == 263 && xy[k][0])
                    x = 1.2f;
                glNormal3f(.125f, j * .125f, i & 1 ? -1 : 1);
                glVertex3f(x, y, .125f * j);
            }
            if (shape == 2)
                glEnd();
        }
        if (shape != 2)
            glEnd();
        glEndList();
        glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, shape != 0);
        if (shape)
            glDisable(GL_CULL_FACE);
        else
            glEnable(GL_CULL_FACE);
        for (int turn = 0; turn < 2; ++turn) {
            glFrontFace(turn && shape ? GL_CW : GL_CCW);
            glCullFace(turn ? GL_FRONT : GL_BACK);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glCallList(list + shape);
            readback(out);
        }
    }
    glDeleteLists(list, 3);
}

/* Adjacent strips share vertices along a seam but use different texture
 * coordinates. Include short and odd runs, a change of state, a buffer
 * wrap, opposite winding and an out-of-view endpoint. */
static void
strips(FILE *out, Display *d, XVisualInfo *v, GLXContext ctx, Window *win,
       Colormap map)
{
    const GLubyte data[] = {
        255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255
    };
    const GLfloat light[] = { .4f, .6f, .8f, 1 };
    const GLfloat direction[] = { -.4f, .2f, .8f, 0 };
    GLuint list = glGenLists(1);
    if (!list)
        exit(1);
    GLuint id;
    glGenTextures(1, &id);
    texture(id, GL_NEAREST, 2, 2, data);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_NORMALIZE);
    glLightfv(GL_LIGHT1, GL_POSITION, direction);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, light);
    glLightfv(GL_LIGHT1, GL_SPECULAR, light);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, light);
    glMaterialf(GL_FRONT, GL_SHININESS, 7);
    /* A non-rigid transform requires the normal matrix. */
    glScalef(.95f, .95f, .8f);
    glViewport(0, 0, W, H);
    for (int pass = 0; pass < 6; ++pass) {
        if (pass)
            *win = drawable(d, v, ctx, map, *win);
        glShadeModel(pass == 2 ? GL_FLAT : GL_SMOOTH);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        /* Repeat with live GLX commands. An excessive texture coordinate
         * forces a mid-group fallback. A three-vertex strip takes the
         * ordinary VBO primitive conversion path. */
        const int live = pass >= 3;
        if (!live)
            glNewList(list, GL_COMPILE);
        for (int i = 0; i < 84; ++i) {
            glBegin(GL_TRIANGLE_STRIP);
            int count = pass == 5 && i == 16 ? 3 : 26 - (i & 1);
            for (int j = 0; j < count; ++j) {
                const int side = (j & 1) ^ ((i >> 2) & 1);
                GLfloat x = (j/2 - 6) / 6.f;
                if (pass == 1 && i == 38 && j == 25)
                    x = 1.25f;
                glNormal3f(.6f, 0, j % 4 < 2 ? .8f : .6f);
                GLfloat u = pass == 4 && i == 22 && j == 17 ?
                            65537.f : (j/2) / 8.f;
                glTexCoord2f(u, side * .75f);
                glVertex3f(x, (i + side - 42) / 42.f, 0);
            }
            glEnd();
        }
        if (!live) {
            glEndList();
            glCallList(list);
        }
        readback(out);
    }
    /* Repeated positions on adjacent quads have the same normal except
     * across a crease. Each face has its own texture coordinates. Force
     * a rejection on the second triangle partway through pass 2. In a
     * display list, collapse just the first or the second half of a quad.
     * In particular, the first quad has no preceding triangle to reuse. */
    const GLfloat pos[] = { .1f, 0, 1.5f, 1 };
    const GLfloat xy[4][2] = { {0, 0}, {1, 0}, {1, 1}, {0, 1} };
    for (int pass = 0; pass < 4; ++pass) {
        *win = drawable(d, v, ctx, map, *win);
        if (pass)
            glLightfv(GL_LIGHT1, GL_POSITION, pos);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (pass == 3)
            glNewList(list, GL_COMPILE);
        glBegin(GL_QUADS);
        for (int i = 0; i < 192; ++i) {
            for (int j = 0; j < 4; ++j) {
                GLfloat x = xy[j][0], y = xy[j][1];
                glTexCoord2f(pass == 2 && i == 79 && j == 2 ? 65537.f : x, y);
                glNormal3f(.6f, 0, i & 4 ? .8f : .4f);
                if (pass == 3 && ((i % 7 == 0 && j == 1) || (i % 7 == 1 && j == 2)))
                    x = 0;
                glVertex3f((i%16 + x - 8) / 8.f, (i/16 + y - 6) / 6.f, 0);
            }
        }
        glEnd();
        if (pass == 3) {
            glEndList();
            glCallList(list);
            readback(out);
            /* The same list must pick up a new filter on the next draw. */
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glCallList(list);
        }
        readback(out);
    }
    glDeleteLists(list, 1);
    glDeleteTextures(1, &id);
}

/* More than one lighting batch. Exercise both windings on quads
 * and use a non-axis-aligned normal for the highlights. */
static GLuint
object_list(GLboolean both)
{
    GLuint id = glGenLists(1);
    if (!id)
        exit(1);
    glNewList(id, GL_COMPILE);
    glBegin(both ? GL_QUADS : GL_TRIANGLES);
    for (unsigned y = 0; y < 9; ++y) {
        for (unsigned x = 0; x < 12; ++x) {
            static const unsigned corner[][2] = {{0,0},{1,0},{1,1},{0,1}};
            static const unsigned order[6] = {0,1,3,1,2,3};
            for (unsigned j = 0; j < (both ? 4u : 6u); ++j) {
                unsigned k = both ? j : order[j];
                if (both && (x & 1))
                    k = 3 - k;
                glNormal3f(.125f * corner[k][0], .25f * corner[k][1],
                           both && (x & 1) ? -1 : 1);
                glVertex3f((x + corner[k][0] - 6.f) / 8,
                           (y + corner[k][1] - 4.5f) / 6, 0);
            }
        }
    }
    glEnd();
    glEndList();
    return id;
}

static void
object_draw(GLuint id, GLboolean both, unsigned angle)
{
    const GLfloat lamp[] = {.1f, 0, 1.5f, 1}, diffuse[] = {.3f, .9f, .5f, 1};
    const GLfloat white[] = {1,1,1,1};
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_DEPTH_TEST);
    if (both)
        glDisable(GL_CULL_FACE);
    else
        glEnable(GL_CULL_FACE);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, both);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, diffuse);
    glLightfv(GL_LIGHT1, GL_SPECULAR, white);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, diffuse);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 23);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glLightfv(GL_LIGHT1, GL_POSITION, lamp);
    glRotatef(angle, 0, 1, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glCallList(id);
    glLoadIdentity();
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
}

/* The first two rows miss all centres along Y or X. The next two rows
 * cover one centre per triangle, including a strip just 1/32 pixel wide.
 * The last row misses diagonally even though both axes straddle a centre.
 * A missing or extra submission changes the kernel's lit count. Verify
 * the visible pixels as well as deferred colour and depth. */
static void
centres(Display *d, Window win, FILE *out)
{
    unsigned submitted = 0;
    GLuint id = glGenLists(1);
    if (!id)
        exit(1);
    glNewList(id, GL_COMPILE);
    glBegin(GL_TRIANGLES);
    for (unsigned i = 0; i < 5; ++i) {
        for (unsigned j = 0; j < 32; ++j) {
            ++submitted;
            const GLfloat x = 4.5f + 8*j, y = 40.5f + 32*i;
            const GLfloat centre = i == 1 ? x - .25f : x;
            const GLfloat half = i == 1 ? .125f : i == 3 ? 1.f/64 : .375f;
            for (unsigned k = 0; k < 3; ++k) {
                GLfloat u = centre + (k == 0 ? -half : k == 1 ? half : 0);
                GLfloat v = y + (k == 2 ? (i ? .375f : -.125f) : -.375f);
                if (i == 4) {
                    u = x - .625f + (k == 1);
                    v = y - .625f + (k == 2);
                }
                glNormal3f(0, 0, 1);
                glVertex3f(u * (2.f/W) - 1, v * (2.f/H) - 1, 0);
            }
        }
    }
    glEnd();
    glEndList();

    /* Compiled lists submit every triangle, including those without a
     * covered sample. Replay the same object before the pixel checks. */
    if (getenv("XIRI_REPLAY_PROBE")) {
        printf("IMPACT_CENTRES %u\n", submitted);
        object_draw(id, GL_FALSE, 0);
        glXSwapBuffers(d, win);
        glFinish();
    }
    /* Reading the back buffer revokes private storage on this drawable. */
    object_draw(id, GL_FALSE, 0);
    glXSwapBuffers(d, win);
    glFinish();
    XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img || glGetError())
        exit(1);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            int occupied = (XGetPixel(img, x, H-1-y) & 0x00ffffff) != 0;
            if (occupied != ((y == 104 || y == 136) && x % 8 == 4)) {
                fprintf(stderr, "bad IMPACT sample at %d,%d\n", x, y);
                exit(1);
            }
        }
    }
    XDestroyImage(img);
    object_draw(id, GL_FALSE, 0);
    readback(out);
    glDeleteLists(id, 1);
}

/* One saved vertex stream containing three different primitive modes.
 * Replacing the list under the same GL name must change all three. */
static void
compile_shapes(GLuint list, float shift)
{
    static const GLenum modes[] = { GL_TRIANGLES, GL_QUADS, GL_POLYGON };
    static const GLfloat x[] = { -.25f, .25f, .25f, -.25f };
    static const GLfloat y[] = { -.625f, -.625f, -.125f, -.125f };
    glNewList(list, GL_COMPILE);
    for (unsigned i = 0; i < 3; ++i) {
        glBegin(modes[i]);
        for (unsigned j = 0; j < (i ? 4u : 3u); ++j) {
            glNormal3f(0, 0, 1);
            glTexCoord2f(.25f, .25f);
            glVertex3f((i - 1.f) * .625f + (!i && j == 2 ? 0 : x[j]),
                       y[j] + shift, 0);
        }
        glEnd();
    }
    glEndList();
}

/* Two adjacent MultMatrixd commands put their 128-byte payloads
 * on opposite sides of an eight-byte boundary in GLX Render. */
static void
double_matrices(void)
{
    const GLdouble t[] = {
        1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  .125, -.25, .5, 1
    };
    GLdouble m[16];
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glMultMatrixd(t);
    glMultMatrixd(t);
    glGetDoublev(GL_MODELVIEW_MATRIX, m);
    glPopMatrix();
    if (glGetError() || m[12] != .25 || m[13] != -.5 || m[14] != 1)
        exit(1);
}

/* Four successive strips share two directional lights, but each row
 * restarts winding. Use a second pass with independent UVs and alpha. */
static void
strip_rows(GLfloat u, GLfloat z)
{
    for (unsigned r = 0; r < 4; ++r) {
        glBegin(GL_TRIANGLE_STRIP);
        for (unsigned i = 0; i <= 12; ++i) {
            for (unsigned j = 0; j < 2; ++j) {
                glNormal3f(0, 0, 1);
                glTexCoord2f(u, .25f);
                glVertex3f(.125f * i - .75f, .375f * (r + 1 - j) - .75f, z);
            }
        }
        glEnd();
    }
}

static int
strip_probe(Display *d, Window win)
{
    const GLfloat lamp[] = {0, 0, 1, 0}, half[] = {.5f, .5f, .5f, 1};
    const GLfloat black[] = {0, 0, 0, 1}, white[] = {1, 1, 1, .5f};
    const GLubyte pixels[] = {255,0,0,255,0,255,0,255,255,0,0,255,0,255,0,255};
    FILE *f = fopen("strips.bin", "wb");
    GLuint id;
    if (!f)
        return 1;
    glViewport(0, 0, W, H);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_CULL_FACE);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, half);
    glLightfv(GL_LIGHT0, GL_SPECULAR, black);
    glLightfv(GL_LIGHT1, GL_POSITION, lamp);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, half);
    glLightfv(GL_LIGHT1, GL_SPECULAR, black);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, white);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 1);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, black);
    glGenTextures(1, &id);
    texture(id, GL_NEAREST, 2, 2, pixels);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    /* Force the inverse normal transform used by the two-light program. */
    glScalef(1.0f, 1.0f, .75f);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (unsigned i = 0; i < 3; ++i) {
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        strip_rows(.25f, .5f);
        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);
        strip_rows(i == 1 ? .25f : .75f, .25f);
        if (i == 2) {
            /* Force software resolution after replacing the live state. */
            glDisable(GL_LIGHTING);
            glDeleteTextures(1, &id);
            glScalef(.5f, .5f, 1);
            readback(f);
            break;
        }
        glXSwapBuffers(d, win);
        glFinish();
        XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
        if (!img || glGetError())
            return 1;
        for (unsigned j = 0; j < 4; ++j) {
            sample(img, 73, 42 + j*36, i ? 255 : 128, i ? 0 : 128, 0);
            sample(img, 181, 47 + j*36, i ? 255 : 128, i ? 0 : 128, 0);
        }
        XDestroyImage(img);
    }
    return fclose(f) != 0;
}

static int
mapped_lists(Display *d, Window win)
{
    FILE *f = fopen("mapped.bin", "wb");
    const GLfloat lamp[] = {0, 0, 2, 1}, white[] = {1, 1, 1, 1};
    const GLfloat black[] = {0, 0, 0, 1};
    const GLubyte red[] = {255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255};
    const GLubyte green[] = {0,255,0,255};
    GLuint id, list = glGenLists(1);
    if (!f || !list)
        return 1;
    double_matrices();
    glViewport(0, 0, W, H);
    glEnable(GL_LIGHTING);
    glEnable(GL_NORMALIZE);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glLightfv(GL_LIGHT1, GL_POSITION, lamp);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, white);
    glLightfv(GL_LIGHT1, GL_SPECULAR, white);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, white);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 23);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, black);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, white);
    glGenTextures(1, &id);
    texture(id, GL_NEAREST, 2, 2, red);
    compile_shapes(list, 0);
    for (unsigned i = 0; i < 5; ++i) {
        if (i == 2)
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1, 1, GL_RGBA,
                            GL_UNSIGNED_BYTE, green);
        if (i == 3) {
            glDeleteLists(list, 1);
            compile_shapes(list, 1);
        }
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glCallList(list);
        if (i == 4) {
            /* Reuse this span with the same programs but new uniforms.
             * The second row moves down. A closer culled copy must not
             * obscure it. The next texture matrix selects the red texel. */
            glTranslatef(0, -1, 0);
            glCallList(list);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_FRONT);
            glTranslatef(0, .5f, -.25f);
            glCallList(list);
            glDisable(GL_CULL_FACE);
            glMatrixMode(GL_TEXTURE);
            glTranslatef(.5f, 0, 0);
            glMatrixMode(GL_MODELVIEW);
            glCallList(list);
            /* Change the sampler and replace part of the same image
             * without invalidating the previously submitted colours. */
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 1, 0, 1, 1,
                            GL_RGBA, GL_UNSIGNED_BYTE, green);
            glMatrixMode(GL_TEXTURE);
            glTranslatef(.125f, 0, 0);
            glMatrixMode(GL_MODELVIEW);
            glTranslatef(.09375f, 0, -.25f);
            glCallList(list);
            /* The deferred back image owns its geometry and texture. */
            glDeleteLists(list, 1);
            glDeleteTextures(1, &id);
            glRotatef(50, 0, 0, 1);
            readback(f);
            break;
        }
        glXSwapBuffers(d, win);
        glFinish();
        XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
        if (!img || glGetError())
            return 1;
        for (int x = 48; x <= 208; x += 80) {
            sample(img, x, i < 3 ? 60 : 156, i < 2 ? 255 : 0, i < 2 ? 0 : 255, 0);
            sample(img, x, i < 3 ? 156 : 60, 0, 0, 0);
        }
        XDestroyImage(img);
    }
    return fclose(f) != 0;
}

static int
objects(Display *d, XVisualInfo *v, GLXContext ctx, Window win, Colormap map)
{
    FILE *f = fopen("objects.bin", "wb");
    if (!f)
        return 1;
    centres(d, win, f);
    win = drawable(d, v, ctx, map, win);
    static GLubyte reference[2][W][4];
    /* Force deferred Mesa replay with the list deleted and a different
     * model-view matrix and light. Check both colour and depth. */
    const GLuint single = object_list(GL_FALSE), both = object_list(GL_TRUE);
    /* Switch between two specialized programs and the interpreter.
     * The same program gets a different matrix on each return. */
    for (unsigned i = 0; i < 9; ++i) {
        glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, i % 3 == 1);
        object_draw(i % 3 == 2 ? both : single, i % 3 == 2, i * 7);
        readback(f);
    }
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_FALSE);
    for (unsigned i = 0; i < 2; ++i) {
        object_draw(i ? both : single, i, 19);
        glDeleteLists(i ? both : single, 1);
        glRotatef(22, 0, 0, 1);
        glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, .25f);
        readback(f);
        glReadPixels(0, 82, W, 1, GL_RGBA, GL_UNSIGNED_BYTE, reference[i]);
        glLightf(GL_LIGHT1, GL_LINEAR_ATTENUATION, 0);
    }
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    glViewport(0, 0, W, H);
    /* Solid IMPACT can draw both of these without texture RAM. Compare
     * interior pixels from several faces against the software read. */
    GLuint list = object_list(GL_FALSE);
    const GLuint double_sided = object_list(GL_TRUE);
    for (unsigned i = 0; i < 2; ++i) {
        object_draw(i ? double_sided : list, i, 19);
        glXSwapBuffers(d, win);
        glFinish();
        XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
        if (!img || glGetError())
            return 1;
        for (int x = 45; x <= 212; x += 15) {
            GLubyte *rgb = reference[i][x];
            if (!(rgb[0] | rgb[1] | rgb[2]))
                return 1;
            sample(img, x, 82, rgb[0], rgb[1], rgb[2]);
        }
        XDestroyImage(img);
    }
    glDeleteLists(double_sided, 1);
    /* Reuse slot zero, replace texels, change filters, then displace
     * the texture through a second drawable under another context. */
    const GLubyte red[] = {255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255};
    const GLubyte green[] = {0,255,0,255,0,255,0,255,0,255,0,255,0,255,0,255};
    GLuint id;
    glGenTextures(1, &id);
    for (unsigned j = 0; j < 5; j++) {
        if (j == 4) {
            GLXContext alt = new_context(d, v, NULL);
            Window second = drawable(d, v, alt, map, None);
            XMoveWindow(d, second, 502, 91);
            XSync(d, False);
            glViewport(0, 0, W, H);
            GLuint tmp = object_list(GL_TRUE);
            object_draw(tmp, GL_TRUE, 12);
            texture(1, GL_LINEAR, 2, 2, red);
            glEnable(GL_TEXTURE_2D);
            quad(.8f, 1.f, -.8f);
            glXSwapBuffers(d, second);
            glFinish();
            if (!glXMakeCurrent(d, win, ctx))
                return 1;
            glXDestroyContext(d, alt);
            XDestroyWindow(d, second);
            XSync(d, False);
        }
        if (j == 0 || j == 2)
            texture(id, GL_NEAREST, 2, 2, j ? green : red);
        if (j == 3) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        object_draw(list, GL_FALSE, 20 + j);
        glColor4ub(255,255,255,255);
        glEnable(GL_TEXTURE_2D);
        quad(.8f, 1.f, -.8f);
        glXSwapBuffers(d, win);
        glFinish();
        XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
        if (!img || glGetError())
            return 1;
        sample(img, 240, 96, j < 2 ? 255 : 0, j < 2 ? 0 : 255, 0);
        if ((XGetPixel(img, 101, 82) & 0x00ffffff) == 0)
            return 1;
        XDestroyImage(img);
    }
    glDeleteLists(list, 1);
    glDeleteTextures(1, &id);
    return fclose(f) != 0;
}

static int
disconnect_client(Display *d, GLXContext ctx, Window win)
{
    /* The tag remains usable until MakeCurrent changes it, even when
     * an explicit destroy has already made the XID invalid. */
    if (getenv("XIRI_DELETE_CURRENT"))
        glXDestroyContext(d, ctx);
    glDrawBuffer(GL_BACK);
    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    GLubyte pixel[4] = {0};
    glReadBuffer(GL_BACK);
    glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    if (glGetError() || pixel[0] || pixel[1] != 255 || pixel[2])
        return 1;
    glXSwapBuffers(d, win);
    glFinish();
    XSync(d, False);

    /* Model a client going away without detaching the current context. */
    _exit(0);
}

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    int attrs[] = {GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None};
    XVisualInfo *v = glXChooseVisual(d, DefaultScreen(d), attrs);
    if (!v || v->red_mask != 0xff0000 || v->green_mask != 0xff00 || v->blue_mask != 0xff)
        return 1;
    Window root = RootWindow(d, v->screen);
    Colormap map = XCreateColormap(d, root, v->visual, AllocNone);
    GLXContext ctx = new_context(d, v, NULL);
    Window win = drawable(d, v, ctx, map, None);
    if (getenv("XIRI_DISCONNECT_PROBE"))
        return disconnect_client(d, ctx, win);
    if (getenv("XIRI_OBJECT_PROBE")) {
        glViewport(0, 0, W, H);
        return objects(d, v, ctx, win, map);
    }
    if (getenv("XIRI_STRIP_PROBE"))
        return strip_probe(d, win);
    if (getenv("XIRI_MAPPED_PROBE"))
        return mapped_lists(d, win);
    FILE *out = fopen("materials.bin", "wb");
    if (!out)
        return 1;
    glViewport(0, 0, W, H);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glClearColor(0, 0, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glColor3f(0, 1, 0);
    quad(-1, 0, 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub(255, 0, 0, 128);
    glDepthMask(GL_FALSE);
    quad(-1, 1, -0.5f);
    glXSwapBuffers(d, win);
    glFinish();
    XImage *img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        return 1;
    sample(img, 47, 80, 128, 127, 0);
    sample(img, 190, 160, 128, 0, 127);
    XDestroyImage(img);
    readback(out);

    win = drawable(d, v, ctx, map, win);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_TEXTURE_2D);
    GLubyte pixels[4*4*4];
    for (int i = 0; i < 16; ++i) {
        pixels[4*i] = (i%4)*64;
        pixels[4*i+1] = (i/4)*64;
        pixels[4*i+2] = 165;
        pixels[4*i+3] = 255;
    }
    GLuint ids[2];
    glGenTextures(2, ids);
    texture(ids[0], GL_NEAREST, 4, 4, pixels);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    quad(-1, 0, 0);
    texture(ids[1], GL_LINEAR, 4, 2, pixels);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glColor4ub(255, 255, 0, 255);
    quad(0, 1, 0);
    glXSwapBuffers(d, win);
    glFinish();
    img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        return 1;
    sample(img, 15, 20, 0, 0, 165);
    sample(img, 96, 130, 192, 128, 165);
    sample(img, 191, 95, 95, 32, 0);
    XDestroyImage(img);
    /* Mutate and delete the source before resolving the last frame. */
    texture(ids[0], GL_NEAREST, 2, 2, pixels);
    glDeleteTextures(2, ids);
    readback(out);

    /* Switch between textured, blended and ordinary triangles in one
     * frame. REPLACE takes its alpha from the texels. The last quad must
     * pass its depth test even though it is behind the first one. */
    win = drawable(d, v, ctx, map, win);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glGenTextures(1, ids);
    for (int i = 0; i < 16; ++i)
        pixels[4*i+3] = 128;
    texture(ids[0], GL_NEAREST, 4, 4, pixels);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    quad(-1, 1, -0.5f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
    glColor3f(0, 1, 0);
    quad(0, 1, 0);
    glXSwapBuffers(d, win);
    glFinish();
    img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        return 1;
    sample(img, 100, 120, 32, 64, 210);
    sample(img, 191, 95, 0, 255, 0);
    XDestroyImage(img);
    glDeleteTextures(1, ids);
    readback(out);

    /* The largest image fills all 16 pages reserved for the first
     * texture. Bind the smallest one in the next slot. Exercise negative
     * repeat coordinates and a projective divisor other than one. */
    win = drawable(d, v, ctx, map, win);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_TEXTURE_2D);
    glGenTextures(2, ids);
    static GLubyte grid[256][256][4];
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x) {
            grid[y][x][0] = x & 240;
            grid[y][x][1] = y & 240;
            grid[y][x][2] = 55;
            grid[y][x][3] = 255;
        }
    texture(ids[0], GL_NEAREST, 256, 256, grid[0][0]);
    glBegin(GL_QUADS);
    glTexCoord4f(-2, -2, 0, 2); glVertex3f(-1, -1, 0);
    glTexCoord4f( 6, -2, 0, 2); glVertex3f( 1, -1, 0);
    glTexCoord4f( 6,  6, 0, 2); glVertex3f( 1,  1, 0);
    glTexCoord4f(-2,  6, 0, 2); glVertex3f(-1,  1, 0);
    glEnd();
    texture(ids[1], GL_NEAREST, 2, 2, pixels);
    quad(.5f, 1, -.5f);
    glXSwapBuffers(d, win);
    glFinish();
    img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        return 1;
    sample(img, 26, 58, 96, 48, 55);
    sample(img, 162, 169, 128, 128, 55);
    sample(img, 250, 120, 192, 0, 165);
    XDestroyImage(img);
    readback(out);

    /* Changing from repeat to an unsupported sampler in mid-frame
     * must resolve the first quad and keep the whole swap off the GE. */
    win = drawable(d, v, ctx, map, win);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    quad(-1, 0, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glBegin(GL_QUADS);
    glTexCoord2f(1.25f, .25f);
    glVertex3f(0, -1, 0); glVertex3f(1, -1, 0);
    glVertex3f(1,  1, 0); glVertex3f(0,  1, 0);
    glEnd();
    glXSwapBuffers(d, win);
    glFinish();
    img = XGetImage(d, win, 0, 0, W, H, AllPlanes, ZPixmap);
    if (!img)
        return 1;
    sample(img, 26, 58, 0, 0, 165);
    sample(img, 192, 58, 64, 0, 165);
    XDestroyImage(img);
    glDeleteTextures(2, ids);
    readback(out);

    /* Exercise the three fixed-size GLX commands interleaved with other
     * commands. Change lighting, shading and the texture before reading
     * back. A retained strip must use its own vertices and provoking color.
     * No swap here, so both boards must return the exact software image. */
    const GLfloat light[] = {.4f, .25f, .1f, 1};
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glGenTextures(1, ids);
    texture(ids[0], GL_NEAREST, 2, 2, pixels);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, light);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-1, 1, -1, 1, 1, 8);
    for (int strip = 0; strip < 2; ++strip) {
        glShadeModel(strip ? GL_FLAT : GL_SMOOTH);
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= 12; ++i) {
            for (int j = 0; j < 2; ++j) {
                glNormal3f(.6f, 0, (i + j) & 1 ? .8f : -.8f);
                glTexCoord2f(i / 8.f, j * .75f);
                glVertex3f(i * .25f - 1.5f, strip + j - 1.f, -2 - j);
            }
        }
        glEnd();
    }
    glShadeModel(GL_SMOOTH);
    glDisable(GL_LIGHTING);
    glDeleteTextures(1, ids);
    glDisable(GL_TEXTURE_2D);
    readback(out);
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    large_scene(d, win, out);
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    lighting(out);
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    stream_scene(out);
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    polygons(out);
    FILE *motion = fopen("motion.bin", "wb");
    if (!motion)
        return 1;
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    faces(motion);
    ctx = new_context(d, v, ctx);
    win = drawable(d, v, ctx, map, win);
    strips(motion, d, v, ctx, &win, map);
    if (fclose(motion))
        return 1;
    glXMakeCurrent(d, None, NULL);
    glXDestroyContext(d, ctx);
    XDestroyWindow(d, win);
    XFreeColormap(d, map);
    XFree(v);
    XCloseDisplay(d);
    return fclose(out) != 0;
}
