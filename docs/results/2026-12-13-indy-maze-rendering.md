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

The next experiment is to count the depth-tested and shaded triangle draws in one actual Maze drag, then time that combination with the same pixel check. If those draws dominate, prototype one supported span operation with a software fallback, preserving the GL back buffer, clipping, and depth visibility before swapping. Speeding up the final upload alone can recover only the swap portion of the measured triangle test.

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
