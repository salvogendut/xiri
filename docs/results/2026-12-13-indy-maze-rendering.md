# Open Inventor rendering on Indy Newport

On the emulated 24-bit Newport Indy, SGI Maze sends OpenGL commands to NetBSD Xorg. Its indirect GLX provider uses Mesa softpipe to rasterize into guest memory. When it presents a buffer, the Xorg swrast loader calls the drawable's X11 `PutImage` operation. XAA can accelerate the transfer to Newport. Enabling XAA does not give Mesa a Newport triangle renderer. Both XiriBSD donor lines use this native graphics stack. [Maze on original IRIX and both XiriBSD releases](2026-12-13-inventor-maze.md) · [Earlier GLX qualification](2026-11-24-indy-glx.md)

The Indy hardware offers a narrower opportunity than a full hardware OpenGL pipeline. The CPU transforms geometry and maintains the depth buffer in system RAM. REX3 can draw flat and shaded spans and accept masks for pixels that pass a software depth test. An implementation aimed at physical Indys can use these operations. The emulator's host GPU settings apply to a later stage and cannot redirect GL calls that softpipe already handled. [SGI REX3 specification, sections 1.2–1.3 and 3.5](https://erikarn.github.io/sgi/indy/datasheets/sgi_indy_rex3.pdf) · [IRIS Newport implementation](https://github.com/techomancer/iris/blob/3ec0f7ddc84aa864bd570c575a5a89d1b8bb0044/docs/graphics/newport.md)

## Where the time went

The tests used disposable copies of the rev04 Maze disks, 256 MB of guest RAM and accelerated IRIS `9481766e`. Each release ran the vendor game as `xiritest` under 4Dwm. A separate X server session ran the native GLX probe. Xorg reported `DRISWRAST` and the probe reported `softpipe`, indirect rendering, on both. The runs shared the workstation. Compare stages and window sizes within each run. These figures are unsuitable for ranking the two CPUs or predicting physical Indy performance.

| Indy desktop | Window | Clear color and depth | Draw and finish one shaded triangle | Swap and synchronize |
| --- | --- | ---: | ---: | ---: |
| 6.5.22f, R4400 | 900×700 | 38.2 ms | 646.3 ms | 32.0 ms |
| 6.5.22f, R4400 | 446×358 | 13.0 ms | 158.5 ms | 8.8 ms |
| 6.5.30f, R5000 | 900×700 | 52.2 ms | 877.4 ms | 37.1 ms |
| 6.5.30f, R5000 | 446×358 | 12.6 ms | 211.0 ms | 8.4 ms |

Drawing occupied about 90% of the measured sequence at 900×700. Reducing the area to one quarter cut triangle time by about four on both systems. The warm-up triangle's center pixel in the GL back buffer was RGB (64, 64, 128) at full size and (63, 64, 128) at reduced size. The presented X window read (64, 64, 127) in all four cases. This simple gradient survived presentation. Maze's blue board on XiriBSD versus gold on IRIX still needs its own material or lighting comparison.

| SGI Maze drag | 900×700 | 446×358 |
| --- | --- | --- |
| 6.5.22f | 1 change in 3 reads over 17.85 s | 3 changes in 6 reads over 10.48 s |
| 6.5.30f | 1 change in 3 reads over 22.20 s | 4 changes in 7 reads over 9.61 s |

The probe starts another read while its eight-second timer is running. A synchronous read or final X synchronization can take it past the deadline. The visible board responded more often at the smaller size in both runs. Between the process samples bracketing the large-window test, Xorg accumulated 11.20 CPU seconds on 6.5.22f and 14.21 on 6.5.30f. The Maze client accumulated 0.05 and 0.04 seconds. Input, resizing, sampling and other desktop activity are included. The original IRIX reference recorded the board's appearance. We have no matched IRIX timing from this run.

## What the real game draws

