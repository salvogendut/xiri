# XScreenSaver 6.17 on four emulated SGI systems

All ten programs drew changing images on all ten configurations. The
Octane's GE11 counters show geometry submissions from **six programs
on High IMPACT** and **five on Solid IMPACT**. The other systems ran the
clients with software 3D rendering. These tests use native NetBSD/sgimips
GLX clients on 4Dwm. They exercise the X server independently of SGI's
IRIX OpenGL libraries.

[Build a test CD](../../lab/xscreensaver-glx/README.md)
 · [Per-client counts, file hashes and guest checks](2026-12-21-xscreensaver.json)
 · [SGI Shuttle and OctaneIntro comparison](2026-12-20-octane-raster.md)

## Try it on the lab workstation

From the Xiri checkout, start a temporary 6.5.30 High IMPACT Octane.

```sh
python3 .work/builds/xscreensaver-glx-rgba-20261220/try-iris.py high 30
```

Use `high`, `solid`, `indy`, `ip28` (Indigo2) or `o2` followed by `22`
or `30`. The private launcher verifies the inputs and copies them into a
temporary directory. **All changes to that copy disappear on exit.**
It prints the guest command and, for the Indy, where to find the test
login. Press Ctrl+P if paused. The other lab desktops use `xiritest`
in both xdm fields.

In winterm on an Octane or Indy, try `sh /CDROM/run stairs`.
The Indigo2 and O2 use `sh /usr/local/share/xscreensaver-glx/run stairs`.
Close the window before launching another client. The launchers leave
the desktop's idle timer and screen lock alone. Use a clean guest
shutdown before closing IRIS.

