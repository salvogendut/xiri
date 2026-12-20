# OctaneIntro on the emulated Octane

Use **High IMPACT** to see the original SGI logo turn with texture
mapping and blending. On Solid IMPACT the logo still runs in software
because the board has no texture RAM. All measurements here use IRIS.

![The original SGI OctaneIntro demo running under 4Dwm on XiriBSD](2026-12-19-octane-intro.png)

## Try it

Run one command from the Xiri checkout on the lab workstation. The new
disks keep the previous demo images and their overlays separate.

**6.5.30**, with High IMPACT by default

```sh
./.work/native/xiri-ip30-impact-intro-6.5.30-20261219/run-iris.sh
```

**6.5.22**, selecting High IMPACT for this boot

```sh
./.work/native/xiri-ip30-impact-intro-6.5.22-20261219/run-iris.sh --device impact@slot_a,model=high
```

1. Press **Ctrl+P** if IRIS starts paused. Use `xiritest` in both xdm fields.
2. In **Icon Catalog → Demos**, double-click **OctaneIntro**. Give the
   logo a few seconds to appear. Leave the entire demo window visible.
3. To check the rendering path, run `vmstat -ev | grep 'hq4fb0 GE'` in
   winterm before and after a few seconds of motion. Keep winterm clear
   of the demo. Watch the textured and blended triangle counts.
4. Quit the demo and choose **Toolchest → System → Shut Down System**.
   Wait for the guest to stop before closing IRIS.

Omit the 6.5.22 board override to compare with Solid IMPACT. These are
private regression images built with owner-supplied media. The
[build instructions](../../lab/impact-glx/README.md) cover the renderer,
the original demo discs and the disk checks.

## Visible motion

On the 6.5.30 High IMPACT disk the logo changed **142 times
in 20 seconds**, up from 7 and 10 changes on the previous build.
That is about 14–20 times as many visible changes. Original IRIX
still rotates the logo much faster. On 6.5.22 the same disk showed
139 changes on High IMPACT and 45 on Solid IMPACT. Solid IMPACT also
improved over the earlier disk, even with zero GE triangles.

| System and board | Changes in 20 s | Changes/s | Textured triangles during the run |
| --- | ---: | ---: | ---: |
| XiriBSD 6.5.30, High IMPACT | 142 | 7.10 | 372,214 |
| XiriBSD 6.5.22, High IMPACT | 139 | 6.95 | 365,924 |
| XiriBSD 6.5.22, Solid IMPACT | 45 | 2.25 | 0 |
| Earlier XiriBSD 6.5.30, High IMPACT | 7, 10 | 0.35, 0.50 | 0 |
| Earlier XiriBSD 6.5.22, Solid IMPACT | 8 | 0.40 | 0 |
| Original IRIX 6.5.30f, High IMPACT | 763 | 38.15 | Unavailable on Xsgi |

We launched the unmodified application through Icon Catalog and left
the pointer outside the logo. The observer sampled every second pixel
along each axis of a 300×300 region starting at screen position (452, 326).
It ignored the first four seconds and counted new images that survived
two consecutive polls during the next 20 seconds. A partial redraw can
count and a short-lived image can be missed. These numbers describe
visible motion. The GE counters span a slightly longer interval that
includes the warmup and the final screenshot.

