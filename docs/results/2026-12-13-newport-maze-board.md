# SGI Inventor Maze in Newport's hardware back buffer

The original SGI program displayed its first 896×696 board from the emulated Indy's Newport RGB444 back buffer on both the 6.5.22f and 6.5.30f desktops. Xorg compared all **623,616 pixels** against Mesa before issuing **22,968 REX3 spans**. The IRIS monitor capture of the visible buffer then matched the checksum of those reference pixels. The one-frame probe restores ordinary Xorg presentation after the flip.

![IRIS monitor capture of the gold Inventor Maze board and its ball, displayed from Newport buffer B on the R4400 Indy](2026-12-13-newport-maze-board.png)

## What completed the frame

The previous capture discarded 8,747 batches when reciprocal W varied across the scanline. Each color channel is a ratio of two linear functions of screen X. With a positive denominator it moves monotonically. Mesa evaluates the endpoints in the same quad lanes as its software shader. If they quantize to the same four-bit colors it emits a solid span. Otherwise it splits the interval. Xorg still checks the final quantization against the completed attachment before programming Newport. [Earlier affine-only result](2026-12-13-newport-postdepth.md)

That change handled all 8,747 batches. A replay of the first board still differed at 13,396 pixels. There were 1,059 batches outside the eligible triangle shader. For these, Mesa can record its ordinary shader's surviving colors immediately before they are copied to the color buffer, provided depth testing is already complete and the render state allows a plain color write. Adding those results in drawing order reduced the differences to zero on both guests. No batches were skipped and the command list stayed within its limit.

The physical-buffer check also verified that drawing to hidden B left A intact, switching back restored A, and the rest of the screen stayed the same. A separate two-triangle test with a 4:1 ratio of clip-space W exercised a curved gradient, a depth-rejected patch and a covering X window. All four scanouts matched an independently calculated reference on both machines. [Build and test commands](../../lab/newport-glx/README.md#perspective-and-the-original-sgi-board)

## Full-size drag timing

| Emulated Indy | Ordinary Mesa | Collecting the full command list |
| --- | ---: | ---: |
| R4400, IRIX 6.5.22f desktop | 617.5 ms (43 intervals) | 879.8 ms (34 intervals) |
| R5000, IRIX 6.5.30f desktop | 601.1 ms (44 intervals) | 860.6 ms (29 intervals) |

These are median intervals between the SGI client's GLX swap requests during a roughly 30-second drag. Both configurations used the existing softpipe color and Z32 optimizations. The timing runs used ordinary software presentation throughout. The hardware demonstration ran separately because it pauses at each flip for monitor capture.

The desktop images keep the faster software configuration. The next performance experiment is to retain Newport's buffers across consecutive swaps and remove duplicate software color writes for eligible spans. GL readback and changes to a window's visible region need to stay correct as it moves or becomes covered.

Both runs used accelerated IRIS `9481766e`. Upstream `3ec0f7dd` was already integrated in fork `xiri` at `46b21ae0`. The lab bundle is `.work/builds/indy-newport-maze-board-20261213.tar.gz`, SHA-256 `631819c859f45293df10dc28b6f9811a642d9caba670f6453a0829404b221056`. The tests cover emulated Newport hardware.
