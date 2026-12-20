/* Only for the isolated, cursor-free Octane Xorg qualification server. */
#include <X11/Xlib.h>

int
main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d)
        return 1;
    int screen = DefaultScreen(d);
    Visual *v = DefaultVisual(d, screen);
    Window root = RootWindow(d, screen);
    if (DisplayWidth(d, screen) != 1280 || DisplayHeight(d, screen) != 1024 ||
        v->class != TrueColor || v->red_mask != 0xff0000 ||
        v->green_mask != 0xff00 || v->blue_mask != 0xff) {
        XCloseDisplay(d);
        return 1;
    }

    /* Each channel walks every possible byte in a different order. */
    GC gc = DefaultGC(d, screen);
    for (unsigned i = 0; i < 256; ++i) {
        unsigned b = (73*i + 17) & 255;
        XSetForeground(d, gc, i << 16 | (255-i) << 8 | b);
        XFillRectangle(d, root, gc, 5*i, 0, 5, 1024);
    }
    XSync(d, False);
    XCloseDisplay(d);
    return 0;
}
