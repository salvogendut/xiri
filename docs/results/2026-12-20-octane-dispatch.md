# OctaneIntro frame times on High IMPACT

The [next comparison](2026-12-20-octane-pipeline.md) covers the faster
OctaneIntro path, accelerated Shuttle and display gamma on both releases.

The animated SGI logo on the 6.5.30 desktop went from **144 to 195
visible changes in 20 seconds** on the same emulated High IMPACT Octane.
That is an increase of 35%. Original IRIX 6.5.30f reached 734 in
the same test. XiriBSD now shows about 27% of the reference motion.

![The original SGI OctaneIntro logo running on the 6.5.30 XiriBSD desktop](2026-12-20-octane-dispatch.png)

## Try it

Run one command from the Xiri checkout on the lab workstation. These
private regression disks use the owner's SGI media. Each has its own
writable overlay. The [December 19 disks](2026-12-19-octane-intro.md)
remain available for comparison.

**6.5.30 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-dispatch-6.5.30-20261220/run-iris.sh
```

**6.5.22 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-dispatch-6.5.22-20261220/run-iris.sh --device impact@slot_a,model=high
```

Press **Ctrl+P** if paused. Use `xiritest` in both xdm fields. Open
**Icon Catalog → Demos → OctaneIntro** and leave the whole window
visible. To check for acceleration, compare the textured and blended
triangle counters from `vmstat -ev | grep 'hq4fb0 GE'` in winterm
before and after a few seconds of motion. Keep winterm clear of the
demo. Quit the demo, choose **Toolchest → System → Shut Down System**
and wait for IRIS to stop.

Omit the board override on 6.5.22 to try Solid IMPACT. It has no texture
RAM, so the logo uses software rendering. Both disks include the
[nine catalog demos](2026-12-19-octane-materials.md). The
[lab instructions](../../lab/impact-glx/README.md) cover building the
modules, staging the original SGI discs and repeating the checks.

## Visible motion

| System | December 19 disk | December 20 disk | New changes/s | Textured triangles on new disk |
| --- | ---: | ---: | ---: | ---: |
| XiriBSD 6.5.30, High IMPACT | 144 | 195 | 9.75 | 512,286 |
| XiriBSD 6.5.22, High IMPACT | 148 | 194 | 9.70 | 509,960 |
| XiriBSD 6.5.22, Solid IMPACT | 45 | 47 | 2.35 | 0 |

All counts in the two disk columns are changes over 20 seconds, measured
on December 20. The original IRIX reference showed 36.70 changes per
second. These are individual runs.

