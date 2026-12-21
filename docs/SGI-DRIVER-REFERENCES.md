# SGI graphics and I/O driver references

[René Rebe's repositories](https://github.com/rxrbln?tab=repositories)
cover several generations of SGI hardware. Match the graphics board as well
as the workstation before comparing register writes. The links below pin
the revisions examined on December 18, 2026.

## Octane and Indigo2 with IMPACT

The closest starting point for our HQ4 Octane and HQ3 Indigo2 is
[xf86-video-impact](https://github.com/rxrbln/xf86-video-impact/tree/88250dcc43a4782835cd23cba7df1071661a5f10/src).
[T2](https://www.t2linux.com/packages/xf86-video-impact) credits Stanislaw
Skowronek as author and René Rebe as maintainer.

The [32-bit Xorg update paths](https://github.com/rxrbln/xf86-video-impact/blob/88250dcc43a4782835cd23cba7df1071661a5f10/src/impact_shadow.c#L326-L352)
use DMA for all Octane damage rectangles. The Indigo2 path selects
programmed I/O for small or narrow rectangles. The original NetBSD
[HQ4 driver](https://github.com/salvogendut/NetBSD-xiri/blob/060462d9d8ff211afb1facf8ff6e25fbb09ce850/sys/arch/sgimips/dev/hq4fb.c#L62-L117)
compares a shadow buffer with the previous frame at roughly 100 ms
intervals. Each changed 32-pixel span waits for an empty FIFO, then
uses a solid fill or sends pixel pairs. The
[HQ3 upload code](https://github.com/salvogendut/NetBSD-xiri/blob/060462d9d8ff211afb1facf8ff6e25fbb09ce850/sys/arch/sgimips/gio/impact.c#L301)
already has a NetBSD DMA allocation example.

### First HQ4 experiment

The [native HQ4 DMA check](results/2026-12-18-octane-hq4-dma.md)
passed on Solid and High IMPACT. IRIS already had a
[page-list test through HEART](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/src/dev/mgras/hq4.rs#L1892-L1939)
for a four-byte transfer across a page boundary. On December 18 the
native kernel sent a 413×239 pattern with padded rows across 106
reverse-mapped pages and verified the visible colour of every pixel.

### Desktop uploads

The [HQ4 desktop comparison](results/2026-12-18-octane-uploads.md) used the same
emulator and refresh interval for the original driver, a PIO-only
control and the new DMA path. The NetBSD worker groups changed
32-pixel spans across up to 16 rows. It retains solid fills and
uses PIO for small or sparse updates. Both boards produced the
same visible pixels on all three paths.

### Geometry in the emulator

For Octane 3D use the [GE11 pixel test](results/2026-12-18-octane-geometry.md),
[window presentation checks](results/2026-12-18-octane-glx.md)
and [SGI texture and blending tests](results/2026-12-19-octane-materials.md).
They exercise the [IRIS MGRAS implementation](https://github.com/salvogendut/iris/tree/6377124f275b3e419c10e844a25d565f4508fcbf/src/dev/mgras)
through the [NetBSD HQ4 driver](https://github.com/salvogendut/NetBSD-xiri/blob/d02a50961c34933be1d1b2c89d91dfbc25f0f74d/xiri/platforms/ip30/HQ4-GL).
IRIS interprets geometry commands directly. The Linux framebuffer work
above covers 2D operations. Physical GE firmware startup remains untested.

The [Octane GPU comparison](results/2026-12-21-octane-gpu.md)
separates the emulated geometry engine, host rasterizer and window
presenter. Its [optional diagnostic patch](../lab/impact-glx/hq4fb-timing.patch)
measures how long the driver spends issuing commands, waiting and
downloading pixels before a page flip.

For texture uploads, compare [IRIS's HQ4 pixel state translation](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/src/dev/mgras/hq4.rs#L419-L433)
with [`hq4_ge_upload`](https://github.com/salvogendut/NetBSD-xiri/blob/d02a50961c34933be1d1b2c89d91dfbc25f0f74d/sys/arch/sgimips/dev/hq4_render.c#L112-L139).
The HQ4 blocks for transfer bounds, destination and element size are
at `0xe34`, `0xe3d` and `0xe43`. These offsets are `0x8c` words above
their Indigo2 HQ3 equivalents. Using the HQ3 addresses on the emulated
Octane left the texture black. Keep this adjustment local to the
affected state blocks.

### Next comparisons

* Use `impact_cursor.c` and `impact_regs.c` to check cursor placement,
  register offsets and FIFO waits. The
  [T2 Linux framebuffer patch](https://github.com/rxrbln/t2sde/blob/1410d2305377051785ce969735e3922ed88b3f96/architecture/mips64/package/linux/4004_all-add-impact-driver.patch)
  also covers rectangle fills and overlapping copies on the two buses.
* Compare pixel output against the [HQ4 rectangle test](results/2026-11-23-octane-rectangle.md)
  before timing window moves. These are 2D references. A working OpenGL
  path also needs a renderer and a way to submit and synchronize commands.

## Octane and Octane2 with VPro

For a future IP30 Odyssey display driver, start with René Rebe's
[xf86-video-vpro](https://github.com/rxrbln/xf86-video-vpro).
We checked [revision `4382bf24`](https://github.com/rxrbln/xf86-video-vpro/tree/4382bf240657008611a9c5b8178d7c318ae5b1dd/src)
on December 18, 2026. The current XiriBSD disks exercise Solid and High
IMPACT. Keep VPro qualification separate. The [IRIS Odyssey model](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/docs/graphics/vpro.md)
provides a way to test an Octane with this graphics option.

* Start with a serial boot and identify the XIO widget. Compare the
  [Linux framebuffer mapping](https://github.com/rxrbln/xf86-video-vpro/blob/4382bf240657008611a9c5b8178d7c318ae5b1dd/src/vpro_driver.c#L527-L562)
  with NetBSD bus space. Keep register access in the driver. Check
  [1280×1024 timing](https://github.com/rxrbln/xf86-video-vpro/blob/4382bf240657008611a9c5b8178d7c318ae5b1dd/src/vpro_modeset.c#L123-L138)
  and the first visible rectangle before starting Xorg.
* Compare [FIFO pixel uploads](https://github.com/rxrbln/xf86-video-vpro/blob/4382bf240657008611a9c5b8178d7c318ae5b1dd/src/vpro_accel.c#L378-L462)
  with [ShadowFB refresh](https://github.com/rxrbln/xf86-video-vpro/blob/4382bf240657008611a9c5b8178d7c318ae5b1dd/src/vpro_accel.c#L502-L526).
  Xorg keeps the desktop in host memory and uploads changed rectangles.
  Verify odd widths, pitch, colour order and partial updates against the
  displayed pixels. Check the [hardware cursor](https://github.com/rxrbln/xf86-video-vpro/blob/4382bf240657008611a9c5b8178d7c318ae5b1dd/src/vpro_cursor.c#L128-L248)
  separately.
* This gives us a 2D reference. An accelerated GLX path would need its
  own Odyssey submission and synchronization code. Reuse the
  [window, depth and Maze checks](results/2026-12-18-octane-glx.md)
  to compare against IMPACT.

## Other boards

| Hardware | Reference | What to compare |
| --- | --- | --- |
| O2 (IP32) | [sgi-crime](https://github.com/rxrbln/sgi-crime/tree/6c08fdb1e57cb057d93264491ba72a8b9e923702) | GBE scanout, CRIME rendering, the kernel interface used by Xorg and Mesa |
| O2 (IP32) | [sgi-vice](https://github.com/rxrbln/sgi-vice/tree/f7c47f084eb145497c25b03a3d04be2fd42ff0f4) | VICE multimedia processing, local RAM and interrupts |

## Octane base I/O

The [T2 Octane board patch](https://github.com/rxrbln/t2sde/blob/1410d2305377051785ce969735e3922ed88b3f96/architecture/mips64/package/linux-ip30/5401_ip30-octane-support.patch#L2917-L2935)
and [IOC3 definitions](https://github.com/rxrbln/t2sde/blob/1410d2305377051785ce969735e3922ed88b3f96/architecture/mips64/package/linux-ip30/5117_ioc3-metadriver.patch#L199-L204)
identify the two bytebus chip selects for the Dallas clock. On our Octane
the register index is at `0x1f6a0000` and the data byte at `0x1f6c0000`.
For the network controller see the [IOC3 Ethernet register and DMA notes](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/docs/dev/ioc3-ethernet.md)
and the [T2 Ethernet patch](https://github.com/rxrbln/t2sde/blob/1410d2305377051785ce969735e3922ed88b3f96/architecture/mips64/package/linux-ip30/5116_ioc3eth-cleanup.patch).
Check these against the hardware model and NetBSD's bus and network APIs
when implementing a driver.
