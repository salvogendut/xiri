# Octane geometry submission on High IMPACT

The new path saves about **1.7 ms per frame in vertex packing** and
**1.7 ms in kernel submission** in separate Shuttle experiments. The
first desktop runs show no consistent gain in visible motion. All 13
fixed Shuttle views match the previous build exactly. Most of
Shuttle’s frame interval lies outside the kernel command writer.

[Measured counters and build hashes](2026-12-21-octane-submission.json) ·
[Try the disks](#try-the-disks) ·
[Driver details](../../lab/impact-glx/README.md#submitting-lit-triangles)

## Visible motion

| Desktop | Shuttle CPU | Shuttle GPU | OctaneIntro CPU | OctaneIntro GPU |
| --- | ---: | ---: | ---: | ---: |
| XiriBSD 6.5.22, previous | 6.70 | 6.30 | 26.20 | 33.40 |
| XiriBSD 6.5.22, new | 6.10 | 6.35 | 25.60 | 31.65 |
| XiriBSD 6.5.30, previous | 6.75 | 6.80 | 25.85 | 33.90 |
| XiriBSD 6.5.30, new | 6.35 | 6.05 | 24.05 | 19.20 |
| IRIX 6.5.30f, Xsgi | 14.00 | 16.50 | 58.70 | 59.85 |

Each number counts stable visible changes per second in a 300×300
interior. The observer required two consecutive matching samples.
It recorded 20 seconds after four seconds of warmup. Partial redraws
can count. Shuttle received a horizontal drag at 24 Hz. OctaneIntro
ran unattended. All tests used High IMPACT, including 6.5.22.

The [previous results](2026-12-21-octane-resident.md#visible-motion)
include the same-day original IRIX reference. We have no equivalent
6.5.22 Xsgi run. Each new table cell comes from one guest running
alone. Both rasterizers use the same wgpu display. The CPU option
uses two raster threads. The GPU option uses Vulkan on the Radeon 780M.
The workstation emulated a single R10000 Octane with 512 MiB and a
1280×1024 display. Physical hardware remains untested.

### Checking the slower 6.5.30 run

The first OctaneIntro Radeon measurement rose from 15.00 visible
changes/s in the first four seconds to 27.75 in the last four. We kept
that run in the table. To check for a persistent change, we booted
the previous 6.5.30 disk and then the candidate on the same host.
We increased `SAMPLE` from 20 to 60 for a private run of
`measure-texture.py`. Each demo still had four seconds of warmup.
The three columns below divide the continuous trace into 20-second
intervals. Each confirmed change belongs to the interval in which the
second matching poll arrived.

| Radeon run | First 20 s | Next 20 s | Last 20 s | Whole minute |
| --- | ---: | ---: | ---: | ---: |
| Shuttle, previous | 6.05 | 6.25 | 6.40 | 6.23 |
| Shuttle, new | 6.45 | 6.05 | 6.55 | 6.35 |
| OctaneIntro, previous | 32.45 | 22.15 | 29.35 | 27.98 |
| OctaneIntro, new | 32.35 | 32.50 | 32.20 | 32.35 |

The minute-long Shuttle comparison went from 6.23 to 6.35 visible changes/s.
OctaneIntro went from 27.98 to 32.35. The previous disk alone ranged from
22.15 to 32.45 across the three 20-second intervals in OctaneIntro.
We have only one extended boot of each disk, so these runs cannot
establish a repeatable speedup or explain the first slow run.

During the first 6.5.30 Radeon run on the new disk, IRIS used about
22% of the graphics engine time in Shuttle and 36% in OctaneIntro.
These figures come from the AMD DRM graphics engine counter around
the whole observer run, about 25 seconds. The emulated CPU thread
used about 99% of one host core during Shuttle.
Shuttle still sent roughly 281,000 HQ words per frame. The board and
guest counters cover slightly different intervals. OctaneIntro sent
no lit triangles and is a control for the unmodified textured path.

## Where the time went

In this experiment the guest still processes GLX, checks visibility
and packs the scene. The emulator’s
[HQ thread](https://github.com/techomancer/iris/blob/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249/iris-mgras/src/gl.rs#L1-L12)
runs the GE11 transform and lighting logic on the host CPU. With
[wgpu](https://github.com/techomancer/iris/blob/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249/iris-mgras/src/wgpu/mod.rs#L1-L17),
the host CPU also sets up triangles. Vulkan then runs the rasterizer
on the Radeon. Faster submission helps feed this pipeline.

The [on-demand readback measurements](2026-12-21-octane-resident.md#what-crossed-the-bus)
found about 280,000 HQ words per Shuttle frame. A separate instrumented
6.5.30 boot counted the words going into `hq4_ge_emit`, the FIFO checks
and the retries. The driver read the status register 830,668 times
during Shuttle. **None of those reads needed a retry.** The
[IRIS build under test](https://github.com/techomancer/iris/blob/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249/iris-mgras/src/hq4.rs#L1110)
reports an empty FIFO. Each check still costs an emulated register read.
A real HQ4 may return a different status.

| Diagnostic counter | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| Completed GE frames | 153 | 869 |
| Programmed I/O words | 42,850,946 | 40,817,896 |
| Empty checks | 830,668 | 750,839 |
| Retries | 0 | 0 |
| Approximate interval between completed submissions | 146.09 ms | 29.13 ms |
| Whole kernel scene handler | 26.09 ms | 5.23 ms |
| Draw and drain within that handler | 19.66 ms | 3.93 ms |

The times are guest `nanouptime` deltas divided by successful frames.
The interval counter skips the first submission and gaps of at least one
second. The handler includes copying and checking records. Draw and
drain includes producing GE commands and finishing the draw. These
intervals overlap. Even eliminating the entire draw and drain would
leave most of Shuttle’s frame interval. It is worth measuring work
earlier in the client and X server.

### Sending the same scene several ways

A diagnostic kernel drew the same scene four times into the hidden
page, rotating the order and waiting for GE idle after each draw.
The table reports mean guest milliseconds per draw including drain.
We dropped the first three GE submissions of the boot. There were 102
timed Shuttle scenes and 595 OctaneIntro scenes. No display list from
this experiment is part of the production driver.

| Command transport | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| Previous buffered register writes | 20.77 | 3.81 |
| Experimental stream through registers | 20.17 | 3.98 |
| HQ4 display lists, up to 80 KiB | 20.57 | 4.34 |
| HQ4 display lists, up to 16 KiB | 22.32 | 3.98 |

The 80 KiB lists beat the control on 50 of 102 Shuttle scenes and 124
of 595 OctaneIntro scenes. The small mean advantage on Shuttle was
inconclusive. OctaneIntro took about 14% longer. The driver continues
using DMA for framebuffer transfers.

We tried two other changes in separate paired runs. Writing every
material directly improved the Shuttle mean from 21.15 to 19.88 ms
but slowed OctaneIntro from 3.68 to 3.96 ms. Finding short strips of
lit triangles raised the Shuttle mean from 16.85 to 38.93 ms. Shared
edges often came with the wrong order for a strip. Different diagnostic
boots have different code and timing overhead. Compare alternatives
within each run.

## What changed

### NetBSD

[NetBSD PR 33](https://github.com/salvogendut/NetBSD-xiri/pull/33) changes
[the command writer](https://github.com/salvogendut/NetBSD-xiri/blob/51eaa1a6044b1717f337bd71c69a804bdea22432/sys/arch/sgimips/dev/hq4_render.c)
to skip a temporary array when sending lit triangles. It takes the
normal and position from the validated records. Each command takes two
64-bit writes. A triangle needs at most 24 words. The driver checks
that much space is available before starting and charges only the
words it sends. Equal consecutive normals can share state within
the same material. A state change starts a fresh budget. The maximum
burst remains 64 words and the timeout path is unchanged.

A diagnostic kernel compared the original and new writers on the
same 266 Shuttle scenes using the final desktop Mesa driver. To balance the
cost of drawing second, the first writer followed a four-frame cycle
(old, new, new, old). Mean draw and drain went from 21.99 to
20.26 ms (7.8% less). The means fell both when drawing first
(18.76 to 16.31 ms) and second (25.26 to 24.15 ms).
The new writer finished faster on 135 of 266 scenes. Both
measurements were under 40 ms on every scene. The gain is an
average for this part of submission. It varied with draw order.

### Mesa

[The private Mesa driver](../../lab/impact-glx/impact-mesa.h) writes the
position and normal components as six aligned binary32 words in
`sp_impact_objects`. This preserves the original two input layouts,
normal sign flip and coordinates saved for software replay. The static
count of MIPS `lwl`, `lwr`, `swl` and `swr` instructions in that function
fell from 36 to 24 in the branch build. The compiler also unrolled
more code. The function itself grew from 3,664 to 5,300 bytes.
The combined desktop build also has 24 such instructions.

A diagnostic 6.5.30 Xorg alternated four packing variants using the same
projection routine. It ran each for four frames, rotating their order
in groups of 16. Of 340 Shuttle frames, 320 formed 20 complete groups
after removing the initial group and the incomplete tail. We took
the median time within each four-frame run and the median of paired
differences from the control. The time covers the object submission
routine including visibility checks and saving the replay data.

| Mesa variant | Median time | Paired difference | Faster groups |
| --- | ---: | ---: | ---: |
| Previous loop and copy | 13.66 ms | — | — |
| Word loop | 12.91 ms | −0.68 ms | 13/20 |
| Six explicit words | 12.19 ms | −1.67 ms | 18/20 |
| Explicit words plus delayed replay positions | 11.66 ms | −2.02 ms | 20/20 |

We kept the explicit words. Reconstructing the replay positions would
save a further fraction of a millisecond and introduce a second
projection during fallback. Timing the full interval between frame
offers gave the explicit writes a median paired advantage of 3.14 ms
in 14 of 20 groups. These measurements include scheduling noise.
The desktop comparison above uses clean builds with the timing code
removed.

## Correctness

* A host comparison of the Mesa packing fragments covered 1,572,864
  vertices with both record layouts, word offsets and winding directions.
  Both matched the original binary32 words and the expected sign bits.
* A host test compiled each revision's material writer and FIFO emitter
  with Clang AddressSanitizer and UndefinedBehaviorSanitizer. It replaced
  bus writes and the empty check with a 32-pair budget and injected
  timeouts. Across 256 batches of one to 256 triangles with mixed
  materials, repeated normals, clipped rows and indexed lighting,
  both emitted identical streams of 3,254,920 bytes. Timeouts returned
  failure and no write exceeded the budget.
* On 6.5.30 High IMPACT we compared the previous and new Shuttle
  windows at rest and after twelve fixed drag steps. All **2,852,070
  pixels** matched in each comparison, including the direct comparison
  of the new CPU and Radeon runs. Each run submitted 86,995 lit triangles.
* We tested the Xiri branch by itself and together with
  [the local GLX changes](https://github.com/salvogendut/xiri/pull/44).
  Each build ran on Solid IMPACT with 6.5.22 and High IMPACT with
  6.5.30. Each board matched ten stock Mesa readbacks, including colour
  and depth. The combined build uses an expanded object test with
  160 subpixel triangles. Its object digest matches that version’s
  stock reference. Both builds passed 13 mapped frame checks on Solid,
  19 on High, 30 repeated frames per board, window moves, covered
  windows, software replay, gears, gamma ramps and console restoration.
* Each standalone disk passed three cold boots with framebuffer DMA.
  The tests covered 32 MiB transfers in each direction, a retained
  file, a disconnected network, 4Dwm and ctwm logins, screensaver
  persistence, Toolchest and desktop shutdown, a read-only data CD
  and the eight SGI demos in the desktop suite. Both release lines still
  log the existing [savecore warning](2026-12-18-octane-io.md) about
  the missing `_dumpdev` symbol.

## Try the disks

The private regression disks include the original Octane demos.
Run one at a time from the Xiri checkout.

```sh
.work/native/xiri-ip30-impact-lists-6.5.30-20261221/run-gpu.sh
# After shutting down and closing the emulator
.work/native/xiri-ip30-impact-lists-6.5.22-20261221/run-gpu.sh
```

Log in with `xiritest` in both fields. Choose **Icon Catalog → Demos →
Shuttle** and drag the model horizontally with the left button.
Keep the whole window visible. **OctaneIntro** animates on its own.
Check the emulator terminal for `raster engine on the GPU` and the
Vulkan adapter name. For the CPU comparison, prefix the same command
with `XIRI_RASTER=cpu`. Both runs select High IMPACT. The separate
`run-iris.sh` uses each disk's default board. On 6.5.22 that is
Solid IMPACT, so textured scenes use software.

## Reproduction

Use the [IP30 graphics build](../../lab/impact-glx/README.md#build)
with the revisions and hashes in the [measurement record](2026-12-21-octane-submission.json).
The native checks use Xiri `10d2bd22` and NetBSD `51eaa1a6044`.
The desktop images also retain Xiri PR 44 and
[NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31).
Only `/netbsd.ip30` and
`/usr/local/lib/xiri-impact-glx/modules/dri/swrast_dri.so` changed
from the earlier regression disks. We verified each guest file,
halted, flattened the private overlay to a new CHD and checked it
with `chdman verify`. The two releases remain separate.

The December 21 IRIS upstream check found `6fdbccc3` already integrated
in [IRIS PR 22](https://github.com/salvogendut/iris/pull/22) at
`54a7fb22`. We used that build for the raster comparisons and
`6377124f` for the regular boot checks. On a private GPU display set
`WGPU_BACKEND=vulkan`, `IRIS_MGRAS_ENGINES=2` and `IRIS_IDLE=0`.
Use a fresh output directory and the
[lab observer](../../lab/impact-glx/README.md) for each run.

```sh
python3 lab/ip30-impact/measure-texture.py --bundle "$disk" \
    --emulator "$IRIS_BIN" --observer "$work/observe" --output "$work/timed" \
    --octane-scenes --board highimpact --require-resident --raster wgpu
```

On the combined tree add `--require-local`. Use `--raster cpu` for
the CPU control. For pixel checks replace `--octane-scenes` with
`--shuttle-poses` and use `lab/ip30-impact/compare-shuttle.py` on
the two output directories.
