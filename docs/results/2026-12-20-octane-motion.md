# Octane motion on High and Solid IMPACT

On the emulated 6.5.30 High IMPACT Octane, Shuttle advanced from
**2.05 to 3.00 visible changes per second**. OctaneIntro went from
**15.20 to 19.35**. These are 46% and 27% gains over the
[previous disks](2026-12-20-octane-pipeline.md#try-it). Original IRIX
6.5.30f still leads at 10.60 and 37.60 respectively.

![Shuttle during a drag on the 6.5.30 test disk at the default display gamma](2026-12-20-octane-motion.png)

## Try it

Run one command from the Xiri checkout on the lab workstation. Each
launcher saves changes in its own overlay. These are private regression
disks with the owner's Octane Demos 1.3, built from the separate December
18 IP30 disks. For a fresh installation see the [installation guide](../XIRI-INSTALLATION.md).

**6.5.30 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-motion-6.5.30-20261220/run-iris.sh
```

**6.5.22 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-motion-6.5.22-20261220/run-iris.sh --device impact@slot_a,model=high
```

Omit the board override on 6.5.22 for Solid IMPACT. It has no texture
RAM, so these two demos use software rendering. Maze can use the
geometry engine on both boards.

1. Press **Ctrl+P** if paused. Use `xiritest` in both xdm fields.
2. Open **Icon Catalog → Demos → Shuttle** and wait for the model.
   Hold the left mouse button and drag horizontally. Leave the whole
   window visible. **OctaneIntro** rotates the SGI logo on its own.
3. For the brightness of the [reference IRIX installation](2026-12-20-octane-pipeline.md#colour),
   run `/usr/X11R7/bin/xgamma -gamma 1.7` in winterm. Restore the
   default with `/usr/X11R7/bin/xgamma -gamma 1.0`.
4. Compare `vmstat -ev | grep 'hq4fb0 GE'` before and after the
   drag. On High IMPACT the textured and blended triangle counts
   should advance. The stationary first view can use software.
5. Exit the demo and use **Toolchest → System → Shut Down System**.

## Visible motion

Each cell gives the number of confirmed changes in 20 seconds and
the rate per second in parentheses.

| System | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| XiriBSD 6.5.22, High, previous | 41 (2.05) | 290 (14.50) |
| XiriBSD 6.5.22, High, new | 61 (3.05) | 381 (19.05) |
| XiriBSD 6.5.30, High, previous | 41 (2.05) | 304 (15.20) |
| XiriBSD 6.5.30, High, new | 60 (3.00) | 387 (19.35) |
| IRIX 6.5.30f under Xsgi, High | 212 (10.60) | 752 (37.60) |
| XiriBSD 6.5.22, Solid, previous | 33 (1.65) | 40 (2.00) |
| XiriBSD 6.5.22, Solid, new | 44 (2.20) | 45 (2.25) |

On 6.5.30 High IMPACT the median interval between confirmed Shuttle
changes fell from 484 to 317 ms. The corresponding logo intervals
were 69 and 53 ms. The IRIX medians were 85 and 28 ms.
The new desktop reached 28% of the original Shuttle rate and 51%
of the OctaneIntro rate in these samples.

There were fewer long pauses during a drag. On 6.5.30 High IMPACT,
14 of the previous 41 Shuttle intervals lasted at least half a second.
The new run had three such intervals out of 60. The 90th percentile
fell from 517 to 355 ms, although the longest pause increased from
577 to 735 ms. Original IRIX had no half-second pauses and its
longest interval was 195 ms. Each row represents one session.

The IRIS build (`6377124f`), R10000, 512 MiB RAM, 1280×1024 output,
two raster threads, observer and SGI executables match the
[previous comparison](2026-12-20-octane-pipeline.md#method). We
recounted the earlier XiriBSD and original IRIX traces from that
comparison, including the run on a disposable IRIX 6.5.30f disk
under Xsgi. We launched the new XiriBSD runs from Icon Catalog,
one guest at a time, with the linear display ramp. No physical
Octane was involved.

The observer follows a 300×300 interior region. It ignores the first
four seconds and records a new image after two consecutive matching
samples. A partial redraw can count. A static image counts once.
Shuttle gets 576 horizontal mouse events at 24 Hz, including warmup.
OctaneIntro gets no mouse input. During those 24 seconds on 6.5.30,
the geometry engine handled 1,709,548 Shuttle triangles and 1,109,550 logo
triangles. These counts include triangles with blending and textures.
Both textured demos on Solid IMPACT submitted zero triangles to the GE.

### Four raster threads

For one more pass we set `IRIS_MGRAS_ENGINES=4` on the same 6.5.30
High IMPACT disk and verified the four RSS threads in the running
emulator. In 20 seconds Shuttle showed 51 changes (2.55/s) and
OctaneIntro showed 401 changes (20.05/s). The two logo traces shared
479 consecutive images. In this pass the logo moved a little
faster and Shuttle moved more slowly. To try the same setting, prefix
the 6.5.30 command above with `IRIS_MGRAS_ENGINES=4`.
The launchers keep the two-thread default used for the IRIX comparison.

## What changed

### Mesa

An instrumented Shuttle drag showed 96,644 input vertices in one frame.
Many reused a position and normal. The projection still changed as
the user moved the model. A cache that checked all the shader constants
across draws gave no reliable speedup. The [new geometry code](../../lab/impact-glx/impact-geometry.h)
keeps its reuse local to a single draw and compares the six input
floats bit for bit.

* For a smooth, one-sided triangle list, project the vertices and check
  winding before lighting. Faces that softpipe would cull need no lighting.
* For two-sided quads and indexed triangles, keep Mesa's original
  diagonal and select front or back colours for each triangle. A
  clipped vertex hands the unsubmitted block back to Mesa.
* OctaneIntro sends short textured strips. Adjacent complete strips
  can share a vertex pass. Each strip restarts winding, and every
  vertex keeps its own texture coordinates, even at a seam.

### IP30 driver

[NetBSD PR 28](https://github.com/salvogendut/NetBSD-xiri/pull/28)
keeps the existing scene interface. Opaque, untextured triangles need
fewer FIFO words. When a texture matches a resident compact image
byte for byte and has the same dimensions, the driver can reuse its
format decision. Skipping the upload also requires the destination
pages and encoding to match. In 49 warm Shuttle frames the median
layout time fell from 7.52 to 3.60 ms. All 26 images matched each
time, including 21 with lossless RGBA4 storage.

For a black background the driver tracks the previous coverage on
each video page and clears colour and depth over both the old and
new bounds. Moving the window or writing to the page from 2D
invalidates that history. The CPU clears the uncovered background
while the geometry engine draws. It still waits for the GE before
starting DMA. A non-black scene such as Shuttle gets a full clear.

Separate diagnostic kernels replayed the same inputs through both
paths and compared the pixels with full-window DMA. These are
paired guest timings of part of the driver, in milliseconds, from
intermediate builds. The rows overlap and cannot be added.

| Experiment | Frames | Pixels checked | Median draw and read before | After |
| --- | ---: | ---: | ---: | ---: |
| Shuttle, short commands with full clear | 40 | 6,300,800 | 79.09 | 59.31 |
| Logo, short commands and bounded clear | 208 | 156,206,336 | 19.58 | 17.30 |
| Logo, background work during drawing | 168 | 126,166,656 | 21.23 | 19.43 |

The first logo comparison used a partial clear in 171 of 208 frames.
A separate 176-scan test timed `memcmp` at 3.85 ms and a hand-unrolled
comparison at 4.05 ms. We kept `memcmp`.

To separate presentation from the rest of the frame we also timed
64 successive swaps per demo on an intermediate kernel before the
background overlap. During the Shuttle drag, the median interval was
329 ms, with 87 ms inside the display callback and 240.5 ms outside
it. For the logo those medians were 54, 21.5 and 32 ms. We measured
each column independently. Time outside the callback includes the
application, Xorg, Mesa and scheduling. Faster display writes alone
cannot account for the difference from IRIX.

## Correctness

* We replayed the same Shuttle button press and movements on the old
  and new 6.5.30 High IMPACT disks. All 13 captures matched, with 11
  distinct views in the sampling region. We also compared a 515×426
  rectangle covering the window and controls at each step. No pixel
  changed between builds. The screenshot above is step 09.
* Including warmup, the previous and new High IMPACT logo traces
  shared 362 consecutive confirmed images on 6.5.22 and 377
  on 6.5.30. The two new releases shared 477 in a row. The traces
  sample the model, so this check complements the full-buffer tests.
* Both boards matched stock Mesa on nine GLX readbacks. The new
  [motion case](../../lab/impact-glx/glx-materials.c) checks culling,
  winding, lighting, texture seams, clipping and fallback. An independent
  interpreter audit covered six positional-light variants and 16,384
  two-light batches. The audit disables the new geometry shortcuts.
  The readbacks and the demo comparisons ran with them enabled.
* All 10 Solid and 16 High full-screen captures matched the mapped
  framebuffer. Tests included a reused black page and an intervening
  2D write. The High presentation check reported 99 texture loads and
  65 reuses. Solid reported zero of each. Both boards passed gamma
  reset, gears, obscured windows, pointer input and framed console checks.

## Desktop checks

Both releases passed CHD verification and three boots on separate
disposable overlays. Each ran all nine Demos entries, displayed the
red Esprit in SGI Performer, opened and ejected a read-only CD,
refused to eject a busy disc, ran the screen saver across logins and
shut down from the menu. The online checks transferred 32 MiB each
way and verified a retained file after reboot. Both desktops also
worked offline. The separate [IRIS PR 21](https://github.com/salvogendut/iris/pull/21)
build ran the 4Dwm and native ctwm checks at 1280×1024 on both images.
Its concurrent smoke tests are excluded from the rates.

The Maze drag ran for 30 seconds with one guest at a time. The
observer also checked the gold board colour.

| Default board | Previous changes/s | New changes/s | GE frames |
| --- | ---: | ---: | ---: |
| 6.5.22, Solid IMPACT | 25.60 | 28.30 | 853 |
| 6.5.30, High IMPACT | 25.97 | 28.37 | 855 |

## Reproduce the checks

Follow the [Octane lab instructions](../../lab/impact-glx/README.md)
with Xiri `ab671a91`, the IP30 kernel and matching module from NetBSD
`31abe2210c2` and the requested release of the SGI demos. Use separate
output directories for each test. The [measurement record](2026-12-20-octane-motion.json)
includes image and component hashes, observer counts, readbacks,
per-pose digests, intermediate timings and both IRIS revisions.

* Use `--octane-scenes --require-ge` on High IMPACT. Add
  `--board highimpact` on the 6.5.22 disk.
* Use `--octane-scenes` on the default Solid IMPACT board.
* Use `--shuttle-poses --require-ge` in a separate run on both
  6.5.30 disks. Compare the pose digests in `result.json`.
* Run the desktop qualification with `--maze-observer` and
  `--measure-redraw` on the default board.

## GE11 transform and lighting test

The desktop [loads identity matrices](https://github.com/salvogendut/NetBSD-xiri/blob/31abe2210c24ebc7b11ebe7c044e0212817e8816/sys/arch/sgimips/dev/hq4_render.c#L434-L442).
Mesa still projects and lights each model on the emulated R10000.
The [measured IRIS revision](https://github.com/salvogendut/iris/blob/6377124f275b3e419c10e844a25d565f4508fcbf/src/dev/mgras/gl.rs#L1423-L1442)
can transform and light vertices in its IMPACT implementation. We
verified that NetBSD can drive those operations directly with a
[separate diagnostic kernel](https://github.com/salvogendut/NetBSD-xiri/pull/29).

The left window used precomputed positions and colours. In the right
window the geometry engine mapped each object point `(x,y,z)` to
`(200+z,150+y,−x)`. A white material and two directional lights
produced blue on one triangle and red on the other. The half-length
normals had to rotate and normalise correctly to give full brightness.
The depth test chose blue in all 9,749 overlapping pixels.

On Solid and High IMPACT each 1280×1024 capture matched the
[existing reference](2026-12-18-octane-geometry.md) pixel for pixel.
With the board disabled the kernel detected zero boards. All three
runs reached a native shell and powered down cleanly. To repeat them
use the [geometry commands](2026-12-18-octane-geometry.md) with
`XIRI_IP30_HQ4_GL` from NetBSD `35116f740cc`. This kernel is for
testing only. Its result has no effect on the desktop rates above.

## Remaining work

The probe used two directional lights. Shuttle's
[lighting code](../../lab/impact-glx/impact-light.h) combines a
directional light with a point light and computes specular highlights.
[IRIS handles those terms](https://github.com/salvogendut/iris/blob/6377124f275b3e419c10e844a25d565f4508fcbf/src/dev/gl/light.rs#L234-L284)
in a different order from Mesa. Check the resulting colours on a real
Shuttle mesh before enabling GE lighting for the desktop.

Measure the total cost of sending one of Shuttle's smooth, untextured
meshes to GE11 with its matrix and lights. The desktop currently uses
the projected bounds to select depth strips. Moving the transform
can require submitting more triangles per strip. Compare the command
count, colours, coverage and time per frame with the current path
before extending the interface to a whole scene. Keep software reads
and fallback working when the window is obscured.