We traced the original SGI binary from startup through a 30-second left-button drag at 446×358. Each disposable Indy ran the stock Xorg configuration on an isolated, authenticated display. NetBSD `ktrace -t i` captured the Maze client's X11 connection. The decoder identified GLX from the server's extension reply, replayed the client's display lists and counted only intervals bounded by two swaps inside the drag. Raw captures contain X authentication data and were discarded. [Trace decoder](../../lab/newport-xaa/maze-trace.py)

| XiriBSD Indy | Complete swap intervals | Median interval between client swap requests | Visible scanline changes / reads |
| --- | ---: | ---: | ---: |
| 6.5.22f, R4400 | 44 | 592.5 ms | 24 / 27 |
| 6.5.30f, R5000 | 43 | 609.8 ms | 23 / 26 |

**All 87 frames had the same geometry.** Maze submitted 2,028 vertices in 373 quads and 56 triangle strips per frame. Counting two triangles per quad gives 1,170 triangles. All 1,170 used `GL_LEQUAL` depth testing and targeted `GL_BACK`. None enabled textures or blending. The default smooth shade model remained in effect. Of 946 triangles with lighting and light zero enabled, 746 used the same normal at all three vertices. The remaining 200 lit triangles had varying normals. These counts describe the submitted geometry. The trace cannot tell us how many fragments survived clipping or depth testing, or how much time an individual face took.

Maze supplied a gold diffuse material of approximately (0.60, 0.40, 0.078) and a directional light of (−0.20, 0.20, 0.98). A native indirect GLX probe drew a half-window quad with that material, one face normal and `GL_LEQUAL`. It drew a farther green quad on the warm-up pass to check depth rejection. On both releases, at both sizes, the sampled GL back-buffer pixel and the presented X pixel were exactly RGB **(157, 108, 29)**. The actual game's blue board therefore still warrants comparing its per-object state and transforms with IRIX.

| XiriBSD Indy | Window | Clear color and depth | Lit quad and finish | Swap and synchronize |
| --- | --- | ---: | ---: | ---: |
| 6.5.22f | 900×700 | 43.0 ms | 1,123.0 ms | 84.2 ms |
| 6.5.22f | 446×358 | 10.4 ms | 184.2 ms | 71.2 ms |
| 6.5.30f | 900×700 | 233.6 ms | 1,028.6 ms | 162.9 ms |
| 6.5.30f | 446×358 | 146.3 ms | 162.6 ms | 37.7 ms |

Each entry averages five synchronized iterations after warm-up. Guests ran together, so scheduling contributes to the spread. The GLX trace uses guest kernel timestamps for the client's swap requests. The quad test uses guest monotonic time and explicitly waits for each stage to finish.

## Testing a Newport span

