# Octane Shuttle and OctaneIntro on XiriBSD

On the emulated Octane with 6.5.30 and High IMPACT, **Shuttle improved
from 3.00 to 5.90–6.00 visible changes per second**. During a drag, the
median interval fell from 317 to 163 ms. Skipping small triangles that
cannot cover a pixel accounted for most of the gain since the
[lighting build](2026-12-20-octane-transform.md).

The new 6.5.30 OctaneIntro runs measured 19.15 and 19.60 changes per
second, close to the previous 19.35. Original IRIX 6.5.30f reached
10.60 in Shuttle and 37.60 in OctaneIntro on the same emulated
machine. The gap remains substantial in both demos.

## Try it

Run one command from the Xiri checkout on the lab workstation. The
private disks contain the owner's Octane Demos 1.3. Each launcher
keeps changes in its own overlay. For a fresh installation, follow
the [installation guide](../XIRI-INSTALLATION.md).

**6.5.30 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-raster-6.5.30-20261220/run-iris.sh
```

**6.5.22 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-raster-6.5.22-20261220/run-iris.sh --device impact@slot_a,model=high
```

Omit the board override on 6.5.22 to try Solid IMPACT. It lacks
texture RAM. Both textured demos take the software path on that board.

1. Press **Ctrl+P** if paused. Use `xiritest` in both xdm fields.
2. Open **Icon Catalog → Demos → Shuttle**. Keep the whole window
   visible. Hold the left mouse button and drag horizontally. Some
   controls and the first stationary view use software.
3. In winterm, compare `vmstat -ev | grep 'hq4fb0 GE'` before and after
   a drag. On High IMPACT expect the lit, textured and blended triangle
   counters to advance. The retained counter increments when the driver
   can reuse an entire set of textures.
4. Close Shuttle and open **OctaneIntro**. The logo rotates by itself.
   The textured and blended counts should increase.
