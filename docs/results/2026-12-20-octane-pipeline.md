# Shuttle and OctaneIntro on XiriBSD and IRIX

On an emulated 6.5.30 High IMPACT Octane, **Shuttle advanced from
4 to 41 visible changes in 20 seconds**. OctaneIntro went from
189 to 304. Original IRIX 6.5.30f reached 212 and 752 in the same
test. Comparing the same poses also explained why both models looked
darker under Xorg. The IRIX installation used a display gamma of 1.7.

![SGI Shuttle on XiriBSD 6.5.30 with the IRIX display gamma](2026-12-20-octane-pipeline.png)

## Try it

Run one command from the Xiri checkout on the lab workstation. Both
private images contain the owner's SGI demos. Their launchers keep
manual changes in separate overlays. The [previous images](2026-12-20-octane-dispatch.md#try-it)
remain available.

**6.5.30 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-pipeline-6.5.30-20261220/run-iris.sh
```

**6.5.22 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-pipeline-6.5.22-20261220/run-iris.sh --device impact@slot_a,model=high
```

1. Press **Ctrl+P** if paused. Use `xiritest` in both xdm fields.
2. To match the brightness in the screenshot, run
   `/usr/X11R7/bin/xgamma -gamma 1.7` in winterm. It changes the entire
   display. Use `/usr/X11R7/bin/xgamma -gamma 1.0` to restore the default.
3. Choose **Icon Catalog → Demos → Shuttle**. Wait for the teal Octane
   model, then drag horizontally with the left mouse button. Keep the
   window fully visible. **OctaneIntro** rotates the SGI logo without
   input.
4. To check for acceleration, run `vmstat -ev | grep 'hq4fb0 GE'` before
   and after moving the model. Watch the textured and blended triangle
   counts and texture reuse. The initial stationary Shuttle frame used
   software on both boards. Dragging exercised High IMPACT. An obscured
   window can fall back to software.
5. Exit the demo and use **Toolchest → System → Shut Down System**.

Omit the board override on 6.5.22 to try Solid IMPACT. This board lacks
texture RAM. Both textured scenes still run there in software.

## Visible motion

Each entry is the number of changes in a 300×300 interior region over
20 seconds. The rates in parentheses are changes per second. A partial
redraw can count and repeated identical frames count once.

| High IMPACT | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| 6.5.22 XiriBSD, previous | 4 (0.20) | 194 (9.70) |
| 6.5.22 XiriBSD, new | 41 (2.05) | 290 (14.50) |
| 6.5.30 XiriBSD, previous | 4 (0.20) | 189 (9.45) |
| 6.5.30 XiriBSD, new | 41 (2.05) | 304 (15.20) |
| 6.5.30f original IRIX under Xsgi | 212 (10.60) | 752 (37.60) |

On 6.5.30 the median time between confirmed changes during a Shuttle
drag fell from 5,245 to 484 ms. IRIX managed 85 ms. The corresponding
logo intervals were 102, 69 and 28 ms. These intervals describe motion
on screen. They exclude the delay before the first image appears.
The longest gaps on the new disk were 577 ms in Shuttle and 122 ms
in OctaneIntro. The respective Xsgi gaps were 195 and 45 ms. On this
run, XiriBSD achieved 19% of the original Shuttle rate and 40% of
the OctaneIntro rate.

On the default 6.5.22 Solid IMPACT board, Shuttle reached 33 changes
and OctaneIntro reached 40. Both ran in software. The logo had
reached [47 changes on the previous disk](2026-12-20-octane-dispatch.md).
We did not repeat that Solid IMPACT control in this comparison.

On High IMPACT the new 6.5.30 run submitted 1,156,218 triangles during the
Shuttle drag and 876,058 during the logo animation, including warmup.

The previous rows are fresh runs of the [merged disks](2026-12-20-octane-dispatch.md).
The [JSON record](2026-12-20-octane-pipeline.json) includes the CHD,
driver, program, observer trace and readback hashes. The
[lab instructions](../../lab/impact-glx/README.md) cover reproducing the
builds and measurements. Add `--octane-scenes --require-ge` for the
new High IMPACT runs. The test checks each demo for completed frames,
blending and texture draws.

### Method

We used the same IRIS `6377124f` build with R10000, 512 MiB, two raster
threads and 1280×1024 output. Each timed run had the host to itself
among IRIS guests. This comparison covers emulation. No physical
Octane was tested. The separate [IRIS integration](../FORKS.md#iris-upstream-updates)
boot checks use another build.

The executable hashes match the owner's Octane Demos 1.3 disc on both
release lines. On XiriBSD we opened both applications from Icon Catalog.
On a disposable copy of the original IRIX installation we launched
them from their demo directories under Xsgi. We disabled pointer
acceleration, used the same 576 horizontal mouse events at 24 Hz for
Shuttle, and let OctaneIntro animate. The observer skips four seconds
of warmup, then requires two consecutive matching samples to count a
new image. The region follows the client window. The IRIX Shuttle
window opened 32 pixels farther right and down. All XiriBSD timings
use the linear display ramp. Colour checks ran separately.

We also compared the sequence of logo poses across all 24 seconds.
After filtering for stable, distinct hashes, the previous and new
High IMPACT runs shared 228 consecutive images on 6.5.30 and 236 on
6.5.22. The two new High IMPACT releases shared 364. This comparison
uses the sampled region. The colour checks below cover separate poses.

## Shuttle

Shuttle draws roughly 24,000 triangles with 26 images. The old
interface accepted 8,192 triangles and two images. Attempting to split
the scene at each material change would also have required keeping its
depth and blending order intact.

* Mesa now submits one ordered scene to
  [the IP30 driver](https://github.com/salvogendut/NetBSD-xiri/pull/26).
  The driver validates up to 32,768 triangles and 32 images, checks the
  full layout against 4 MiB of TRAM and retains the two older interfaces.
  It uses RGBA4 only where all four channels survive the conversion
  exactly.
* The board keeps a kernel-owned copy of its last texture set. A matching
  slot requires the same destination pages, storage format, dimensions
  and identical bytes. A new userspace pointer alone cannot prove that
  a texture changed or stayed the same. A failed copy, one edited texel
  and repacked pages all have dedicated tests.
* Mesa batches only complete, adjacent, smooth, filled polygons when
  their state permits the same triangulation. Large independent triangle
  arrays run in chunks of at most 4,095 vertices. The original code handles
  any remaining input. Six positional-light programs now have specialised
  implementations checked against the Mesa interpreter.

## Where the time goes

A separate instrumented build measured **95.67 ms** per Shuttle upload
before texture reuse and **0.0015 ms** for the check after a warm upload.
The kernel still copies and validates user data. That cost rose from
14.95 to 19.60 ms. Median time in the scene request fell from 180.88
to 94.67 ms. These are guest times over five and six warm samples,
respectively. They cover only part of each frame.

OctaneIntro sends 14,537 GLX commands per frame, including 4,680
normal, texture and position groups. The private decoder now recognises
both attribute orders. Mesa can copy checked runs into its existing
vertex buffer. Changes in attribute format, display-list compilation
and the vertex that would fill the buffer take Mesa's ordinary path.
The geometry engine can reuse two vertices of an adjacent strip when
winding, material and every vertex attribute match.

In a 36-frame intermediate profile, the median time inside GLX rendering
outside softpipe draws fell from 26.02 to 11.99 ms compared with the
[earlier profile](2026-12-20-octane-dispatch.md#where-the-time-goes).
Presentation fell from 31.67 to 23.85 ms. This probe predates the final
Mesa strip and lighting changes. The motion table uses the installed
drivers with instrumentation disabled.

For a black clear, the driver reads only the conservatively projected
horizontal span in each 16-row band. It clears the rest in both
software copies. Other clear colours retain full readback. The following
diagnostic builds rendered the same geometry twice before presenting.

| Comparison | Verified frames | Result |
| --- | ---: | --- |
| Strips and bounded readback vs separate triangles and full readback | 180 | All pixels matched. The driver read 38,044,800 of 135,178,560 pixels and omitted 715,628 duplicate vertices. |
| Texture reuse and shorter FIFO wait vs forced upload and original wait | 248 | All 167,848,384 pixels matched. |
| DMA display lists vs programmed writes | 232 | All 154,052,096 pixels matched. |

The shorter wait gave essentially identical median logo draw times
(23.06 and 23.07 ms). DMA display lists took **83.19 vs 64.74 ms** for
Shuttle and **17.15 vs 15.88 ms** for the logo in a paired comparison
after the first four-frame group of each scene. The driver keeps the
original wait and programmed submission. Ordinary [2D DMA uploads](2026-12-18-octane-uploads.md)
remain enabled.

## Colour

Compare the stationary model under [Xsgi on IRIX](2026-12-20-octane-shuttle-xsgi.png),
[stock Xorg on XiriBSD](2026-12-20-octane-shuttle-stock.png) and
[the new Xorg modules at gamma 1.7](2026-12-20-octane-pipeline.png).
All three screenshots show the emulated display at its original resolution.

The original 6.5.30f installation reports 1.7 in
`/etc/config/system.glGammaVal`. We read the emulated IMPACT DAC and
decoded the active 5-bit-per-channel buffer. Expanding each channel to
eight bits and applying Xsgi's 10-bit ramp reproduced every displayed
pixel in the stationary Shuttle sample. The display ramp explains most
of the difference.

The table reports mean absolute error per colour channel on a 0–255
scale against Xsgi. We measured the actual display after setting
`xgamma`. Xorg starts at 1.0 to preserve the existing appearance of
the rest of the desktop.

| Model | Pixels compared | Stock Xorg at 1.0 | New Xorg modules at 1.7 |
| --- | ---: | ---: | ---: |
| Shuttle at rest | 100,724 | 42.09 | 4.99 |
| OctaneIntro at matched orientation | 132,378 | 45.61 | 3.59 |

* Shuttle uses the same 338×298 crop of the stationary model. The
  corrected image matches the predicted Xorg gamma transform of the
  earlier linear Xorg capture in every channel.
* For the logo we selected a stable stock Xorg pose, then chose the
  closest black/nonblack silhouettes from the Xsgi and accelerated
  runs. The 1004×748 silhouettes differed from the target at 1,375 and
  175 pixels respectively. We scored colour only where all three
  images contain the logo. Xsgi averaged (118.04, 107.27, 109.60).
  Accelerated Xorg averaged (117.96, 107.24, 109.56). Applying the
  same gamma to the stock image predicts the accelerated result to
  within 0.53 levels on average. Edge coverage, precision and the
  slight pose difference can still affect individual pixels.

The private wsfb driver reads all three Xorg gamma ramps and passes
them to the IP30 framebuffer driver. The kernel writes the DAC only
in graphics mode and restores a linear ramp on return to the console.
Both boards passed a separate test of all 256 intensities with
different red, green and blue ramps, followed by an exact reset.

## Regressions caught by the tests

* Adding the subnormal `0x000000e0` to `0x3e410565` exposed a bad
  forward branch in the NetBSD MIPS software floating-point path.
  One operand order returned `0x3e000001`, the other `0x3e000000`.
  Both should return `0x3e410565`. After the label fix, the same
  `t_single_add_tiny` case went from four failed checks to a pass.
  We ran the MIPS test case directly in the guest. The full ATF suite
  was outside this run. An independent signed and reversed-operand
  probe went from 80 failures to zero.
* The first R10000 build passed the GLX pixel tests, then SGI
  Performer terminated Xorg on both releases. We reproduced the
  crash on a new login. The fault sites in Mesa were an `MSUB.S`
  and a branch with `MADD.S` in its delay slot. The compiler emitted
  718 four-operand instructions despite `-ffp-contract=off`. The private
  Octane build now uses `-mno-madd4` and checks the linked driver with
  objdump. The guard rejected the failed build and accepted the new
  one. Both desktops subsequently displayed the red Esprit and
  continued to the next demo.
* All eight native GLX readbacks matched stock on both boards. The
  [materials test](../../lab/impact-glx/glx-materials.c) crosses GLX
  requests and vertex-buffer wraps, replays a display list, checks
  inherited attributes, and exercises 221 polygons and an 8,193-vertex
  triangle list. The [presentation test](../../lab/ip30-impact/present.c)
  covers a vacated black area, a texture seam, rejected addresses,
  a one-texel edit and a changed page layout. It counted 99 texture
  uploads and 65 reuses on High IMPACT and zero of each on Solid IMPACT.
* In an instrumented session using the installed driver, all six Shuttle
  lighting programs matched Mesa. Audit checkpoints included 262,144
  vertices for the common positional light and 1,048,576 for the
  textured two-light logo. On each Indy release the shared transform
  changes passed six stock comparisons, 262,144 one-light vertices
  and 8,192 audited batches. Host checks covered 198 tests and the
  GLX and packed-word probes under address and undefined-behaviour
  sanitizers.

## Desktop checks

Each new disk passed three cold boots with its default board. Both
verified the installed components, the real-time clock across restarts,
32 MiB transfers in each direction, file retention and an offline
boot. Both ran all nine demos from Icon Catalog, opened a read-only
CD, refused a busy eject, then ejected and reloaded the disc. We
checked SGI Clock, screen saver settings across logout, and both
shutdown menus. Both 4Dwm and native ctwm came up at 1280×1024.

The two disks also passed login, restacking, Maze, logout and shutdown
on the separate IRIS integration build `32368d77`. In the first
concurrent 6.5.22 run, the file manager remained on top after a click
to raise winterm. A fresh boot passed the same test. These concurrent
runs are excluded from the motion tables.

The 30-second Maze drag used the same observer on each default board.
The earlier column uses the [previous measurements](2026-12-20-octane-dispatch.md#regression-checks),
including the isolated 6.5.22 retry. That same older Solid IMPACT disk
also recorded 11.67 changes/s in a separate boot. Both new runs cleared
20 changes/s. A single run per board cannot establish a lasting speedup.

| Maze | Previous changes/s | New changes/s | New GE frames |
| --- | ---: | ---: | ---: |
| 6.5.22, Solid IMPACT | 22.93 | 25.60 | 772 |
| 6.5.30, High IMPACT | 22.63 | 25.97 | 782 |

## Remaining work

The High IMPACT results still leave a substantial gap to Xsgi.
Shuttle spends time rebuilding nearly the same geometry for each
motion event. Measure how much of that input can survive a matrix
change, then compare the transform, submission and readback costs
on the same frames. For the logo, measure the wait for the back page
separately from copying it. Check the original applications and the
stock readbacks after each change. These measurements give no reason
to enable the slower DMA display-list experiment.
