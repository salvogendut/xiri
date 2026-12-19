# Octane IMPACT 3D in 4Dwm

The [December 19 update](2026-12-19-octane-materials.md) adds texture
mapping, source-alpha blending and eight more Icon Catalog entries.

Both emulated Octanes ran the original SGI Inventor Maze above the 20 FPS
target. The board stayed gold while moving. Maze uses SGI's own client
libraries. The server now sends eligible 3D frames to the emulated IMPACT
board through NetBSD.

| Desktop | Board | Stock Mesa | IMPACT | Confirmed changes in 30 s | Native glxgears |
| --- | --- | ---: | ---: | ---: | ---: |
| [6.5.22](2026-12-18-octane-glx-6.5.22.png) | Solid IMPACT | 0.63 | 22.87 | 686 | 28.375 |
| [6.5.30](2026-12-18-octane-glx-6.5.30.png) | High IMPACT | 0.70 | 22.53 | 676 | 27.125 |

The rates count visible changes per second on a Ryzen 9 PRO 8945HS.
Both Maze columns use a 900×700 window on a 1280×1024 4Dwm desktop.
The last column measures native NetBSD `glxgears` at 300×300 under Xorg without
a window manager. [Gears scanout](2026-12-18-octane-gears.png).
These workloads have different sizes and drawing costs.
IRIS emulates the graphics hardware. We have no physical Octane measurements.

[Machine-readable results and hashes](2026-12-18-octane-glx.json) ·
[Build and repeat the checks](../../lab/impact-glx/README.md) ·
[Earlier 2D results and disks](2026-12-18-octane-uploads.md)

![Gold Maze board tilted with the mouse on the 6.5.30 Octane](2026-12-18-octane-glx-6.5.30.png)

## Try the private disks

From the Xiri checkout on the test workstation, run one launcher.

```sh
./.work/native/xiri-ip30-impact-gl-6.5.22-20261218/run-iris.sh
```

```sh
./.work/native/xiri-ip30-impact-gl-6.5.30-20261218/run-iris.sh
```

1. If IRIS is paused, press **Ctrl+P**. Log in at xdm with `xiritest` for
   both fields. The separate `netbsdtest` login opens ctwm.
2. Open **Icon Catalog → Demos** and double-click **maze**. The equivalent
   winterm command is `/emul/irix/usr/demos/Inventor/maze`. Keep the whole
   board visible. Hold the left mouse button and drag near the centre to
   tilt the board. Try `glxgears` from winterm for a native GLX client.
3. Compare `vmstat -ev | grep '^hq4fb0 GE'` before and after the drag.
   The initial exposure can use software. The geometry counters should
   advance when the board is moving. A renderer string of `softpipe` is
   normal because Mesa still runs the front end.
4. Choose **Shut Down System** in Toolchest or on the desktop menu. Wait
   for power-off before closing IRIS.

The launchers look up the tested IRIS binary by SHA-256. `XIRI_IRIS`
overrides that selection. These disks default to two raster threads on
the host. Prefix either command with `IRIS_MGRAS_ENGINES=1` to compare
with a single raster thread. The release-specific monitor ports are 20722
and 20730. Avoid running two generations of the same release at once.
Each base CHD has its own write overlay. Keep it with that base image.
To compare the standard software modules, log out, create
`/etc/xiri/disable-impact-glx` as root and restart xdm. Remove the flag
and restart xdm again to restore the accelerated path.

These are private upgrades of the two HQ4 DMA reference disks.
The 6.5.22 and 6.5.30 images retain separate donor files and
[Inventor manifests](../../lab/impact-glx/maze.json). The installer ISO
still targets Indy. It is unchanged and contains no IRIX software.

## How a frame reaches the display

1. The [Mesa changes](../../lab/impact-glx/impact-mesa.h) collect
   triangles with positions and RGB colours after vertex processing.
   Mesa retains enough state to reproduce the back buffer and its depth
   values when the application reads pixels or draws something that
   needs the software path.
2. [Xorg GLX](../../lab/impact-glx/impact-xorg.patch) checks the visual.
   [wsfb](../../lab/impact-glx/impact-present.c) verifies the full window
   clip, position and framebuffer mapping. It uses X damage handling
   for the software cursor. Only the privileged X server submits a frame.
