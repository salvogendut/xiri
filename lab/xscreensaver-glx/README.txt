XScreenSaver 6.17 GLX clients for NetBSD/sgimips

From a winterm or xterm on the XiriBSD desktop, run

    sh /CDROM/run gears

Substitute pipes, morph3d, superquadrics, rubik, cage, stairs, moebius,
hypertorus or glmatrix. Use the window menu to close the client before
opening another. To show its own frame counter, add -fps. For a smaller
window, add -geometry 200x200. The launcher leaves the desktop, idle
settings, screen locking and display server configuration alone.

Use the GLX-enabled NetBSD X server. The stock NetBSD 11.0/sgimips Xorg
on older disks has a known indirect GLX crash. Test on a disposable disk
and save open work before trying it.

These are native NetBSD clients. The local build adjusts the PNG loader
for the byte order of SGI machines. This test disc contains the original
archives, notices and patch in source/. The project sites are
https://www.jwz.org/xscreensaver/
and https://github.com/pnggroup/libpng.
