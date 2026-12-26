# Octane input and 3D rendering

Xorg now moves the hardware cursor during long GLX requests. During a
Shuttle drag the cursor advanced **24.74 times per second before and
77.24 after** the changes. The test sent 80 mouse movements per
second. While OctaneIntro animated, the cursor on the desktop outside
the viewer went from 70.20 to 79.34 updates per second.

Shuttle gained 17.8% on the previous build. It reached **17.24**
visible changes per second on XiriBSD with the 6.5.30 desktop. The
goal of 20 remains open. OctaneIntro reached **47.94**, up 27.8%.
Both unmodified SGI applications use the
Octane's IMPACT geometry engines in IRIS. A physical Octane has yet to
be tested.

[Full results and build identifiers](2026-12-22-octane-strips.json) ·
[Previous compiled geometry tests](2026-12-22-octane-compiled.md) ·
[Driver and test setup](../../lab/impact-glx/README.md#two-light-strips-and-input-during-glx)

## Try the test disks

These are two local **upgrades** of the previous Octane lab disks. Both
contain Octane Demos 1.3. The repository does not distribute IRIX or
the demos. Start one guest from the top of the workstation checkout.

| Desktop | Command for High IMPACT with Vulkan |
| --- | --- |
| 6.5.30 | `./.work/native/xiri-ip30-impact-strips-6.5.30-20261222/run-gpu.sh` |
| 6.5.22 | `./.work/native/xiri-ip30-impact-strips-6.5.22-20261222/run-gpu.sh` |

1. If paused, press **Ctrl-P**. Use the local `xiritest` test account
   and the same word for its password.
2. Open **Icon Catalog → Demos → Shuttle**. Keep the whole viewer
   visible. Hold the left mouse button and drag the model in a circle.
   Continue dragging past the window edge. Release to stop it.
3. Close Shuttle. Open **OctaneIntro** and move the pointer over an
   exposed part of the desktop. Watch the logo and pointer separately.
4. In winterm, compare `vmstat -ev | grep '^hq4fb0 GE '` before and
   after a demo. On Shuttle, `plays` grows faster than `builds` once the
   model has loaded. OctaneIntro changes the geometry on each draw, so
   look for `builds`, `lit` and `listed` increasing together.
5. Choose **Toolchest → System → Shut Down System**.

For CPU rasterization, prefix either command with `XIRI_RASTER=cpu`.
Both launchers keep High IMPACT. The separate `run-iris.sh` uses the
release's normal board, Solid IMPACT on 6.5.22 and High IMPACT on
6.5.30. The earlier disks and any manual overlays remain separate.

## Where the mouse paused

There were two distinct causes.

* **Xorg queued cursor movement behind drawing.** The wsfb driver now
  asks Xorg to enable SilkenMouse when supported. Xorg can update the VC3
  hardware cursor from its input signal handler. The handler uses a
  local request, preserves `errno` and avoids logging. In the isolated
  [driver test](../../lab/impact-glx/impact-wsfb.patch), the drag rate
  rose from 26.1 to 74.2 updates per second with the same Mesa and kernel.
  Use `Option "SilkenMouse" "false"` in the Xorg Device section to
  restore synchronous movement.
* **The file monitor occasionally occupied the whole guest CPU.** The
  desktop had about 126 watches. The native FAM daemon walked them in
  one pass each second. In a diagnostic build the median pass took
  41.4 ms. After [scheduling shorter batches](../../lab/native-fam/README.md#keeping-the-pointer-responsive-during-a-scan),
  the median batch took 4.1 ms. The two profiles ran under different
  loads. These durations describe the length of an interruption. Total
  work still depends on the number and cost of watches. The daemon
  keeps its one-second timer and checks for a yield every four watches
  after a budget of 3.5 ms. On a yield it resumes after 10 ms.

| Pointer test | Previous | New | IRIX | Previous p95 | New p95 | IRIX p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle desktop | 77.40 | 79.59 | 80.00 | 20.1 | 25.0 | 15.2 |
| Shuttle, dragging inside | 24.74 | 77.24 | 80.00 | 75.0 | 25.0 | 15.2 |
| Shuttle, released outside | 77.60 | 79.34 | 80.00 | 25.1 | 20.1 | 15.2 |
| OctaneIntro, outside | 70.20 | 79.34 | 80.00 | 25.1 | 24.9 | 15.2 |

Each rate combines the cursor changes from both 9.8-second samples.
The last columns show the slower of the two 95th-percentile gaps
between movements, in milliseconds. Each independent cursor probe
sends an 80 Hz PS/2 circle for 10 seconds. The
[monitor](../../lab/ip30-impact/vc3_motion.py) samples the VC3 position
registers at 200 Hz, discards the first 200 ms and checks that the
cursor returns to its starting point. Only complete positions on the
path count. A host display at 60 Hz cannot show every register write.
These timings do not measure input latency through the host compositor.

One separate Xsgi pointer probe started at x=1277, clipping the circle
at the right edge. We excluded that cursor interval. We repeated it on
a fresh copy of the same IRIX disk with the logo moving and verified
that it started and ended at (1160, 810). The timed OctaneIntro sample
had already finished before that probe began.

### Dragging beyond the window

We pressed the button inside Shuttle, moved past the lower right
corner and held it while sending the same 80 Hz circle. We checked
that the cursor stayed beyond both window edges at every poll. The
observer also recorded nine seconds of motion inside the window.
The last column counts changes inside Shuttle, separate from the
cursor. This is one additional observation per system on 6.5.30.

| System | Cursor changes/s | p95 gap (ms) | Longest gap (ms) | Shuttle changes/s |
| --- | ---: | ---: | ---: | ---: |
| Previous | 25.10 | 65.14 | 105.06 | 14.44 |
| New | 76.33 | 20.24 | 60.21 | 16.78 |
| IRIX | 80.00 | 15.14 | 15.37 | 15.89 |

Beyond the window edge the cursor went from 25.10 to 76.33
updates per second. Gaps longer than 50 ms fell from 132
to 2. This remained a Shuttle drag throughout. Movement
of the pointer did not transfer control to the window underneath it.

![Cursor movement during a sustained drag outside Shuttle, measured at 200 ms intervals](2026-12-22-octane-cursor.svg)

### Pauses which remain

Here are the total counts of pauses longer than 50 ms over the two
9.8-second samples in each case. The last three columns give the single
longest gap in milliseconds. Sampling every 5 ms leaves some uncertainty
for gaps close to the cutoff.

| Pointer test | Previous | New | IRIX | Previous max | New max | IRIX max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Idle desktop | 3 | 0 | 0 | 50.07 | 40.11 | 15.44 |
| Shuttle, dragging inside | 257 | 4 | 0 | 125.05 | 59.95 | 15.53 |
| Shuttle, released outside | 1 | 0 | 0 | 55.08 | 25.15 | 15.58 |
| OctaneIntro, outside | 14 | 0 | 0 | 60.06 | 30.07 | 15.40 |

In a diagnostic 21-second orbit the usual desktop produced 40 gaps
longer than the median plus 28 ms. Moving xclock below Shuttle left
23. Temporarily pausing FAM with the clock below left two. Restoring
the clock to its normal position with FAM paused produced 24.
Doubling the input rate with both services active produced 42.

xclock at (820, 32) occupies some of the same horizontal framebuffer
bands as Shuttle at (32, 32). Even when their pixels do not overlap,
a CPU access can require NetBSD to finish an existing GE draw and
download current pixels. The first run counted 42 mapping faults and
74 downloads. Both counts were zero with xclock below. The test disks
keep the clock in place and the monitor active. In the final drag
tests the longest cursor gap was 59.95 ms. A single expensive watch
or a synchronous framebuffer operation can still hold up input.

## Scene motion

Visible changes per second and 95th-percentile gaps in milliseconds on 6.5.30.

| Application | Previous | New | Gain | IRIX | New / IRIX | Previous p95 | New p95 | IRIX p95 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Shuttle | 14.63 | 17.24 | +17.8% | 18.23 | 94.6% | 103.4 | 91.0 | 69.2 |
| OctaneIntro | 37.50 | 47.94 | +27.8% | 59.93 | 80.0% | 32.7 | 40.4 | 22.7 |

The observer hashes a 300×300 interior region of the window. It counts
a new image only after two consecutive observations agree. A partial
draw visible for two observations can count, and a shorter update can
be missed. The reported rate is a measure of visible motion. Kernel
draw and page flip counts are separate.

In our two complete IRIX runs Shuttle averaged 18.23 changes per
second. XiriBSD reached 94.6% of that rate, with longer pauses.
Shuttle's median interval on XiriBSD fell from 67.0 to 51.0 ms. OctaneIntro
improved from 24.8 to 16.5 ms at the median, with less even spacing.
Its 95th-percentile gap grew from 32.7 to 40.4 ms, while long pauses
became rarer. We counted 120 intervals over 50 ms before the change
and four after it. In Shuttle, intervals over 100 ms fell from 158
to 75.

Counting after one or three matching polls instead of two produced
17.24 and 17.24 changes per second in Shuttle,
and 48.05 and 44.78 in OctaneIntro. The faster logo
is more sensitive to the sampling rule.

| Boot | System | Shuttle/s | OctaneIntro/s | Shuttle p95 (ms) | OctaneIntro p95 (ms) | Cursor/s during drag |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | IRIX | 17.47 | 59.93 | 69.34 | 22.62 | 80.00 |
| 2 | Previous | 14.25 | 37.38 | 103.53 | 33.69 | 25.31 |
| 3 | New | 17.12 | 48.00 | 91.92 | 40.42 | 76.73 |
| 4 | New | 17.37 | 47.88 | 89.17 | 40.40 | 77.76 |
| 5 | Previous | 15.02 | 37.62 | 103.23 | 32.44 | 24.18 |
| 6 | IRIX | 18.98 | 59.93 | 69.02 | 22.80 | 80.00 |

We used a private 60 Hz desktop on a Ryzen 9 PRO 8945HS and
Radeon 780M via Vulkan. Each emulated IP30 has one R10000, 512 MiB and
High IMPACT at 1280×1024. The two SGI applications came from Octane
Demos 1.3. The reference boots used disposable copies of original
IRIX 6.5.30f and Xsgi. We took two 60-second measurements per scene
per system after a four-second warmup. We reversed the XiriBSD order
and ran one IRIS process at a time for timing. Cursor tests ran outside
those intervals. The analog clock stayed at (820, 32), updating each
second. Shuttle received a circular drag at 24 events per second.
OctaneIntro animates itself.

One discarded IRIX run illustrates why we checked both pixels and
driver activity. The pointer landed on a winterm title bar. The
observer saw 24.15 changes per second, but the model did not move.
The before and after views matched, the colour span was only 269
samples and Shuttle accumulated no whole second of CPU time. The
motion check rejected the run. The repeat checked the cursor before
timing. We also discarded a reference boot when its private display
stopped 57 seconds into OctaneIntro. That boot had produced 15.15
Shuttle changes per second before the interruption. The donor still
matched its original hash. Only complete runs count in the comparison.

Results for the new build on High IMPACT, in visible changes per second.

| Desktop | Rasterizer | Per scene | Shuttle | OctaneIntro |
| --- | --- | --- | ---: | ---: |
| 6.5.30 | Vulkan | 2 × 60 s | 17.24 | 47.94 |
| 6.5.22 | Vulkan | 1 × 24 s | 16.33 | 47.38 |
| 6.5.30 | CPU | 1 × 20 s | 13.10 | 48.35 |
| 6.5.22 | CPU | 1 × 20 s | 13.30 | 47.85 |

The shorter samples are checks of each release and rasterizer. Even
with the CPU rasterizer, the guest submits real IMPACT commands to
the emulated board. For all demos, client interaction, GLX dispatch,
some Mesa state updates and kernel submission still run on the guest
CPU.

## How the rendering changed

* **Shuttle reuses more Mesa work.** A context retains up to 64
  validated fixed-function shader matches across compatible spans.
  Mesa still loads current uniforms and verifies the live buffer,
  rasterizer, texture and image generation. A different program,
  incompatible state or unsupported draw uses the full validation
  path. A software read can still replay the original drawing order.
* **OctaneIntro sends lit strips to GE11.** The
  [kernel change](https://github.com/salvogendut/NetBSD-xiri/pull/36)
  accepts a typed list of textured strips with two directional
  lights. It validates vertex ranges, alpha and state, emits commands
  into the kernel's DMA storage and resets winding between strips.
  The same vertices serve adjacent triangles. Each strip can use
  alpha blending and independent depth writes. In 255 consecutive
  frame comparisons, the vertex bank changed every time. The median
  comparison had 2,551 positions and 3,989 texture coordinates change
  in a bank of about 4,692 entries. Reusing the whole previous bank
  would render stale data.
* **GLX aligns doubles on MIPS.** A GLX matrix command can place a
  double at a four-byte boundary. An experimental optimized build
  faulted there in `glMultMatrixd`. The private extension now enables
  Xorg's double-alignment handling and checks the resulting matrix.
  We discarded that build and its timing.

These kernel totals combine two 6.5.30 runs per build. They include
warmup and the capture boundaries. Xorg CPU times are in milliseconds
per submitted frame. The final column is mean host AMD graphics engine
activity during observation. The Vulkan runs had no scanout copies.

| Application | Build | Frames | Builds | Plays | Listed triangles | Xorg user | Xorg system | GPU |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Shuttle | Previous | 1,804 | 6 | 1,798 | 66,028,536 | 54.78 | 5.95 | 59.5% |
| Shuttle | New | 2,122 | 6 | 2,116 | 77,679,420 | 45.28 | 5.22 | 63.0% |
| OctaneIntro | Previous | 4,911 | 0 | 0 | 0 | 14.08 | 6.65 | 65.0% |
| OctaneIntro | New | 6,459 | 6,459 | 0 | 27,902,880 | 10.69 | 3.41 | 66.7% |

A different depth-strip boundary offered little. In 30 Shuttle views,
about 9,948 triangles per draw were submitted again across the boundary.
Even choosing the best two-pass cut separately for every view would
leave about 9,679. A separate prototype reduced the command count by
roughly 23% using shared vertices. Motion stayed at 14.2 per second
versus 14.3 in its control. Neither experiment is enabled.

## Correctness and stability

* The standalone Xiri branch passed 218 host tests and the combined
  lab tree passed 223. The IP30 kernel and both smaller fallback
  configurations built. A host check of the kernel's strip validation
  compared two million ranges with independent limits and counts.
* On both the standalone branches and the combined build we booted
  Solid IMPACT with 6.5.22 and High IMPACT with 6.5.30. The checks
  covered console restore, eight DMA upload cases, presentation, input,
  gamma, GLX and the previous list interface. High IMPACT submitted
  384 lit strip triangles in the new probe. Solid used software.
  All 12 colour and depth captures matched stock Mesa on each boot.
  Ten unchanged probes also matched the previous suite. We expanded
  the mapped-list scene to change uniforms, culling, sampling and image
  contents between draws. Its new image matched the stock renderer.
* All 13 fixed Shuttle views on **each** release matched the preceding
  compiled geometry build pixel for pixel. We checked 515×426 pixels
  per view, or 2,852,070 per release.
* During development we paused both OctaneIntro paths at 12 matching
  draw numbers. Their silhouettes agreed in every frame. For ten
  frames no colour channel changed by more than one level. In frames
  3 and 239, 329 and 11 pixels respectively differed by more than one
  level. The largest channel differences were 13 and 32. To run the
  previous path, start **Xorg** with
  `XIRI_IMPACT_STRIPS=0`. Setting this in winterm after login has no
  effect.
* Tested the current Mesa against both the previous kernel and the
  previous wsfb module in separate boots. Shuttle reused compiled
  objects. OctaneIntro retained textured draws with the earlier
  lighting path. The current headers are required at build time.
* The old file monitor and the new one on both desktops passed the
  same 48-watch test. We cancelled 24 subscriptions and observed one
  create and one delete for each retained watch. The daemon stayed
  alive and delivered the same execution events per phase as the
  [recorded IRIX reference](../../lab/native-fam/exec-events-reference.json).

### Closing and reopening each demo

Each row used a single Xorg process through 12 open, draw and close
cycles. The numbers are Xorg resident memory in MiB. In an earlier
short test one four-frame drag built geometry three times and replayed
it once. We extended the drag to 32 moves and required more replays
than builds on **each** launch. Both desktops passed.

| Desktop | Application | Before | After 1 | Peak after close | After 12 |
| --- | --- | ---: | ---: | ---: | ---: |
| 6.5.22 | Shuttle | 25.5 | 60.0 | 189.0 | 189.0 |
| 6.5.22 | OctaneIntro | 25.5 | 39.4 | 68.5 | 68.5 |
| 6.5.30 | Shuttle | 29.5 | 52.6 | 193.9 | 193.9 |
| 6.5.30 | OctaneIntro | 31.7 | 34.1 | 61.0 | 52.9 |

Xorg kept more memory after the clients closed, particularly with
Shuttle. The previous build also retained memory with shorter drags.
These runs verify reuse and client exit over 12 launches. They leave
longer-session memory growth open for investigation. The
[December 26 follow-up](2026-12-26-octane-memory.md) measured the
allocator and repeated both applications after changing GLX teardown.

### Booting the two upgraded lab disks

We checked both 154-entry component manifests against their parents.
In each guest we verified the five new binaries by hash. They are the
IP30 kernel, the wsfb driver, GLX, Mesa and the native file monitor.
Each disk completed three cold-boot checks on its usual board.
The checks included desktop and native xdm sessions, the demo catalog,
Maze, the saved clock, network operation and disconnected operation.
Each connected boot transferred 32 MiB in each direction. All six
boots shut down cleanly and the source disks retained their hashes.

We excluded incomplete tests. After losing a test controller during
the disconnected 6.5.30 check, we halted the guest cleanly and ran the
full disconnected phase again with the same disk and clock. The two
connected phases had already passed. We reran a file monitor
check after the display was unavailable. A 6.5.22 login probe missed
the highlighted title of a maximized terminal. The focus check now
samples a row shared by both window layouts. We verified it against
the captures and repeated all three boots on a fresh copy. These
checks cover upgrades of the lab disks. No installer ISO changed.

## Reproduction

The previous pair is [Xiri PR 51](https://github.com/salvogendut/xiri/pull/51)
and [NetBSD PR 35](https://github.com/salvogendut/NetBSD-xiri/pull/35).
The new code uses [NetBSD PR 36](https://github.com/salvogendut/NetBSD-xiri/pull/36)
with Xiri driver `1d569389` and measurement scripts `f3e452d5`. The standalone
checks use the two topics on their respective integration branches.

Both local desktops retain the lab combination with Xiri PRs
[44](https://github.com/salvogendut/xiri/pull/44),
[49](https://github.com/salvogendut/xiri/pull/49) and
[50](https://github.com/salvogendut/xiri/pull/50), the kernel with
[NetBSD PR 34](https://github.com/salvogendut/NetBSD-xiri/pull/34)
and the existing module from
[PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31).
The [IRIS upstream check](../FORKS.md) found `6fdbccc3` already in
[IRIS PR 22](https://github.com/salvogendut/iris/pull/22).
Motion used `54a7fb22`. Native and three-boot checks used `6377124f`.

Run the [IMPACT setup](../../lab/impact-glx/README.md) on an isolated
X display. For the circular drag use the harness with
[PR 49](https://github.com/salvogendut/xiri/pull/49). On the standalone
branch omit `--shuttle-path orbit` for its original horizontal drag.
Keep the path identical across any comparison.

```sh
lab=$PWD/lab/ip30-impact
work=$(mktemp -d)
cc -O2 lab/newport-glx/observe-window.c -o "$work/observe" -lX11
export WGPU_BACKEND=vulkan IRIS_MGRAS_ENGINES=2 IRIS_NO_IDLE=1 IRIS_IDLE=0
python3 "$lab/measure-texture.py" \
    --emulator "$PWD/.work/emulators/iris-xiri-54a7fb22/accelerated" \
    --bundle "$PWD/.work/native/xiri-ip30-impact-strips-6.5.30-20261222" \
    --observer "$work/observe" --output "$work/orbit" \
    --board highimpact --raster wgpu --octane-scenes --shuttle-path orbit \
    --seconds 60 --require-lists --require-strips --require-resident --cursor-motion
```

Use a fresh output directory for each run. Add `--drag-outside` for the
extra outside drag. Omit `--require-strips` on the previous disk.
For the 13-view test, replace the last two lines with
`--board highimpact --raster wgpu --shuttle-poses --require-lists`.
Compare the two output directories with
[compare-shuttle.py](../../lab/ip30-impact/compare-shuttle.py).
