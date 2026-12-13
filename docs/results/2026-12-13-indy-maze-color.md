# Smooth color shading on the Indy

The original SGI Inventor Maze drew a tilted 446×358 frame in about 178 ms on each emulated Indy. That took 27% less time on the R4400 and 26% less on the R5000 than the previous experimental Mesa module, which already accelerated constant-color faces and 32-bit depth testing. The full back-buffer RGBA and depth values matched the NetBSD 11.0 release module on both machines. [Previous module and CPU profile](2026-12-13-indy-maze-depth.md)

## What changed

Maze uses a fragment shader that copies the primary vertex color to the pixel. The previous optimization used Mesa’s perspective interpolation only when the triangle’s three vertex colors were identical. The same calculation works when the colors differ. It evaluates each color component and reciprocal W at the four pixel centers and divides in the same order as Mesa’s interpreter. The shader needs only W from the position vector. This removes the three-vertex color comparison, unused position calculations and interpreter setup for eligible triangles, including a single surviving quad. [Mesa patch](../../lab/newport-xaa/softpipe-constant-spans.patch)

The optimization accepts a single unmodified RGBA move with center interpolation. Invariant spans can still share a shade result. Textured and more complex shaders use the interpreter, as do active pipeline statistics queries. The measured change is in Xorg’s software rasterizer. Newport still presents the RGB888 image.

## Fixed-frame measurements

Each guest recorded a tilted frame from its installed SGI binary. It replayed that same frame with the release module, the previously qualified module and this candidate. The two experimental modules each ran twice, in opposite orders on the two guests. Each run used a fresh authenticated Xorg server and excluded its warm-up from timing. The table gives median guest wall time over 14 draws for each experimental module and seven for stock. Presentation includes the swap and a GLX Finish. The guests ran concurrently. [Replay and timing method](2026-12-13-indy-softpipe.md#qualification-method)

| XiriBSD Indy | Stock draw | Previous draw | New draw | New presentation |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22f, R4400 | 591.1 ms | 244.2 ms | 178.5 ms | 7.6 ms |
| 6.5.30f, R5000 | 574.0 ms | 239.9 ms | 177.1 ms | 7.9 ms |

## Live board drag

The original SGI binary ran as `xiritest` on each guest. A 30-second mouse drag tilted the board. The counts below are complete intervals between the game’s GLX swap requests within the drag, using guest kernel timestamps. Each run also sampled a visible scanline. It changed on 75 of 78 reads on the R4400 and 76 of 79 on the R5000 with the candidate. Host scheduling and synchronous screen reads contribute to these measurements.

| XiriBSD Indy | Previous frames | New frames | Previous median interval | New median interval |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22f, R4400 | 96 | 153 | 268.1 ms | 195.3 ms |
| 6.5.30f, R5000 | 109 | 153 | 265.9 ms | 192.7 ms |

## Pixel checks

The new GLX probe draws a red, green and blue triangle with a different W and alpha at each vertex. It checks three interior RGB samples against independently computed perspective weights, repeats with a flat blue provoking vertex, then scissors the gradient to a single pixel and checks the surrounding area. It saves color and depth after each draw. Run each module in its own directory and compare the resulting `color-scenes.bin` files with `cmp`. [Color probe](../../lab/newport-xaa/glx-color.c)

```sh
cc -O2 -Wall -Wextra -Werror -I/usr/X11R7/include -L/usr/X11R7/lib \
    -Wl,-rpath,/usr/X11R7/lib glx-color.c -lGL -lX11 -o glx-color
./glx-color
```

Stock, previous, candidate and candidate with color optimization disabled produced identical output on both guests. Of the 1,057 quads per guest in the new probe, the previous module used direct perspective shading on zero and the candidate used it on 529. Both reused a shade result on another 448 quads. Disabling the color option brought both counters to zero. The mixed lighting and texture test also matched stock for back-buffer color, depth and the presented window. All 36 dedicated Z32 checkpoints matched stock. [Mixed scene](../../lab/newport-xaa/glx-mixed.c) · [Depth probe](../../lab/newport-xaa/glx-depth32.c)

## Reproduction

### Try the preconfigured desktop on the project workstation

From the Xiri checkout, launch either private manual-test disk in its own IRIS window.

```sh
# Indy R4400 with the 6.5.22f desktop
toolbox run -c xiri-iris .work/images/indy-maze-7088d44-6.5.22f/run-iris.sh
# Indy R5000 with the 6.5.30f desktop
toolbox run -c xiri-iris .work/images/indy-maze-7088d44-6.5.30f/run-iris.sh
```

Log in at xdm as `xiritest` with the password in the chosen disk’s `local-logins.txt`. Double-click **Icon Catalog → Demos → maze** and hold the left mouse button while dragging to tilt the board. You can also launch `/emul/irix/usr/demos/Inventor/maze` from winterm. The game opens at 900×700. Resize the window to compare how the board responds at a smaller size. The measurements above used a 446×358 game window.

Both disks passed a cold boot through their launchers. The running Xorg had both options enabled, `xiritest` logged in through xdm, and the original SGI binary displayed the 900×700 board under 4Dwm. Each launcher directory contains a `maze-preview.png` from that check. The test sessions powered off and their overlays were discarded.

Each disk creates its own writable overlay on launch. Its xdm server wrapper enables both Mesa options before starting Xorg. The saved release module and previous Xservers configuration sit next to their replacements with the suffix `.pre-maze`.

### Build the module

Build the experimental module against NetBSD 11.0 sgimips. With Xorg stopped, install it on a disposable disk. Set `SOFTPIPE_CONSTANT_SPANS=true` and `SOFTPIPE_Z32_LEQUAL=true` in the Xorg server environment before restarting it. The comparison used both options on the experimental modules and enabled `SOFTPIPE_SPAN_STATS=true` to count quads. The tested module is retained locally at `.work/builds/indy-softpipe-color-20261213/gallium_dri.so.0`, SHA-256 `8a3f174236f1c0fded620150f5cc50864f857aefd211f86f7620859d6e38b985`. [Build and install instructions](2026-12-13-indy-softpipe.md#building-the-experimental-driver)

The guests used 256 MB of RAM and the same accelerated IRIS build `9481766e` as the earlier runs. IRIS upstream `3ec0f7dd` was already integrated in fork `xiri` at `46b21ae0`. All 115 Xiri workstation tests passed. The tuning is opt-in. The existing difference in Maze board color from IRIX and performance on a physical Indy remain open.
