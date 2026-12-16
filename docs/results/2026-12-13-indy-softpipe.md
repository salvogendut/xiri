# Mesa softpipe constant-color spans on Indy

The experiment changes the fragment shading stage of NetBSD 11.0’s Mesa 19.1.7 software renderer. It runs inside the Xorg server that handles indirect GLX from IRIX clients. The application, Xiri kernel module and Newport Xorg driver use their existing interfaces. [Maze’s original GLX workload](2026-12-13-indy-maze-rendering.md)

The first candidate shared one shade result across spans whose interpolated color and reciprocal W were constant. It reused 521,328 of 598,398 quads in the lit-face benchmark on each release. During real Maze sessions it reused **zero** quads on both. The vendor game moves its primary color directly to the fragment output, but the board has a perspective projection. Equal vertex colors need not produce bit-identical floating-point values after dividing by W.

The candidate at `856cbbb` recognizes a single unmodified RGBA move from vertex color to fragment output. Triangle setup compares the three post-lighting color vectors. When all three agree and W varies, the renderer uses the interpreter’s exact four-lane perspective calculation and writes the result straight to Mesa’s quad. Invariant spans can still share a shade result. Varying vertex colors, textures and other fragment programs retain the generic path in that revision. Depth, clipping, blending, GL readback and swap behavior stay in their existing Mesa stages. [Patch at the tested revision](https://github.com/salvogendut/xiri/blob/856cbbb/lab/newport-xaa/softpipe-constant-spans.patch) · [Subsequent smooth color shading results](2026-12-13-indy-maze-color.md)

## Results

The original SGI Maze completed roughly twice as many frames during the 30-second drag. Both emulated Indys spent about 93% of their shaded pixel quads in the new perspective path. Each reading below uses the median interval between consecutive client swap requests. The emulator and guest scheduling contribute to these times.

| XiriBSD Indy | Stock frames | Optimized frames | Stock interval | Optimized interval |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22f, R4400 | 44 | 83 | 615.2 ms | 336.2 ms |
| 6.5.30f, R5000 | 41 | 82 | 804.0 ms | 337.6 ms |

Replaying the **same tilted frame** at 446×358 reduced drawing time by 40% on the R4400 and 42% on the R5000. The table gives the median of seven repeats after warm-up. Draw time ends at GLX Finish. Presentation includes the buffer swap and a second Finish.

| XiriBSD Indy | Stock draw | Rebuilt, option off | Rebuilt, option on | Stock presentation | Optimized presentation |
| --- | ---: | ---: | ---: | ---: | ---: |
| 6.5.22f, R4400 | 538.2 ms | 658.5 ms | 324.9 ms | 7.8 ms | 8.0 ms |
| 6.5.30f, R5000 | 552.4 ms | 631.7 ms | 318.7 ms | 7.5 ms | 7.7 ms |

The recorded frame’s entire RGBA and depth buffers matched the release driver byte for byte with the option both off and on. Both stationary board captures and the mixed-scene color, depth and presented pixels also matched stock on each release. The moving board’s existing color difference from original IRIX remains a separate issue.

The measurements put the dominant cost inside guest software drawing. Presentation through the current Newport driver took about 2% of the optimized draw-and-swap time. The rebuilt driver with the option off was slower than the release binary in this replay. The cause of that difference and performance on physical Indy hardware remain unverified. Keep this module opt-in while qualifying other workloads.

## Building the experimental driver

The workstation builder needs the NetBSD 11.0 release source tree, the corresponding X source tree, a sgimips/mipseb NetBSD tools directory, and a sysroot populated from the 11.0 sgimips `base`, `comp`, `xbase`, `xcomp` and `xserver` sets. The sysroot needs both `/lib` and `/usr/lib`. Use a dedicated output directory. The builder verifies the input source hashes, patches a temporary copy of Mesa and invokes NetBSD’s own `gallium.old` makefile. It also builds the independently selectable [Z32 depth path](2026-12-13-indy-maze-depth.md). [Workstation builder](../../lab/newport-xaa/build-softpipe.sh)

```sh
lab/newport-xaa/build-softpipe.sh /path/to/src /path/to/xsrc /path/to/sysroot \
    /path/to/sgimips-tools /path/to/softpipe-obj
```

The resulting `gallium_dri.so.0` can replace `/usr/X11R7/lib/modules/dri/gallium_dri.so.0` on a disposable disk while Xorg is stopped. Keep the release module to restore it. Set `SOFTPIPE_CONSTANT_SPANS=true` in the environment of the Xorg server to enable the experiment. Leaving it unset uses the generic interpreter. Setting `SOFTPIPE_SPAN_STATS=true` prints counts of shared, perspective-specialized and total quads when a rendering context is destroyed.

The tested sgimips module is retained locally at `.work/builds/indy-softpipe-20261213/gallium_dri.so.0` (SHA-256 `52a1a0f6233b4ec45b04f8a60981a8edec6a7c78918777e1d0740ff7025d4265`). The installer and both reference disks still ship the NetBSD release module.

## Qualification method

Each test disk started from the matching rev04 Maze installation. The emulated Indy had 256 MB of RAM and ran the pinned accelerated IRIS build `9481766e`. We compared the installed module and the source-built module with the optimization switched off and on. The two donor lines ran concurrently. Each guest reused its CPU configuration, disk and private swap across the comparisons. The synthetic probes and Maze each got a fresh authenticated Xorg server.

The mixed-scene test reads back every color and depth pixel from a 157×119 GL back buffer and every pixel in the presented window. It exercises LEQUAL rejection, equal-depth replacement, scissoring, fixed-function lighting, a perspective gradient and a texture. It writes three files for bytewise comparison across runs. [Mixed-scene probe](../../lab/newport-xaa/glx-mixed.c)

```sh
cc -O2 -Wall -Wextra -Werror -I/usr/X11R7/include -L/usr/X11R7/lib \
    -Wl,-rpath,/usr/X11R7/lib glx-mixed.c -lGL -lX11 -o glx-mixed
./glx-mixed
cksum -a SHA256 back.rgba back.z screen.rgb
```

The real-game check starts SGI Maze as `xiritest`, captures the stationary board twice, then traces a 30-second left-button drag at 446×358. The reported intervals use kernel timestamps for successive GLX swap requests within the drag markers. The lit-quad microbenchmark measures a half-window face at both sizes. [Drag and timing probe](../../lab/newport-xaa/glx-timing.c) · [Trace decoder](../../lab/newport-xaa/maze-trace.py)

To replay an identical tilted frame, pass `--replay frame.bin` to the trace decoder. It exports the initialization commands and the interval between the tenth and eleventh swaps in the marked drag. The fixture contains the local donor game’s geometry. Keep it with the private test material. On the corresponding big-endian Indy, the replay uses the original visual, established display lists and rendering commands, replacing the X context and window IDs. It measures eight draws with synchronized presentation and saves the warm-up frame’s color and depth. Compare these files with `cmp` across renderers. [Fixed-frame probe](../../lab/newport-xaa/maze-replay.c)

```sh
python3 maze-trace.py maze.ktr markers --replay frame.bin
cc -O2 -Wall -Wextra -Werror -I/usr/X11R7/include -L/usr/X11R7/lib \
    -Wl,-rpath,/usr/X11R7/lib maze-replay.c -lxcb-glx -lxcb -o maze-replay
./maze-replay frame.bin
```

IRIS upstream `3ec0f7dd` was already integrated in fork `xiri` at `46b21ae0`. All 115 Xiri regression tests passed on the workstation.