3. The [NetBSD driver](https://github.com/salvogendut/NetBSD-xiri/blob/9323f44b2153d5a63475b156276517cdbf4904d2/xiri/platforms/ip30/HQ4-GL)
   validates a complete window and up to 8,192 triangles.
   Two full colour pages leave room for only 288 scanlines of depth
   at once. The driver draws in strips with separate depth clears. It
   preserves the surrounding desktop and alternates two 80 KiB buffers
   while returning the new pixels to the framebuffer that Xorg reads.
   The display changes pages once the last transfer finishes.
4. [IRIS](https://github.com/salvogendut/iris/pull/18) copies compatible
   ABGR8 pixel rows in tile runs and handles the host transfer one
   translated page at a time. This reduces the cost of returning each
   frame. The tested build uses the GR4 raster JIT. Two raster threads
   share the work by drawing alternate scanlines. The guest still has
   a single R10000. No host OpenGL context or device register mapping
   is handed to the IRIX client.

The first version of Maze also exposed a [MIPS floating-point exception
bug](https://github.com/salvogendut/NetBSD-xiri/commit/d088a6c4a7a272a1e3f40951942e7f00b96f04db).
A subnormal multiply in a branch delay slot inside `powf` could make
Xorg resume on the wrong instruction while calculating lighting.
The branch-delay flag is bit 31 of Cause even with 64-bit registers.
The [standalone regression](../../lab/ip30-impact/fp-delay.c) reproduced
the failure on the earlier kernel and passed with the correction.

### Software rendering

On the older HQ4 reference disks, selecting the system modules for Maze
made Xorg call address zero on the first redraw. The old GLX loader
advertised version 5 but only supplied the three version 1 callbacks.
We reproduced the crash on two disposable 6.5.22 overlays. Both new disks
use the [corrected sgimips Xorg and GLX pair](2026-12-13-inventor-maze.md#updating-xorg-on-a-rev04-indy)
for the software route. The [staging helper](../../lab/impact-glx/add-xorg.sh)
checks the same native update CD as Indy. The install also checks the
original and replacement binaries individually. The driver recorded zero GE frames and zero GE triangles during
both software runs.

## What passed

* The [standalone triangle and depth probe](2026-12-18-octane-geometry.md)
  checked all 1,310,720 pixels on each board. A third boot checked the
  no-board case.
* The [native submission test](../../lab/ip30-impact/present.c) rejected
  invalid requests and a caller that inherited the display descriptor
  before dropping privileges. Four full-screen hashes per board matched
  the mapped framebuffer, including odd dimensions, an edge move and
  a resize across multiple depth strips.
* Six GL colour and depth readback files matched stock Mesa byte for
  byte on both desktops. The [window test](../../lab/ip30-impact/glx_check.py)
  checked eight complete scanouts, including an opaque cover, a partial
  redraw, movement before and after repainting and close. The test
  observed both hardware submissions and software fallback. Full-screen
  Xlib drawing, PS/2 input, separate 2D DMA cases and scrolling on the
  restored framed console also passed.
* The login test ran at securelevel 1. A separate [Icon Catalog check](../../lab/ip30-impact/desktop_check.py)
  used the emulated mouse to double-click **maze** and drag the board.
  It required motion away from the pointer and new geometry submissions.
  The first stationary image had zero submitted triangles on both boards.
* Each release completed three more cold boots on a disposable disk
  overlay. Checks included a clean root, the IOC3 clock, serial I/O,
  a persistent 32 MiB transfer, Ethernet connected and disconnected,
  [SGI Clock and the CD-ROM](2026-12-18-octane-desktop.md),
  [Qix after a second login and menu shutdown](2026-12-18-octane-session.md),
  and both 4Dwm and ctwm returning to xdm. See the run details below.

### Boot checks and retries

We checked the host raster workers during boot. The uninterrupted
three-boot sequences used two raster threads for 6.5.22 and one for
6.5.30. Both timed Maze runs and both launchers used two. Two additional
checks needed attention.

On 6.5.22 with one thread the first two boots passed. During the
disconnected boot 4Dwm appeared, but the test could not bring up its
verification terminal. The last screenshot showed File Manager and Icon
Catalog with `fmserv.core` and `gettxt.core` in the home directory.
The cause is unresolved. The private 6.5.22 evidence directory retains
`one-thread-offline.png` and the serial log.

On 6.5.30 with two threads the first boot passed, including a real mouse
drag in Maze and shutdown from Toolchest. The connected reboot displayed
4Dwm but did not return to xdm after the automated logout keystrokes.
We reran both the connected and disconnected boots with two threads,
each on a separate copy of the cleanly halted 6.5.30 single-thread test
overlay. Both passed, including login, logout and clean halt. The private
`two-thread-*.gz` records preserve the first timeout and both retries.
The cause of the missed logout is unknown.

### Timing method

The [host observer](../../lab/newport-glx/observe-window.c) reads the IRIS
window at 1:1 on a private 1600×1200 Xvfb display. The host used
`LIBGL_ALWAYS_SOFTWARE=1` and `LP_NUM_THREADS=2` to display the emulator.
IRIS used `IRIS_NO_IDLE=1`, `IRIS_MGRAS_ENGINES=2` and the GR4 raster JIT.
During Maze input the observer samples a 144×544 strip away from the
mouse every 8 ms. It checks gold coverage in
six bands and rejects blue or incomplete frames. Each new digest must
appear on consecutive polls. The 30-second interval starts at the first
confirmed motion. The gears test uses a 4 ms polling interval and checks
for all three gear colours over eight seconds.

Each five-second segment of the accelerated drag exceeded 100 confirmed
changes on both boards. Here are the counts, measured from first motion.

| Board | 0–5 s | 5–10 s | 10–15 s | 15–20 s | 20–25 s | 25–30 s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Solid IMPACT | 109 | 118 | 117 | 115 | 117 | 110 |
| High IMPACT | 104 | 116 | 115 | 116 | 115 | 110 |

The two IMPACT Maze sessions recorded 688 and 679 submitted frames,
or 804,960 and 794,430 triangles respectively. Those are guest totals
across the session. The table counts only stable changes visible at the
host. Each software comparison uses the same disk, board, emulator and
input method with standard Mesa and wsfb selected on a fresh overlay.
The comparison covers the whole accelerated stack, including the Mesa
optimisations. It does not isolate a speedup for the graphics engine alone.

The earlier [NetBSD driver validation](https://github.com/salvogendut/NetBSD-xiri/pull/24)
measured 635 and 641 changes over 30 seconds. Those runs predated the
system GLX loader correction. Those tests and the following comparisons
used a single raster thread. A 6.5.22 software control with one raster thread
showed 24 changes (0.80 FPS). With the corrected fallback we first
observed 598 and 593 changes (19.93 and 19.77 FPS). The 6.5.22 process
ended after the timing window, before the harness recorded its shutdown.
A second pair of accelerated boots gave 602 and 600
changes (20.07 and 20.00 FPS). A further run without another guest reached
600 changes on Solid IMPACT. Its display process stopped after the drag.
We discarded an interrupted start that showed only the stationary board.
The table uses separate, complete sessions with two raster threads,
including logout and a clean halt.

Two more tests on Solid IMPACT used IRIS tuning options. Enabling
`sgiemu_optimizations` produced 600 changes. Three JIT compiler workers
produced only 310. The launchers keep both defaults.

### Transfer experiments

To compare alternatives on Solid IMPACT we used a separate diagnostic
kernel. Its display checks use the same four [native frames](../../lab/ip30-impact/present.c).
The timings below are guest milliseconds for 30 repeated 896×696 swaps.
They measure how quickly the driver accepts and presents frames. They
are independent of the visible frame rates at the top.

* In eight rounds alternating ABGR, RGBA, RGBA, ABGR, the medians were
  524 ms for ABGR and 556.5 ms for RGBA. Sending red first shortened
  the CPU pixel loop but took longer overall.
* Alternating four transfer heights gave ABGR medians of 511.5, 512.5,
  519 and 523.5 ms for 16, 32, 64 and 128 lines respectively.
* An unrolled comparison of the desktop rows averaged 532.44 ms, the
  same as NetBSD's `memcmp`.
* Waiting for the engine once per frame instead of after each depth
  strip gave 559.5 versus 559 ms. With 1,168 extra small triangles at
  the far depth plane those medians were 584 versus 575 ms. All four
  screen hashes still matched. The driver keeps the per-strip wait.

The desktop retains 16-line ABGR transfers and the system `memcmp`.
The colour-order trials used an experimental build of IRIS with tile
copies for both channel orders. Neither the experimental code nor the
diagnostic switches are required by the desktop.

### Limits

The fast path handles complete, unobscured, opaque windows with a full
colour and Z32 clear, simple colour shading and depth writes using
`LESS` or `LEQUAL`. Partial clips, blending, textures, unsupported states
and batches that exceed the limit return to software. Readbacks can
also require software rendering. The tests cover these particular
scenes and do not establish full OpenGL conformance. Performance depends
on the host, window size and rendering state. Physical GE11 startup
and microcode remain open.
