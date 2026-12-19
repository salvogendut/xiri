# SGI demos and texture mapping on the emulated Octane

Both private XiriBSD desktops open nine entries from **Icon Catalog → Demos**.
Choose **High IMPACT** for textured scenes. On the emulated Octane it
ran the original SGI SceneViewer texture demo above 20 visible FPS
with both releases. Solid IMPACT has no texture RAM and draws the same
scene in software. Both boards support source-alpha blending and
depth testing with depth writes disabled.

[Build and test](../../lab/impact-glx/README.md) ·
[Measurements and hashes](2026-12-19-octane-materials.json) ·
[Why Shuttle and OctaneIntro are slow](2026-12-19-octane-scenes.md) ·
[Earlier Maze disks](2026-12-18-octane-glx.md)

![Textured model rotated in SGI SceneViewer on High IMPACT](2026-12-19-octane-texture.png)

## Try the private disks

From the Xiri checkout on the test workstation, run one launcher at a time.
The 6.5.30 disk defaults to High IMPACT.

```sh
./.work/native/xiri-ip30-impact-demos-6.5.30-20261219/run-iris.sh
```

For 6.5.22, select High IMPACT for this boot. Omit the `--device`
argument to use the disk's default Solid IMPACT board.

```sh
./.work/native/xiri-ip30-impact-demos-6.5.22-20261219/run-iris.sh --device impact@slot_a,model=high
```

1. If paused, press **Ctrl+P**. Use `xiritest` for both xdm fields. The
   `netbsdtest` account with its matching password opens NetBSD's ctwm.
2. Select **Demos** in Icon Catalog. Several launchers have the same
   generic icon. Double-click the one labelled **texture** and drag the
   model with the left button. Leave its window completely uncovered.
   The winterm command is `/emul/irix/usr/demos/xiri/texture`.
3. Check `vmstat -ev | grep '^hq4fb0 GE'` before and after the drag.
   Watch `GE textured` on High IMPACT. Try **Sphere** or **maze** on
   either board and check `GE triangles`. Mesa still identifies itself
   as softpipe because it processes the vertices and handles fallback.
4. Choose **Shut Down System** in Toolchest or on the desktop menu. Wait
   for power-off before closing IRIS. Each CHD keeps its own write overlay.

The launchers select the tested IRIS binary by digest and default to two
raster threads. Prefix the command with `IRIS_MGRAS_ENGINES=1` for one.
The monitor ports are 20730 for 6.5.30 and 20722 for 6.5.22. Both
profiles disable host audio. These private test disks
upgrade the separate [HQ4 DMA references](2026-12-18-octane-uploads.md).
The [native installer](../XIRI-INSTALLATION.md) still targets the Indy.

## What ran

The test double-clicked each entry and looked for the model inside its
window. **GE** means the IMPACT geometry engine drew triangles during
the test. **Software** means the driver received no geometry for that
scene. Other scenes in the same application can use a different path.

| Demos entry | Visible result | Solid IMPACT 6.5.22 | High IMPACT 6.5.30 |
| --- | --- | --- | --- |
| **maze** | Gold board tilts when dragged | GE | GE |
| [**noodle**](2026-12-19-octane-noodle.png) | Circle turns the square into a shaded cylinder | Software | Software |
| **SceneViewer** | Jack in the Box with explanatory text | Software | Software |
| **texture** | The same viewer rotates `texture.iv` | Software | Textured GE triangles |
| [**perfly**](2026-12-19-octane-perfly.png) | Red Esprit with wheels and licence plate | Software | Software |
| [**Sphere**](2026-12-19-octane-sphere.png) | Blue shaded sphere with a white highlight | GE | GE |
| **OctaneIntro** | Textured SGI logo | Software | Software |
| **Shuttle** | Teal Octane chassis | Software | Software |
| **VKI** | Pthreads Viewer cylinder grid | Software | Software |

During ten pointer steps, Sphere submitted 21,824 triangles in 11 frames
including the initial draw. A symmetric sphere looks much the same after
the drag, so we used the textured model to check motion. High IMPACT
submitted 3,100 textured triangles in ten frames. The first exposure
and interactive frames can use different rendering paths.

We compared the 418×340 area starting at (32, 65) inside the two viewer
windows. The initial images matched. After dragging, 3,873 of the
142,120 pixels differed. Only two exceeded 17 out of 255 when converting
the absolute RGB difference to luminance.

## Visible performance

| Default desktop | Maze with stock Mesa | Maze with IMPACT | Confirmed changes in 30 s | glxgears with IMPACT |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22, Solid IMPACT | 0.63 FPS | 21.87 FPS | 19 → 656 | 28.75 FPS |
| 6.5.30, High IMPACT | 0.57 FPS | 20.90 FPS | 17 → 627 | 29.38 FPS |

