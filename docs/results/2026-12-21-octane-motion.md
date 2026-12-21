# Shuttle and OctaneIntro on the emulated Octane

**OctaneIntro improved 4.6%. Shuttle was effectively unchanged.**
With High IMPACT and Vulkan, the selected driver raised OctaneIntro
from 35.05 to 36.68 visible changes per second. Shuttle went from
7.23 to 7.26. The original IRIX 6.5.30f desktop reached 59.93 and
17.70 respectively on the same emulated Octane.

The driver shares work within a draw and keeps Mesa's ordinary flush
path. We excluded the persistent mesh cache from draft PR 48 and
removed a flush shortcut that slowed Shuttle on the desktop.
No changes to NetBSD, IRIS or the SGI applications were required
for this comparison. Performance on a physical Octane remains untested.

We also found why a horizontal drag can appear to stall while
rendering continues. Shuttle sometimes draws the same view as it
reverses direction. A circular drag avoids that particular pause.

[Measurements and build hashes](2026-12-21-octane-motion.json) ·
[Try the disks](#try-the-disks) ·
[Driver details](../../lab/impact-glx/README.md#preparing-textured-strips)

The host was a Ryzen 9 PRO 8945HS with a Radeon 780M. IRIS emulated
one R10000, 512 MiB and a 1280×1024 display on a private 60 Hz
Xwayland screen. We counted a change when two consecutive polls of
the same 300×300 interior confirmed a new RGB image. The first
stable image established the baseline. A partial redraw can count
if it lasts long enough. All Shuttle drags used 24 PS/2 events per
second and kept the cursor outside the observed region.

## One-minute comparisons

We measured each scene for a minute, starting four seconds after
motion began. Each row is a new boot of the same single-CPU emulated
Octane with High IMPACT and Vulkan. The two XiriBSD pairs ran in
opposite orders. The previous disk is the
[December 21 geometry build](2026-12-21-octane-submission.md).
The demos ran one after the other, Shuttle first. We used the same
circular drag on each system. OctaneIntro ran without input.

| Desktop in run order | Shuttle changes/s | Shuttle p95 | OctaneIntro changes/s | OctaneIntro p95 |
| --- | ---: | ---: | ---: | ---: |
| IRIX 6.5.30f with Xsgi | 17.70 | 72.96 ms | 59.93 | 22.83 ms |
| Selected XiriBSD 6.5.30 (1) | 7.30 | 170.20 ms | 36.68 | 34.76 ms |
| Previous XiriBSD 6.5.30 (2) | 7.23 | 170.60 ms | 34.97 | 36.55 ms |
| Previous XiriBSD 6.5.30 (3) | 7.23 | 169.79 ms | 35.13 | 36.59 ms |
| Selected XiriBSD 6.5.30 (4) | 7.22 | 171.85 ms | 36.67 | 34.86 ms |

The rates count stable changes seen in the window. The p95 column
gives the 95th percentile of intervals between changes. Shorter is
better. The Xsgi control uses the 60 Hz host display. OctaneIntro
reaches its refresh rate, so this test cannot measure how much faster
the client might render.

| Two-boot means | Previous | New | Change | New as a share of Xsgi |
| --- | ---: | ---: | ---: | ---: |
| Shuttle | 7.233 | 7.258 | +0.3% | 41.0% |
| OctaneIntro | 35.050 | 36.675 | +4.6% | 61.2% |

OctaneIntro gained 103 visible changes in one minute and 92 in the
other. Its pooled 95th percentile dropped from 36.57 to 34.80 ms.
Shuttle gained four changes in the first pair and lost one in the
second. Its pooled 95th percentile went from 169.92 to 170.50 ms.
No interval in these five circular drags exceeded 250 ms. Both pairs
showed an OctaneIntro gain. Two boots per build tell us little about
longer-term variability.

As a check, we recounted the same samples with one and three matching
polls instead of two. The OctaneIntro gain was 4.66% with one poll
and 4.47% with three. All five Shuttle counts stayed the same.

### What reached the graphics board

The host and board counters span the whole 65 seconds, including
warmup and the final second outside the timed interval. The XiriBSD
rows give the mean of the two boots. A thread at 100% occupied one
host CPU. The GPU column measures graphics engine time reported for
IRIS by the host driver. Thread and GPU activity can overlap.

| Scene and system | MIPS thread | JIT compiler | HQ thread | GPU | HQ display lists | GPU readback syncs |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Shuttle, Xsgi | 99.4% | 81.1% | 72.8% | 66.7% | 1,124 | 0 |
| Shuttle, previous XiriBSD | 99.4% | 93.5% | 10.1% | 25.8% | 0 | 119.5 |
| Shuttle, selected XiriBSD | 99.4% | 91.6% | 10.2% | 25.9% | 0 | 117 |
| OctaneIntro, Xsgi | 99.6% | 24.7% | 29.3% | 68.6% | 19,495 | 0 |
| OctaneIntro, previous XiriBSD | 99.5% | 97.1% | 10.6% | 64.2% | 0 | 0 |
| OctaneIntro, selected XiriBSD | 99.5% | 96.7% | 11.1% | 64.4% | 0 | 0 |

With Shuttle, XiriBSD kept the emulated CPU busy while the GPU
worked for about a quarter of the sample. With Xsgi, the HQ command
processor and host GPU were both busier. Xsgi used hardware display
lists and showed no readback synchronizations. XiriBSD sent commands
through registers and occasionally read pixels back. Neither needed a
scanout copy. OctaneIntro already avoided those synchronizations.

An HQ display list is a command stream for the board. A Mesa display
list contains OpenGL operations replayed by Xorg. The zero in the HQ
column says nothing about how many Mesa lists were played. The earlier
[same-scene transport test](2026-12-21-octane-submission.md#sending-the-same-scene-several-ways)
found little benefit in sending the same commands as HQ lists. The
next useful measurement is the guest time spent on the reads Shuttle
still requests and which OpenGL operations cause them.

### Short runs on both releases

Each cell is one 20-second observation on the new disk. Shuttle used
the normal horizontal sweep here. CPU and Vulkan refer to the IRIS
rasterizer. Both kept the wgpu display and selected High IMPACT,
including on 6.5.22. Treat these runs as checks of both paths.

| IRIX desktop | Shuttle CPU | Shuttle Vulkan | OctaneIntro CPU | OctaneIntro Vulkan |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22 | 6.30 | 7.25 | 27.70 | 37.00 |
| 6.5.30 | 7.05 | 7.00 | 28.65 | 36.70 |

## Why Shuttle sometimes appears to pause

A repeated orientation adds a frame to the submission count and
nothing to the visible change count. We compared the same relative
mouse movements in original IRIX and the two 6.5.30 builds from
[draft PR 48](https://github.com/salvogendut/xiri/pull/48). Each row
gives visible changes per second over 20 seconds. We returned the
model to its home view between attempts.

| Gesture | IRIX with Xsgi | Previous XiriBSD | Both draft changes |
| --- | ---: | ---: | ---: |
| 48 px across and back each second | 17.60 | 7.25 | 6.80 |
| Same distance, half the speed | 17.90 | 7.20 | 7.15 |
| 15 px radius circle each second | 18.50 | 7.10 | 6.95 |
| Drag for half a second and release | 0 | 0 | 0 |

In four earlier one-minute sweeps, 56 of 60 visible intervals over
250 ms ended less than 150 ms after a scheduled direction change.
The longest gap between observer polls was 20.34 ms. A temporary
Mesa build then compared consecutive frames' HQ4 lighting records
byte for byte, including the model-view and projection matrices.
It logged the interval between offers to Xorg, triangle counts and
the pointer position at submission. The application may have read
the pointer earlier.

| 42-second drag | Changes | Gaps over 250 ms | Repeats including warmup | Longest submission interval after startup |
| --- | ---: | ---: | ---: | ---: |
| Sweep | 286 | 10 | 11 | 199.56 ms |
| Circle | 295 | 0 | 0 | 185.69 ms |
| Half-speed sweep | 299 | 1 | 1 | 186.25 ms |

One sweep repeat was in warmup. The other ten aligned with all ten
long visible intervals in sequence, after accounting for the repeated
views. Submissions continued 127–186 ms apart at those points. We used
sequence order because the observer used the host clock and Mesa used
the guest clock. The maximum excludes the first two submissions of each
gesture. The circular drag eliminated those pauses and still produced
only 7.02 changes per second. Most of the gap to Xsgi remains.

## Display-list playback

A 32-second Shuttle profile found 108.01 ms in 39 outer display lists
per frame. This included 99.32 ms replaying 111 vertex buffer lists.
Mesa spent 68.97 ms drawing and 18.89 ms preparing state. Vertex
constant updates took 6.64 ms, including 3.52 ms loading the values.
Presentation took 26.16 ms. These are nested timings with independent
medians over 185 frames. The extra clock reads slow down the diagnostic.
We used uninstrumented builds for the desktop comparisons.

### Changes we kept

- **Two-light strips.** The driver shares a colour only for bit-identical
  normals in the matched directional-light program. It can reuse
  projection if the positions also match. Each corner keeps its own
  texture coordinates. In the previous draft's timing log, OctaneIntro
  used a median 4,628 strip vertices per frame and zero vertices from
  its mesh cache. Strip preparation fell from 3.30 to 2.14 ms. All 61
  complete blocks were faster. The mesh cache is absent from this PR.
- **Texture and quad reuse.** The first accepted triangle acquires the
  image for the group. In a quad, two surviving triangles can share
  two packed corners. A culled first half cannot supply those corners.
  This saved a median 0.35 ms in Shuttle quad setup, faster in 32 of
  38 blocks. OctaneIntro strip setup saved 0.43 ms, faster in all 61
  blocks. No new state survives a draw.

### Changes we dropped

Reading common matrix columns directly and avoiding a redundant clear
of an empty constant buffer made state loads faster in only 9 of 45
blocks. The paired median was 0.14 ms slower. We also tried skipping
flushes when the draw pipeline was empty. The guard checked the
renderer, frontend, next stage, vertex buffer and primitive callbacks.
Parameter changes still triggered rebinding. It skipped a median 1,145
of 1,148 requested walks per Shuttle frame.

A temporary host test compared the old and new flush functions with
modeled callbacks across 14,336 combinations of pipeline state and
flags. The results matched, including callback resets and parameter
invalidation. It skipped 462 walks in that model. Both the ordinary
build and the AddressSanitizer and UndefinedBehaviorSanitizer build
passed.

| Instrumented Shuttle with flush guard | Median paired saving | Blocks faster |
| --- | ---: | ---: |
| State preparation | 0.70 ms | 30/36 |
| Vertex buffer list playback | 1.64 ms | 30/36 |
| Outer display lists | 1.69 ms | 27/36 |
| Frame interval | 2.22 ms | 25/36 |

In each 44-second trial, A and B alternated inside one guest in
eight-frame blocks, A B B A B A A B. The interval ends at the recorded
submission. We excluded the first 16 submissions, used complete blocks
with a following sample and took the median of the paired differences
between block medians. Logs retained at most the last 500 entries per
scene. The 56-second exploratory test balanced the matrix and flush
options independently. Consecutive frames can show different poses.

**The flush saving did not carry over to Shuttle on the desktop.**
Two clean boots of that experiment averaged 6.975 changes/s against
7.158 for the previous driver, down 2.6%. Both run orders were slower.
OctaneIntro improved from 34.658 to 35.992. We kept the normal Mesa
flush path after the following check.

### Isolating the changes

We booted the same 6.5.30 kernel by TFTP, installed a driver on a
disposable overlay and measured one minute of Shuttle with the same
circular drag. Each row adds one change. The first and last driver
hashes match the two builds in the flush comparison.

| Driver | Changes | Changes/s | p95 | Gaps over 250 ms |
| --- | ---: | ---: | ---: | ---: |
| Previous driver | 436 | 7.27 | 171.72 ms | 0 |
| Add strip reuse | 439 | 7.32 | 168.54 ms | 0 |
| Add image and quad reuse (selected) | 436 | 7.27 | 171.79 ms | 0 |
| Add the idle flush check (dropped) | 426 | 7.10 | 173.12 ms | 0 |

The selected driver matched the control in this trial. The slowdown
returned when we added the guard. One boot per variant cannot separate
code layout, compilation and scheduling effects. This is enough
evidence to leave the optimization out of the selected build.

## Validation

- Both SGI executables and all their data came from Octane Demos 1.3.
  All 71 files in the reference disc archive matched the SHA-256
  manifests of the two new disks, the two previous disks and the
  6.5.30 draft. The original IRIX tests used a disposable disk
  and extracted this archive into a temporary directory.
- The standalone Xiri branch passed 209 host tests. A second tree with
  [local GLX transport](https://github.com/salvogendut/xiri/pull/44)
  passed 212. The source checksums and patched cross-builds passed in
  both trees. The linker printed the existing libm compatibility warnings
  for `cabs` and `cabsf`.
- On Solid IMPACT with 6.5.22 and High IMPACT with 6.5.30, both
  builds matched stock Mesa on all ten readbacks. The expanded case
  covers [collapsed quads and texture filter changes](../../lab/impact-glx/README.md#preparing-textured-strips).
  The remaining nine files matched the previous build. All four guests
  restored the console and halted.
- During the flush experiment an instrumented driver compared the two
  strip transformations on the same input. It checked the acceptance
  decision and the full transformed output for accepted batches.
  It also recomputed packed triangles with a fresh image lookup and
  compared the material and three vertices. The totals below cover
  both applications in each boot. No comparison found a mismatch.

| High IMPACT audit | Strip batches | Transformed vertices | Packed triangle comparisons |
| --- | ---: | ---: | ---: |
| 6.5.22 CPU | 2,734 | 2,449,382 | 1,184,303 |
| 6.5.30 Vulkan | 3,485 | 3,120,104 | 1,471,997 |

The 6.5.30 desktop comparison used [13 fixed views](../../lab/ip30-impact/compare-shuttle.py)
of Shuttle. Each comparison covered 2,852,070 pixels in the 515×426
window crops. The previous and new drivers matched on CPU and Vulkan.
Both rasterizers also matched each other on the new disk. No pixel
differed in any of the three comparisons.

The two selected disks descend from the December 21 geometry disks.
Only `impact/swrast_dri.so` changed in the component manifest. The test
configuration retains the kernel from
[NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31),
the local GLX transport and the Vulkan build from
[IRIS PR 22](https://github.com/salvogendut/iris/pull/22).
The standalone source patch builds independently. The rates above
include the local transport.

Both replacement CHDs passed verification and the
[three-boot desktop check](../../lab/impact-glx/README.md#exercise-icon-catalog-and-the-rest-of-the-desktop)
on their default boards. The online checks transferred 32 MiB in each
direction. Each disk also booted offline, with a working IRIX 4Dwm
session and a separate NetBSD ctwm session. The original disks were
unchanged.

## Try the disks

These are local regression images for an emulated Octane. Both commands
choose High IMPACT. Run one at a time from the Xiri checkout.

**IRIX 6.5.22 desktop**

```sh
./.work/native/xiri-ip30-impact-motion-6.5.22-20261221/run-gpu.sh
```

**IRIX 6.5.30 desktop**

```sh
./.work/native/xiri-ip30-impact-motion-6.5.30-20261221/run-gpu.sh
```

Press **Ctrl+P** if paused. Enter `xiritest` in both xdm fields. Open
**Icon Catalog → Demos → Shuttle** and drag the teal model with the left
button. Try a short horizontal sweep and a small continuous circle.
Keep the whole window visible. **OctaneIntro** rotates the logo on its
own. Prefix either command with `XIRI_RASTER=cpu` to use the CPU
rasterizer in the same wgpu window. Use **Toolchest → System → Shut
Down System** before switching disks.

### Repeating the measurements

Use an isolated 1600×1200 X display with Vulkan, one guest and a
disposable overlay. Start from the checkout containing the new harness.
The harness checks the emulator and the image against the manifest.

```sh
lab=lab/ip30-impact
work=$(mktemp -d)
cc -O2 lab/newport-glx/observe-window.c -o "$work/observe" -lX11
export IRIS_IDLE=0 IRIS_NO_IDLE=1 IRIS_MGRAS_ENGINES=2 WGPU_BACKEND=vulkan
sed 's/^SAMPLE = 20$/SAMPLE = 60/' "$lab/measure-texture.py" > "$work/minute.py"
PYTHONPATH="$lab" python3 "$work/minute.py" \
    --bundle .work/native/xiri-ip30-impact-motion-6.5.30-20261221 \
    --emulator .work/emulators/iris-xiri-54a7fb22/accelerated \
    --observer "$work/observe" --output "$work/orbit" \
    --board highimpact --raster wgpu --require-resident \
    --octane-scenes --shuttle-path orbit
```

This sets the same one-minute interval in a temporary copy. Run
`python3 "$lab/measure-texture.py"` with the same arguments for the
usual 20-second interval. Use a fresh output directory for each run.
The combined harness also used `--require-local` from PR 44 to check
the display connection. Replace `orbit` with `sweep` or `slow` to
change the drag.

The short four-gesture probe advanced the angle continuously on
each system. For the one-minute comparisons, the harness repeated
the same 24 integer steps to prevent rounding errors from accumulating.
