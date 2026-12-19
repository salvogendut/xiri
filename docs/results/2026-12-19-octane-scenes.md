# Shuttle and OctaneIntro before packed depth support

On the [original demo build](https://github.com/salvogendut/xiri/commit/9ad2790954c3bc4d858d8fa2f2c591f2f9876ff6)
both demos drew in software inside Xorg. The IMPACT geometry engine (GE)
received **zero frames and zero triangles** on both XiriBSD desktops.
Shuttle ran out of texture slots. OctaneIntro used a depth format that
the driver could not handle and finished with lines. These measurements
document the baseline for each demo.

[Test disks and launchers](2026-12-19-octane-materials.md) ·
[Repeat the test](../../lab/impact-glx/README.md#measure-textured-motion) ·
[Measurements and hashes](2026-12-19-octane-scenes.json)

## What appeared on the screen

Each number counts visible changes inside the model in **20 seconds**.
The original IRIX and XiriBSD 6.5.30 runs used the same emulated High
IMPACT Octane. The 6.5.22 disk defaults to Solid IMPACT.

| Guest and renderer | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| Original IRIX 6.5.30f, Xsgi | 211 | 763 |
| XiriBSD 6.5.30, IMPACT modules | 2 | 7 |
| XiriBSD 6.5.30, stock Xorg modules | 3 | 9 |
| XiriBSD 6.5.22, IMPACT modules | 5 | 8 |
| XiriBSD 6.5.30, IMPACT modules, repeat | 5 | 10 |
| XiriBSD 6.5.30, stock Xorg modules, repeat | 4 | 8 |

We sampled a 300×300 interior at the same coordinates on each desktop.
Shuttle received 24 horizontal mouse movements per second with the left
button held outside that area. OctaneIntro ran untouched. Xorg sometimes
took about two seconds to move the pointer off the logo after launch.
We discarded the first four seconds of every 24-second recording and
started counting from the first image confirmed after that point.

Each new image had to persist for two polls. Partial redraws can count
and identical images can be missed. These counts measure visible motion.
They cannot establish a precise swap rate or rank the two software paths
from such small samples.

Comparing only the first and last screenshots can also miss motion.
In a separate stock run Shuttle rotated back to its starting pose.
Just seven pixels exceeded the difference threshold at the end, but
the number of predominantly blue sampled pixels had changed by 1,957
between confirmed images. The test accepts either kind of evidence
and still requires the model in both screenshots.

## Where the time goes

On separate disposable boots we logged the first rejected triangle, texture
state, clear operations, line calls and swaps inside Mesa. During an
18-second motion sample on 6.5.30, Xorg accumulated 17.30 guest CPU seconds
for Shuttle and 17.31 for OctaneIntro. The respective clients accumulated
0.10 and 0.05. CPU readings bracketed the observer run.

| Instrumented run | Median interval between swaps | Median time from first triangle to swap |
| --- | ---: | ---: |
| Shuttle, 6.5.22 | 5.44 s | 5.41 s |
| Shuttle, 6.5.30 | 6.09 s | 6.06 s |
| OctaneIntro, 6.5.22 | 3.62 s | 3.52 s |
| OctaneIntro, 6.5.30 | 3.45 s | 3.39 s |

The medians exclude empty swaps and the first scene draw. The diagnostic
builds add overhead, and the intervals use the guest clock. Almost all
the delay occurs before Mesa presents the image. Faster framebuffer
copies alone would leave most of this cost in place.

### Shuttle

In every recorded rotation frame, [Mesa](../../lab/impact-glx/impact-mesa.h)
queued 140 triangles using two 256×256 images. Triangle **141** needed
the third image. `impact_snapshot` had no free slot. Mesa drew the queued
triangles in software and continued the frame there. This also happened
on High IMPACT with texture memory.

* The [HQ4 interface](https://github.com/salvogendut/NetBSD-xiri/blob/3cef37476d9815da36d7084387f741100b2d4d24/sys/arch/sgimips/dev/hq4io.h)
  accepts 8,192 triangles per frame. Shuttle submitted 23,989–24,076
  triangles to softpipe per rotation frame.
* The detailed 6.5.22 trace counted 26 distinct image versions per frame.
  At four bytes per texel, keeping them all resident would take 4,849,664
  bytes (4.625 MiB). The [emulated texture memory](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/src/dev/mgras/te1.rs#L203)
  on High IMPACT holds 4 MiB. Solid IMPACT has no texture RAM.
* The 512×128 and 1024×128 images exceed the [sampler's 256-pixel
  limit](../../lab/impact-glx/impact-texture.h). A luminance image also
  requires replicating a single channel into RGB.

Shuttle needs ordered batches that can change resident textures without
losing the colour buffer, depth history or transparency order. Simply
raising the texture count would leave the other limits in place.

### OctaneIntro

The first triangle already falls back. The application clears colour and
depth to start a frame, preserving stencil in a packed 24-bit depth and
8-bit stencil buffer (`Z24S8`). Softpipe's `sp_clear.c` handles this with
`util_clear_depth_stencil`. The [original IMPACT path](https://github.com/salvogendut/xiri/blob/9ad2790954c3bc4d858d8fa2f2c591f2f9876ff6/lab/impact-glx/impact-mesa.h)
requires a full depth clear recorded in the tile cache and a private
`Z32_UNORM` buffer. Neither condition holds.

The logo fits the current geometry budget at 2,048–2,088 triangles.
The detailed trace showed one 128×128 texture and **79 depth-tested
line segments** after the triangles. The current GE interface handles
triangles only. A change to the depth format alone would still leave
the final lines to draw.

These observations make OctaneIntro the smaller first change. Its
acceptance tests need to cover stencil preservation across a depth
clear, the final lines and their depth tests, stock pixel readback,
GE counters and visible motion.

## Reproduction notes

The two XiriBSD disks and the original IRIX test used the same 71 files
from the owner's Octane Demos 1.3 disc, checked by SHA-256. We ran the
originals from temporary storage under Xsgi and launched the XiriBSD
copies from Icon Catalog. Each run used a separate disk overlay. The
stock control restarted xdm with the stock Xorg modules on the same
6.5.30 disk. The logging builds ran on separate overlays.

Use the [recorded emulator and display settings](2026-12-19-octane-materials.json)
with one R10000, 512 MiB RAM and an unscaled 1280×1024 display.
The lab's `--octane-scenes` option measures the XiriBSD display and GE
counters without instrumenting Mesa. The trace details above came from
temporary logging in `sp_setup_tri`, `sp_setup_line`, `softpipe_clear` and
`drisw_swap_buffers`. All results are from IRIS emulation.