Both accelerated Maze runs cleared 20 visible FPS. These individual
results are slightly below the [earlier Maze measurements](2026-12-18-octane-glx.md).
The rate varies between runs. It is specific to the model, window size,
IRIS build and host.

For **Demos → texture**, we switched the board in slot A and repeated
the same SceneViewer drag on each disk. Stock Mesa used the default
board on each disk. Both High IMPACT runs drew 310 textured triangles
per submitted frame. Solid IMPACT resolved the same draws in the new
Mesa software path. It sent zero textured triangles to the board.

| Disk | Stock Mesa | Solid IMPACT | High IMPACT | High IMPACT textured triangles |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22 | 4.08 FPS | 10.08 FPS | 20.58 FPS | 88,040 |
| 6.5.30 | 4.25 FPS | 9.92 FPS | 21.83 FPS | 93,000 |

Switching from Solid to High IMPACT roughly doubled the visible rate
on each release. To repeat the Solid IMPACT comparison on 6.5.30, add
`--device impact@slot_a,model=solid` to that launch command. The override
tests cover the textured scene. We ran the complete desktop checks with
each disk's default board.

For both tables we ran one guest at a time in a private, unscaled X
display with two IRIS raster threads. The observer counted
changed images that persisted for two consecutive samples. It also
checked that the gold board or the red, green and blue parts of the
model stayed visible. The software comparisons restarted xdm with
stock Xorg modules on separate overlays of the same CHDs.

The Maze test followed a 900×700 window for 30 seconds from the first
movement. For SceneViewer, the monitor sent 780 mouse steps over 13
seconds and acknowledged each one. The observer measured a 300×300
interior region for the first 12 seconds. The pointer stayed outside
the region. The kernel counters cover the whole drag, including its
final second. Native NetBSD glxgears used an eight-second sample on
Xorg without a window manager.

Host load matters. When we retested the window lookup with three
other guests running, the 6.5.22 High IMPACT texture scene dropped
to 154 confirmed changes in 12 seconds, or 12.83 FPS.

## What the tests cover

All 185 Xiri tests and 18 NetBSD platform tests passed. We also ran
the following checks in the emulated Octanes.

* **Rendering.** Both boards matched stock Mesa byte for byte on all
  seven readbacks, including colour, depth and the five material scenes.
  The material checks counted four blended and ten textured triangles
  on High IMPACT. Solid IMPACT counted two blended and zero textured
  triangles because it fell back for the combined scene. The checks
  also cover a texture modified after drawing, a change to clamping
  within a frame, repeat across negative coordinates, projective
  coordinates, overlapping windows and moving a window before redraw.
* **Compatibility.** We ran 12 mapping checks under each of o32 and n32
  as `xiritest` on each disk. All 48 passed. They cover the Performer
  layout, zero filling, the 48 MiB limit, file sizes, address overflow,
  large gaps and the rule against zero-filled executable segments.
* **Desktop.** Each disk passed three cold boots with one IRIS raster
  thread and three with two threads. Each run used a separate overlay.
  We checked both xdm logins at 1280×1024, logging out, CD-ROM access,
  Clock, the Qix saver, menu shutdown and cancellation, DMA, RTC, serial
  I/O, persistent disk writes, Ethernet and booting with the cable
  disconnected. The original disk and firmware hashes stayed unchanged.
* **Window checks.** An early Noodle screenshot caught the square that
  precedes the cylinder. The test now requires shaded sides. A separate
  run stopped because a transient window disappeared during a second
  scan for Performer. The test now retries incomplete queries and reads
  the mapped client's ID and coordinates together. Every demo still has
  a check for its visible content.

## What changed

