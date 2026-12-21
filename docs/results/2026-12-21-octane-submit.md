# Faster Octane GLX and repeated demo launches

On emulated High IMPACT, OctaneIntro now rotates at **20.85–22.15
visible changes per second**. Shuttle responds to a continuous drag
at **6.00–6.15**. The original IRIX 6.5.30f desktop still leads at
37.60 and 10.60 respectively. The largest improvement for daily use
is that Xorg can reclaim a GLX context when the application disappears.

The [measurements](2026-12-21-octane-submit.json) cover both IRIX
desktop releases on XiriBSD and a replay of the original IRIX 6.5.30f
traces. The [build guide](../../lab/impact-glx/README.md) includes
the commands for checking acceleration, motion, transport and repeated
launches. The new disks use Xiri `b898a6c2` and the module from
[NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31).
The kernel, Xorg executable and wsfb driver are unchanged.

## Try it

These [private Octane disks](../../lab/impact-glx/README.md#make-a-private-test-disk)
pair the XiriBSD IP30 kernel and module with the owner's SGI software.
Use the normal [installation guide](../XIRI-INSTALLATION.md) for a new
system. On the lab workstation, start one guest from the Xiri checkout.

**6.5.30 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-stream-6.5.30-20261221/run-iris.sh
```

**6.5.22 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-stream-6.5.22-20261221/run-iris.sh --device impact@slot_a,model=high
```

Omit the board argument on 6.5.22 for Solid IMPACT. The two textured
scenes use software on that board.

1. If paused, press **Ctrl+P**. Use `xiritest` in both xdm fields.
2. Open **Icon Catalog → Demos → Shuttle** and drag horizontally in
   the model. Leave the entire window visible. Run
   `vmstat -ev | grep 'hq4fb0 GE'` in winterm before and after the
   drag to compare the lighting, texture and blend counts.
3. Close Shuttle. Double-click **OctaneIntro**. The textured SGI logo rotates
   by itself. Close and reopen it several times.
4. To compare the original connection on the same desktop, close the
   demo and run the command below in winterm. Shut down from
   **Toolchest → System → Shut Down System** when finished.

```sh
XIRI_GLX_KEEP_DISPLAY=1 /emul/irix/usr/demos/xiri/OctaneIntro
```

The [launcher](../../lab/impact-glx/launch-demo.c) checks only Xiri's
screen-zero loopback session. NetBSD Xlib accepts `unix/:0` for the
local transport. The SGI program uses `unix:0`. Trying the SGI spelling
in the native check silently kept the old loopback connection during
qualification. We verified the native socket family and added
`--require-local` to check the program's display **after** it starts.
The launcher preserves a different display, a failed connection or an
explicit opt-out. It uses the user's normal X authority and leaves the
rest of 4Dwm on its existing display.

## Visible motion

Each number is a rate in visible changes per second. Each pair of
numbers comes from two independent cold boots. The previous results
come from the [December 20 builds](2026-12-20-octane-raster.md).

| Desktop and board | Previous Shuttle | New Shuttle | Previous OctaneIntro | New OctaneIntro |
| --- | ---: | ---: | ---: | ---: |
| XiriBSD 6.5.30, High | 5.90, 6.00 | 6.00, 6.10 | 19.60, 19.15 | 20.85, 21.65 |
| XiriBSD 6.5.22, High | 5.55, 5.75 | 6.10, 6.15 | 18.90, 19.50 | 22.15, 21.85 |
| XiriBSD 6.5.22, Solid | 2.60, 2.60 | 2.95 | 1.95, 2.30 | 2.10 |
| IRIX 6.5.30f, High, Xsgi | — | 10.60 | — | 37.60 |

Shuttle's median time between confirmed changes on High IMPACT fell
from 163–167 ms to 150–151 ms. OctaneIntro's median stayed near 53 ms.
The logo had more visible changes during the full interval even though
its typical interval changed little. With just two runs on each High
IMPACT desktop the small differences between releases are inconclusive.
On Solid IMPACT both textured applications drew in software with zero
geometry engine submissions. We have no 6.5.22 Xsgi comparison.

We used the [same observer](2026-12-20-octane-pipeline.md#method)
with IRIS `6377124f`, one emulated R10000, 512 MiB of memory,
1280×1024 output and two raster threads. Only one guest ran during
each timing test. We checked the hashes of both Octane Demos 1.3
executables and recounted the earlier traces, including the original
6.5.30f run on a disposable disk under Xsgi.

After four seconds of warmup, the observer samples a 300×300 interior
region for 20 seconds. A new image has to persist for two polls.
Partial redraws can count and changes elsewhere on the screen do
not count. The drag sends 24 mouse events per second throughout
warmup and sampling. OctaneIntro rotates on its own. Board counters
include the warmup and the interval to capture a final screenshot,
so they cover more time than the observer.

## What changed

### Shuttle

When Shuttle draws the model, the original client sends GLX commands to
Xorg. Mesa transforms vertices for visibility checks, packs eligible
geometry for the Octane board and retains enough information to replay a
draw in software. Three changes reduce the cost of that work.

* The [coverage test](../../lab/impact-glx/impact-words.h) finds the
  range of pixel centres that a projected triangle might reach. For a
  small range it also checks whether any triangle edge separates the
  **entire** range from the triangle. That catches thin diagonal
  surfaces whose horizontal and vertical bounds each contain a sample.
  The test keeps ties, pads each axis by 9/256 pixel for rounding and
  requires the same matrix and viewport checks as the previous build.
* [Mesa](../../lab/impact-glx/impact-mesa.patch) computes software edge
  data when it rasterises or replays a triangle. Accepted hardware
  triangles keep their original coordinates, order and reciprocal area.
* The vertex interpreter can stay on its previous program while a
  recognised program runs through the specialised path. Switching
  back, auditing or receiving a short buffer binds the correct program
  first. Softpipe reads caller-supplied constants without allocating a
  temporary resource per update. It still flushes before changing the
  binding, retains actual resources and tracks updates at reused addresses.

The fixed drag needed 86,995 lit triangles, down from 97,723. The
blended count stayed at 132, textured at 18,961 and retained texture
sets at ten over eleven board submissions. The comparison used the
whole 515×426 model area for the initial view and twelve positions.
**All 2,852,070 pixels were identical** to the previous accelerated
build. Twelve views were distinct.

### OctaneIntro

A large GLX Render request carries 209,856 bytes. With the old local
socket defaults, one trace split it across 27 writes. The application
did not request more space. The [IRIX probes](../../lab/irix-browser-network/)
ran on original 6.5.22f and 6.5.30f and on both XiriBSD desktops.

| Fresh socket | Original IRIX, both ABIs | XiriBSD, both ABIs |
| --- | ---: | ---: |
| Local send and receive | 128 KiB | 128 KiB, previously 8 KiB |
| TCP send and receive | 60 KiB | 32 KiB |

[NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31)
requests those local reservations in `compat_irix_o32` when an IRIX
program creates a stream socket. Native limits still apply. The test
machines kept NetBSD's local defaults of 8192 bytes and the existing
TCP defaults. The o32 and n32 tests also set each size explicitly to
8, 64 and 128 KiB. All of those values read back correctly. The existing
pending-error probes still returned the expected sixteen words.

A separate instrumented 6.5.30 boot interleaved four loopback and four
local launches on the same board. Each launch sampled visible motion
for 13 seconds. The table gives the median of the four measurements in
each group. The server measured the gap before the large request, the
time inside Render and the swap separately. The gap includes client work,
transport and scheduling.

| X connection | Visible changes/s | Gap before Render | Inside Render | Swap |
| --- | ---: | ---: | ---: | ---: |
| Loopback TCP | 18.65 | 9.49 ms | 13.85 ms | 19.24 ms |
| Local stream | 22.12 | 5.17 ms | 13.92 ms | 19.03 ms |

### Repeated launches

Before this change the X server held on to the current GLX context
if the client disappeared before releasing it. One 6.5.30 run started
with 64,600 KiB of Xorg virtual memory. The sixth launch reached
1,722,744 KiB. The seventh failed with `GLXBadContext`.

In this Xorg version the context tag is the resource ID. An explicit
destroy of a bound context already defers removing that ID until the
client changes context. On disconnect the resource can disappear
before the drawable. The [GLX change](../../lab/impact-glx/impact-xorg.patch)
releases the binding at that point so normal context destruction can
finish. Ten small clients per board read back a green pixel, swap and
exit with the context bound. Five explicitly destroy the current
context **before** drawing to check that its tag still works.

We repeated the full application test on both High IMPACT desktops.
Each 4Dwm login launched OctaneIntro 24 times from Icon Catalog. After
each launch we verified visible rotation, textured board submissions
and the client's local display. We disconnected the client, waited
for the process to exit and checked the X server's process ID. All
48 launches succeeded. Each login used a single Xorg process.

Xorg memory in KiB comes from NetBSD `ps`. The peak columns show the
largest sample taken with a window open. The final columns are the
sample after the last disconnect.

| Release | Initial virtual | Peak virtual | Final virtual | Initial resident | Peak resident | Final resident |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 6.5.22 | 58,008 | 327,976 | 130,888 | 26,080 | 100,136 | 90,248 |
| 6.5.30 | 61,592 | 334,552 | 115,672 | 29,184 | 88,664 | 69,080 |

The large per-launch jump that preceded the seventh-launch failure
is gone. Both servers retained more memory than at login. These
measurements do not distinguish allocator caching from smaller leaks.
An earlier build with the same GLX change and loopback TCP also passed
12 launches on each release. The evidence records those runs separately.

## Diagnostic timings

Shuttle's initial profile showed 32 vertex program changes and 132
vertex constant updates per frame. For each experiment we alternated
four modes in four-frame groups. We discarded the initial block and
incomplete blocks, took a median for each group, then compared those
medians within the same 16-frame block. The test modes were only in
diagnostic builds. The intervals overlap, so their differences cannot
be added together.

| Comparison against that experiment's control | Median difference | Faster blocks |
| --- | ---: | ---: |
| Reject triangles separated from all possible sample centres, time between swaps | −3.58 ms | 14/17 |
| Defer edge setup, time between swaps | −5.14 ms | 14/17 |
| Defer vertex interpreter binding, program changes only | −4.37 ms | 16/16 |
| Borrow constants directly, constant updates only | −2.20 ms | 16/16 |
| Apply both state changes, time between swaps | −9.22 ms | 15/16 |

The coverage test skipped a median of 897.5 additional triangles per
paired group at a cost of 0.48 ms in the geometry loop. An alternative
using only the two diagonal axes skipped 339 and cost 0.65 ms there.
The median interval differences were close, so we kept the edge test
that removed more board work. For OctaneIntro the paired difference
from both state changes was only −0.86 ms in seven blocks. The logo
changes programs and constants much less frequently than Shuttle.

## Desktop checks

The graphics checks ran on 6.5.22 with Solid IMPACT and 6.5.30 with
High IMPACT. On each board ten readbacks, including colour and depth,
matched stock Mesa. The display checks also covered the 256-entry
gamma ramp, packed swaps and software replay, windowed gears,
and 28 full-frame comparisons across the two boards. The High IMPACT
texture tests counted 99 page loads and 65 reuses. Both counters
stayed at zero on Solid IMPACT.

The host suite passed 206 tests, including 37 Octane GLX tests.
Clang's address and undefined-behaviour sanitizers passed the word,
strip and dispatch checks. We also combined the code with the
[XScreenSaver tools](https://github.com/salvogendut/xiri/pull/43)
in a temporary checkout. All 212 tests passed together.

The functional checks below ran on
disposable overlays with other IRIS guests active. The speed table
above uses separate, single-guest boots.

* Both disks booted with the framed console and showed 1280×1024
  sessions for `xiritest` in 4Dwm and `netbsdtest` in ctwm. The
  separate desktop checks covered window stacking and a visible,
  gold Maze board during a drag.
* The first of three additional boots per disk opened Maze, Noodle,
  SceneViewer, Texture, Perfly, Sphere, Shuttle, VKI and OctaneIntro.
  We checked the CD icon, read-only media, refusal to eject a busy
  disc, eject, reload and opening the volume. The saver ran after
  logout and a fresh login. The 6.5.22 desktop confirmed shutdown from
  its desktop menu. On 6.5.30 Toolchest confirmed it. Both also cancelled
  a shutdown request from the other menu.
* The next boots checked the retained clock setting and files,
  serial I/O, network service with a 32 MiB transfer in each direction
  and operation with the network disconnected. Both user sessions
  worked in both conditions. All six boots used HQ4 DMA and halted
  cleanly. The original disk and firmware hashes still match.