The [measurement record](2026-12-20-octane-dispatch.json) includes
disk and component hashes, the scanout counts and the graphics engine
(GE) counters. We used one emulated Octane at a time, with an R10000,
512 MiB of RAM, 1280×1024 video, two raster threads and the same IRIS
build (`6377124f`). Each measurement started on a fresh overlay with
timing and audit probes off. The separate
[IRIS upstream test](../FORKS.md#iris-upstream-updates) used a newer
emulator and is excluded from the comparison.

Both XiriBSD releases launched the original demo from Icon Catalog. The
reference ran the identical executable from the Octane Demos 1.3 disc
on a disposable copy of original IRIX 6.5.30f under Xsgi. We launched
it from its demo directory there. The window started at (100, 100).
After four seconds of warmup the observer counted changes in a 300×300
region at (452, 326) for 20 seconds. An image had to persist across
two samples. This counts visible motion, including some partial redraws.
It can miss frames. GE deltas also include the warmup interval. Use
`--scene OctaneIntro` in the
[measurement tool](../../lab/ip30-impact/measure-texture.py) to run
the logo alone.

## Image comparison

On High IMPACT, the previous and new disks produced **166 consecutive
matching image hashes** on 6.5.30 and **174** on 6.5.22. The two new
releases also shared 228 consecutive hashes. We compared the 300×300
region over the full 24 seconds, retaining a hash once it appeared
twice in a row and dropping repeated values. This checks the sequence
of poses independently of playback speed. Solid IMPACT shared 40
image hashes, with a longest matching sequence of three. Its two
runs showed 45 and 47 changes, too close to establish a speedup.

The texture, shading and thin signature at the bottom right remain
visible. The logo looks darker under Xorg. The mean RGB of the
nonblack pixels in the opening 1004×748 drawable was about (71, 60, 62)
on both December 19 and 20 High IMPACT disks, versus (118, 106, 109)
on original IRIX. Solid IMPACT averaged (71, 60, 62) too.
The captures show different poses. This comparison
documents a pre-existing difference and cannot identify its cause.

## Where the time goes

A separate instrumented 6.5.30 High IMPACT run sampled 32 frames.
The median interval between swaps was **104.53 ms**. Rendering commands
and presenting the result both take substantial time.

| Work in the guest | Median ms | Included work |
| --- | ---: | --- |
| GLX Render requests | 56.84 | All three requests, including the Mesa draws below |
| ↳ Outside softpipe draw calls | 26.02 | Dispatch, GL state, immediate-mode input and other work |
| ↳ Inside softpipe draw calls | 29.75 | 8.25 ms transforming batched vertices, 14.09 ms emitting their primitives and 7.35 ms of other draw work |
| GL finish before swap | 0.07 | Completion of pending GL work |
| Swap and presentation | 31.67 | The drawable swap through the IMPACT presentation callback |
| Outside Render and swap | 15.59 | Gaps between requests, client work and scheduling |

The rows use independent medians. The two indented rows break down
the first one. They do not measure pure dispatch or hardware time.
We timestamped the start and end of each GLX Render request, finish and
swap on the guest monotonic clock. For every eighth Mesa swap we timed
`softpipe_draw_vbo`, the batched transform and the renderer's
`draw_arrays`. Matching the DRI swap timestamp to its enclosing GLX
swap showed a one-swap offset between the counters. All 32 matches
after the first 16 swaps had the draw calls inside the third Render
request. The temporary profiling code is absent from both disks.

## What changed

* **Xorg.** In 63 command samples, three Render requests carried 14,537
  commands (210,088 bytes) per frame. Normal, texture coordinate and
  vertex vectors accounted for 14,123 commands. The
  [private GLX decoder](../../lab/impact-glx/impact-dispatch.h) calls
  the current GL dispatch table directly for those three exact native
  formats after request bounds checks. Swapped clients, other commands
  and other lengths use the ordinary decoder. The private module binds
  its own entry points and dispatch tables because NetBSD's Xorg also
  exports GLX symbols.
* **Mesa.** The [vertex code](../../lab/newport-glx/vertex-batch.h)
  accepts packed position, normal and optional texture coordinates for
  the two known two-light programs. It checks the input offsets, bounds
  and output layout, and falls back on clipping or unsupported inputs.
  In the profile, 181–183 strips per frame took this path.
* **IMPACT.** The [renderer](../../lab/impact-glx/impact-mesa.h) saves
  sorted vertex data and the flat shading colour. It constructs software
  triangle edges and interpolation planes only when needed, using
  Mesa's own functions. A readback or a later unsupported draw can still
  recover the colour and depth buffers after the application changes
  its textures. Thin lines retain their original pixel coverage.

Two exploratory 6.5.30 runs help put these changes in context. The
private GLX decoder and vertex batching together gave 182 visible
changes in 20 seconds. Deferring triangle setup as well gave 191. Those
runs used temporary modules on the previous disk. The table above uses
the installed modules. Single runs cannot isolate the contribution of
each optimization.

## Regression checks

* On both IMPACT boards all eight readbacks matched stock Xorg. The
  extended [materials probe](../../lab/impact-glx/glx-materials.c)
  checks smooth and flat shading, texture replacement and deletion
  before readback. The packed depth test took the GE path three times
  and fell back three times on each board. The tests also exercised
  glxgears, covered windows and moves.
* The private GLX decoder reported actual use in both guests. The
  [host test](../../lab/impact-glx/check-dispatch.c) covers every 16-bit
  length for all three commands and every opcode at the two supported
  lengths, including byte-swapped clients.
* On High IMPACT each release matched at least 262,144 textured vertices
  against Mesa's interpreter and at least 8,192 batches against the
  ordinary vertex emitter. On emulated Indy, both releases matched
  six stock readbacks and at least 262,144 one-light vertices.
* The two new disks each passed three cold boots. Tests covered all
  nine catalog demos, SGI Clock, CD-ROM, Qix across logins, shutdown
  from the desktop and Toolchest, serial I/O, network transfers of
  32 MiB each way, disconnected boot and disk and clock persistence.
  Separate logins covered both 4Dwm and ctwm at 1280×1024.

The 30-second Maze drag uses the same scanout observer. We repeated
it on both generations of each default disk.

| Maze | Previous changes/s | New changes/s | New changes in 30 s |
| --- | ---: | ---: | ---: |
| 6.5.22, Solid IMPACT | 11.17 | 11.67 | 350 |
| 6.5.30, High IMPACT | 21.77 | 22.63 | 679 |

Both High IMPACT runs exceeded 20 changes per second. Both Solid
IMPACT runs were below the 20.33/s recorded on the December 19 disk
the day before. The same-day comparison shows no loss with the new
renderer. All four runs passed the gold board and blue pixel checks.
Only one guest was running during each observed drag. A previous guest
could still be logging out during the next boot.

On the previous and new Solid disks, the kernel recorded 669 and 701
GE submissions by the end of the session, while the observer saw 335
and 350 visible changes during the 30-second drags. A submission does
not guarantee a distinct displayed pose. The counters cover different
intervals, so this ratio alone cannot identify dropped frames.

An additional isolated 6.5.22 boot reached winterm but did not show
the gold board in 80 seconds. The harness stopped the guest without
changing the base disk. This attempt produced no drag measurement.
On a fresh overlay with no other guest running from power-on, the
retry recorded **688 changes in 30 seconds (22.93/s)** and 690 GE
submissions by the end of the session. The same disk can reach the
target with a similar number of submissions. These tests do not establish
why its rate varied. To investigate, align individual input events,
GE submissions and displayed images on one timeline.

## Remaining work

To narrow the gap to Xsgi, split the 26 ms outside softpipe drawing
between command handling, immediate-mode input and GL state updates.
Time GE submission and completion separately inside the 32 ms swap.
The transform alone accounts for about 8 ms. Reducing that cost alone
would leave most of the gap in place.

[Shuttle](2026-12-19-octane-scenes.md) still draws in software. It
needs more than two images and 8,192 triangles per frame. The next
renderer change for that demo needs to preserve depth and transparency
order across batches when changing textures.
