# How much work remains before Newport can draw?

The [vertex and span implementation](2026-12-15-indy-maze-rows.md)
uses this baseline to measure completed frames with drawing enabled.

The [Newport replay test](2026-12-15-netbsd-3d-acceleration.md#how-much-time-would-a-prepared-frame-need) found that REX3 can draw a prepared Maze board in about 20 ms in IRIS. To see how much work it takes to produce that board, we used Mesa's own switch to skip rasterization. Even with this work removed, the two Indys took around 60 ms between completed swaps. Getting below 50 ms for a **rendered** frame will require improvements on both sides of triangle setup.

## Two input rates and a control with no drawing

We ran the original SGI Inventor Maze as `xiritest`, on disposable copies of both [gold-board images](2026-12-13-newport-continuous.md). Each test used a new authenticated X server without 4Dwm or a sampler, the same native-color Mesa, the Newport tile uploader and accelerated IRIS `9481766e`. The 900×700 window held an 896×696 GL drawable. During a 30-second drag the input helper waited either 100 or 10 ms after each `XSync`. It never read the framebuffer.

| Test | R4400 · 6.5.22f | R5000 · 6.5.30f |
| --- | ---: | ---: |
| Rendered, 100 ms delay | 1.95 FPS · 508 ms | 1.92 FPS · 518.5 ms |
| Rendered, 10 ms delay | 1.97 FPS · 507 ms | 1.97 FPS · 501 ms |
| No rasterization, 100 ms delay | 15.63 swaps/s · 64 ms | 15.00 swaps/s · 66 ms |
| No rasterization, 10 ms delay | 16.24 swaps/s · 61 ms | 16.85 swaps/s · 59 ms |

Rates use the first and last completed swaps during each drag. Times are median intervals. The R4400 ran the two controls without drawing first, then the two rendered drags, reversing the input order. The R5000 reversed the sequence. Faster input raised the number of events from 157 to 246 and 151 to 254 without drawing. With full rendering both guests processed just 31–32 events per drag.

[`SOFTPIPE_NO_RAST=true`](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/drivers/softpipe/sp_context.c#L319-L331) skips [clears](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/drivers/softpipe/sp_clear.c#L50-L60) and [triangle rasterization](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/drivers/softpipe/sp_setup.c#L796-L811). The program, indirect GLX, vertex processing, input synchronization and presentation still run. The same image keeps flipping, with median presentation down to 4 ms at the faster input rate. These rates are diagnostics. They depend on scheduling and input, and **none of the swaps without drawing count toward the goal**.

## What remains in Mesa

Two separate 10 ms input runs used the [Xorg CPU sampler](../../lab/newport-glx/README.md#profile-a-full-size-desktop-drag) with drawing disabled. The symbol map came from the [matching native-color Mesa build](2026-12-15-indy-maze-profile.md).

| Xorg CPU samples during the drag | R4400 | R5000 |
| --- | ---: | ---: |
| Total | 2,736 | 2,794 |
| In Mesa | 2,101 (76.8%) | 1,998 (71.5%) |
| `fetch_source` | 381 | 401 |
| `fetch_src_file_channel` | 296 | 279 |
| `get_index_registers` | 158 | 151 |
| Three fetch routines combined | 30.5% | 29.7% |

The software [vertex shader executor](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/auxiliary/draw/draw_vs_exec.c#L155-L174) calls the TGSI interpreter. Its [register fetch code](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/auxiliary/tgsi/tgsi_exec.c#L1513-L1790) handles four vertices at a time. Even when all four read the same register number, the general path computes four indices and fetches each lane individually. The above percentages describe just the runs without rasterization. [Normal desktop profiles](2026-12-15-indy-maze-profile.md) instead put most time in color, depth and tile handling.

## A narrower register fetch

In the [lab-only vertex trial](../../lab/newport-xaa/softpipe-vertex-fetch.patch), a direct input or temporary read copies one four-lane channel. A direct constant or immediate read repeats one value. The original implementation still handles indirect and multidimensional indexing, other register files and other shader stages. All source modifiers and arithmetic stay in the existing code. Build it with [`--direct-tiles --vertex-fetch`](../../lab/newport-glx/README.md#continuous-swaps). The default build is unchanged.

A workstation comparison compiled the original and modified fetch functions from the same verified Mesa sources. They matched bit for bit in 800,000 four-lane comparisons covering random input words, swizzles, execution masks, indirect and dimensioned reads, out-of-bounds constants and fallback cases. We repeated it with the compiler's undefined-behavior checks enabled.

Each Indy ran four 30-second drags with drawing and four without, with a 10 ms input delay. Within each set, the R4400 used the original build, the trial twice, then the original build. The R5000 reversed both the build order and the order of the two sets. We pooled the number of intervals divided by their total duration per build. The median uses all intervals in the pair.

| Guest and rendering | Original rate | Trial rate | Original median | Trial median |
| --- | ---: | ---: | ---: | ---: |
| R4400 · rendered | 1.968 FPS | 1.997 FPS | 508 ms | 499 ms |
| R5000 · rendered | 1.979 FPS | 1.976 FPS | 503 ms | 501 ms |
| R4400 · no rasterization | 15.501 swaps/s | 16.946 swaps/s | 64 ms | 58 ms |
| R5000 · no rasterization | 15.136 swaps/s | 16.968 swaps/s | 65 ms | 56 ms |

With drawing disabled, throughput rose by 9.3% and 12.1%. With drawing enabled, the changes were **+1.5% and −0.2%**. All 473 measured intervals with drawing were over 50 ms. The two R5000 trial runs ranged from 1.927 to 2.025 FPS, spanning both control rates. Presentation alone varied from 4 to 9 ms without rasterization. Input counts and first-run costs varied too. Two runs per case cannot establish a small rendering improvement.

The register change remains an opt-in comparison. The first large saving has to come from avoiding work across whole triangles. Further vertex work should focus on the actual transforms and lighting those triangles require. See the [proposed division of work between Mesa and Xorg](2026-12-15-netbsd-3d-acceleration.md#what-to-build-first).

## What the vertex programs do

Outside the timed comparisons we enabled [`GALLIUM_DUMP_VS=true`](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/auxiliary/draw/draw_vs.c#L49-L60) and [`SOFTPIPE_DUMP_FS=true`](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/drivers/softpipe/sp_context.c#L217). We used the original driver on the R4400 and the trial on the R5000. These options report programs created by the X server, including internal blitters. They do not measure invocation counts.

The two releases produced identical vertex programs of 4 and 16 instructions, excluding the final `END`. Both start with four operations to transform a position, one multiply and three multiply-adds. The longer program also normalizes the normal vector, takes two dot products, evaluates lighting and emits color. The two fragment programs created alongside them copy either interpolated color or a constant. These are good candidates for reducing interpreter dispatch. A shortcut must match the actual operations, register masks and modifiers, and preserve the original arithmetic and rounding.

All their constants use `CONST[0][n]`. Mesa [prints the extra subscript](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/MesaLib.old/dist/src/gallium/auxiliary/tgsi/tgsi_dump.c#L110-L143) for dimensioned registers. This means those constants still use the general path in this trial. A follow-up should handle a fixed constant bank as well as direct vertex inputs and temporaries.

## Verification

Both releases matched all five SHA-256 digests from the earlier baseline for RGBA, depth, X11 RGB, Z32 scenes and mixed color scenes. In a separate drag using the trial library all 12 physical scanout samples on each release kept the gold board. Successive captures changed 7 times on the R4400 and 5 on the R5000. These visual checks are excluded from timing. An earlier R4400 control lost its X server during the pixel check. A clean boot passed both builds. The cause of the earlier exit remains unknown.

The native-color library had SHA-256 `67ea1448d29cd4e8a30a35dd40759ba3f237b28eeb068402883543cf6320ea45`. The trial had SHA-256 `5580c406157fda6a576e80a33f871d83f56b2f9fa58154e80954afd16251b305`. A second cross-build using the checked-in builder matched byte for byte after normalizing eleven embedded temporary directory paths. No installed image was changed.
