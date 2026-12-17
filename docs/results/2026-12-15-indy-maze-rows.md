# Drawing SGI Inventor Maze with Newport spans

The [first vertex experiment](2026-12-15-indy-maze-vertices.md) measured
1.97–1.98 completed frames per second in isolated Xorg. The [REX3 replay
test](2026-12-15-netbsd-3d-acceleration.md) showed why finished spans were
worth trying. The new path generates them during the actual GLX draw.

## What runs where

* The unmodified IRIX application sends indirect GLX to NetBSD Xorg. The
  same X server runs the SGI desktop. The test requires no new IRIS device,
  host OpenGL forwarding or NetBSD kernel interface.
* Mesa recognizes two exact fixed-function TGSI programs and evaluates the
  same matrix and single-light operations in C. A second check lets tightly
  packed, non-indexed, entirely unclipped XYZ and XYZ/normal batches feed
  softpipe directly. Clipped input or a different layout uses Mesa's ordinary
  vertex path. [Vertex program checks](../../lab/newport-glx/transform.h) ·
  [Batch checks](../../lab/newport-glx/vertex-batch.h)
* Mesa still sets up triangles. For eligible opaque RGBX or RGBA draws with
  Z32 and LEQUAL, it uses the two original triangle edges to find each row.
  The CPU tracks the winning depth plane in each visible interval. A bounded
  fixed-point comparison accepts or rejects a whole interval only when the
  two planes have a strict order throughout it. Crossings, ties and uncertain
  depths use the original 2×2 floating-point evaluation and Z32 rounding.
  [Visibility](../../lab/newport-glx/row-visibility.h)
* A perspective-correct color can be constant **after** 8-bit conversion
  even when its interpolation coefficients vary. Mesa tests bounds over the
  face and checks each span against the tested rectangle. Other visible
  samples retain per-pixel shading. [Color bounds](../../lab/newport-glx/row-constant.h)
* With a full clear and private attachments, Mesa can defer filling the
  color and depth surfaces. It presents only the final visible runs. A read,
  independent clear, ordinary tile operation or new mapping resolves the
  affected data. Shared resources lose the private-buffer optimization.
  [Attachment handling](../../lab/newport-glx/row-raster.patch)
* The version 4 DRI extension offers one complete back buffer to Xorg.
  Only a fully visible, matching window qualifies. The Newport driver
  validates the entire list before programming REX3. A refused offer follows
  the ordinary swap path. Partial runs use the high bit of ZPATTERN first,
  with one bit per pixel. The CPU has already tested depth. Newport draws
  the clear rectangle and visible spans into the hidden RGB444 plane,
  then XMAP9 selects it. [FIFO submission](../../lab/newport-glx/row-fifo.h)
* The driver retains an RGB888 copy or the equivalent full-precision commands
  for X11 readback. It restores the front before window-tree changes or an
  overlapping XAA operation, including either end of a copy. Sync and
  register setup have no pixel extent on this non-linear framebuffer.
  [XAA changes](../../lab/newport-glx/continuous-ddx.patch)

## How the runs were measured

These are emulated Indy results with 256 MiB per guest. The R4400 and R5000
use separate 6.5.22f and 6.5.30f desktop images. The [fork
check](../FORKS.md) records the pinned emulator. Tests use disposable copies
of the qualified native-color images. No installer or donor is changed.

The test drags the original 900×700 window for 30 seconds under 4Dwm after
logging in through xdm. Only the 896×696 GL drawable counts. The input
helper waits 10 ms after each XSync in the first two runs. For the third
it waits 10 ms after XFlush, allowing events to queue as they would with
a physical mouse. One input event may produce multiple swaps. Throughput
is the number of intervals divided by elapsed time from the first to
last completed swap. Completion includes the device wait. Color capture,
CPU sampling, shader comparisons
and full RGB888 replay audits use separate runs. The [lab
guide](../../lab/newport-glx/README.md) describes the build and controls.

