# Moving glxgears on Indy Newport

The original NetBSD `glxgears` animated on both XiriBSD Indys. The experimental Xorg driver also displayed eight successive gear positions from Newport's RGB444 back buffer on each machine. For every position, the IRIS monitor capture matched Mesa’s reference across the entire 300×300 window. Pixels outside the window stayed stable throughout the sequence.

![Ordinary indirect GLX on the emulated R4400 Indy, sampled every 200 ms](2026-12-13-newport-glxgears.gif)

The animation above shows ordinary desktop rendering on the 6.5.22f test system. The monitor sampled 24 frames over 4.6 seconds and all 23 transitions showed movement. The separate [eight-frame Newport capture](2026-12-13-newport-glxgears-rgb444.gif) shows the verified hardware-buffer positions. Its playback shortens the two-second pauses used to capture each position.

## What glxgears exposed

Mesa's software display target aligns each row of this 300-pixel window to 304 pixels. Its full-image callback passes the pitch in pixels as the width. The original probe required equality with the window width and skipped the swap. Maze's 896-pixel rows had obscured the problem. The GLX provider now passes the pitch separately to the Newport driver, which uses it to address each source row and clips to the window bounds. The diagnostic remains opt-in.

On each release, the first twelve frames in an unpaused test matched the reconstructed Mesa colors, with zero skipped batches. In the separate hardware capture, Xorg submitted roughly 5,000 REX3 spans per frame, displayed buffer B and restored the ordinary RGB888 display after each sample. The host independently checked the RGB444 colors and the visible-region checksum. The full SGI Maze frame and the forced software fallback also passed with the pitch-aware modules. [Maze result](2026-12-13-newport-maze-board.md)

## Timing

| Emulated Indy | Ordinary indirect GLX | With Mesa span collection |
| --- | ---: | ---: |
| R4400, 6.5.22f desktop | 8.3 FPS | 6.3 FPS |
| R5000, 6.5.30f desktop | 8.5 FPS | 6.2 FPS |

These are client-reported frame rates from two concurrent emulated Indys. Each figure is the median of four reporting periods after discarding the initial burst of queued requests. The timing runs used ordinary presentation, without monitor capture or deliberate pauses. Collecting spans alongside Mesa's existing color writes cost time on both machines. Continuous Newport presentation and avoiding duplicate color writes remain the next performance work.

To try the same GLX route as SGI Maze from winterm, run `LIBGL_ALWAYS_INDIRECT=1 /usr/X11R7/bin/glxgears -info`. Both default direct rendering and forced indirect rendering reported `softpipe`. Each measurement above used indirect rendering.

Both tests used IRIS `9481766e` with 24-bit Newport. The qualified module and client bundle is `.work/builds/indy-newport-gears-20261213.tar.gz`, SHA-256 `0f205c9370db3cf58026302388d787070b99c792969a4265ba7dae2ee768ab6b`. [Build and test commands](../../lab/newport-glx/README.md#moving-gears)