* [**NetBSD PR 25**](https://github.com/salvogendut/NetBSD-xiri/pull/25)
  keeps the original opaque frame interface and adds
  `HQ4IO_MATERIALS` for validated, ordered triangles. The kernel copies
  and checks all arrays before issuing commands. It programs the HQ4
  texture transfer addresses, loads up to two images once per frame,
  draws the depth strips in order and restores desktop state. Solid
  IMPACT declines a textured frame before drawing anything.
* **Mesa and Xorg** recognize specific fixed-function REPLACE and MODULATE
  shaders and `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` blending. Textures must
  repeat in both directions, use matching nearest or linear filters and
  have power-of-two dimensions from 2 through 256. Mesa keeps a private
  copy of each image so a later mutation, read or clipped swap can still
  produce the original pixels. Other states, including mipmaps, alpha
  testing and volume textures, stay in software.
* **Inventor** needs the SGI font library, Utopia Regular and a populated
  IRIX iconv table. The original Jack in the Box scene faulted in the
  text path without the font resources. The guest builds the table with
  SGI's `iconv_comp`. The catalog launchers set the working directory
  for each demo and run the original programs as the desktop user.
* **Performer** uses the release's own `perfly_N32`, libraries and PFB
  loader. The 6.5.30 `libpf.so.9` data segment has `0x201000` initialized
  bytes and a memory size of `0x2207229`. The previous 16 MiB limit
  rejected it. The module now allows up to 48 MiB of writable memory
  while retaining a 16 MiB file limit per segment. Only zero-filled
  pages can increase the span allowance. See the [mapping checks](../../lab/irix-elfmap-relocation/README.md#large-writable-segments-in-performer).
  The launcher uses `-m 0 -x 0 -g 0 -W 640,480 esprit.pfb` from the
  Performer data directory. This checks a single-process viewer.

## Media and original IRIX comparison

Each release uses Foundation 1 and its own overlays. Inventor is on
Overlay 2 for 6.5.22 and Overlay 3 for 6.5.30. The
[disc profile](../../lab/impact-glx/demos.json) selects Performer 7
or 9 and the matching supporting files. The [Maze profile](../../lab/impact-glx/maze.json)
pins the common Inventor dependencies. The optional **Octane Demos 1.3 /
Octane2 Demos 1.0** disc lists 21 Octane launchers and four Octane2
demo directories. We took OctaneIntro, Shuttle and VKI from the Octane
set and Sphere from the Octane2 set. The test profile groups them
on the existing Demos page. SGI's full Octane package creates a
separate `OctaneDemos` page.
The `install` distribution on **General and Platform Demos 6.5.12,
disc 2** yielded the same 73 selected files byte for byte. The full
profile stages 101 checked files per release. Without the optional
disc the same process staged 28 files per release. Substituting
Foundation 2 as the Octane disc or 6.5.30 Overlay 3 for the 6.5.22 one
failed without leaving a partial output directory. The media, programs,
assets and licence files remain private.

On a disposable copy of original IRIX 6.5.30 on an emulated Octane, we
compared the cylinder, Jack in the Box text, Esprit, Sphere and Shuttle.
The same subjects appeared on XiriBSD. This was a visual check of the
specified scenes. We did not qualify every control, the full intro
sequence or its audio.

## Rendo and SGI colour tables

On disposable copies of both desktops we also tried the medical volume
demo. From the Octane disc we used `usr/demos/OCTANE/Rendo/bin/rendo3`,
both `cthead.test1*.IV` files, both `cthead.96*.tiff` volumes and
`cogniseis.small.rgb` in the matching `data` directory. Foundation 2
supplied `usr/lib/ifl/ifl_database` and five libraries under `usr/lib32` —
`libiflSGI.so`, `libiflTIFF.so`, `libtiff.so`, `libxtiff.so` and `libjpeg.so`.
We kept the existing `libifl.so` from each release. Mixing the Foundation
TIFF reader with newer TIFF libraries failed to load the images.

```sh
cd /emul/irix/usr/demos/OCTANE/Rendo
LD_LIBRARY_PATH=$PWD ./bin/rendo3 ./data/cthead.test1.sub2.IV ./data/cthead.test1.IV
```

IRIX showed a gold volume and wireframe. XiriBSD loaded both the
128×128×48 and 256×256×96 volumes, then showed a black viewport.
In two concurrent runs we dragged at 64 seconds. At about 142 seconds
both tests found 12,053 gold pixels in the [coarse view](2026-12-19-octane-rendo.png).
The viewport stayed unchanged for 30 seconds after a second drag.
Both boards recorded zero GE frames. A separate 6.5.30 run with
stock Xorg modules also showed the model after dragging, about 160
seconds after launch. These are observations of a slow first image.
We have yet to demonstrate interactive rotation.

With `MESA_DEBUG=1` the stock server logged `GL_INVALID_ENUM` for
`glDisable(GL_TEXTURE_COLOR_TABLE_SGI)` and `GL_INVALID_OPERATION` for
`glColorTable`. The latter always reports that error in this version of
`MesaLib.old/dist/src/mesa/main/colortab.c`. The [IRIS texture engine](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/src/dev/mgras/te1.rs)
models the lookup table for native IRIX. The XiriBSD stock control sent
zero GE frames. The errors show a compatibility gap, but the eventual
image rules out treating those errors as proof of a failed launch.
Rendo is excluded from both catalog profiles because of the delay.

All measurements are under IRIS. Physical Octane startup, firmware and
texture RAM behaviour remain unverified. No emulator changes were needed.