The host check reads the private Xvfb window that IRIS actually displays.
It hashes a 144×544 strip of the board away from the simulated pointer.
It counts a new image only after two consecutive samples agree and uses
a fixed 30 seconds from the first movement. It checks gold coverage in
six bands at every sample, including the ones that do not count as a
change. A frame shown only briefly may be missed. The observer never
reads the guest framebuffer through X11.

## Full-size 4Dwm measurements

The [December 13 desktop](2026-12-13-newport-continuous.md) completed
1.68 FPS on the R4400 and 1.75 on the R5000. With span rendering both
systems exceeded 20 **completed swaps** per second in all three
unobserved runs. A swap can display an identical image. Check the
separate visible counts below when judging motion.

The two systems ran one at a time during these measurements. The lab CD
was detached. The intervals include stalls. Times in the last columns
are in milliseconds. Presentation includes the Newport wait and the last
column counts the median number of span commands in one frame.

| Indy | Input | Intervals / time | FPS | Median | 95th percentile | Under 50 ms | Median presentation | Commands |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| R4400 · 6.5.22f | Sync | 656 / 29.802 s | 22.01 | 44 | 60 | 577 / 656 | 4 | 9,893 |
| R4400 · 6.5.22f | Repeat | 646 / 29.969 s | 21.56 | 46 | 56 | 501 / 646 | 4 | 10,104 |
| R4400 · 6.5.22f | Queued | 616 / 29.943 s | 20.57 | 48 | 63 | 384 / 616 | 4 | 10,100 |
| R5000 · 6.5.30f | Sync | 657 / 29.785 s | 22.06 | 43 | 59 | 545 / 657 | 4 | 9,893 |
| R5000 · 6.5.30f | Repeat | 674 / 30.008 s | 22.46 | 43 | 54 | 587 / 674 | 4 | 10,098 |
| R5000 · 6.5.30f | Queued | 663 / 29.950 s | 22.14 | 44 | 55 | 543 / 663 | 4 | 10,094 |

The 3,918 swaps in this table all used the direct FIFO path. The
average across a drag can exceed 20 FPS even when individual intervals
exceed 50 ms. The two original runs used slower input pacing. The new
measurements show the change in delivered throughput with the faster
input, including the cost of the application, Xorg and the emulated GPU.

In the following **separate drags** the host watched the IRIS window.
The host counted persistent changes in the same part of the board for
30 seconds. The Xorg column includes every completed swap in the guest
drag, including any repeated image.

| Indy | Input | Xorg swaps | Distinct changes | Visible FPS | Samples | Longest sampling gap |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| R4400 | Sync | 665 | 661 | 22.03 | 4,460 | 12.85 ms |
| R4400 | Queued | 628 | 627 | 20.90 | 4,464 | 12.50 ms |
| R5000 | Sync | 702 | 351 | 11.70 | 4,465 | 13.81 ms |
| R5000 | Queued | 614 | 339 | 11.30 | 4,458 | 13.29 ms |

The board stayed gold in all 17,847 samples. On the R5000 the
synchronized run sent 353 motion events and produced 702 swaps.
Successive frames often carried the same command and mask counts.

We also booted disposable copies of both **manual images**, with the
three usual CD drives attached and Xorg timing disabled. The same
30-second queued input test gave these host observations.

| Indy | Motion events sent | Distinct changes | Visible FPS | Samples | Longest sampling gap |
| --- | ---: | ---: | ---: | ---: | ---: |
| R4400 · 6.5.22f | 1,493 | 649 | 21.63 | 4,455 | 13.71 ms |
| R5000 · 6.5.30f | 1,489 | 625 | 20.83 | 4,448 | 13.66 ms |

The fresh R5000 session shows that the demo can exceed 20 visible FPS.
The cause of the repeated frames on the earlier launch is still open.
Logging, attached discs and the session all changed together. A future
test should trace a session that exhibits repeated images and compare
the GLX commands between successive swaps. Matching span counts alone
cannot establish that the submitted geometry was identical.

