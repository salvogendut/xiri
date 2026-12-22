# Compiled IMPACT geometry on the Octane

**Shuttle reached 15.14 visible changes per second on XiriBSD**, up from
7.22 in the same comparison. That clears our target of 12 and reaches
92.8% of the rate on original IRIX 6.5.30f. The longer-term goal is
20. Both systems ran on the same emulated High IMPACT Octane.

| Visible changes/s | Previous | Compiled | Gain | IRIX + Xsgi | Compiled vs IRIX |
| --- | ---: | ---: | ---: | ---: | ---: |
| Shuttle | 7.217 | 15.142 | +109.8% | 16.325 | 92.8% |
| OctaneIntro | 37.292 | 37.575 | +0.8% | 59.925 | 62.7% |

The gain comes from reusing object-space geometry and letting GE11
transform and light it for the current view. OctaneIntro uses a
different drawing path and saw little change. The 13-view image test
found 35 changed pixel samples. Physical hardware remains untested.

[Try the disks](#trying-the-disks) ·
[Image checks](#image-checks-and-fallbacks) ·
[Measurements and revisions](2026-12-22-octane-compiled.json)

## Comparing the desktops

We ran SGI's unmodified Shuttle and OctaneIntro from Octane Demos 1.3.
Each system started on a separate disk copy. All tests ran in IRIS on
an emulated Octane with one R10000, 512 MiB of RAM and High IMPACT at
1280×1024. The host was a Ryzen 9 PRO 8945HS with a Radeon 780M. For
the main comparison we used Vulkan, direct presentation and a private
60 Hz Xwayland display. We ran one emulator at a time for all timings.

The observer counted changes in a 300×300 RGB region inside each demo.
We kept images that persisted for two consecutive polls. The first
stable image established the baseline. This measures visible movement.
Very short changes may be missed and a partial redraw can count if it
persists. No screenshot or window move took place during observation.

Each boot used the same conditions.

* The 180×180 xclock stayed at (820, 32). We checked that its hands
  changed beside Shuttle. The larger OctaneIntro window covers most
  of the clock. Shuttle opened at (32, 32) and received 24 pointer events
  per second in a circle of radius 15 pixels. OctaneIntro then ran at
  (100, 100) without input.
* Each demo ran for four seconds of warmup and a 60-second sample.
  The observer stayed active for another second. The p95 column shows
  the 95th percentile of intervals between confirmed changes.
* The two original IRIX 6.5.30f boots used Xsgi. In between, we booted
  XiriBSD with the 6.5.30 desktop four times, reversing the order of
  the two builds for the second pair. Both XiriBSD builds used local
  GLX through Xorg. The table follows the boot order.

| Boot | Shuttle/s | Shuttle p95 | Intro/s | Intro p95 |
| --- | ---: | ---: | ---: | ---: |
| IRIX 6.5.30f, first | 17.200 | 70.48 ms | 59.933 | 22.86 ms |
| Previous, first | 7.283 | 170.88 ms | 37.450 | 32.50 ms |
| Compiled, first | 15.233 | 104.35 ms | 37.650 | 32.38 ms |
| Compiled, second | 15.050 | 106.16 ms | 37.500 | 32.43 ms |
| Previous, second | 7.150 | 173.08 ms | 37.133 | 32.50 ms |
| IRIX 6.5.30f, second | 15.450 | 72.96 ms | 59.917 | 24.44 ms |

Shuttle showed 1,817 changes in 120 seconds, versus 866 on the
previous build and 1,959 on IRIX. The median time between visible
changes fell from 133.5 ms to 66.5 ms. Its p95 fell from 172.1 ms to
105.7 ms. We combined only intervals within each run. Both pairs
favoured the compiled driver. Using one or three polls to confirm
motion preserved the gain.

IRIX ranged from 15.45 to 17.20 changes/s. It varied more between
boots than XiriBSD. Its two cold boots reached 64.9 ms at the median
and 72.2 ms at p95. XiriBSD still has wider gaps between visible
updates, even though its average rate comes close. The measurement
record includes six 10-second counts per demo so a slow start is visible.

The earlier [7.53 changes/s result](https://github.com/salvogendut/xiri/pull/50)
came from a different session. This table uses the previous driver
measured again today. Two boots per configuration describe these runs.
OctaneIntro on Xsgi reached the display's 60 Hz ceiling.

Two attempts ended when the host test display stopped. One ended
during XiriBSD startup, before any sample. The other finished measuring
IRIX but stopped during shutdown. Its readings of 15.62 for Shuttle
and 59.93 for OctaneIntro are in the JSON record under `excluded`.
We required a clean shutdown for the table and repeated each affected
boot on a fresh copy.

### Other release and CPU rasterizer

We ran shorter checks on the second desktop release and on the IRIS CPU
rasterizer. The CPU runs still use the emulated IMPACT geometry engine.
All three used High IMPACT. Builds and replays refer to Shuttle.

| Release | Rasterizer | Seconds per demo | Shuttle/s | Intro/s | Builds | Replays |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 6.5.22 | Vulkan | 24 | 13.417 | 35.833 | 3 | 342 |
| 6.5.22 | CPU | 20 | 12.700 | 27.100 | 3 | 250 |
| 6.5.30 | CPU | 20 | 11.850 | 26.050 | 3 | 237 |

These single boots check that both applications move and the new path
is used with each configuration. Only the longer comparison pairs
the two builds with original IRIX.

## What reached the board

| XiriBSD | GE frames | Builds | Replays | Waits | Listed triangles | GPU reads | Xorg user ms/frame | Xorg system ms/frame |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Previous, first | 453 | 0 | 0 | 0 | 0 | 116 | 103.9 | 24.6 |
| Compiled, first | 940 | 3 | 937 | 62 | 34,406,512 | 170 | 52.5 | 5.9 |
| Compiled, second | 927 | 3 | 924 | 61 | 33,930,218 | 179 | 53.0 | 6.0 |
| Previous, second | 447 | 0 | 0 | 0 | 0 | 117 | 105.1 | 25.4 |

The driver counts all triangles queued through a list before culling
and splitting the image into depth strips. A build creates a fresh set
of vertex commands. A replay uses an existing set. A wait means the
driver completed the preceding page flip synchronously. GPU reads
count host readback synchronizations. Xorg times divide the change
in guest process CPU time by submitted GE frames. User time includes
Mesa. System time includes the driver as well as other kernel work.

| Per frame, approximate | List calls | HQ words | Vertices | Normals | Matrix loads | Cull enables | Two-sided state writes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Previous | 0.0 | 283,999 | 34,622 | 16,522 | 50.4 | 0.0 | 0.0 |
| Compiled | 117.4 | 1,131,042 | 133,566 | 132,851 | 166.1 | 60.2 | 92.0 |
| IRIX + Xsgi | 1.0 | 796,724 | 96,644 | 95,834 | 46.0 | 60.0 | 173.0 |

IRIS counted command words, list calls and GE operations. We divided
the sums by kernel GE frames on XiriBSD and hardware swaps on Xsgi.
The hardware counters bracket warmup, sample and tail. The kernel
counts include a few surrounding guest commands, so ratios are
approximate. The underlying counts include any duplicate work between
strips. A write to the two-sided lighting switch can turn it on or off.

During Shuttle, **1,861 of 1,867 list frames reused the saved geometry**.
The driver uploaded it on the other 6 frames. Average guest Xorg
CPU time per GE frame fell from 129.5 ms to 58.7 ms. Host graphics
engine activity averaged 26.0% with the earlier build and 61.1% with
the compiled one. This includes presentation and other emulator work.
The emulated CPU thread used approximately one host core in both builds.

The new path sends more geometry to GE11 because the board now
rejects back faces. It also submits work again across depth strips.
XiriBSD sent about 133,566 vertex commands per frame versus
96,644 on Xsgi. For scale, drawing the 36,845 submitted triangles just
once with three vertices apiece would take about 110,536 vertices.
A shared strip can reuse some of those vertices. The driver also
repeats geometry when a group overlaps more than one 288-line depth
strip. The counters have slightly different sampling windows.

Xsgi made about one hardware list call per swap. XiriBSD switched
between geometry ranges to preserve draw order, materials and lighting.
The next useful measurements are the number of vertices repeated
between depth strips and the time spent changing state between lists.
The counters alone cannot predict a speedup.

## Why compile the geometry

In the [earlier Shuttle profile](https://github.com/salvogendut/xiri/blob/757cf03db8db70ff8eb344de749fd36e938daa8c/docs/results/2026-12-21-octane-motion.md)
the median time in 39 outer OpenGL display lists was 108.01 ms. At
12 visible changes/s the whole frame has about 83 ms. A
[previous experiment](https://github.com/salvogendut/xiri/pull/48)
found that 97.8% of the vertex inputs repeated. Remembering which
vertices were equal still left Mesa projecting, sorting and rebuilding
the commands on each draw.

We also checked the cost of indirect GLX on original IRIX 6.5.30f.
On a disposable copy we launched the original Shuttle on Xsgi using
the default settings and with `setenv GLFORCEDIRECT no`. A separate
SGI `par` trace showed the client opening `/dev/opengl`, attaching to
the board and requesting swaps in the default case. Those calls
disappeared from the client trace in the indirect case.

In an indirect, default, default, indirect sequence with 20 seconds
per launch, Xsgi showed 19.53 changes/s for indirect and 19.20 for
default. Each mode sent about 96,644 vertices and 95,834 normals per
swap. The device display-list counter stayed at zero in the indirect
runs. These short measurements show the original application can run
quickly over indirect GLX. They do not establish how Xsgi stores a
list internally. The longer runs above used separate cold boots.

[SGI's OpenGL tuning guide](https://pixelbart.net/SGI/IRIX/i/65/20/doc/usr/share/Insight/library/SGI_bookshelves/SGI_Developer/books/OpenGLonSGI/sgi_html/ch16.html)
describes saving parts of a display list in hardware format on Indigo2
IMPACT and using DMA for suitable lists. On XiriBSD, the
[earlier submission experiment](2026-12-21-octane-submission.md)
found little benefit from moving the same rebuilt stream to DMA.
Here the main saving comes from reusing work across frames.

## What changed in XiriBSD

1. **Mesa saves eligible geometry once.** When compiling an immutable
   display-list node, Mesa records the packed positions, normals,
   optional texture coordinates and primitive layout. At playback it
   validates the current OpenGL state and expands a new stream into
   ordered object-space triangles only on a cache miss. The cache uses
   the identity of the saved node, so a client can redefine the same GL
   name safely. Motion and changes in lighting remain live.
2. **The IP30 driver builds native IMPACT commands.** Xorg supplies
   typed arrays through the private `HQ4IO_LISTS` interface. NetBSD checks
   the inputs, creates the commands in a wired DMA pool and returns
   a generation number. Later frames can reference the stored ranges
   and interleave ordinary draws. Switching drawables can displace the
   geometry. A stale generation tells Xorg to send the arrays again.
3. **GE11 handles the face work.** For these draws the board receives
   the current matrices, culling mode, lighting and any texture binding.
   Mesa projects conservative bounds for groups of up to 48 triangles
   to select depth strips. A box near a clip plane gets a vertex check.
   If a vertex needs clipping, Mesa takes the ordinary path. The current
   view can change without rebuilding the object.
4. **The server can prepare the next frame during a draw.** The
   framebuffer driver allows one deferred list frame on the back page.
   It finishes the flip before reusing a buffer, reading its pixels or
   giving the console back. A CPU read, an obscured window or an
   unsupported operation can still use the saved inputs for software
   rendering. No GLX client chooses a DMA address.

The [driver notes](../../lab/impact-glx/README.md#compiled-display-lists)
describe eligibility and fallbacks. The [kernel notes](https://github.com/salvogendut/NetBSD-xiri/blob/25deb85bf14683c456a62dbee89292d01b1c4fb9/xiri/platforms/ip30/HQ4-GL)
give the bounds and synchronization rules. This work uses the existing
HQ4 and GE11 command paths. In IRIS, host CPU threads still emulate
the Octane CPU and its graphics processors. The Vulkan rasterizer uses
the host GPU. Physical board initialization and geometry microcode
remain separate work.

### What the profile shows

We instrumented a development build separately from the release timing
runs. After the first 16 frames we kept 158 Shuttle samples and 489
OctaneIntro samples. The following are medians. The timed regions nest
and include instrumentation overhead.

| Work per frame | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| Outer GL display lists | 39 | 5 |
| Time in those lists | 45.91 ms | 0.25 ms |
| Saved vertex streams queued | 111 | 0 |
| Ordinary draws | 22 | 12 |
| Triangles queued through lists | 36,638 | 0 |
| Of those, two-sided | 11,130 | 0 |
| Of those, textured | 1,804 | 0 |

Shuttle reused 82 entries containing 33,774 plain and 1,160 textured
triangles with 69 lighting records. A triangle can appear more than
once in a frame. In this profile Mesa queued all 111 saved streams
without its old per-face projection step. OctaneIntro's animated work
uses immediate-mode strips. Its display lists contained no eligible
vertex streams.

## Image checks and fallbacks

The compiled path changes **35 of 2,852,070 pixel samples** from
the [previous build](https://github.com/salvogendut/xiri/blob/1ee3d2393ab15fd917ae0ae85bbe583a23edade1/docs/results/2026-12-21-octane-readback.md)
on each release. The stationary view matches exactly. Both new disks
give identical crops in all 13 views. Both the exact comparison and
`--allow-rounding` against the previous disks **fail**. We kept both
checks and their original tolerances.

We compared a 515×426 area at rest and at 12 steps with the left
button held. Each position had to settle before capture. We repeated
the comparison on 6.5.30 with diagnostic builds that sent one class
of draw at a time through the old path. None added a new difference.

| Class routed through the old path | Differences removed | Largest channel difference removed, out of 255 |
| --- | ---: | ---: |
| Explicit texture coordinates | 33 | 27 |
| Generated texture coordinates | 0 | – |
| Untextured, one-sided lighting | 1 | 57 |
| Untextured, two-sided lighting | 1 | 64 |

Of the 33 texture samples, 28 changed by at most 13, three by 14 and
two by 27. The two larger differences occur on edges. This experiment
isolates the draw paths. It does not establish which renderer is closer
to physical hardware. With the new server modules on the previous kernel,
all 13 views matched the previous build exactly. The new kernel and server
also matched with `XIRI_IMPACT_LISTS=0` in Xorg's environment.

### Regression checks

* The standalone changes and the combined tree passed 209 and
  214 host tests respectively. Both desktop kernels built. We
  also compiled the affected driver objects for the smaller Xorg
  and DMA configurations.
* We ran the native presentation and GLX tests on Solid and High IMPACT
  with both builds. All 11 GL colour and depth readbacks in each of
  those four runs matched stock Mesa byte for byte. Ten also matched
  the earlier readbacks. The added test replaces a texture, deletes and
  redefines a display list under the same name and checks the result
  after removing the objects. High IMPACT used compiled textures.
  Solid IMPACT used software for that draw.
* The checks cover invalid list submissions, stale generations, face
  selection, mixed draw order, the first mapping access after a deferred
  swap, eight upload cases per board, window moves, console scrolling and
  console restoration. The combined test also checked three scanouts
  after writes through different aliases.
* We upgraded private copies of both earlier disks. Only the kernel,
  `swrast_dri.so` and `wsfb_drv.so` changed among 153 tracked components.
  Each disk passed three cold boots, including a boot with Ethernet
  disconnected. The checks included the RTC, serial console, two
  32 MiB transfers in each direction, xdm, 4Dwm, ctwm, logout, moving
  Maze and clean shutdown. These tests cover existing systems. A fresh
  installation and a physical machine were outside this test.

### Reopening Shuttle

On 6.5.22 we repeated the full 13-view test three times on each of
the previous and compiled builds. We disconnected the client after
each drag. The window moved 32 pixels at each launch. Comparing the
two builds at matching positions gave the same individual channel
differences every time. Each launch with the new driver uploaded
geometry on three frames and reused it on eight.

We also opened the new build 12 times on each release, using a short
drag, checking for a changed image and a list replay, then closing
the client and waiting for it to disappear. Each series kept one
Xorg process. The table shows its resident memory in MiB, rounded to
one decimal place.

| Desktop | Before | After 1 | Peak after close | After 12 |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22 | 25.5 | 45.6 | 146.7 | 132.0 |
| 6.5.30 | 29.5 | 52.7 | 136.4 | 91.0 |

Xorg released some memory during both series and retained more memory
at the end than at the start. This is a bounded test of client exit
and reuse. Longer sessions still need observation.

## Trying the disks

Choose one command from the top of the workstation checkout. These are
local test disks with the Octane Demos 1.3 installed. The repository
does not distribute IRIX or the demo files.

| IRIX desktop | Command for High IMPACT with Vulkan |
| --- | --- |
| 6.5.30 | `./.work/native/xiri-ip30-impact-compiled-6.5.30-20261222/run-gpu.sh` |
| 6.5.22 | `./.work/native/xiri-ip30-impact-compiled-6.5.22-20261222/run-gpu.sh` |

1. Start one guest. Press Ctrl-P if it starts paused. Use the local
   `xiritest` test login and the same word for the password.
2. In **Icon Catalog → Demos**, open **Shuttle**. Keep the whole viewer
   visible. Hold the left mouse button and drag the model in a small
   circle. The first draw can take longer. Release the mouse to stop.
3. In winterm, run `vmstat -ev | grep '^hq4fb0 GE '` before and after
   a drag. Once the model is loaded, `plays` and `listed` should grow
   rapidly with few new `builds`. These are kernel counters, so other
   applications can also contribute.
4. Close Shuttle and try **OctaneIntro**. The logo moves on its own.
   To stop the guest, choose **Toolchest → System → Shut Down System**.

Use `XIRI_RASTER=cpu` before the same command for the two-thread
CPU rasterizer with the same High IMPACT configuration. The separate
`run-iris.sh` uses each release's normal board, Solid IMPACT for 6.5.22
and High IMPACT for 6.5.30. Solid lacks the texture memory used here.

### Repeating the motion check

On a private, GPU-capable X display use the
[IMPACT test setup](../../lab/impact-glx/README.md#measure-textured-motion).
This example uses the circular path from
[PR 49](https://github.com/salvogendut/xiri/pull/49). The standalone
driver branch also supports the original sweep. Omit
`--shuttle-path orbit` on that branch. Keep the same path for both
sides of a comparison.

```sh
lab=$PWD/lab/ip30-impact
work=$(mktemp -d)
cc -O2 lab/newport-glx/observe-window.c -o "$work/observe" -lX11
export WGPU_BACKEND=vulkan IRIS_MGRAS_ENGINES=2 IRIS_NO_IDLE=1 IRIS_IDLE=0
python3 "$lab/measure-texture.py" \
    --emulator "$PWD/.work/emulators/iris-xiri-54a7fb22/accelerated" \
    --bundle "$PWD/.work/native/xiri-ip30-impact-compiled-6.5.30-20261222" \
    --observer "$work/observe" --output "$work/orbit" \
    --board highimpact --raster wgpu --octane-scenes --shuttle-path orbit \
    --require-lists --require-resident
```

The default sample lasts 20 seconds. For the minute runs we set
`SAMPLE` to 60 in the test harness and kept `WARMUP` at 4. We also
recorded board statistics, process times and clock position around the
observation interval. To measure the previous disk use a fresh output
directory, pass its bundle path and remove `--require-lists`. For fixed
images replace `--octane-scenes --shuttle-path orbit` with
`--shuttle-poses`. Use [compare-shuttle.py](../../lab/ip30-impact/compare-shuttle.py)
on the resulting directories. It verifies the recorded model digests
before comparing the larger crops.

### Source combinations

These are topic builds. The [JSON record](2026-12-22-octane-compiled.json)
lists source revisions, component digests and the individual test results.

* We built the [IP30 kernel](https://github.com/salvogendut/NetBSD-xiri/pull/35) on the fork's `xiri` branch
  and again with the [2D scan optimization](https://github.com/salvogendut/NetBSD-xiri/pull/34).
  The disk comparison includes that optimization on both sides.
  The existing [compatibility module](https://github.com/salvogendut/NetBSD-xiri/pull/31)
  stayed the same.
* We built the private modules on Xiri `main` and again with the
  [local GLX changes](https://github.com/salvogendut/xiri/pull/44),
  [motion tests](https://github.com/salvogendut/xiri/pull/49) and
  [earlier measurements](https://github.com/salvogendut/xiri/pull/50).
  The disks use the combined builds. We left the experimental
  [mesh cache](https://github.com/salvogendut/xiri/pull/48) out.
* The [IRIS integration](https://github.com/salvogendut/iris/pull/22)
  at `54a7fb22` already includes upstream `6fdbccc3`. We used it for
  both rasterizers and original IRIX. The native presentation and
  cold boot suites used the existing `6377124f` build.
