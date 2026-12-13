# How original IRIX draws Maze on Newport

The original IRIX and XiriBSD versions of the 6.5.22f desktop selected different GLX visuals for the same SGI demo on the same emulated R4400 Indy. A GLX visual specifies properties of the drawing window, including color precision and double buffering. The visible game window was 900×700 on both systems. We inspected its 896×696 drawing child, since the containing window can have a different visual.

| What the game used | Original IRIX 6.5.22f | XiriBSD with Mesa at `7088d44` |
| --- | --- | --- |
| OpenGL renderer | SGI `NEWPORT 24` | Mesa `softpipe`, indirect GLX |
| Drawing visual | `0x29`, TrueColor, double-buffered | `0x295`, TrueColor, double-buffered |
| Red, green, blue bits per buffer | 4, 4, 4 | 8, 8, 8 |
| GLX depth and stencil bits | 24 and 8 | 32 and 0 |

On IRIX, `gfxinfo` identified a 24-plane NG1 board. We installed `inventor_eoe.demo.progs` from the owner’s original overlay 2 on a private donor copy. We joined the drawing child’s `xwininfo` visual ID to the native `glxinfo` table. During the session IRIS reported new REX3 command combinations with 12-bit RGB shading, dithering and both buffer selections. These are command types seen during the session, not per-frame counts. On XiriBSD the SGI client’s own GLX CreateContext request selected `0x295`, and the server’s GetVisualConfigs reply agreed with the Xorg visual table.

## What the delay feels like at full size

A 25.09-second drag on XiriBSD contained **34 complete intervals between swap requests**, with a median interval of **642 ms**. The previously measured interval of 195 ms on this CPU was for the smaller 446×358 window. The full-size trace used a new authenticated Xorg server with the two Mesa optimizations enabled and 192 MiB of temporary guest swap. [Smaller-window measurements](2026-12-13-indy-maze-color.md)

An earlier desktop measurement lost its X connection before the drag. It supplied the mapped window’s visual ID only. The cause of the disconnection was not established.

In a separate check, we held the left mouse button, moved the emulated mouse repeatedly and sampled a 400×205 rectangle of the board away from the pointer. The rectangle stayed identical for six stationary reads on each system. During roughly 20 seconds of dragging it changed on **118 of 118 successive comparisons** on original IRIX and **32 of 102** on XiriBSD. The sampling loop can miss frames, so these counts establish visible responses rather than an exact IRIX frame rate. The two tests used accelerated IRIS `9481766e`, 256 MiB of guest RAM and the same Newport configuration. IRIX used its normal 4Dwm desktop. The Xiri timing display ran Xorg without a window manager.

## Where to implement acceleration

SGI describes the Indy CPU transforming and lighting geometry, splitting triangles into horizontal runs of pixels, and handling depth tests in RAM. REX3 shades and writes those runs. Newport’s 24 physical color planes can hold two RGB444 buffers. Xiri’s current Mesa module shades an RGB888 back buffer in guest RAM, and Xorg presents the completed image. [SGI Indy Technical Report, chapter 4](https://erikarn.github.io/sgi/indy/IndyReport/Indy_Report.ch4.pdf) · [SGI OpenGL system-specific tuning](https://tech-pubs.net/sgi_developer/books/007-2392-002/ch16.html) · [Xiri’s GLX path and span measurements](2026-12-13-indy-maze-rendering.md)

The first prototype belongs in the **guest Xorg GLX/Mesa renderer and Newport Xorg driver**. Expose a separate double-buffered RGB444 visual and test one window with REX3 color fills, software depth masks and a per-window buffer swap. Cover the window with another X client and read back both buffers to check clipping, back-buffer isolation and presentation. The RGB888 visual can continue to serve applications that request that precision. Measure the actual full-size Maze drag before promoting a new rendering path.

NetBSD’s `newport_mmap` already exposes the device registers used by Xorg. Kernel work becomes relevant if the prototype finds a missing mapping or synchronization operation. IRIS already executes the vendor’s Newport draws on the same machine profile. A remaining mismatch on a specific REX3 command would justify an emulator change. IRIS upstream `3ec0f7dd` was already integrated in fork `xiri` during this check. Physical Indy timings remain open.

The [window swap experiment](2026-12-13-newport-glx-swap.md) subsequently verified both physical color buffers with an overlapping X client on both XiriBSD desktop releases.
