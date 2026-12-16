# Where the emulated Indy spends a Maze frame

The original SGI application used less than 0.3 CPU seconds on each Indy while Xorg rendered a full-size board drag. Mesa accounted for 83–84% of Xorg CPU samples. Perspective color interpolation, Z32 depth tests, writing color quads, and converting color tiles accounted for over half the samples on both machines. The Newport driver's upload loop accounted for about 7%.

Both guests booted disposable copies of the gold-board images, logged in through xdm as `xiritest`, and ran one SGI Inventor Maze under 4Dwm. The SGI window measured 900×700 with an 896×696 GL drawable. Both used the same accelerated IRIS executable at `9481766e`. [Previous normal desktop measurements](2026-12-13-newport-continuous.md)

| Measured during the full-size drag | R4400 · 6.5.22f | R5000 · 6.5.30f |
| --- | ---: | ---: |
| Xorg PC samples | 2,915 | 3,055 |
| Mesa | 83.7% | 82.5% |
| C library | 8.5% | 9.9% |
| Newport Xorg driver | 6.9% | 6.8% |
| Xorg executable | 0.3% | 0.3% |
| Xorg CPU seconds across the input helper | 30.11 | 42.55 |
| SGI Maze CPU seconds across the same helper | 0.17 | 0.27 |
| Gold physical board captures | 12 / 12 | 12 / 12 |
| Changes between successive captures | 11 / 11 | 8 / 11 |

The sampler records the interrupted instruction address on each delivered 10 ms Xorg process CPU timer expiration. The input helper marks the sample-file byte offsets immediately before the button press and before release. The sample percentages describe where Xorg ran, excluding time asleep. Process CPU deltas come from NetBSD `ps` around the entire helper invocation, including window setup, waits and release. An unsampled process can run while Xorg sleeps. Direct GLX dispatch received no samples in the separate `libglx.so` module in these two intervals. Library calls are charged to the library holding the sampled instruction.

| Sampled routine | R4400 | R5000 |
| --- | ---: | ---: |
| Perspective color interpolation, `tgsi_perspective_color` | 14.1% | 13.6% |
| Z32 interpolation, LEQUAL comparison and depth write | 12.7% | 11.1% |
| RGBX8 tile packing to the mapped color surface | 12.3% | 12.2% |
| Softpipe quad color output, `single_output_color` | 9.1% | 10.1% |
| RGBX8 tile unpacking to float colors | 6.5% | 6.6% |
| Newport upload | 6.8% | 6.5% |

A separate drag in each sampled Xorg session logged completed swaps. The R4400 completed 56 intervals at 1.89 FPS with a 524 ms median. The R5000 completed 28 intervals at 1.30 FPS with a 582.5 ms median. Median presentation took 27 and 29 ms respectively. All 57 and 29 measured swaps used Newport. Neither run completed an interval under 50 ms. Use the normal-launcher measurements for the user-facing frame rate. The diagnostic adds a timer and a file write while Xorg is running.

The qualification Mesa binary has SHA-256 `67ea1448d29cd4e8a30a35dd40759ba3f237b28eeb068402883543cf6320ea45`. We rebuilt from its patched sources with local function names retained to interpret the sample addresses. All 6,082 named original text symbols matched by address, name and size. Both binaries have identical MIPS procedure descriptor tables with 14,850 entries, SHA-256 `f17e98de21e71e7102022b1ee2fdcfed577755ad77ae2cc82db5b4e3536ee5eb`. The two profiled guests ran the qualified binary. [Reproduction and reporting tools](../../lab/newport-glx/README.md#profile-a-full-size-desktop-drag)

## Testing the RGBX8 tile shortcut

On big-endian sgimips, `PIPE_FORMAT_RGBX8888_UNORM` expands to `PIPE_FORMAT_X8B8G8R8_UNORM`. The two profiles landed in the distinct `PIPE_FORMAT_R8G8B8X8_UNORM` pack and unpack routines. We added that exact enum to the lab’s `u_direct_color_tile` predicate in a trial build. This lets matching mapped surfaces skip the temporary packed tile and lets untouched tiles use a packed clear value. Each touched tile still converts between packed RGBX8 pixels and Mesa’s float colors.

Each release ran two 30-second drags per build on fresh X servers without 4Dwm or the CPU sampler. The R4400 used the previous driver, trial, trial, then previous driver. The R5000 used the reverse order. Both retained the normal board size and waited for Newport to finish each swap. The FPS columns count all intervals over their combined elapsed time.

| Emulated Indy | Previous median intervals (ms) | Trial median intervals (ms) | Previous FPS | Trial FPS |
| --- | ---: | ---: | ---: | ---: |
| R4400 · 6.5.22f | 520, 505.5 | 507, 503 | 1.935 | 1.970 |
| R5000 · 6.5.30f | 510, 515 | 511, 500 | 1.942 | 1.965 |

The trial improved pooled throughput by 1.8% and 1.2% respectively, with overlapping run medians on both machines. Every measured swap used Newport. The previous and trial drivers produced identical SHA-256 values for the RGBA back buffer, Z readback, displayed RGB, depth scenes, and mixed color scenes on both guests. The qualified desktop images remain the versions to use for manual testing. A gain of this size does little to close the gap to 20 FPS.

One possible experiment is a packed RGBX8 color tile for the opaque, full-color-mask path. It would test whether Mesa can avoid repeated float-tile conversion and the intermediate quad color write. Compare a fixed frame’s complete color and depth readback against the qualified renderer, then time the full-size board. Perspective color and Z32 together still account for about a quarter of Xorg samples even if tile conversion improves.

Later [tests without rasterization](2026-12-15-indy-maze-vertices.md) showed that vertex processing and other work before drawing also strain the 50 ms budget. The [NetBSD driver comparison](2026-12-15-netbsd-3d-acceleration.md) explains how to split the work between Mesa and Newport.

The local evidence bundle is `.work/builds/indy-maze-profile-20261215.tar.gz` (SHA-256 `dc17fa9fc53c174929af8aea205e75966e2f352ab6140461b874dfcce57166ed`). It contains the drag boundaries, Xorg logs, CPU samples and mappings, matching function symbols, and monitor captures for both releases. One disposable R4400 profiling run needed a host stop after it had synced the results and exceeded the shutdown timeout. Both subsequent comparison disks completed the shutdown hooks. The cycle checked upstream IRIS `3ec0f7dd`, already integrated into fork `xiri` at `46b21ae0`. All 115 Xiri host tests passed.
