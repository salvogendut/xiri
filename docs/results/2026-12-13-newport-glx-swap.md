# One indirect GLX window on Newport's two RGB444 buffers

On the emulated R4400 Indy with the 6.5.22f desktop and the R5000 Indy with the 6.5.30f desktop, a guest Xorg prototype drew to the hidden half of Newport's color memory and flipped it into view. A second X client's window kept its color and position. Both guests used accelerated IRIS `9481766e`. Upstream `3ec0f7dd` was already in the fork's `xiri` branch at `46b21ae0`. The prototype used the existing NetBSD device mapping.

![Indy scanout showing the GL gradient, magenta depth-tested patch and blue covering window](2026-12-13-newport-rgb444-scanout.png)

## What ran

The GLX client drew a 256×96 gradient into the back buffer on visual `0x295`. In a 24×32 rectangle it cleared depth to 0.25 and color to magenta. The gradient fragments at depth 0.5 failed the GL depth test there. An independent X client covered a different 72×48 rectangle in blue. The ordinary GL back-buffer readback matched the expected result, including the pixels behind the second window.

At `glXSwapBuffers` the Xorg swrast provider passed the image and its validated GC clip to the experimental Newport DDX. Four clip rectangles described the visible part of the window. The driver encoded them in 1,041 VC2 SRAM words. The VC2 display ID selected XMAP9 mode 1 inside the rectangles and the desktop's RGB888 mode outside. REX3 wrote the low or high 12 planes according to the write mask. XMAP9's buffer-select bit controlled which half was displayed. Register values and the scratch table were restored before normal Xorg presentation resumed. [Build, sources and reproduction](../../lab/newport-glx/README.md)

| Stage sampled at the emulator's display output | Result on both releases |
| --- | --- |
| Display A | Solid red in the exposed window, blue occluder |
| Draw gradient and depth-tested patch into B with A visible | Entire screen identical to A |
| Display B | All visible gradient pixels matched RGB444 quantization, magenta patch preserved, blue occluder unchanged |
| Display A again | Entire screen returned to the first A image |
| Resume ordinary RGB888 presentation | Entire screen matched a fresh stock-Xorg control |

Both donor lines passed twice with the clean rebuild and fresh X servers. The checker compared all 1282×1024 pixels of each monitor PNG. The desktop itself was configured for 1280×1024. Changing a single pixel inside the blue occluder caused the comparison to fail at that pixel.

The stock control also revealed a channel-order issue on this GLX visual. At window position (12,12) the client rendered RGB (12,243,51). X11 readback agreed with the drawable's visual, but the stock monitor image showed (51,243,12) on both releases. The hardware RGB444 phase displayed the expected quantized (0,255,51). Color regressions on this path need a display capture alongside X11 readback.

## What this establishes for Maze

Guest Xorg can drive Newport's two color buffers for one clipped GL window on the existing kernel and emulator. This experiment still lets Mesa shade into RAM before converting the completed image to REX3 spans. It exercises presentation and carries the result of software depth testing through the swap. Maze still selects its ordinary software visual. The last full-size measurement on the R4400 remains a median of 642 ms between swap requests. [Original IRIX comparison and timing](2026-12-13-indy-maze-irix-visual.md)

The next implementation needs an RGB444 GLX configuration with matching X visual and pixel readback, window lifetime and clip updates, and submission of depth-passing spans before Mesa writes their colors into RAM. That is the point at which a full-size Maze drag can measure the benefit of transferring raster work to REX3. Physical Indy qualification remains open.
