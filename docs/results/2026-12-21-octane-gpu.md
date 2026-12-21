# Where Octane 3D runs and why the host GPU loses time

The Octane already sends parts of these two scenes to IMPACT. IRIS
can also run IMPACT's rasterizer on the workstation GPU. Enabling both
made **XiriBSD slower** on this machine. The NetBSD driver reads pixels back
from the board before every accelerated page flip. That forces repeated
synchronization with the Radeon. Original IRIX presented both scenes
without a guest DMA read in the sampled intervals. A separate
[Xsgi control](#forcing-indirect-glx-on-irix) also ran Shuttle
quickly through indirect GLX without hardware display lists.

**Start with framebuffer ownership in wsfb and the NetBSD HQ4 driver.**
Keep completed windows on the board where possible. Then address
repeated command submission and GLX and Mesa work on the R10000.
Keep the existing defaults until a candidate passes both performance
and image checks.

[Measurements, revisions and hashes](2026-12-21-octane-gpu.json) ·
[How to repeat the comparison](#repeat-the-comparison) ·
[Recommended work](#what-to-change)

## Matched desktop tests

Visible changes per second on the same emulated High IMPACT Octane.
Both columns use the Radeon to present the emulator window. The switch
changes where IRIS runs IMPACT rasterization. CPU means two host raster
threads. GPU means Vulkan compute on a Radeon 780M.

| Guest | Shuttle CPU | Shuttle GPU | OctaneIntro CPU | OctaneIntro GPU |
| --- | ---: | ---: | ---: | ---: |
| XiriBSD with 6.5.22 | 6.20 | 5.35 | 23.15 | 17.35 |
| XiriBSD with 6.5.30 | 6.45 | 5.30 | 23.15 | 17.65 |
| IRIX 6.5.30f with Xsgi | 14.00 | 16.50 | 58.70 | 59.85 |

These are fresh runs of both operating systems. The [previous
comparison](https://github.com/salvogendut/xiri/blob/9a63d471c0d711ca300f08e102eb6ad1443a0ed7/docs/results/2026-12-21-octane-submit.md#visible-motion)
used earlier Xsgi traces. Compare columns within this table. One
20-second sample per scene and configuration measures visible motion,
including possible partial redraws. It cannot certify complete frames
or distinguish small differences near the 60 Hz display limit.

### Host GPU counters

Deltas from `mgras stats` with GPU rasterization. The observer runs
for about 25 seconds including warmup. The counters cover more time
than the 20-second motion measurement.

| Guest and scene | Guest DMA reads | GPU readback syncs | Downloaded (MiB) | HQ list calls | IRIS gfx engine time |
| --- | ---: | ---: | ---: | ---: | ---: |
| XiriBSD 6.5.22 Shuttle | 3,013 | 2,882 | 211.9 | 0 | 21.7% |
| XiriBSD 6.5.30 Shuttle | 2,990 | 2,860 | 210.2 | 0 | 22.0% |
| IRIX 6.5.30f Shuttle | 0 | 0 | 0 | 409 | 62.8% |
| XiriBSD 6.5.22 OctaneIntro | 15,446 | 15,012 | 1,149.7 | 0 | 40.9% |
| XiriBSD 6.5.30 OctaneIntro | 15,705 | 15,264 | 1,167.4 | 0 | 41.8% |
| IRIX 6.5.30f OctaneIntro | 0 | 0 | 0 | 7,492 | 66.6% |

All six GPU samples recorded **zero display readbacks**. The requested
pixel pages were attributed to `dma-read`. The GPU mirror transfers
whole dirty pages, so their byte count can differ from the guest's
rectangle sizes. The last column divides the IRIS process's AMD
`drm-engine-gfx` time by elapsed time. With CPU rasterization this
ranged from 1.3% to 2.5%. The MIPS thread stayed busy in both modes
with idle parking off. It can also be polling or waiting on hardware.

The [HQ list counter](https://github.com/salvogendut/iris/blob/54a7fb22318714956207f456b6ba818d36803004/iris-mgras/src/hq3.rs#L1423-L1492)
counts board command lists. It cannot identify an application's
`glNewList` calls or prove how much geometry was reused. NetBSD
changes the XMAP display pointer directly, so the emulator's HQ swap
counter stays at zero even when the picture changes. The kernel
recorded 130 GE frames and 1,357,855 submitted triangles for Shuttle
on XiriBSD 6.5.30 with the GPU, and 443 frames and 1,013,918 triangles
for OctaneIntro. The matching CPU runs still issued 149 and 581 GE
frames and 3,427 and 20,553 DMA reads respectively. CPU rasterization
already has those pixels in host memory.

## Where a draw goes

1. Shuttle and OctaneIntro use SGI's OpenGL libraries. On XiriBSD,
   Xorg receives indirect GLX requests over a local X connection.
   [Direct and indirect GLX](https://registry.khronos.org/OpenGL/specs/gl/glx1.4.pdf#page=10)
   describe which process executes OpenGL. The server can drive
   a graphics board. The local socket used by these demos reduces
   transport overhead while retaining GLX.
2. Our [private Xorg and Mesa modules](../../lab/impact-glx/README.md#rendering-and-fallback)
   still start from the software driver. The emulated MIPS processor
   runs the application, GLX decoding, state handling and Mesa work
   such as clipping, face selection and preparation for software replay.
   [Shuttle's lighting path](2026-12-20-octane-transform.md#how-the-work-is-divided)
   uses projected bounds on the CPU to choose depth strips, then submits
   positions and normals to the geometry engine for transformation and
   lighting. The board also receives textures and blended triangles.
   The logo uses textured and blended triangles without that lighting path.
3. At swap, [wsfb](../../lab/impact-glx/impact-present.c) checks the
   drawable and sends an eligible scene to the [NetBSD HQ4 driver](https://github.com/salvogendut/NetBSD-xiri/blob/4fb6643ced2ee8f245735ba24f316ff304228869/sys/arch/sgimips/dev/hq4fb.c#L602-L738).
   It copies and validates vertices and materials. Texture contents
   can stay on the board between frames. Geometry still goes through
   the command FIFO for each frame. [The presentation code](https://github.com/salvogendut/NetBSD-xiri/blob/4fb6643ced2ee8f245735ba24f316ff304228869/sys/arch/sgimips/dev/hq4fb.c#L445-L558)
   waits for drawing, downloads the affected pixels in 16-row bands,
   maintains the CPU framebuffer and switches the visible page.
   Only one DMA transfer can be outstanding here.
4. IRIS emulates the [IMPACT command processor and geometry engine](https://github.com/techomancer/iris/blob/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249/docs/graphics/mgras.md#the-pipeline)
   on host CPU threads. These run separately from the emulated R10000.
   Its usual rasterizer also runs on host CPU threads. With
   [GPU rasterization](https://github.com/techomancer/iris/blob/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249/docs/graphics/mgras.md#on-the-host-gpu)
   the host GPU runs compute shaders for IMPACT raster operations and
   scanout. Command decoding, geometry and primitive setup still run
   on the host CPU. A [DMA read of dirty pixel pages](https://github.com/techomancer/iris/blob/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249/iris-mgras/src/wgpu/mod.rs#L823-L871)
   makes IRIS wait and copy those pages from GPU memory to its CPU mirror.

There are two different copies to consider. Direct window presentation
avoids downloading the finished display to the host. It cannot remove a
pixel read requested by the guest itself. Xorg expects its CPU-side view
of the desktop to stay valid when windows move, become covered, are read
or switch to software rendering.

## What an SGI client sees

A small n32 client linked to the owner's SGI libraries chose a
double-buffered RGBA visual with at least 16 bits of depth. It called
`glXCreateContext` with direct rendering allowed, then with it
disabled, checked `glXIsDirect` and read `GL_RENDERER` after
`glXMakeCurrent` on a window.

| Server and display | Direct allowed | Indirect requested | Renderer in both contexts |
| --- | --- | --- | --- |
| XiriBSD 6.5.22 and 6.5.30 Xorg, `unix:0` | Indirect | Indirect | `softpipe`, Mesa 19.1.17 |
| IRIX 6.5.30f Xsgi, `:0` | Direct | Indirect | `IMPACT/1/1/4`, SGI OpenGL 1.1 |

These are results for the probe. Individual applications can request
different visuals and contexts. Both GLX servers reported vendor
`SGI`. Neither that string nor the `softpipe` name describes the
private server-side acceleration in XiriBSD. [SGI's OpenGL
guide](https://irix7.com/techpubs/007-2392-003.pdf#page=142)
explains the extra protocol and context-switch work of indirect
rendering. The two modes can both use a graphics board.

### Forcing indirect GLX on IRIX

We repeated the GPU run on a fresh copy of the IRIX 6.5.30f disk with
`GLFORCEDIRECT=n` exported to the probe and both demos. The display
stayed `:0`. The probe now returned `direct=0` for **both** requests
and still reported `IMPACT/1/1/4`. The demos inherited the setting.
We did not instrument their internal contexts.

| Xsgi on the Radeon | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| Normal environment, visible changes/s | 16.50 | 59.85 |
| Indirect environment, visible changes/s | 19.85 | 55.65 |
| Indirect environment, HQ list calls | 0 | 6,912 |
| Indirect environment, DMA reads / GPU readback syncs | 0 / 0 | 0 / 0 |

One run per mode cannot establish that indirect rendering improves
Shuttle. It does show that a fast Shuttle run is possible without
HQ list calls and that both demos can move quickly in the indirect
environment. The extra protocol work merits profiling, but a direct
client is a poor first fix for the GPU slowdown.

## Driver time per accelerated frame

Separate boots with an instrumented NetBSD 11.99.11 IP30 kernel.
These values are **averages in guest milliseconds** for successful
geometry frames. The guest clock and host wall clock are different.
Do not subtract these values from the visible frame period.

| Desktop | Demo | Rasterizer | Frames | Prepare | Restore | Issue | Drain | Download | Flip |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 6.5.22 | Shuttle | CPU | 153 | 3.656 | 3.299 | 16.735 | 2.362 | 3.646 | 0.004 |
| 6.5.22 | Shuttle | GPU | 136 | 3.704 | 3.810 | 17.316 | 2.158 | 18.895 | 0.005 |
| 6.5.30 | Shuttle | CPU | 150 | 3.661 | 3.284 | 17.026 | 2.149 | 3.587 | 0.005 |
| 6.5.30 | Shuttle | GPU | 134 | 3.693 | 4.300 | 17.638 | 2.142 | 19.208 | 0.005 |
| 6.5.22 | OctaneIntro | CPU | 588 | 0.799 | 0.281 | 3.141 | 8.473 | 4.659 | 0.007 |
| 6.5.22 | OctaneIntro | GPU | 450 | 0.797 | 0.320 | 3.030 | 2.381 | 24.117 | 0.007 |
| 6.5.30 | OctaneIntro | CPU | 603 | 0.816 | 0.291 | 3.108 | 8.279 | 4.612 | 0.007 |
| 6.5.30 | OctaneIntro | GPU | 447 | 0.811 | 0.292 | 3.107 | 2.374 | 24.344 | 0.007 |

* **Prepare** includes copying inputs, verifying them, acquiring the
  lock and setting up texture layout. **Restore** covers board readiness,
  restoring the target page and computing affected bounds.
* **Issue** includes command setup, uploads, FIFO waits and drawing
  commands in `hq4_ge_draw`. **Drain** includes work on uncovered black
  areas of the CPU mapping and waiting for the board.
* **Download** includes restoring 2D state, DMA, CPU pixel conversion
  and a final idle wait. **Flip** updates XMAP and page tracking.
  Application code, GLX processing, Mesa and cleanup fall outside
  these intervals. Pending GPU work can be charged to the first read.

On 6.5.30, Shuttle's download grew by **15.6 ms** per frame with GPU
rasterization. Issuing the scene still cost about 17 ms in either mode.
For OctaneIntro, drain time fell by **5.9 ms**, but download time grew
by **19.7 ms**. Each page flip itself took less than 0.01 ms. This
identifies the first cost to remove when using the host GPU. It does
not explain the entire gap with Xsgi or predict performance after a
driver change.

## What to change

The measurements above describe the original synchronous driver.
[NetBSD PR 32](https://github.com/salvogendut/NetBSD-xiri/pull/32)
implements the first step below for the single-CPU emulated Octane.
The timing patch in this report targets the earlier kernel.

1. **Keep the displayed 3D window on IMPACT.** Start in NetBSD
   `hq4fb_present` and Xorg's `WsfbImpactSwap2`. Give the driver and
   Xorg an explicit region and generation for pixels whose newest
   copy lives on the board. Preserve both pages across flips. Make the
   desktop uploader skip those pixels until CPU access is required.
   Synchronize affected regions before a CPU read, a partial 2D
   update, a software cursor save, a move, an expose, loss of display
   ownership or software fallback. Full overwrites can discard the
   previous contents. A mapped framebuffer can also be accessed
   outside these hooks. Use a protected backing surface or keep eager
   synchronization whenever those accesses cannot be tracked. Simply
   deleting the download would give other clients stale pixels.
2. **Feed IMPACT in larger batches.** [The current emitter](https://github.com/salvogendut/NetBSD-xiri/blob/4fb6643ced2ee8f245735ba24f316ff304228869/sys/arch/sgimips/dev/hq4_gl.c#L74-L102)
   waits for an empty FIFO before bursts of at most 64 words. Compare
   a less restrictive FIFO watermark with validated, kernel-owned
   DMA command lists. The Xsgi indirect control shows why list counts
   alone are a poor target. Measure command issue time and total
   visible motion. Retain repeated geometry and state where possible,
   fence buffer reuse and keep DMA under kernel control.
3. **Move hardware submission earlier in Mesa.** Handle more draws at
   [Gallium's draw and resource interfaces](https://docs.mesa3d.org/gallium/context.html)
   before doing software vertex and replay work. Keep SGI clients
   working through indirect GLX. A native DRI driver would need a
   compatible user-space driver and kernel interface. SGI's direct
   client also expects IRIX graphics services. Turning on a DRI option
   in Xorg cannot supply those interfaces. Compare the remaining time
   between submissions with GLX decoding and application work before
   considering an IRIX direct client.

For the first experiment, keep the same High IMPACT scenes, emulated
CPU and presenter. Look for fewer `dma-read` bytes and GPU syncs per GE
frame, shorter downloads and faster visible motion. Retest both releases
with CPU and GPU rasterizers. Require [stock Mesa color and depth
comparisons](2026-12-18-octane-glx.md), X image reads, overlapping
windows, window moves, 2D drawing, cursor movement, mixed fallbacks,
repeated opens and logout. Include Solid IMPACT to check software
fallback and bring-up without texture RAM.

### Other applications and machines

The [XScreenSaver 6.17 checks](https://github.com/salvogendut/xiri/blob/3b560886b96a6837f3f405058d13421c466036f9/docs/results/2026-12-21-xscreensaver.md#what-reached-the-octane-board)
saw geometry submissions from six of ten programs on High IMPACT and
five on Solid. Stairs needs texture memory. Cage, Moebius, Hypertorus
and GLMatrix stayed in software on both. Current limits include
alpha testing, mipmaps, volume textures and partially covered windows.
A program with GE submissions may still draw other parts in software.

Indy, Indigo2 and O2 used software 3D for that suite. Indy's
[Newport path](../../lab/newport-glx/README.md) can accelerate
selected drawing after CPU work. Indigo2 has a different IMPACT host
interface. The Octane driver does not cover it or O2. These results are
for emulators. [Physical Octane GE firmware initialization](../SGI-DRIVER-REFERENCES.md#geometry-in-the-emulator)
still needs verification.

If the product goal is broad **host GPU acceleration on every emulated
model**, a separate virtual GPU is worth evaluating. A design along
the lines of [Mesa VirGL](https://docs.mesa3d.org/drivers/virgl.html)
would need a virtual device in IRIS, a NetBSD transport and resource
manager, a compatible Mesa driver and host rendering service, plus
buffer sharing with the desktop. It could move vertex and fragment
work to the host GPU across boards. It would only help emulated
machines, and applications would still run on the emulated CPU.

## Repeat the comparison

Use one guest at a time. These workstation commands use private
regression disks. The bundled emulator selection pins a build without
the GPU rasterizer. Set `XIRI_IRIS` to the newer build for **both**
measurements. The normal launcher uses a persistent overlay. Use
separate copies when comparing cold boots.

```sh
cd ~/Dev/xiri
export XIRI_IRIS="$PWD/.work/emulators/iris-xiri-54a7fb22/accelerated/iris" WGPU_BACKEND=vulkan
run=.work/native/xiri-ip30-impact-stream-6.5.30-20261221/run-iris.sh
"$run" --renderer wgpu --raster cpu
# After shutdown and closing the first emulator
"$run" --renderer wgpu --raster wgpu --gpu-present direct
```

For the 6.5.22 desktop use
`.work/native/xiri-ip30-impact-stream-6.5.22-20261221/run-iris.sh`
and append `--device impact@slot_a,model=high` to each launch. Its
default Solid IMPACT has no texture RAM. `--renderer wgpu` alone
selects the window presenter. Confirm the GPU raster run prints
`mgras: raster engine on the GPU` with the hardware adapter name.

* Log into 4Dwm and use **Icon Catalog → Demos**. Keep the whole
  window visible. Drag Shuttle horizontally, then close it and let
  OctaneIntro rotate. From winterm run `vmstat -ev | grep '^hq4fb0 GE'`
  before and after the animation. Look for increasing frame, texture
  and blend counters, plus lighting for Shuttle. In IRIS, sample
  `mgras stats` around the same interval. Keep screenshots outside
  the interval because requesting a picture can trigger a readback.
* For driver timings only, apply the
  [optional HQ4 patch](../../lab/impact-glx/hq4fb-timing.patch)
  at the root of a disposable NetBSD source tree at the revision
  in the [data file](2026-12-21-octane-gpu.json). Rebuild
  `XIRI_IP30_DESKTOP` and boot that kernel on private overlays.
  Divide each `GE us_*` delta by the `GE frames` delta and by 1,000
  to obtain guest milliseconds per successful submission. The lab
  patch compiled to the same `hq4fb.o` text as the timed kernel.
* For the recorded runs we used the
  [scene observer](https://github.com/salvogendut/xiri/blob/9a63d471c0d711ca300f08e102eb6ad1443a0ed7/lab/ip30-impact/measure-texture.py#L59-L83)
  with four seconds of warmup, a 20-second sample and one second
  of margin. Shuttle received 576 horizontal mouse events at 24 Hz
  across warmup and sample. OctaneIntro received none. Each change
  in the 300×300 interior had to persist for two consecutive polls.
  The data file contains counts and SHA-256 digests of the traces.
  The kernel sampling interval includes the final capture.
* The host used a Ryzen 9 PRO 8945HS, Radeon 780M and Mesa 26.1.5
  RADV on a private 1600×1200, 60 Hz Xwayland display. The Octane
  had one R10000, 512 MiB and High IMPACT at 1280×1024.
  `IRIS_MGRAS_ENGINES=2` applies to CPU rasterization. The GPU mode
  uses a single raster unit. We ran 6.5.30 GPU then CPU, 6.5.22 CPU
  then GPU and the native IRIX 6.5.30f desktop with both rasterizers.
  Only the diagnostic runs used a replacement kernel.
* XiriBSD used the [local GLX connection](https://github.com/salvogendut/xiri/pull/44)
  and [NetBSD compatibility module](https://github.com/salvogendut/NetBSD-xiri/pull/31).
  Original IRIX used a separate copy of the owner's installed Octane
  disk and Xsgi. We staged the same original Octane Demos 1.3 files
  in a temporary directory on that copy. All 71 files in the two demo trees matched
  the [manifest](../../lab/impact-glx/demos.json). XiriBSD launched
  as a desktop user from Icon Catalog. The IRIX control launched
  from the console against the logged-in display. There is no native
  IRIX 6.5.22 Octane measurement here.
* On December 21, the upstream check found
  [`6fdbccc3`](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249)
  already included in [IRIS PR 22](https://github.com/salvogendut/iris/pull/22).
  No additional merge was needed. The tested `54a7fb22` build has
  the same `iris-mgras` tree as the fork's `3d8d6158`. The paired
  boots exercised both rasterizers and the hardware presenter.