The [earlier measurements](https://github.com/salvogendut/xiri/blob/72cab2c521f1889e01de5f5ab02a366bcb2c483e/docs/results/2026-12-19-octane-scenes.md)
include the original IRIX 6.5.30f comparison and the software controls.
Use the [scene observer](https://github.com/salvogendut/xiri/blob/72cab2c521f1889e01de5f5ab02a366bcb2c483e/lab/ip30-impact/measure-texture.py)
with `--octane-scenes` for the two-demo test. We measured OctaneIntro
alone on the new disks. The timing runs used one guest at a time,
one R10000, 512 MiB RAM, an unscaled 1280×1024 display and two IRIS
raster threads. See the [measurements and hashes](2026-12-19-octane-intro.json).

## Where the time went

1. **Depth and stencil.** The application clears colour and depth between
   frames while retaining an eight-bit stencil in the same word as the
   24-bit depth value. Mesa used a second mapping for that clear, which
   made the buffer ineligible for deferred drawing. The
   [IMPACT path](../../lab/impact-glx/impact-mesa.h) now clears just the
   depth bits in the existing mapping. It can reuse a previous clear if
   the intervening geometry never reached the software depth buffer.
2. **Line overlay.** A few lines at the end of the frame used to force
   the entire scene back to software. Mesa still chooses the covered
   pixels. Each pixel of a supported thin line now consumes one triangle
   in the same ordered batch. The original software spans remain
   available for readback and fallback. These two changes alone gave
   **74 visible changes in 20 seconds** on High IMPACT with each release.
3. **Lighting.** Guest profiling then pointed to the vertex interpreter.
   The [transform code](../../lab/newport-glx/transform.h) matches the
   exact two-light programs with and without texture coordinates. It
   computes the normal transform and lighting in the same order as the
   interpreter. Other shaders keep their previous paths. In separate
   instrumented 6.5.22 runs the median interval between swaps fell from
   266 to 133 ms. The median time in the IMPACT presentation callback
   stayed near 32 ms.

Shuttle still exceeds the two-image and 8,192-triangle limits. It needs
multiple ordered batches that keep depth across texture changes.

## Next performance check

The [December 20 follow-up](2026-12-20-octane-dispatch.md) records the
frame timings, new disks and paired measurements for this check.

The 6.5.30 result is still about 19% of the visible motion measured on
original IRIX. Start by measuring how much time each frame spends in
indirect GLX command processing, Mesa vertex and triangle setup, and
IMPACT presentation. The 6.5.22 timing above makes the work before
presentation the first place to look. Measure those stages within the
same frames so the timings can be compared directly.

Repeat the 20-second test with instrumentation off on both High IMPACT
disks and the original IRIX 6.5.30f reference. Keep the emulator version,
raster thread count, window position and sampling region fixed. Check
the texture, lighting and line overlay as well as motion. Repeat the
Maze drag on the previous and new disks to check the High IMPACT result
below.

## Regression checks

* On both boards the [packed depth probe](../../lab/impact-glx/glx-packed.c)
  matched stock Mesa byte for byte for displayed RGB, back-buffer RGBA,
  depth and stencil. Three swaps used the GE. A stencil write, a depth-only
  clear and a line crossing the batch limit each forced a software swap.
  All eight output files matched stock Mesa on each board.
* With transform auditing enabled on the installed 6.5.30 disk, the
  specialised code agreed with the interpreter through 131,072 textured
  and 2,048 untextured two-light vertices. A separate 6.5.22 comparison
  with and without the lighting optimisation matched 82 consecutive
  confirmed images in the sampled region. The same sequence took 22.01
  seconds with interpreted lighting and 11.45 seconds with the new code.
* The transform code is shared with Indy. We built the separate Newport
  driver and ran it on disposable copies of both Indy releases. All six
  common readbacks matched stock Mesa. During the Maze drag, the one-light
  transform matched through 262,144 vertices and the direct emitter
  matched through 8,192 batches on each. We excluded all audit runs from
  the performance measurements.
* Both CHDs passed verification and three cold boots. Tests covered
  the nine catalog demos, clock, CD-ROM, Qix, menu shutdown, the serial
  port, online and offline operation, 32 MiB transfers, disk and clock
  persistence, and 1280×1024 sessions for 4Dwm and ctwm.
* In separate 30-second Maze drags the board stayed gold. The observer
  saw 610 changes on Solid IMPACT 6.5.22 (20.33/s) and 560 on High
  IMPACT 6.5.30 (18.67/s). The [previous disks](2026-12-19-octane-materials.md)
  measured 21.87 and 20.90 per second respectively. The High IMPACT
  run fell below the 20/s target. Single runs cannot establish the cause.
* In the first 6.5.22 run, the Maze observer recorded 628 changes
  (20.93/s). A later click in the window stacking test failed to bring
  winterm forward within ten seconds. The harness stopped the guest.
  The figures above use the complete rerun on a fresh overlay.
