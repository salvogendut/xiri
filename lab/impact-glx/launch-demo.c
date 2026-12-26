/* Unprivileged Icon Catalog launcher for the original SGI executables.
 * The demos look up their assets relative to different directories. */
#include <err.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <X11/Xlib.h>

#define USR "/emul/irix/usr/"
#define DEMOS USR "demos/"
#define INVENTOR DEMOS "Inventor/"
#define DATA DEMOS "data/Inventor"
#define OCTANE DEMOS "OCTANE/"

static const struct {
    const char *name, *directory;
    char *args[12];
} demos[] = {
    {"noodle", DATA, {INVENTOR "noodle"}},
    {"SceneViewer", DATA, {INVENTOR "SceneViewer", "jackInTheBox.iv"}},
    {"texture", USR "share/data/models/simple", {INVENTOR "SceneViewer", "texture.iv"}},
    {"perfly", USR "share/Performer/data", {DEMOS "Performer/bin/perfly_N32",
        "-m", "0", "-x", "0", "-g", "0", "-W", "640,480", "esprit.pfb"}},
    {"OctaneIntro", OCTANE "OCTANE_Intro/bin", {"./octane_intro"}},
    {"Shuttle", OCTANE "Shuttle/bin", {"./shuttle"}},
    {"Sphere", DEMOS "OCTANE2/Sphere", {"./sphere_demo"}},
    {"VKI", OCTANE "VKI/bin", {"./parviewer.x", "cylinder", "50", "50", "50"}}
};

/* Xiri's local xdm session normally uses loopback TCP. Keep the desktop
 * on that connection, but let the demos send GLX commands directly over
 * the local socket when the session can open it with its own X authority.
 * Preserve other displays, including forwarded ones. */
static void
local_display(void)
{
    const char *display = getenv("DISPLAY");
    if (!getenv("XIRI_SESSION_DIR") || !display ||
        (strcmp(display, "127.0.0.1:0") && strcmp(display, "127.0.0.1:0.0")) ||
        getenv("XIRI_GLX_KEEP_DISPLAY"))
        return;

    /* NetBSD Xlib spells the local transport unix/:0. The original SGI
     * clients use unix:0 for the same socket. */
    Display *local = XOpenDisplay("unix/:0");
    if (local) {
        XCloseDisplay(local);
        if (setenv("DISPLAY", "unix:0", 1))
            warn("setenv DISPLAY");
    }
}

int
main(void)
{
    for (size_t i = 0; i < sizeof(demos)/sizeof(demos[0]); ++i) {
        if (strcmp(demos[i].name, getprogname()))
            continue;
        local_display();
        if (chdir(demos[i].directory))
            err(1, "%s", demos[i].directory);
        execv(demos[i].args[0], demos[i].args);
        err(1, "%s", demos[i].args[0]);
    }
    errx(1, "unknown demo");
}