The CD can also be attached directly to the
[existing Octane launchers](2026-12-20-octane-raster.md#try-it).

```sh
./.work/native/xiri-ip30-impact-raster-6.5.30-20261220/run-iris.sh --device "optical:cdrom@scsi1/t6,path=$PWD/.work/builds/xscreensaver-glx-rgba-20261220/xscreensaver-6.17-sgimips.iso"
```

The CD contains the ten clients, launcher, license information and source
archives. It is separate from the XiriBSD installer. Two clean builds
produced identical `clients.tgz` archives. The ISO timestamps can differ.

## What reached the Octane board

| Programs | High IMPACT | Solid IMPACT |
| --- | --- | --- |
| Gears, Pipes, Morph3D, Superquadrics, Rubik | GE11 | GE11 |
| Stairs | GE11 with textures | Software |
| Cage, Moebius, Hypertorus, GLMatrix | Software | Software |

Stairs is a useful texture test. Its wooden staircase and bouncing ball
drew on both boards. On High IMPACT with 6.5.22, the kernel counted 50 GE
frames and 4,800 textured triangles. With 6.5.30 it counted 52 and 4,992.
Each frame recorded a resident texture reuse. On Solid IMPACT, which
lacks texture RAM, both runs recorded zero GE frames for Stairs.
A GE count indicates that the board accepted work. It does not show
that every draw in the window was accelerated.

[![Stairs on the High IMPACT Octane](2026-12-21-xscreensaver-stairs.png)](2026-12-21-xscreensaver-stairs.png)

[Indy with Gears](2026-12-21-xscreensaver-gears.png)
 · [Indigo2 with Rubik](2026-12-21-xscreensaver-rubik.png)
 · [O2 with Superquadrics](2026-12-21-xscreensaver-superquadrics.png)
 · [Octane with GLMatrix](2026-12-21-xscreensaver-glmatrix.png)

## Visible changes in 12 seconds

Each entry counts distinct changes lasting at least two consecutive
samples of the visible window. The suffixes 22 and 30 identify the
IRIX 6.5.22 and 6.5.30 desktop content on XiriBSD. The first four
columns are the two Octane configurations. **These are motion checks.**
The host ran up to four guests concurrently. The programs use different
animation delays and can randomise their scenes. Use single-guest,
matched scenes for performance comparisons.

| Client | High 22 | High 30 | Solid 22 | Solid 30 | Indy 22 | Indy 30 | IP28 22 | IP28 30 | O2 22 | O2 30 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| gears | 29 | 51 | 64 | 55 | 44 | 56 | 30 | 29 | 44 | 39 |
| pipes | 14 | 18 | 25 | 19 | 24 | 26 | 11 | 16 | 23 | 28 |
| morph3d | 25 | 23 | 32 | 25 | 18 | 42 | 20 | 18 | 22 | 29 |
| superquadrics | 36 | 41 | 50 | 46 | 29 | 29 | 21 | 20 | 26 | 22 |
| rubik | 16 | 12 | 8 | 19 | 10 | 13 | 29 | 12 | 19 | 35 |
| cage | 41 | 38 | 44 | 37 | 28 | 24 | 36 | 39 | 39 | 44 |
| stairs | 46 | 47 | 57 | 43 | 19 | 17 | 23 | 24 | 21 | 24 |
| moebius | 16 | 15 | 21 | 16 | 17 | 16 | 16 | 22 | 15 | 20 |
| hypertorus | 2 | 2 | 3 | 2 | 2 | 2 | 2 | 1 | 2 | 4 |
| glmatrix | 77 | 83 | 103 | 93 | 66 | 104 | 94 | 79 | 84 | 72 |

Hypertorus managed only one to four changes per run. It passes a basic
motion check but moves very slowly. Pipes can spend several seconds
creating display lists before drawing its first image.

## What had to change

* **PNG byte order.** The original GLMatrix showed blue fragments on
  these big-endian machines. All four initial captures had zero pixels
  whose green channel exceeded both other channels by more than 15.
  After the [client-side patch](../../lab/xscreensaver-glx/rgba.patch),
  the same four configurations had 833, 1,330, 2,260 and 886 green
  pixels respectively on the 6.5.22 Indy and Solid IMPACT Octane, the
  6.5.30 High IMPACT Octane and the 6.5.30 Indigo2. The patch changes
  only the local extraction of XScreenSaver. It keeps PNG bytes in
  RGBA order and uses the matching Xlib pixel accessors.
* **Older X servers.** Running Gears on the November Indigo2 and O2
  images could terminate Xorg. The Indigo2 server faulted at address
  `0x4`. On the O2, replacing only Mesa still lost the session. With
  the [matching Xorg and GLX loader](../../lab/impact-glx/README.md#build)
  the O2 got further and raised a bus error in `powf`. Both machines
  passed with the matched server pair, their existing software Mesa
  and current kernels and modules. Keep a disposable copy for experiments
  with old disks.
* **The 6.5.30 Indigo2 serial console** dropped characters during the
  first setup. Sending shorter groups on serial B let the update and
  reboot complete. All media checksums were verified before testing.

## Reproduction details

The tests used IRIS `6377124f`. Start from the
[December 20 Octane disks](2026-12-20-octane-raster.md#try-it),
the Indy `indy-maze-rows-20261215` disks (R4400 and R5000) or copies
of the [November 26 Indigo2 and O2 v6 systems](2026-11-26-platform-v6.md).
The Octane and Indy tests used the client ISO directly. On the older
systems the setup CD also carried the updates below. The binaries and
launcher matched the same hashes on every system.

For the Indigo2 and O2, stop xdm on the disposable copy and install
the generic Xorg and GLX pair in `/usr/X11R7/bin/Xorg` and
`/usr/X11R7/lib/modules/extensions/libglx.so.0`. Use the
[NetBSD fork at a56d503e](https://github.com/salvogendut/NetBSD-xiri/commit/a56d503e9ec8211b1a227e4d04d433b6e272d978)
for `XIRI_IP28` or `XIRI_IP32_DESKTOP` and the matching
`compat_irix_o32.kmod`. The kernels include the
[MIPS delay-slot correction](https://github.com/salvogendut/NetBSD-xiri/commit/d088a6c4a7a272a1e3f40951942e7f00b96f04db).
Follow the [per-board kernel locations](2026-11-26-platform-v6.md)
and reboot. Verify the module is loaded and check the file hashes.
The private test copies also have the clients under `/usr/local/share`
because the older systems require a manual CD mount. The original
disks, firmware and boot files remain unchanged.

Each guest logged in through xdm. The test user ran a single 320×320
client in a 4Dwm window. After startup, the host
[observer](../../lab/newport-glx/observe-window.c) sampled alternate
pixels and rows in the 300×300 interior approximately every 4 ms with
the pointer outside. It accounts for IRIS's two extra border columns
on the Indy. A second check compared all pixels of the interior in the
starting and ending images.
All 100 windows changed in both checks. The Octane board counters
bracket the sample period with slightly wider boundaries. The checker
closed each window before starting the next one. All ten guests halted
cleanly and checks of the original inputs passed.

This covers the standalone clients. Screen locking, idle activation
and integration with the SGI Screen Saver control panel are outside
this trial. No physical machine was involved.
