# Octane desktop lighting on GE11

On the emulated 6.5.30 Octane with High IMPACT, Shuttle went from
**3.00 to 4.35 visible changes per second**. During a drag, the median
interval fell from 317 to 211 ms. The same change helped 6.5.22 on
High IMPACT. Original IRIX 6.5.30f reached 10.60 on this model.

OctaneIntro stayed near 19 changes per second, about half the Xsgi
rate. The moving logo consists of textured surfaces and an overlay.
The new lighting path handles opaque, untextured meshes.

## Try it

Run one command from the Xiri checkout on the lab workstation. The
private disks contain the owner's Octane Demos 1.3. Each launcher
keeps changes in its own overlay. For a fresh installation, follow
the [installation guide](../XIRI-INSTALLATION.md).

**6.5.30 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-transform-6.5.30-20261220/run-iris.sh
```

**6.5.22 with High IMPACT**

```sh
./.work/native/xiri-ip30-impact-transform-6.5.22-20261220/run-iris.sh --device impact@slot_a,model=high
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
the rate per second in parentheses. The
[previous disks](2026-12-20-octane-motion.md#try-it) already use
texture RAM, depth strips and a bounded clear for black backgrounds.

| System | Shuttle | OctaneIntro |
| --- | ---: | ---: |
| XiriBSD 6.5.22, High, previous | 61 (3.05) | 381 (19.05) |
| XiriBSD 6.5.22, High, new | 90 (4.50) | 379 (18.95) |
| XiriBSD 6.5.30, High, previous | 60 (3.00) | 387 (19.35) |
| XiriBSD 6.5.30, High, new | 87 (4.35) | 383 (19.15) |
| IRIX 6.5.30f under Xsgi, High | 212 (10.60) | 752 (37.60) |
| XiriBSD 6.5.22, Solid, previous | 44 (2.20) | 45 (2.25) |
| XiriBSD 6.5.22, Solid, new | 43 (2.15) | 46 (2.30) |

Both High IMPACT runs previously had three gaps of at least half a
second during a Shuttle drag. Neither new run had one. On 6.5.30 the
90th percentile fell from 355 to 245 ms. IRIX had a median interval
of 85 ms and a maximum of 195 ms. The new 6.5.22 Solid run included a
2.50 s pause. These are single runs. Differences of a few changes
over the full sample need repeat measurements.

The [comparison method](2026-12-20-octane-pipeline.md#method) uses
IRIS `6377124f`, a single emulated R10000, 512 MiB of RAM, 1280×1024
output and two raster threads. We ran one guest at a time. We
recounted the earlier XiriBSD and original IRIX traces, including
the run on a disposable IRIX 6.5.30f disk under Xsgi. We checked the
executable hashes across both demo installations and the original.
The XiriBSD tests use the linear display ramp. This comparison covers
emulation only.

The observer watches a 300×300 interior rectangle. After four seconds
of warmup, it accepts a changed image after two consecutive matching
samples. A partial redraw can count. A static image counts once.
Shuttle gets 576 mouse events at 24 Hz, including warmup. OctaneIntro
gets no input. This measures visible changes, independently of the
number of swaps or triangles submitted by the guest.

## How the work is divided

The original [GE11 check](2026-12-20-octane-motion.md#ge11-transform-and-lighting-test)
used directional lights. Shuttle also uses a point light and specular
highlights. We compared the same 65,295 input vertices in a private
diagnostic kernel. The geometry engine has enough depth storage for
part of the 440×358 window at a time. Blindly submitting the entire
mesh to both depth strips more than doubled the draw time.

| Geometry sent to GE11 | Submitted vertices | Command words | Median draw |
| --- | ---: | ---: | ---: |
| Mesa projection, lighting and culling | — | — | 25.30 ms |
| Whole mesh in both strips | 130,590 | 872,632 | 68.55 ms |
| Select the strips that each face touches | 68,568 | 459,172 | 34.14 ms |
| Select strips and cull hidden faces in Mesa | 32,835 | 219,544 | 26.02 ms |

The times cover the draw through board idle. They exclude Mesa's
preparation and the subsequent pixel comparison. We discarded the
first pass and took the median of seven more. All four paths covered
the same 49,543 pixels. With board lighting, five pixels differed from
the prelit reference by one RGB level. No pixel changed coverage.

The [desktop path](../../lab/impact-glx/README.md#rendering-and-fallback)
uses the last split. Mesa keeps the projection needed for clipping,
face selection and depth strips. GE11 transforms the submitted
positions and normals, evaluates the lights and draws the pixels.
Mesa preserves the shader inputs and triangle order for a software
read or a swap with an obscured window. A lit frame gets a full clear
and readback.

Across 41 rotating Shuttle frames we also replayed four command
variants per frame in a diagnostic kernel. The full XRGB mappings
matched. Reusing the last normal within a light group saved a median
1.97 ms per paired presentation. Switching to bulk bus writes cost
2.33 ms. The desktop keeps individual command writes.

The driver returns a generation for the complete set of textures in
TRAM. Mesa verifies the source bytes before reusing that generation.
The kernel checks the generation and layout under the board lock.
Changing an image or replacing the set in another context leads to
a fresh comparison and upload where needed.

On 6.5.30 High IMPACT the board drew 2,189,497 lit triangles during
103 Shuttle frames including warmup. It reused the full texture set
102 times. On 6.5.22 High IMPACT the corresponding counts were
2,232,633 lit triangles and 104 reuses over 105 frames. The logo
used no board lighting on either release.

## Correctness

We captured the resting view and 12 steps of the same Shuttle drag
on the previous and new 6.5.30 disks. A move has to change the model,
then two successive captures must agree. This avoids comparing a cold
first draw with a later position. Both runs showed 12 distinct views
in the observer rectangle. Over the full 515×426 window, **26 of
2,852,070 pixel positions differed**. Every difference was a single
RGB level. The views include the controls and window borders.

The High IMPACT logo traces shared 478 consecutive confirmed images
between old and new 6.5.30 runs. The 6.5.22 pair shared 475. The
new releases shared 476 in sequence, including warmup. This comparison
covers the observed rectangle.

Both boards matched stock Mesa on all ten GLX readbacks, including
the new object and texture lifetime test. The native presentation
check matched all 11 Solid and 17 High full-screen captures with the
XRGB mapping. High reported 99 individual texture loads and 65 reuses,
Solid zero of each. Both passed the separate gamma, clipping, gears,
pointer and framed console checks.

## Desktop checks

Both CHDs passed verification. Each release passed three boots on
a disposable overlay. Both ran all nine Demos entries, opened and
ejected a read-only CD, refused to eject a busy disc, ran the screen
saver after a second login and shut down from the menu. The online
tests transferred 32 MiB in each direction and checked a retained file.
Both desktops worked offline. On the merged IRIS tree, both releases
also passed the 1280×1024 4Dwm and native ctwm sessions, Maze,
restacking, logout and shutdown. Those checks ran separately from the
motion comparison.

The Maze check followed a 30-second drag on the default boards and
checked the board's gold colour. Both samples were lower than in the
previous runs. We have seen [variation between boots](2026-12-20-octane-dispatch.md#regression-checks)
and have kept the individual results.

| Default board | Previous changes/s | New changes/s | GE frames |
| --- | ---: | ---: | ---: |
| 6.5.22, Solid IMPACT | 28.30 | 26.63 | 800 |
| 6.5.30, High IMPACT | 28.37 | 26.37 | 796 |

## Where time goes

We timed intermediate builds separately from the visible runs.
In the Shuttle profile, 158 softpipe draw calls per frame took a
median 163 ms in the previous renderer and 84 ms with board lighting.
The second profile preceded the complete texture reuse and final
compiler changes. Presenting that frame cost another 76 ms, including
49 ms sending commands. These figures help locate work and come
from different runs than the table above.

In the logo profile, softpipe drawing took 8.65 ms per frame and
kernel presentation took 17.36 ms, including 5.10 ms waiting for the
board and 4.54 ms reading pixels. A separate Xorg trace saw the same
nine GLX requests in all 66 sampled frames. The largest Render request
was 209,856 bytes. It arrived after a median 10.76 ms gap and took
17.36 ms to dispatch. The dispatch interval includes Mesa work.
The gap includes client work, transport and scheduling.

Two separate experiments identified work for the next build.

* We alternated five-frame groups on the same rotating logo, with
  and without a short path for adjacent GLX strips and shared setup
  in softpipe. Together they reduced the median time inside Render
  by 3.38 ms across 14 paired blocks. Thirteen blocks were faster.
* For Shuttle we compared three-frame groups with different checks
  for triangles that miss all pixel centres. Across 13 complete
  blocks, checking both axes cut the median presentation interval
  by 35.8 ms compared with the lighting build. Xorg dispatch time
  varied in both directions. This run shared the host with other
  guests. The paired results guide the next test. The disks above
  use the full set of lit triangles.

## Reproduce the checks

Use the [Octane lab instructions](../../lab/impact-glx/README.md) with
Xiri `9c6405d6`, the IP30 desktop kernel and matching module from NetBSD
`09211a59d8a` and the owner's SGI demos. The
[measurement record](2026-12-20-octane-transform.json) includes the
component hashes and release-specific disk, readback and motion results.

* Use `--octane-scenes --require-ge` for High IMPACT. Add
  `--board highimpact` on 6.5.22. The default 6.5.22 board uses
  `--octane-scenes` alone.
* Run `--shuttle-poses --require-ge` separately on the two 6.5.30
  disks. Use the same board, gamma and mouse settings. Compare the
  full 515×426 window as well as the interior digests.
* Check the board counters alongside visible output. The GE frames
  include warmup. Use the standalone observer for motion rates and
  keep the concurrent login checks separate.