The traced workload gives us a practical first primitive. The CPU can transform and light a face, test depth in RAM, and submit solid spans for runs of visible pixels. REX3 also accepts a 32-bit visibility mask. The existing Xorg driver registers hardware solid fills for the screen and leaves offscreen pixmap acceleration disabled. Native REX3 double buffering on a 24-plane Indy uses RGB444 per buffer. Using that mode for an RGB888 GLX drawable would lose precision. [Newport XAA source](https://github.com/NetBSD/xsrc/blob/b2f7e3892002986f53e61cb0540e281fcbfab335/external/mit/xf86-video-newport/dist/src/newport_accel.c) · [SGI REX3 specification, sections 3.7–3.9](https://erikarn.github.io/sgi/indy/datasheets/sgi_indy_rex3.pdf)

The span prototype clips a solid trapezoid, compares depth against an occluder and emits one or two surviving runs per scanline. It includes a column where the two surfaces have exactly equal depth. It draws once to a visible X window and once to a hidden native-depth pixmap, then presents with `XCopyArea`. The prototype compares every output pixel with an independent visibility calculation. In the staged case it also checks the window before presentation. The X11 calls exercise the existing driver. The direct window case measures only what is possible when a visible target is acceptable. [Span prototype](../../lab/newport-xaa/maze-spans.c)

| XiriBSD Indy | Window | Runs per draw | Visible fill | Hidden pixmap depth/clip | Hidden pixmap fill | Present pixmap |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 6.5.22f | 900×700 | 929 | 4.4 ms | 5.3 ms | 7.8 ms | 34.8 ms |
| 6.5.30f | 900×700 | 929 | 5.5 ms | 5.0 ms | 7.9 ms | 33.9 ms |
| 6.5.22f | 446×358 | 473 | 2.7 ms | 1.0 ms | 2.2 ms | 7.6 ms |
| 6.5.30f | 446×358 | 473 | 2.9 ms | 1.5 ms | 3.8 ms | 8.9 ms |

The five-iteration means exclude buffer initialization and readbacks. On the full-size window the visible-target depth/clip stage took 6.0 and 6.1 ms, respectively. All full-image checks passed at both sizes on both releases. These workloads use one pre-lit color and one clipped shape with a known depth gradient. They exclude vertex processing, material changes and the rest of the game. A direct speedup estimate for Maze would require measuring Maze with an integrated renderer.

The next implementation target is an opaque constant-color path inside the guest renderer. Select it **after lighting** when all vertex colors agree, preserve Mesa’s own depth and color buffers, and keep the generic rasterizer for varying colors or unsupported state. This preserves GL readback and ordering across mixed draws. Measure complete Maze frames against the current traces, with pixel comparisons for both the uniform faces and the smoothly lit geometry. A separate RGB888 hardware render target would be needed to send those GL back-buffer writes directly to REX3 without changing the visual. Both manual-test disks retain their qualified renderer.

## Reproducing the measurements

Build the probe with the NetBSD compiler and X11 development headers. Run it from a terminal in the graphical session. It requests an indirect, double-buffered RGBA context with a depth buffer, warms it up, and times five iterations at each window size. Each stage waits for completion. The triangle covers half the window. Guest monotonic time includes the synchronization round trips.

```sh
cc -O2 -I/usr/X11R7/include -L/usr/X11R7/lib -Wl,-rpath,/usr/X11R7/lib \
    glx-timing.c -lGL -lX11 -lXtst -o glx-timing
./glx-timing
```

With SGI Maze open, pass its client window ID and width to the same probe. It resizes the window, holds the left mouse button, moves the pointer and samples one horizontal scanline for eight guest seconds. The changed sample count measures visible responses along that line. It cannot count every frame. [Probe source](../../lab/newport-xaa/glx-timing.c)

```sh
win=$(xwininfo -root -tree | awk '/"Inventor Maze"/ && !/ 1x1[+-]/ {print $1; exit}')
./glx-timing "$win" 900
./glx-timing "$win" 446
```

To repeat the vendor workload trace on a disposable XiriBSD disk, run the following in a terminal as the desktop user. The trace should cover only this Maze process. The decoder supports the big-endian v2 Indy kernel trace and the SGI call sequence seen on these releases. It rejects unfamiliar rendering commands.

```sh
umask 077
job=$(mktemp -d)
ktrace -t i -f "$job/maze.ktr" /emul/irix/usr/demos/Inventor/maze &
# Wait for the mapped board.
win=$(xwininfo -root -tree | awk '/"Inventor Maze"/ && !/ 1x1[+-]/ {print $1; exit}')
./glx-timing "$win" 446 "$job/maze.ktr" > "$job/markers"
# Close Maze before reading the completed trace.
python3 maze-trace.py "$job/maze.ktr" "$job/markers"
```

The Python decoder can also run on the workstation. Transfer the trace privately and discard it after taking the aggregate counts. Run the synthetic probes on an unobstructed display using the same Xorg configuration.

```sh
./glx-timing --maze-face
cc -O2 -Wall -Wextra -Werror -I/usr/X11R7/include -L/usr/X11R7/lib \
    -Wl,-rpath,/usr/X11R7/lib maze-spans.c -lX11 -o maze-spans
./maze-spans
```

IRIS upstream `3ec0f7dd` was already included in fork `xiri` at `46b21ae0`. These measurements used the pinned emulator `9481766e` to preserve comparability with the previous Maze tests.
