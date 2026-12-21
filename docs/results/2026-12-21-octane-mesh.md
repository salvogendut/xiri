# Reusing Octane meshes and preparing textured strips

**Keep the previous disks for Shuttle.** In both 6.5.30 Vulkan comparisons,
OctaneIntro ran faster and Shuttle ran slower. Over 120 seconds per
build, OctaneIntro gained **4.5%** in visible changes and Shuttle lost
**4.7%**. The slowest 5% of Shuttle updates took at least 287 ms on
the new disk, up from 206 ms. With only two boots per build, the
size and cause of that slowdown need further checks.

The paired driver measurements show a saving of **1.12 ms** in
Shuttle projection and **1.13 ms** in OctaneIntro strip preparation
per frame. For Shuttle that saves less than 1% of the typical frame
interval. We should time the remaining display-list work and the
long pauses before adopting this build. The changes use the existing
IMPACT commands. [Host GPU geometry and paravirtualization](../ROADMAP.md#future-iris-graphics-experiments)
remain separate IRIS experiments.

[Measurements and build hashes](2026-12-21-octane-mesh.json) · [Try the disks](#try-the-disks) · [Driver details](../../lab/impact-glx/README.md#reusing-positions-and-preparing-textured-strips)

## Visible motion

| Desktop | Shuttle CPU | Shuttle Vulkan | OctaneIntro CPU | OctaneIntro Vulkan |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22, previous | 6.10 | 6.35 | 25.60 | 31.65 |
| 6.5.22, new | 6.60 | 5.75 | 25.60 | 31.75 |
| 6.5.30, previous | 6.35 | 6.05 | 24.05 | 19.20 |
| 6.5.30, new | 6.65 | 6.40 | 27.00 | 34.35 |
| IRIX 6.5.30f, Xsgi | 14.00 | 16.50 | 58.70 | 59.85 |

These are stable visible changes per second. The observer checked
every second pixel along both axes in a 300×300 area inside each window.
We counted a change after two consecutive identical samples.
This can include partial redraws. We warmed up for four seconds and
measured 20 seconds. Shuttle received a horizontal drag at 24 Hz.
OctaneIntro rotated by itself. Each run used one
emulated R10000 with 512 MiB and High IMPACT, including on 6.5.22.
Both rasterizers used the same private 60 Hz display. The CPU
rasterizer used two host threads. Vulkan ran on a Radeon 780M.

The previous rows are the [earlier measurements on this host](2026-12-21-octane-submission.md#visible-motion).
On 6.5.22 the short Shuttle run got slower with Vulkan and faster with
CPU rasterization. With Vulkan the median wait between changes grew
from 150 to 159 ms. The kernel recorded 132 deferred frames, down
from 143, with both disks using the IMPACT lighting path. We
repeated just Shuttle on two fresh boots in reverse order, with
the same Vulkan settings, drag and 20-second interval. The new
disk gave **6.65** and the previous disk **6.65** visible changes
per second. The first drop did not repeat, but these two pairs are
insufficient to rule out smaller changes.

The [Xsgi comparison](2026-12-21-octane-resident.md#visible-motion) used
the same emulated High IMPACT board with original IRIX 6.5.30f. There
is no equivalent 6.5.22 Xsgi measurement. These are emulation results.
The physical Octane still needs separate validation.

### Longer comparison

The previous 20-second OctaneIntro Vulkan sample on 6.5.30 was unusually
slow. Its earlier [minute-long repeat](2026-12-21-octane-submission.md#checking-the-slower-6530-run)
gave 32.35 changes per second. We repeated the disk comparison with
one guest at a time in both orders. Each row gives three successive
sections of one continuous minute, followed by its overall rate.
Each boot measured Shuttle and then OctaneIntro.

| 6.5.30 Vulkan, in run order | First 20 s | Next 20 s | Last 20 s | Full minute |
| --- | ---: | ---: | ---: | ---: |
| Shuttle, previous (1) | 5.95 | 5.95 | 5.95 | 5.95 |
| Shuttle, new (2) | 5.55 | 5.85 | 5.50 | 5.63 |
| Shuttle, new (3) | 6.15 | 6.20 | 6.35 | 6.23 |
| Shuttle, previous (4) | 6.20 | 6.60 | 6.70 | 6.50 |
| OctaneIntro, previous (1) | 30.00 | 29.30 | 28.70 | 29.33 |
| OctaneIntro, new (2) | 31.50 | 31.75 | 31.70 | 31.65 |
| OctaneIntro, new (3) | 34.20 | 34.20 | 34.10 | 34.17 |
| OctaneIntro, previous (4) | 33.60 | 33.75 | 33.60 | 33.65 |

Across the two one-minute runs for each build, Shuttle averaged
**6.225 → 5.933** visible changes per second and OctaneIntro averaged
**31.492 → 32.908**. On the candidate, the emulated CPU thread used
99% of one host core during Shuttle. IRIS’s JIT compiler
thread used another 96% of a core and the graphics command
thread used 10%. The GPU graphics engine was active
23% of the time for Shuttle and
64% for OctaneIntro. The utilisation counters
include warmup and the final sampling second.

The table below gives the wait between visible changes, in milliseconds.
The 95th percentile shows the slower updates. We pooled complete gaps
from the two minute-long traces per build. We excluded the partial
intervals at the start and end of each run and used the nearest rank
for the 95th percentile.

| 6.5.30 Vulkan | Median gap, previous | Median gap, new | 95th percentile, previous | 95th percentile, new |
| --- | ---: | ---: | ---: | ---: |
| Shuttle | 151.1 | 155.4 | 205.8 | 287.3 |
| OctaneIntro | 29.9 | 28.6 | 41.8 | 40.7 |

## Why the demos take different paths

The first probe compared each input batch with the same draw slot
in the preceding frame. It compared all vertex bytes and the 16-bit
indices of indexed lit faces when present. It checked the combined
model-view and projection matrix separately. Counts below are weighted
by vertices fetched. The first four captured frames were excluded.

| 6.5.30 High IMPACT | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| Captured frames used | 86 | 496 |
| Median vertices fetched per frame | 96,626 | 4,684 |
| Vertices in identical input batches | 8,123,812 of 8,309,836 | 0 of 2,323,260 |
| Vertices with both identical input and matrix | 386,504 | 0 |
| Median cost of comparing and refreshing full copies | 5.50 ms | 0.70 ms |

**Shuttle** reuses about 98% of its input, but only 4.7% of the
sample also had the same matrix. During a typical rotation the median
number with the same matrix was zero. Reusing the last frame's screen
coordinates would freeze or distort the model. Rechecking full copies
would consume much of the possible saving.

[The new mesh table](../../lab/impact-glx/impact-mesh.h) remembers
where another vertex with the same XYZ appeared earlier in the batch.
It stores 16-bit links. Each lit back buffer gets at most 98,304 links
(192 KiB) and 128 descriptors. A full pool resets. Addresses are lookup
hints only. The driver validates every link against all three current
position words, including signed zero. It projects the first position
with the current matrix and shares that result only within this draw.
Indices, normals and lights stay live. Different normals at the same
point still produce correct shading across a crease.

The [IMPACT submission routine](../../lab/impact-glx/impact-mesa.h)
checks that the framebuffer and state can take the draw before doing
the projection work. Clipping still rejects the complete batch. A
subsequent read can reconstruct the CPU result even after the program
has deleted the display list.

**OctaneIntro** streams varying batches. A zero in the table means
no whole matching batch in the same slot. Many individual vertices
repeat within a strip group. The [specialized strip routine](../../lab/impact-glx/impact-geometry.h)
handles one exact two-light program and the packed eight-word vertex
format. Matching normals can share a colour because these lights are
directional and the viewer is fixed. Matching positions as well can
share a projection. Each corner keeps its own texture coordinates,
including across a seam. The ordinary draw path remains available
for unsupported state and clipping.

## Measuring the work inside Mesa

A private 6.5.30 driver alternated the old and new routines in one
guest. Each eight-frame block ran A, B, B, A, B, A, A, B, with A the
old routine. Both arms used the same state checks and timer locations.
The mesh comparison measured projection after acceptance. The strip
comparison covered vertex preparation before triangle setup. We
used the guest’s `gettimeofday` clock for these phases. The timer
around the draw covered the softpipe call from initial setup through
`draw_vbo`. These measurements overlap.

We sampled 52 seconds per demo after four seconds of warmup. The
diagnostic captured up to the last 500 eligible frames, including
warmup when it fit. We excluded frame numbers below 16 and incomplete
blocks. Each block contributed one median per arm. The last two
columns use differences within each block. Adjacent frames rotated
by different amounts, so the workloads were close but not identical.

| Median per frame | Old | New | Median saving within blocks | Faster blocks |
| --- | ---: | ---: | ---: | ---: |
| Shuttle projection | 8.94 ms | 7.80 ms | 1.12 ms | 39/42 |
| Shuttle draw | 64.18 ms | 62.22 ms | 1.82 ms | 25/42 |
| Shuttle frame interval | 149.30 ms | 146.42 ms | 1.10 ms | 26/42 |
| OctaneIntro strip preparation | 3.30 ms | 2.14 ms | 1.13 ms | 61/61 |
| OctaneIntro draw | 8.49 ms | 7.35 ms | 1.16 ms | 61/61 |
| OctaneIntro frame interval | 29.66 ms | 28.24 ms | 1.36 ms | 42/61 |

A median Shuttle frame passed 87,462 vertices through the lit mesh
path. The new routine recognized batches covering the same number
of vertices. Only an exact shared position can skip projection.
OctaneIntro passed 4,628 vertices through the textured strip routine.

Another probe timed Mesa state processing with the previous driver.
Over 143 Shuttle frames, medians were 148.15 ms between submissions,
96.55 ms in outer display-list calls, 88.13 ms in 111 vertex-buffer
playbacks and 58.46 ms in `draw_vbo`. State preparation consumed
18.45 ms. These intervals overlap and should not be added together.
OctaneIntro had no vertex-buffer list playbacks in the 496 samples.
The next Shuttle investigation should separate the display-list
state changes from the remaining draw and presentation costs.

An alternative tested more texture sharing across quads. It reduced
texture lookups, but the median paired Shuttle draw time increased
by 0.71 ms across 18 blocks. We left it out.

## Correctness

The standalone build applies the Mesa changes and tests to Xiri
`3bc440c2`.
The desktop build also includes the local GLX transport in
[Xiri PR 44](https://github.com/salvogendut/xiri/pull/44). A Git
trial merge verified the exact lab sources used for that combination.
The kernel and compatibility module on the desktop disks match
[the preceding disks](2026-12-21-octane-submission.md). Both desktop disks
retain the local socket changes in [NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31).

- All 208 host tests passed. The [mesh unit test](../../lab/impact-glx/check-mesh.c)
  passed with Clang AddressSanitizer and UndefinedBehaviorSanitizer.
  It exercises stale links, collisions, changed data at the same
  address, different normals, count changes and repeated pool resets.
  A clean export of the combined tree passed 211 tests, including
  all 41 Octane GLX tests.
- Each build ran with Solid IMPACT on 6.5.22 and High IMPACT on 6.5.30.
  All ten readback files per run matched stock Mesa, including colour
  and depth. The expanded `objects.bin` test reads four additional
  views, so its digest changes. The other nine match the previous
  checks. The two builds have different subpixel test cases. The
  logs must show a successful mesh hit and a completed strip group.
- Each Solid run compared 13 mapped frames, each High run 19. All four
  repeated 30 frames, checked the expected 496 or 1,792 lit triangles,
  exercised the cursor, gamma, window movement, cover and fallback,
  and restored the decorated console before clean shutdown.
- A separate instrumented driver ran old and new routines on identical
  inputs while the demos moved. It checked the completion decision for
  each eligible batch and compared all binary32 output words on success.
  The two runs matched **22,199,728 vertex records**. This includes
  projected XYZ and reciprocal W for the lit path and position, colour
  and texture coordinates for the strip path. The frames in this audit
  do twice the vertex work and are excluded from the visible rates.
- On 6.5.30 we compared Shuttle at rest and after twelve fixed drag steps.
  Each comparison covered 2,852,070 pixels in the 515×426 model window.
  The new and old CPU runs matched exactly. The new and old Vulkan runs
  matched exactly. The CPU and Vulkan images also matched each other. Each
  new run submitted 86,995 lit triangles.
- Both standalone disks passed three cold boots with framebuffer DMA.
  Checks included 32 MiB transfers in each direction, a retained file,
  4Dwm and ctwm logins with and without networking, eight SGI demos,
  CD insertion and ejection, screensaver persistence and shutdown.
  Both releases still log the [known savecore warning](2026-12-18-octane-io.md)
  about the missing `_dumpdev` symbol.

| Live vertex check on High IMPACT | Projected positions | Textured vertices | Differing batches |
| --- | ---: | ---: | ---: |
| 6.5.22, CPU | 8,571,388 | 2,588,196 | 0 |
| 6.5.30, Vulkan | 8,396,464 | 2,643,680 | 0 |

## Try the disks

These private regression disks include owner-supplied IRIX software.
Run one at a time from the Xiri checkout.

```sh
.work/native/xiri-ip30-impact-mesh-6.5.30-20261221/run-gpu.sh
# After shutting down and closing the emulator
.work/native/xiri-ip30-impact-mesh-6.5.22-20261221/run-gpu.sh
```

Sign in with `xiritest` in both fields. Choose **Icon Catalog → Demos →
Shuttle** and drag horizontally with the left button. Leave the entire
window visible. **OctaneIntro** rotates the logo on its own. Prefix
a command with `XIRI_RASTER=cpu` to compare CPU rasterization on the
same High IMPACT board. The separate `run-iris.sh` uses each disk's
default board, Solid IMPACT for 6.5.22 and High IMPACT for 6.5.30.

## Reproduction

[Build the private graphics modules](../../lab/impact-glx/README.md#build)
at [`69dac35f`](https://github.com/salvogendut/xiri/commit/69dac35f65f679fc1819b8a964181cb3f22fd782)
for the standalone tests. The cold boot and native checks use IRIS
`6377124f`. On December 21 we fetched [IRIS upstream](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249)
and verified that [IRIS PR 22](https://github.com/salvogendut/iris/pull/22)
at `54a7fb22` already contains that revision. We used that build for both
rasterizers. No new IRIS or NetBSD changes were needed.

For the desktop comparison, build the driver and run the observer
from the combined tree. With both commits available in the Xiri
checkout, export a copy without changing branches.

```sh
tree=$(git merge-tree --write-tree 69dac35f 9a63d471) &&
    test "$tree" = d8c3f398990af1d5aaa79d82c9220cf39ab43d98 &&
    combined=$(mktemp -d) &&
    git archive "$tree" | tar -xf - -C "$combined"
```

The [measurement record](2026-12-21-octane-mesh.json) identifies the
two parent disks and component hashes. On each separate parent, we
verified the checksums in single-user mode, replaced only
`/usr/local/lib/xiri-impact-glx/modules/dri/swrast_dri.so` on a private
overlay, verified the resulting file, halted and flattened the
overlay. Both standalone images passed `chdman verify`. This is a
driver regression procedure. For a fresh installation use the
[installer and xiriprep](../XIRI-INSTALLATION.md).

Measure on a private 1600×1200 display with the [observer](../../lab/impact-glx/README.md)
and one guest at a time. From the combined tree, set absolute paths
for the IRIS binary directory, disk bundle, observer and a fresh
output directory. The combined tree adds the local transport check.

```sh
export WGPU_BACKEND=vulkan IRIS_IDLE=0 IRIS_NO_IDLE=1 IRIS_MGRAS_ENGINES=2
python3 lab/ip30-impact/measure-texture.py --emulator "$IRIS_BIN" \
    --bundle "$disk" --board highimpact --raster wgpu \
    --observer "$observer" --output "$out" --octane-scenes \
    --require-local --require-resident
```

Use `--raster cpu` for the CPU control. For the one-minute samples,
set `SAMPLE = 60` in a private copy of the harness. For the fixed
views replace `--octane-scenes` with `--shuttle-poses`. Compare two
output directories with `lab/ip30-impact/compare-shuttle.py`.