For an input check through the emulator, we also moved the emulated
PS/2 mouse while holding the left button. On the R5000, waiting for
each monitor reply limited the sender to 512 motions in 30.04 seconds.
The host saw 506 changes (16.87 FPS). On the R4400, queuing the same
relative movements allowed 1,721 motions in 30.05 seconds and the host
saw 662 changes (22.07 FPS). The rates reflect different input pacing.
Only the R4400 has been tested with the queued PS/2 sequence.

On the R4400 a separate short trace of the running Maze client
contained 44 GLX swap requests. Three of the 43 consecutive pairs had
identical commands. The other 40 changed `LoadMatrixf` or `Rotatef`
arguments. This gives a comparison for a future trace of the slower
R5000 behavior.

## Why a second display check matters

The desktop showed two separate problems during development.

* Xclock sometimes drew a large rectangle whose clipping mask excluded
  the entire board. Treating the bounding box alone as an overlap forced
  needless restoration of the X11 front buffer. The driver now checks
  the active exclusion mask and screen coordinates. Unknown or invalid
  extents still release the buffers.
* The earlier IRIS CPU raster path could copy one set of bitplanes and
  apply the next XMAP selection. That left a black band even though the
  guest had produced the right frame. On the R4400 with IRIS `9481766e`,
  two of 72 composed screenshots and 160 of 8,690 live samples were
  incomplete. With the same guest build and [IRIS
  `a114c46e`](https://github.com/salvogendut/iris/pull/13), all 72
  screenshots and 8,917 live samples passed. These controls precede
  the final change to omit spans the same color as the clear.

The IRIS change publishes the XMAP state and its sequence number under
one lock. Capture checks the sequence again after copying the planes
and retries a changed frame with fresh data. The emulator continues to
execute ordinary Newport register writes.

## Startup memory

The R5000 opened an extra File Manager window on the test CD during one
login. A Maze window query stalled and that run was discarded. Booting
without the disc still produced a long black interval before the board
appeared. At that point Xorg had 161,016 KiB resident and the system
was using 12,608 swap pages. The R4400 also showed a large Xorg working
set even though it started promptly.

MesaLib.old reserves a texture cache for every sampler view on every
shader stage. Six stages × 128 views × 16 tiles × 32 × 32 texels × 16
bytes per texel comes to **192 MiB per context** before allocator
overhead. Even initializing just the invalid flag of every tile touches
otherwise unused pages. The [texture patch](../../lab/newport-glx/texture-storage.patch)
keeps the allocations and their failure handling at context creation.
It initializes the metadata first, then zeros the texels and invalidates
the tags when a texture is first bound. An empty binding on an unused
slot leaves the data untouched. Cache sizes and texture filtering stay
the same.

These measurements used the same ready point after xdm login, with
the 900×700 window visible and before starting the first drag. Sizes
are in KiB. Swap use is system-wide in 8 KiB pages.

| Indy | Texture initialization | Xorg virtual | Xorg resident | Swap pages in use | Page-in requests |
| --- | --- | ---: | ---: | ---: | ---: |
| R4400 | At allocation | 320,184 | 140,984 | 1,690 | 172 |
| R4400 | First binding | 325,864 | 54,192 | 0 | 0 |
| R5000 | At allocation | 317,016 | 161,016 | 12,608 | 6,707 |
| R5000 | First binding | 307,896 | 57,608 | 0 | 0 |

The manual images also reported zero swap use. Their Xorg resident
sizes were 54,104 and 57,864 KiB respectively, with 8,192-byte pages.

## Correctness checks

* All 124 host tests passed. The row checks covered 5,995 certified
  color planes, 5,153,383 Z32
  visibility decisions, and 31,964 ordered commands including 14,572
  partial masks. Both GCC with undefined-behavior checks and Clang with
  AddressSanitizer and UndefinedBehaviorSanitizer passed.
* Both guests compared the specialized vertex math with Mesa's TGSI
  interpreter. The last logged checkpoints covered at least 32,768
  position vertices and 262,144 lit vertices per guest. The batch audit
  also matched at least 2,048 position batches and 4,096 lit batches
  per guest. Checkpoints are logged at powers of two.
* Both guests matched the reference hashes for all six GL and X11 pixel
  files. The extra rows test includes clears, partial updates, scissoring,
  lighting and ordinary Mesa drawing. Its SHA-256 was
  `f084bd95c04b9f48b6c6c833c8b8728620dcb131bfee3579bd5a9cc6a722e744`.
  The synthetic tests exercised 1,400 masked commands on each guest.
  A separate exact comparison at 12,544 texel centers passed against both
  Mesa builds on each guest, including a subimage crossing four tiles.
* For moving Maze the Xorg driver replayed the commands into a separate
  RGB888 image and compared every pixel with Mesa's resolved color buffer.
  The R4400 passed 335 frames with 4,955 masked commands and the R5000
  passed 291 with 4,296. There were zero differences in 390,383,616
  comparisons. This checks command generation and replay. The full-screen
  capture checks exercise the actual RGB444 planes.
* Both guests matched eight window lifecycle captures with the software
  reference, including adjacent drawing, overlap, movement, closing the
  window and reading full-precision X11 pixels after flipping.
* Further 30-second drags with 72 monitor captures apiece showed gold
  boards and 71 changing transitions on each machine. Screenshot
  acquisition slows these runs, so they are excluded from the timing
  table. Including those and the two host-observed drags per machine,
  all 3,684 swaps on the R4400 and all 3,760 on the R5000 used the direct
  FIFO path. The driver logged no release of the display planes during
  the drags. A separate glxgears test showed 23 changing positions in
  4.60 seconds on each guest.
* Both manual images also passed an actual 4Dwm title-bar drag. After
  reading the GL child with `xwd`, we covered it with a 180×80 dialog
  and dismissed the dialog. Every pixel matched the original at RGB444
  precision. The move from (32, 32) to (182, 132) changed only the 94
  red and white pointer pixels in the original image. Maze and 4Dwm
  stayed running. Xorg timing was off throughout.

## Try the lab images

These are separate local test disks with the same unmodified SGI
application and the same three CDs as the earlier native-color images.
From the Xiri checkout, choose one of the following launchers.

```sh
toolbox run -c xiri-iris .work/images/indy-maze-rows-20261215-6.5.22f/run-iris.sh
toolbox run -c xiri-iris .work/images/indy-maze-rows-20261215-6.5.30f/run-iris.sh
```

Log in through xdm as `xiritest` using the password in the image's
`local-logins.txt`. Choose **Icon Catalog → Demos → maze** or run
`/emul/irix/usr/demos/Inventor/maze` in winterm. Leave the window its
original size, bring it to the front, then hold the left button and
drag. Try reading it with `xwd`, overlapping it with another window
and moving it by its title bar. The [lab checks](../../lab/newport-glx/README.md#check-what-reaches-the-iris-window)
describe how to verify the scanout. Shut down the guest before switching
images. The previous native-color images are unchanged.

This path accelerates a subset of indirect GLX on an emulated 24-bit
Newport. It uses RGB444 for each displayed buffer, retains RGB888 for
reads and falls back to Mesa when a draw is ineligible. It remains
untested on physical hardware and other SGI graphics devices. The
[subsequent revision 05 installer checks](2026-12-16-indy-installer.md)
cover the default xdm configuration and the standard renderer option.

## Local reproduction files

The workstation retains the following archives in `.work/builds/`.
The native archive includes its own SHA-256 manifest. The test archive
contains swap timestamps, display samples, monitor captures and audit
summaries. Use `desktop05` for the instrumented measurements, `real05`
for the manual disks and `manual04` for the overlap and move test.

| Archive | SHA-256 |
| --- | --- |
| `indy-maze-rows-native-20261215.tar.gz` | `f75fd63ba16e7ba639d01860297b86c107c403cc3b6d0ac57002fa45c30c527a` |
| `indy-maze-rows-20261215.tar.gz` | `fbcf5df100823f3645fff61e7d542d2228e668d4aa3926f4db2a6981b98c8bfa` |