5. For the [reference display ramp](2026-12-20-octane-pipeline.md#colour),
   try `/usr/X11R7/bin/xgamma -gamma 1.7`. Use `-gamma 1.0` to restore
   the default. Shut down from **Toolchest → System → Shut Down System**.

## Visible motion

Each cell gives the number of confirmed changes in 20 seconds and
the rate per second in parentheses. **Merged** is the
[earlier build](2026-12-20-octane-motion.md) at Xiri PR 41.
**Lighting** introduced board transforms and texture reuse. **New**
and **repeat** are separate cold boots of the same new disk per release.

| System | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| XiriBSD 6.5.30, High, merged | 60 (3.00) | 387 (19.35) |
| XiriBSD 6.5.30, High, lighting | 87 (4.35) | 383 (19.15) |
| XiriBSD 6.5.30, High, new | 118 (5.90) | 392 (19.60) |
| XiriBSD 6.5.30, High, repeat | 120 (6.00) | 383 (19.15) |
| IRIX 6.5.30f, High, Xsgi | 212 (10.60) | 752 (37.60) |
| XiriBSD 6.5.22, High, merged | 61 (3.05) | 381 (19.05) |
| XiriBSD 6.5.22, High, lighting | 90 (4.50) | 379 (18.95) |
| XiriBSD 6.5.22, High, new | 111 (5.55) | 378 (18.90) |
| XiriBSD 6.5.22, High, repeat | 115 (5.75) | 390 (19.50) |
| XiriBSD 6.5.22, Solid, merged | 44 (2.20) | 45 (2.25) |
| XiriBSD 6.5.22, Solid, lighting | 43 (2.15) | 46 (2.30) |
| XiriBSD 6.5.22, Solid, new | 52 (2.60) | 39 (1.95) |
| XiriBSD 6.5.22, Solid, repeat | 52 (2.60) | 46 (2.30) |

On Solid IMPACT the two runs submitted zero triangles to GE11 for
either textured demo. Shuttle reached 2.60 in both. The logo slowed
to 1.95 in the first run, then matched the 2.30 lighting result.
The software path still has much longer stalls than High IMPACT.

The [measurement method](2026-12-20-octane-pipeline.md#method) uses
IRIS `6377124f`, one emulated R10000, 512 MiB of RAM, 1280×1024 output
and two raster threads. We ran one guest at a time. The observer counts
changes persisting for two consecutive samples in a 300×300 interior
rectangle. Partial redraws can count. A change outside the rectangle
does not count. After four seconds of warmup, the observer samples for
20 seconds. Shuttle gets 24 mouse events per second throughout the run.
OctaneIntro rotates without user input.

We checked the Octane Demos 1.3 executable hashes and recounted the
lighting traces and the earlier run on a disposable original IRIX
6.5.30f disk under Xsgi. We have no corresponding Xsgi trace for
6.5.22.

### Shuttle response on High IMPACT

Times in milliseconds measure intervals between confirmed changes.
Shorter intervals mean the model responded more frequently to the
continuous drag.

| System | Median | 90th percentile | Longest |
| --- | ---: | ---: | ---: |
| 6.5.30, lighting | 211 | 245 | 459 |
| 6.5.30, new | 163 | 195 | 366 |
| 6.5.30, repeat | 163 | 199 | 224 |
| 6.5.22, lighting | 207 | 240 | 467 |
| 6.5.22, new | 167 | 203 | 407 |
| 6.5.22, repeat | 163 | 202 | 346 |
| IRIX 6.5.30f, Xsgi | 85 | 102 | 195 |

## IRIS settings

We kept the 6.5.30 High IMPACT disk and input sequence fixed and
checked the number of MGRAS raster threads in each running emulator.
One and four threads each had one run. The two default runs give
a sense of the spread across boots.

| Raster threads | Shuttle changes/s | OctaneIntro changes/s |
| --- | ---: | ---: |
| 1 | 5.55 | 16.85 |
| 2, default for the test disks | 5.90–6.00 | 19.15–19.60 |
| 4 | 5.25 | 20.55 |

Two threads gave the best Shuttle results. Four helped the logo,
which fills a much larger window. To try the four-thread setting on
the same image, run this from the checkout.

```sh
IRIS_MGRAS_ENGINES=4 ./.work/native/xiri-ip30-impact-raster-6.5.30-20261220/run-iris.sh
```

The emulator filled all 4,096 JIT page slots on both default runs.
With `IRIS_JIT_PAGES=8192`, it used 6,064 slots. The larger pool gave
5.25 in Shuttle and 19.50 in OctaneIntro in one trial at two raster
threads. We kept the original page capacity.

## What changed

### Shuttle

Shuttle sends its opaque meshes through the [GE11 lighting path](2026-12-20-octane-transform.md#how-the-work-is-divided).
Many small, distant triangles take time to assemble and submit even
when they cannot cover a pixel. Mesa now tests their projected bounds
before sorting and packing them. If all three vertices fall between
the same two sample centres along either axis, the triangle can be
skipped.

This test only applies to the single-sample, half-pixel-centred
framebuffer with a matching full viewport. Mesa checks that the
projection and model-view product agrees with the shader matrix.
The [interval test](../../lab/impact-glx/impact-words.h) expands
the bounds by 9/256 pixel at both ends for rounding and the board's
subpixel grid. Geometry close to a sample centre still goes to GE11.
If the matrix check fails, the whole draw keeps the old coverage path.

### Textured surfaces and the Octane logo

* The [GLX decoder](../../lab/impact-glx/impact-run.h) recognises an
  exact pair of commands, `End` and `Begin(GL_TRIANGLE_STRIP)`, after
  a complete run of packed vertices. Mesa starts a new strip record
  while keeping the current attributes. Three-vertex strips, buffer
  boundaries and display-list compilation still use Mesa's handlers.
* [Softpipe](../../lab/impact-glx/impact-mesa.h) can prepare a set of
  smooth, unclipped strips or quads once. Each strip starts with its
  own winding. Quads use the same diagonal and final vertex as the
  ordinary draw path. If a triangle needs software rendering, Mesa
  resumes at that triangle and keeps the accepted prefix.
* For textured draws with positional lighting, Mesa can reuse the
  projection and colour of an identical position and normal in that
  draw. It computes the texture coordinates separately for each vertex.
  This preserves texture seams and lighting changes at sharp edges.

Xorg and Mesa use version 2 of their private vertex stream. Update
both modules together. This stage uses the same kernel and matching
compatibility module as the [lighting disks](2026-12-20-octane-transform.md#try-it).

## How we chose the changes

We alternated variants every three frames of a single Shuttle drag.
For each complete block we compared the median time per variant
with the control in the same block. These diagnostic builds ran with
instrumentation and sometimes shared the host with another guest.
The times overlap and should be read separately.

| Diagnostic change | Complete blocks | Median change inside GLX Render | Blocks with faster Render |
| --- | ---: | ---: | ---: |
| Skip unsampled geometry before sorting | 22 | −10.98 ms | 19 |
| Reuse projected positions and lighting | 13 | −3.22 ms | 10 |
| Share quad setup | 13 | −2.30 ms | 10 |
| Look up the last texture first | 13 | −0.20 ms | 7 |

The largest reduction came at swap. With the coverage check enabled,
the median paired swap time fell by 39.67 ms. We kept the normal
texture lookup because the small difference was inconsistent.
The earlier [strip experiment](2026-12-20-octane-transform.md#where-time-goes)
measured the cost of processing adjacent logo strips in Xorg and
Mesa. Unlike Shuttle, OctaneIntro uses no GE11 lighting in these runs.

## Correctness

We compared the same button press and movements on the two 6.5.30
High IMPACT disks. Each movement had to produce a new stable image.
The [comparison](../../lab/ip30-impact/compare-shuttle.py) verifies
the recorded model hashes and checks the same 515×426 rectangle from
the client origin for the resting view and each of 12 steps.

All 13 views matched exactly across **2,852,070 pixel positions**.
The control and new runs each had 12 distinct model images. Over the
same 11 board submissions the lit count fell from 232,496 triangles to
97,723, a reduction of 58%. Both runs kept all 18,961 textured and
132 blended submissions and reused the texture set ten times.

In the 6.5.30 OctaneIntro run, the control and new traces had 480
consecutive matching images in the sampled region. The 6.5.22 High
IMPACT pair shared 470. The two new High IMPACT releases shared 474.
These checks include warmup.

On both boards all ten GLX readbacks matched stock Mesa byte for byte.
The tests require log evidence that the grouped paths ran. They cover
texture seams, a format change, clipping and fallback partway through
a group. A separate mesh places 128 triangles around pixel centres.
Exactly 64 reached GE11, including triangles just 1/32 pixel wide.
The test checks the displayed image first because a back-buffer read
can return the drawable to software rendering.

All 11 Solid and 17 High full-screen captures matched the framebuffer
mapping. The High board recorded 99 individual texture loads and 65
reuses. Solid recorded zero for both. The tests also exercised 256
gamma entries, the colour ramp reset, moving gears, obscured windows,
pointer input and the framed console.

## Desktop checks

Both CHDs passed verification. Both releases reached the 1280×1024
4Dwm desktop and the standard NetBSD ctwm desktop, completed the
window stacking test, returned to xdm and halted cleanly.

In an isolated boot of each default board, Maze remained gold and
the host counted changes during a 30-second drag. The GE frame counter
and the host observer cover different work. Only the column of visible
changes measures what persisted on screen.

| Default board | Lighting changes/s | New changes/s | GE frames |
| --- | ---: | ---: | ---: |
| 6.5.22, Solid | 26.63 | 26.93 | 1049 |
| 6.5.30, High | 26.37 | 26.70 | 803 |

Both systems also passed the two login sessions, Maze, window stacking,
logout and shutdown on the [merged IRIS tree](../FORKS.md#iris-upstream-updates).
Those two guests ran together. The table uses the isolated runs on the
same emulator revision as the IRIX comparison.

On the first of three additional boots each release opened all nine
Icon Catalog demos. Both opened a read-only CD, refused to eject it
while busy and ejected it after the last user closed it. The screen
saver ran again after logout and login. On 6.5.22 we cancelled a
Toolchest shutdown and confirmed it from the desktop menu. On 6.5.30
we cancelled the desktop dialog and shut down from Toolchest.

The networked boot transferred 32 MiB in each direction, checked the
file retained from the first boot and verified the saved clock offset.
The final boot ran offline. Both logins worked with and without the
network. All six boots verified the installed components, recorded HQ4
DMA uploads and ended with clean shutdowns.

## Reproduce the comparison

Follow the [Octane lab guide](../../lab/impact-glx/README.md) with
the IP30 desktop kernel and module from [NetBSD PR 30](https://github.com/salvogendut/NetBSD-xiri/pull/30)
at `09211a59d8a`. The rendering changes are at `545aaf3e` and the
capture comparison is in `0a02ea73`. The [measurement record](2026-12-20-octane-raster.json)
includes hashes of the images, components, original applications and
traces. Keep licensed material in the owner's private test directories.

* Use `--octane-scenes --require-ge` on 6.5.30. Add `--board highimpact`
  for 6.5.22 High IMPACT. Use `--octane-scenes` alone for 6.5.22 Solid.
* In separate runs use `--shuttle-poses --require-ge` on the lighting and
  raster disks, keeping the board and display gamma unchanged. Run
  `python3 lab/ip30-impact/compare-shuttle.py CONTROL CANDIDATE` with
  the two output directories. This comparison uses the exact default.
* Use the visible motion runs for timing. Cold boots, overlays and
  input sequences are separate for each release. The Xorg counters
  include warmup. They measure driver work across a longer interval.
