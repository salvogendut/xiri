# Octane 3D windows with on-demand readback

Keeping the finished window on IMPACT nearly doubled OctaneIntro's
visible rate on the Radeon. On the 6.5.30 desktop it rose from **17.65
to 33.90 changes per second**. Shuttle improved from **5.30 to 6.80**
and still falls well short of Xsgi. On this host the GPU now helps
OctaneIntro. CPU and GPU rasterization are close for Shuttle.

On-demand readback is enabled by the paired IP30 kernel and private
wsfb module. The choice of IRIS rasterizer stays separate. The new
test disks include a launcher for each configuration.

[Measurements and hashes](2026-12-21-octane-resident.json) ·
[Try the disks](#try-the-disks) ·
[Driver contract](https://github.com/salvogendut/NetBSD-xiri/blob/069f2fd9e34a26a9b2e4feacc819518188e14fb6/xiri/platforms/ip30/HQ4-GL) ·
[Lab instructions](../../lab/impact-glx/README.md#keeping-complete-frames-on-impact)

## Visible motion

| Guest and rendering path | Shuttle CPU | Shuttle GPU | OctaneIntro CPU | OctaneIntro GPU |
| --- | ---: | ---: | ---: | ---: |
| XiriBSD 6.5.22, immediate | 6.20 | 5.35 | 23.15 | 17.35 |
| XiriBSD 6.5.22, on demand | 6.70 | 6.30 | 26.20 | 33.40 |
| XiriBSD 6.5.30, immediate | 6.45 | 5.30 | 23.15 | 17.65 |
| XiriBSD 6.5.30, on demand | 6.75 | 6.80 | 25.85 | 33.90 |
| IRIX 6.5.30f, Xsgi | 14.00 | 16.50 | 58.70 | 59.85 |

The units are stable visible changes per second in a 300×300 interior.
This includes possible partial redraws. We used one cold boot per row
and rasterizer, one guest at a time. Both modes use wgpu for display.
CPU runs IMPACT rasterization in two host threads. GPU runs it on the
Radeon via Vulkan. Every XiriBSD timing used High IMPACT, including
6.5.22. The [earlier controls](https://github.com/salvogendut/xiri/blob/7bac2a1f4b9304dc40c2dc9cfb6eb548fab04ceb/docs/results/2026-12-21-octane-gpu.md#matched-desktop-tests)
are from the same day, IRIS binary, workstation, scene files and
observer. The native reference is IRIX 6.5.30f with Xsgi. We have no
equivalent original 6.5.22 Octane measurement. Treat small differences
between single runs cautiously.

## What crossed the bus

Each pair gives the immediate and on-demand readings with GPU rasterization.

| XiriBSD release | Scene | Guest DMA reads | GPU readback syncs | Downloaded MiB |
| --- | --- | ---: | ---: | ---: |
| 6.5.22 | Shuttle | 3,013 → 43 | 2,882 → 43 | 211.9 → 3.0 |
| 6.5.30 | Shuttle | 2,990 → 39 | 2,860 → 39 | 210.2 → 2.7 |
| 6.5.22 | OctaneIntro | 15,446 → 0 | 15,012 → 0 | 1,149.7 → 0.0 |
| 6.5.30 | OctaneIntro | 15,705 → 0 | 15,264 → 0 | 1,167.4 → 0.0 |

The board counters bracket about 25 seconds, including four seconds of
warmup and a final second of observation. The motion sample covers the
middle 20 seconds. GPU downloads cover dirty pages attributed to
`dma-read` in `mgras stats`. IRIS took both screenshots outside the
counter interval. The XiriBSD driver counters span the final capture
as well. The two sets of counters can differ.

On 6.5.30 with the Radeon, Shuttle's average GPU synchronizations per
submitted frame fell from about 22 to 0.25. We recorded 155 completed
GE frames, 3,505 unread bands replaced and 289 pointer updates.
OctaneIntro replaced 40,091 bands across 853 frames and needed no
download. The IRIS process used about 23% of the Radeon graphics
engine time in Shuttle and 63% in OctaneIntro, measured from the AMD
`drm-engine-gfx` deltas for the process.

The remaining gap is substantial. In Shuttle, HQ still counted 43.46
million words, roughly 280,000 per submitted frame, close to the earlier
283,000. The per-frame figures are approximate because the counter
intervals differ. The [HQ4 command writer](https://github.com/salvogendut/NetBSD-xiri/blob/069f2fd9e34a26a9b2e4feacc819518188e14fb6/sys/arch/sgimips/dev/hq4_gl.c#L74-L105)
waits for the command FIFO to empty before bursts of at most 64 words.
The next experiment should time those waits and compare larger batches
with the same poses. Measure the interval between submissions as well.
The guest still runs application logic, indirect GLX and parts of Mesa.
These counters alone cannot assign the remaining time to one of them.

[Shuttle after the drag](2026-12-21-octane-resident-shuttle.png) ·
[OctaneIntro after the sample](2026-12-21-octane-resident-intro.png)
on the 6.5.30 XiriBSD desktop with Radeon rasterization.

## What changed

* The [private wsfb driver](../../lab/impact-glx/impact-present.c)
  marks a complete, fully visible swap with `HQ4_FRAME_DEFER`. A
  covered, redirected or partially clipped drawable keeps its previous
  Xorg path. Existing callers can still request immediate readback.
* The [NetBSD driver](https://github.com/salvogendut/NetBSD-xiri/blob/069f2fd9e34a26a9b2e4feacc819518188e14fb6/sys/arch/sgimips/dev/hq4fb.c)
  flips between two IMPACT colour pages. It removes user mappings of
  the affected 16-row bands. The first CPU access downloads the
  intersection with the window before mapping the page, including for
  a partial write through another mapping. A complete replacement at
  the same bounds discards any unread bands. A change of bounds or
  console handoff resolves all that remain. A 2D upload resolves its
  band before it can copy stale pixels.
* The first version still used a software cursor. On 6.5.30 with the
  Radeon, dragging Shuttle caused 466 guest DMA reads. A control boot
  with the pointer hidden cut that to 46. The final driver puts the
  two-colour pointer on the VC3 at scanout. Up to 32×32 pixels can move
  without Xorg saving or restoring the pixels underneath. Other cursor
  shapes can fall back to software.
* The optimization needs the single-CPU, non-preemptible IP30 kernel
  and page-aligned bands of wired genfb memory. This limits the time
  between the device pager validating a mapping and installing it to
  one execution context. Other configurations retain synchronous
  readback. The change is local to IP30. It does not change generic
  UVM or require a new IRIS device.

## Correctness checks

* On the native NetBSD lab disks the [presentation probe](../../lab/ip30-impact/present.c)
  matched the XRGB mapping in all 19 High and 13 Solid IMPACT captures.
  It writes one pixel through a second mapping, checks the neighbours,
  moves a window with unread pixels and hands a final pending frame to
  the console. Both boards skipped 1,320 bands in 30 replacements of
  an 896×696 window.
* Both boards matched stock Mesa on ten GLX readbacks. We exercised
  moving gears, gamma ramps, occlusion, moves before redraw and the
  decorated console. The clipped pointer at the corner and the complete
  pointer at (83, 79) matched the expected hotspot, shape, transparency
  and two colours. The same wsfb module on the preceding kernel passed
  the GLX checks using synchronous readback and a software pointer.
* On High IMPACT with 6.5.30, [13 fixed Shuttle views](../../lab/ip30-impact/compare-shuttle.py)
  matched exactly before and after the change on each rasterizer. The
  final CPU and GPU views also matched. Each comparison covered
  2,852,070 pixels in 13 rectangles of 515×426. We repeated the same
  11 draws with immediate copying (253 reads), deferred copying and
  the software pointer (70 reads), and deferred copying and VC3
  (22 reads). All three matched. The driver accepts `HWCursor`.
  Setting `SWCursor` alone left VC3 active in this Xorg build.
* Both test disks passed three boots with DMA active. Each retained its
  test file across a cold boot and transferred 32 MiB each way on
  both networked boots. The last boot had no Ethernet. We verified
  4Dwm and ctwm at 1280×1024, window stacking, Clock, Maze, the eight
  other demos, CD insertion and eject, idle screensaver, logout and
  shutdown. The default 6.5.22 Solid IMPACT desktop ran the textured
  scenes in software. The default 6.5.30 High IMPACT desktop used
  texture RAM. Additional overlapping runs measured 869 visible Maze
  changes on Solid and 1,002 on High over 30 seconds. Those runs
  served as a functional check under load.
* Four consecutive OctaneIntro launches and forced client closes on
  each High IMPACT desktop kept the same Xorg PID and used the local
  display. Xorg's resident set after close rose from 33,704 to 50,392
  KiB on 6.5.30 and from 40,264 to 60,520 KiB on 6.5.22. Four launches
  cannot establish a memory plateau or distinguish caching from a leak.

## Try the disks

These are private regression disks with the original SGI demos. The
ordinary `run-iris.sh` still selects the recorded older IRIS build and
the disk's default board. The additional `run-gpu.sh` selects High IMPACT
and the GPU-capable IRIS build on the test workstation. Run one at a time.

```sh
cd ~/Dev/xiri
.work/native/xiri-ip30-impact-resident-6.5.30-20261221/run-gpu.sh
# After shutdown and closing IRIS
.work/native/xiri-ip30-impact-resident-6.5.22-20261221/run-gpu.sh
```

Use `xiritest` for both login fields. In **Icon Catalog → Demos**, open
**OctaneIntro**, then **Shuttle**. Keep the whole window visible. Drag
Shuttle horizontally with the left button. Watch the terminal for
`mgras: raster engine on the GPU` with the Vulkan adapter name. For
the CPU control, prefix the same launch command with `XIRI_RASTER=cpu`.
On a host without a working Vulkan adapter use `run-iris.sh`. The 6.5.22
disk then starts with Solid IMPACT, which uses software for textures.
Manual changes go to the disk's private overlay.

In winterm, compare counters before and after the animation.

```sh
/usr/bin/vmstat -ev | grep -E '^hq4fb0 (GE|VC3)'
```

Look for `GE deferred` to advance with `GE frames`, many `GE superseded`
bands and few `GE downloads`. `VC3 moves` advances while dragging.
To force immediate reads set `XIRI_IMPACT_EAGER=1` in the environment of
Xorg before startup. Use `Option "HWCursor" "false"` in the wsfb device
section for the software pointer. The [stock Mesa switch](../../lab/impact-glx/README.md#keeping-the-pointer-off-the-framebuffer)
remains available.

## Reproduction

The hardware under test was an emulated IP30 with one R10000, 512 MiB
and 1280×1024 IMPACT. The workstation used a Ryzen 9 PRO 8945HS, Radeon
780M with RADV Mesa 26.1.5 and a private 1600×1200, 60 Hz Xwayland
display. Physical SGI hardware, other adapters and other SGI models were
outside these measurements.

1. Follow the [IP30 build instructions](../../lab/impact-glx/README.md#build).
   Use NetBSD 11.99.11 `XIRI_IP30_DESKTOP` with the mips64eb tools,
   the sgimips Xorg 1.10.6 headers and the mipseb tools for wsfb. The
   native checks used the previous main-branch Mesa and GLX modules.
   For desktop comparisons we retained the [local GLX desktop](https://github.com/salvogendut/xiri/pull/44)
   and [compatibility module](https://github.com/salvogendut/NetBSD-xiri/pull/31).
   We replaced only `/netbsd.ip30` and the private
   `/usr/local/lib/xiri-impact-glx/modules/drivers/wsfb_drv.so` on
   separate copies. We checked the guest file hashes, shut down cleanly,
   flattened each copy to a new standalone CHD and verified the disks.
   The original bases and any manual overlays remain separate.
2. Use IRIS `6377124f` for the native and three-boot checks. On December
   21, [upstream `6fdbccc3`](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249)
   was already included in [IRIS PR 22](https://github.com/salvogendut/iris/pull/22)
   at `54a7fb22`. No further merge was needed. This is the build tested
   for both rasterizers. Use the same binary for both sides of each
   raster comparison.
3. On a private GPU display set `WGPU_BACKEND=vulkan`,
   `IRIS_MGRAS_ENGINES=2` and `IRIS_IDLE=0`. Use the
   [lab observer](../../lab/impact-glx/README.md) with the pinned emulator
   hashes and a fresh output directory per boot. On the combined
   tree with the local GLX changes, add `--require-local`. We ran 6.5.30
   GPU then CPU and 6.5.22 CPU then GPU. Each drag sent 576 events at
   24 Hz. OctaneIntro animated on its own. Two consecutive samples had
   to agree before a change counted.

```sh
python3 lab/ip30-impact/measure-texture.py --bundle "$disk" \
    --emulator "$IRIS_BIN" --observer "$work/observe" --output "$work/scene-gpu" \
    --octane-scenes --board highimpact --require-resident --raster wgpu
```
