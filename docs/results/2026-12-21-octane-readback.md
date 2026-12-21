# Octane IMPACT readbacks and desktop updates

**Skipping unchanged parts of the desktop improved Shuttle by 3.7% and
OctaneIntro by 4.4%.** NetBSD now uses the framebuffer's VM modify bits
to avoid comparing clean rows while IMPACT holds newer 3D pixels.
The clock beside Shuttle caused the remaining GPU readbacks. Moving
the clock removed them, but had little effect on animation speed.

| Demo, visible changes/s | Previous kernel | New kernel | Gain | Original IRIX | New rate as % of IRIX |
| --- | ---: | ---: | ---: | ---: | ---: |
| Shuttle | 7.267 | 7.533 | +3.7% | 17.567 | 42.9% |
| OctaneIntro | 36.542 | 38.133 | +4.4% | 59.917 | 63.6% |

Each rate above covers two minutes of observation with 6.5.30.
The only change between the two XiriBSD disks is the
[NetBSD IP30 framebuffer driver](https://github.com/salvogendut/NetBSD-xiri/pull/34).
These are emulation results. Physical Octane testing remains open.

[Try the disks](#trying-the-disks) ·
[Measurements and revisions](2026-12-21-octane-readback.json) ·
[IMPACT driver and tests](../../lab/impact-glx/README.md)

## Comparing the desktops

We ran Octane Demos 1.3 on an emulated IP30 with one R10000, 512 MiB
and High IMPACT at 1280×1024. IRIS `54a7fb22` used Vulkan on a Radeon
780M with direct presentation to a private 60 Hz Xwayland display. The
host CPU was a Ryzen 9 PRO 8945HS. We ran one guest at a time.
The same 180×180 xclock remained at (820, 32) on both systems.

Each boot started Shuttle at (32, 32) and then OctaneIntro at
(100, 100). Shuttle received 24 pointer events per second in a circle
of radius 15 pixels. OctaneIntro ran without input. The observer
watched the same 300×300 interior on each system. After four seconds
of warmup, it counted new RGB images confirmed by two successive
polls for one minute. The first stable image set the baseline. This
is a measure of visible motion. It can miss brief changes or count a
partial redraw that stays on screen long enough.

The XiriBSD rows are in run order. We reversed the order for the
second pair. The two Xsgi controls used separate disposable copies
of the original IRIX 6.5.30f installation, one before and one after
the XiriBSD runs. The observer excluded screenshots and window moves.
The p95 column gives the 95th percentile of intervals between changes.
We pooled only intervals within individual runs.

| Boot | Shuttle changes/s | Shuttle p95 | OctaneIntro changes/s | OctaneIntro p95 |
| --- | ---: | ---: | ---: | ---: |
| Full comparison, first | 7.25 | 170.10 ms | 36.38 | 35.37 ms |
| Tracked, first | 7.57 | 163.01 ms | 38.22 | 31.17 ms |
| Tracked, second | 7.50 | 164.53 ms | 38.05 | 31.45 ms |
| Full comparison, second | 7.28 | 170.27 ms | 36.70 | 34.97 ms |
| IRIX 6.5.30f and Xsgi, first | 17.43 | 70.60 ms | 59.92 | 23.62 ms |
| IRIX 6.5.30f and Xsgi, second | 17.70 | 70.00 ms | 59.92 | 22.78 ms |

Shuttle advanced from 872 to 904 changes in 120 seconds. Its pooled
p95 fell from 170.21 to 163.88 ms. OctaneIntro advanced from 4,385
to 4,576 changes and its p95 fell from 35.07 to 31.28 ms. Both pairs
favoured the new kernel. Recounting the same traces with one or three
polls instead of two preserved both gains. Two boots per configuration
describe these runs only. OctaneIntro on Xsgi reached the display's
60 Hz ceiling.

The host recorded 119 and 118 readback synchronizations during Shuttle
on the previous kernel, 115 and 120 on the new one and zero during all
four OctaneIntro runs. Neither system copied the displayed image back
to the host CPU during observation. The board counters include the
four-second warmup and a one-second tail. Guest counters also include
the commands immediately around the test, so their totals can differ
by a few events.

The 2D worker skipped 40,391 and 40,449 band comparisons during
Shuttle and 42,208 and 42,216 during OctaneIntro. The ordinary
partial-write and readback paths stayed active.

## What caused the reads

The [earlier motion comparison](https://github.com/salvogendut/xiri/pull/49)
counted about 117 host GPU synchronizations per 65 seconds of Shuttle.
We used a temporary kernel to classify faults that led to a download.
It recorded the faulting task, whether the access was a read or a write,
and which part of the framebuffer it touched. We timed the resolution
inside `hq4fb_mmap` with `nanouptime`. The release kernel omits those
probes.

We moved the live 180×180 xclock with its 4Dwm title bar. Shuttle stayed
at (32, 32). Four circular drags ran in one XiriBSD 6.5.30 session.
Each ran for 36 seconds at 24 pointer events per second. We counted
visible changes after four seconds and collected counters over about
37 seconds. Window moves and screenshots were outside each interval.

| Clock origin | Changes in 32 s | GE frames | Xorg write faults | IMPACT reads | GPU syncs | Time in resolution |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| (820, 32) | 225 | 241 | 68 | 68 | 68 | 264.93 ms |
| (103, 720) | 224 | 256 | 0 | 0 | 0 | 0 ms |
| (103, 720) | 205 | 234 | 0 | 0 | 0 | 0 ms |
| (820, 32) | 215 | 240 | 70 | 70 | 70 | 386.85 ms |

All 138 faults in the timed intervals were Xorg writes in the clock
area. None fell in Shuttle. The hands visibly changed in every pair
of screenshots. The two upper runs spent about 0.88% of their
combined elapsed time resolving faults. The lower runs eliminated
every readback but showed no consistent gain in visible motion.
The demo and its OpenGL calls were the same throughout.

The desktop is 1280 pixels wide at four bytes per pixel. The driver
protects whole 16-row bands of the RAM framebuffer while the board holds
newer 3D pixels. A write anywhere in such a band can require fetching
the 3D part before allowing further access through the mapping. Even
disjoint horizontal areas can share a VM page. The driver preserves
neighbouring pixels on partial writes. We left that rule and the
desktop layout intact.

## Reducing the cost of 2D updates

Every tenth of a second the IP30 worker checked 5 MiB of genfb pixels
against a saved copy. A complete window on IMPACT often leaves almost
all of this memory unchanged. We first timed the full worker pass,
including any uploads. We then repeated it with the VM modify bits
checked before comparing each band. These runs used the usual clock
position and separate temporary timing kernels.

| Demo | Worker | GE frames | Passes | Worker time | Per GE frame | Share of interval |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Shuttle | Full scan | 255 | 401 | 1,556 ms | 6.10 ms | 3.79% |
| Shuttle | Track writes | 273 | 405 | 301 ms | 1.10 ms | 0.73% |
| OctaneIntro | Full scan | 1,443 | 412 | 1,580 ms | 1.09 ms | 3.85% |
| OctaneIntro | Track writes | 1,536 | 413 | 175 ms | 0.11 ms | 0.43% |

Each run covered roughly 41 seconds of wall time. Guest timers can
include interrupts and overlap other work. The per-frame column
divides total worker time by completed frames. The worker runs on its
own schedule.

The new kernel compares every band on entry. With an unread 3D window
on screen, it then checks and clears the modified bits for every page
in each band. A store through any user mapping makes that band eligible
for the existing byte comparison. The driver's own writes update both
copies. A mode change resets tracking. Console mode, synchronous
presentation and kernels that cannot defer downloads retain the full
comparison. No new Xorg interface or emulator operation is needed.

An audit kernel also compared the bytes of every band it would skip.
All 17,104 Shuttle and 18,728 OctaneIntro comparisons matched. The
instrumented runs establish the cost and check correctness. We used
the release builds for the visible rates above.

## Where the remaining time goes

The server and client account for the work very differently on these
systems. The table shows guest CPU seconds from `ps` around each
observation. It includes warmup, the tail and the surrounding guest
commands. The XiriBSD numbers average the two new-kernel runs, using
the same emulated CPU. IRIX reports whole seconds.

| Desktop and demo | Client | X server | Server user time | Server system time |
| --- | ---: | ---: | ---: | ---: |
| XiriBSD, Shuttle | 2.53 | 58.33 | 46.96 | 11.35 |
| IRIX, Shuttle | 53 on both runs | 1 and 0 | — | — |
| XiriBSD, OctaneIntro | 11.06 | 50.74 | 33.68 | 17.01 |
| IRIX, OctaneIntro | 19 on second run | 0 and 1 | — | — |

The first IRIX process filter missed the shortened name `octane_in`.
The second included it. These are CPU counters from different operating
systems. They show where to profile and cannot establish the cost of
any one graphics operation.

On the host, the IRIS MIPS thread used about one full core throughout.
The Radeon graphics engine was busy for 26% of the Shuttle interval on
XiriBSD and 66% on IRIX. The corresponding figures for OctaneIntro
were 65% and 69%. These are deltas of the emulator's DRM engine
counters, including presentation. Neither demo saturated the host GPU
throughout its run.

### What the SGI clients do

A snapshot with `fuser` on IRIX did not identify a device owner. We
booted a third disposable 6.5.30f copy and traced startup in each
demo's own `bin` directory under Xsgi, with `DISPLAY=:0`. We kept
this entirely separate from the timing comparisons.

```sh
/usr/sbin/par -s -i -SS -t 12 -o /tmp/Shuttle.par ./shuttle
/usr/sbin/par -s -i -SS -t 12 -o /tmp/OctaneIntro.par ./octane_intro
```

The same sequence succeeded in **each client process**. After opening
`/dev/opengl`, the demo issued these requests on the returned descriptor.

| Operation | Requests observed on original IRIX |
| --- | --- |
| Identify IMPACT | `GFX_GETNUM_BOARDS`, `GFX_GETBOARDINFO` |
| Attach and open a rendering node | `GFX_ATTACH_BOARD`, `RRM_OPENRN` |
| Bind the process and the clip region | `RRM_BINDPROCTORN`, `RRM_BINDRNTOCLIP` |
| Swap buffers | `RRM_SWAPBUF` |

These are selected successful calls from startup. They show that the
client attaches to the board and requests swaps. They do not measure
the cost of each operation or establish which processor transforms
every vertex.

On XiriBSD the same SGI applications use local indirect GLX. Xorg
runs Mesa and submits eligible primitives through NetBSD's HQ4 driver.
The [earlier Shuttle profile](https://github.com/salvogendut/xiri/blob/757cf03db8db70ff8eb344de749fd36e938daa8c/docs/results/2026-12-21-octane-motion.md#display-list-playback)
measured 68.97 ms drawing and 18.89 ms preparing state within 108.01 ms
of display-list playback. The next measurement should split the draw
time between transforming vertices, preparing materials and packing
HQ4 commands in Xorg. Keep the hardware submission format and check
the same poses and gestures.

## Reproducing the checks

Both private test disks descend from the December 21 motion builds.
Their installed component manifests differ from their respective
parents only in the kernel. They retain the private Mesa changes in
[Xiri PR 49](https://github.com/salvogendut/xiri/pull/49) and the
local GLX connection in [Xiri PR 44](https://github.com/salvogendut/xiri/pull/44)
and [NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31).
The [persistent mesh experiment](https://github.com/salvogendut/xiri/pull/48)
is absent. The native kernel and GLX checks used the driver built from
Xiri main separately. These disks and the original SGI media stay local.

### Native checks

Build `XIRI_IP30_DESKTOP` in the NetBSD fork. Follow the
[IMPACT build and test instructions](../../lab/impact-glx/README.md)
and pass `--xorg --uploads dma --present --check-frame --impact-glx "$work/glx"`
to `lab/ip30-impact/check.py` on each board. The test pauses after
each of three stores to the last pixel of the screen through two
mappings. The observer checks the colour on the board and the triangle
in the 3D window. Only then does the test hash the CPU mapping.

| Check | Solid IMPACT, 6.5.22 | High IMPACT, 6.5.30 |
| --- | ---: | ---: |
| 2D upload cases | 8 | 8 |
| Displayed images matching RAM and the previous kernel | 13 | 19 |
| Consecutive alias writes visible | 3 | 3 |
| GL colour and depth checks matching stock Mesa | 10 | 10 |
| Gamma ramp entries | 256 | 256 |
| Window swaps | 9 | 9 |

Both boards restored the decorated console and scrolled its text.
The tests also built the framebuffer object without the rendering
option. The complete desktop kernel kept the same baseline linker
warnings about a deprecated property function and the floating-point
object flags.

### Desktop coverage

Each release booted three times. The first boot checked the xdm logo,
Maze, the demo entries in Icon Catalog, the screen saver, wake on a key,
logout, the next login and the shutdown dialog. The next two boots
started 4Dwm and the native NetBSD ctwm desktop, with networking enabled
and disabled in turn. Both networked boots transferred 32 MiB in each
direction and the second verified the file retained from the first.
All six boots verified the 153 installed components and shut down cleanly.

We also compared 13 Shuttle poses on each High IMPACT disk with its own
previous release. All 5,704,140 pixels in the 26 crops matched. These
are fixed views, so they check drawing accuracy independently of the
timing runs. The older High IMPACT kernel passed the new alias test as
well. It has no `GE skipped` counter.

The Xiri test suite passed 207 tests on the topic branch and 212 in a
temporary tree with PRs 44 and 49. The NetBSD topic also combined
cleanly with PR 31. See the [build record](2026-12-21-octane-readback.json)
for the source revisions, component hashes, board counters and timings.

### Short tests on High IMPACT

These checks used 20 seconds of observation per demo after warmup.
The CPU option changes how IRIS rasterizes the submitted IMPACT
commands. The NetBSD graphics driver and Mesa stay active in both
modes. Use the paired minute runs above to assess the kernel change.

| IRIX release | IRIS rasterizer | Shuttle changes/s | OctaneIntro changes/s |
| --- | --- | ---: | ---: |
| 6.5.22 | Vulkan | 7.30 | 37.50 |
| 6.5.22 | CPU | 7.40 | 29.60 |
| 6.5.30 | CPU | 7.40 | 29.35 |

On 6.5.22 the Vulkan run gained 7.9 changes/s over CPU rasterization
in OctaneIntro. Shuttle stayed near 7.4 in both modes. The 6.5.30
Vulkan runs are in the one-minute table and have a different duration.

### Timing a pair

Use the [one-minute motion test](https://github.com/salvogendut/xiri/blob/757cf03db8db70ff8eb344de749fd36e938daa8c/docs/results/2026-12-21-octane-motion.md#repeating-the-measurements)
with a separate output directory and disposable overlay for each boot.
For the previous kernel, keep the `impact-motion` bundle in that
command. For the new kernel, change `impact-motion` to `impact-readback`.
Check that the GLX display is local with `--require-local` when using
the combined harness. Leave the 3D windows fully exposed.

Record the xclock position with `xwininfo -root -tree` and sample
`ps -axo pid,utime,stime,time,ucomm` and
`vmstat -ev | grep '^hq4fb0 GE '` on each side of the gesture.
Collect `mgras stats` in the monitor immediately around observation.
Take screenshots outside that interval. Compare deltas from the same
boot. On original IRIX, use `ps -e` and verify the same window positions.
To isolate the clock, run the same drag twice at each position with
the upper position first and last.

### Trying the disks

Choose one command from the Xiri checkout. The GPU launcher selects
High IMPACT on either disk. The ordinary `run-iris.sh` selects Solid
IMPACT for 6.5.22 and High IMPACT for 6.5.30. Both launchers use the
same writable overlay for a given release. Shut down the guest before
switching.

**IRIX 6.5.22**

```sh
.work/native/xiri-ip30-impact-readback-6.5.22-20261221/run-gpu.sh
```

**IRIX 6.5.30**

```sh
.work/native/xiri-ip30-impact-readback-6.5.30-20261221/run-gpu.sh
```

Press **Ctrl+P** if IRIS starts paused. At xdm, enter `xiritest` in both
fields. Open **Icon Catalog → Demos → Shuttle**. Hold the left mouse
button and drag the model in a small circle. Leave the window
fully visible in the top left. Compare `vmstat -ev | grep '^hq4fb0 GE '`
before and after a drag. Then move xclock below Shuttle and repeat.
Look for `frames` and `skipped` increasing in both runs. While the clock
is below the model, `faults` and `downloads` should stay nearly flat
if no other window touches those rows. The move itself can cause reads.
**OctaneIntro** rotates the logo without pointer input.

Use **Toolchest → System → Shut Down System** before switching disks.
Prefix either launcher with `XIRI_RASTER=cpu` to test CPU rasterization.
