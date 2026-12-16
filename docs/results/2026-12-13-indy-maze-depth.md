# Maze depth testing on the emulated Indy

The first Mesa change sped up shading on flat-colored faces. A CPU profile of the original SGI game on that renderer showed that testing and storing depth for each pixel accounted for about a third of Xorg’s samples. Both Indys used a 446×358 game window and the accelerated IRIS build `9481766e`. [Previous renderer and measurements](2026-12-13-indy-softpipe.md)

| Xorg user-mode samples during a board drag | 6.5.22f, R4400 | 6.5.30f, R5000 |
| --- | ---: | ---: |
| Total | 3,049 | 3,059 |
| Mesa | 2,728 | 2,743 |
| Generic depth path, including its comparison and store helpers | 977 (32.0%) | 926 (30.3%) |
| Newport Xorg driver | 24 | 31 |

For the profile, a temporary sampler in the guest Xorg process recorded the interrupted user program counter on each 10 ms CPU timer expiration. Sampling covered the resize and drag. The process’s executable mappings and the matching Mesa link map identified the functions. The busiest conversion loop in the generic depth path converts a float to double, multiplies by the unsigned 32-bit maximum and converts back to an unsigned integer. The timing runs used a fresh Xorg server with the sampler removed.

## What changed

The new path handles a writable unsigned 32-bit normalized depth buffer with the OpenGL `LEQUAL` comparison. It interpolates depth with Mesa’s existing code, compares only covered pixels, writes passing depths and passes the surviving coverage mask to the next stage. Shader-supplied late depth, depth clamping, alpha or stencil tests, active queries and other formats or comparisons use Mesa’s existing dispatch. [Depth patch](../../lab/newport-xaa/softpipe-z32-lequal.patch)

For a binary32 depth `z` from 2⁻⁹ through 1, `z × 2³²` is an integer. The original conversion truncates `z × (2³² − 1)`, which equals that integer minus one after truncation. Extracting the significand and shifting it computes the same value, including `0xffffffff` at the far plane. A workstation comparison against the double-precision expression agreed for all 75,497,473 float encodings in that interval. Smaller values use the original conversion.

## Fixed-frame results

The depth change reduced draw time by a further **22% on the R4400 and 24% on the R5000** compared with the previously qualified shading module. Each guest replayed the same frame across all four configurations. The table shows median guest wall time in milliseconds. The previous and combined modules each ran twice in opposite orders, with seven measured frames per run. The stock and option-off controls each contributed seven frames. The guests ran concurrently, so compare configurations within each row.

| XiriBSD Indy | Stock draw | Previous shading module | New module, shading only | New module, shading and Z32 | Combined module presentation |
| --- | ---: | ---: | ---: | ---: | ---: |
| 6.5.22f, R4400 | 431 | 238 | 226 | 186 | 5.6 |
| 6.5.30f, R5000 | 565 | 325 | 305 | 247 | 7.9 |

Switching only the Z32 option on the same rebuilt module reduced draw time by 18% and 19%, respectively. The full RGBA and depth readbacks matched stock on every fixed-frame run. The dedicated depth scenes also matched stock byte for byte on both guests, as did the back-buffer color, depth and presented pixels in the mixed lighting and texture test.

The original SGI binary also completed more frames in a 30-second board drag. NetBSD kernel timestamps mark consecutive GLX swap requests within the drag. These guest timings include input and scheduling. Each pair uses the two modules built for the project.

| Indy donor | Previous frames | Shading and Z32 frames | Previous median interval | Shading and Z32 median interval |
| --- | ---: | ---: | ---: | ---: |
| 6.5.22f | 91 | 136 | 263.6 ms | 190.9 ms |
| 6.5.30f | 73 | 92 | 335.4 ms | 270.9 ms |

A second profile of the running game confirmed it used the specialized depth routine on both Indys. The routine accounted for 437 of 2,975 samples on the R4400 and 431 of 3,093 on the R5000, about 14–15%. The routine that writes shaded colors into Mesa’s tile cache accounted for another 7–8%. Shader input fetching and interpretation also appeared in both profiles.

## Reproducing the checks

Build the experimental module using the [sgimips cross-build instructions](2026-12-13-indy-softpipe.md#building-the-experimental-driver). Set `SOFTPIPE_CONSTANT_SPANS=true` in Xorg’s environment to reproduce the previous shading result. Also set `SOFTPIPE_Z32_LEQUAL=true` to enable the depth optimization. The flags can be tested independently.

The tested sgimips module is available locally at `.work/builds/indy-softpipe-z32-20261213/gallium_dri.so.0` (SHA-256 `148f90579cdfed6558c97003a23c9f25d591e3592385b4b8f8775ac3bfd58ca8`). Both options default to off. The installer and the reference disk images retain the NetBSD release module.

The [fixed-frame replay](../../lab/newport-xaa/maze-replay.c) measures the same tilted board with each renderer. The [Z32 probe](../../lab/newport-xaa/glx-depth32.c) requires a double-buffered indirect visual with 32 depth bits. It captures color and depth at 36 checkpoints and verifies an expected center color at each step. The scenes cover equal depth, strict less-than, disabled depth writes, alpha rejection, scissored partial quads, zero, one and depths on either side of the conversion threshold. Run each renderer in its own directory, then compare `z32-scenes.bin` with `cmp`.

```sh
cc -O2 -Wall -Wextra -Werror -I/usr/X11R7/include -L/usr/X11R7/lib \
    -Wl,-rpath,/usr/X11R7/lib glx-depth32.c -lGL -lX11 -o glx-depth32
./glx-depth32
```

All 115 Xiri regression tests passed on the workstation. IRIS upstream `3ec0f7dd` was already integrated in fork `xiri` at `46b21ae0`. These measurements use emulation. Physical Indy timing remains open.

The next experiment used this module as its baseline and extended the shading optimization to triangles with varying vertex colors. [Smooth color shading and Maze timings](2026-12-13-indy-maze-color.md)
