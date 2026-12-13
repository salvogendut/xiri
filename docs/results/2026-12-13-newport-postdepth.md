# Depth-tested Mesa triangles on Indy Newport

On both emulated Indy desktops, Mesa passed the visible pieces of two gradient triangles to Xorg, and Newport REX3 shaded them into the hidden RGB444 buffer. The displayed pixels matched the expected gradient, depth-rejected patch and overlapping X window. The full-size SGI Inventor Maze still uses software rendering. Its first drawn board shows exactly where this path loses coverage.

## What reaches the hardware

Mesa softpipe records horizontal runs after the early depth test and before the color shader. Each run carries the starting color and three fixed-point increments for REX3. Adjacent runs can share a command when the coordinates and all three color progressions agree exactly. The list belongs to the drawable's back attachment and resets on color clear.

At swap the private Xorg GLX provider obtains that attachment's list. The Newport driver replays it in memory and checks every RGB444 pixel against Mesa's normal color output before touching the hardware. It then intersects the commands with Xorg's window clip. The lab restricts hardware submission to the 256×96 test drawable on the qualified 24-bit Newport configuration. The ordinary RGB888 buffer also serves GL readback and software fallback. [Build and reproduction](../../lab/newport-glx/README.md)

The test card produced **1,600 depth-passing runs and 224 commands** before window clipping. On both guests, all four 1282×1024 monitor captures matched their expected pixels. Drawing into the hidden buffer left the visible buffer intact. The second client's blue window survived both flips. After restoring Xorg presentation, the full display matched the stock control. Disabling the eligible shader rejected 800 batches, submitted zero commands and preserved GL and X readback.

## SGI Inventor Maze

The original SGI binary ran in a 900×700 window with an 896×696 GL drawable. Both releases produced the same counts on the first drawn board after two clear-only presentations. **59,218 recorded runs combined into 11,911 candidate spans.** Mesa declined 9,806 additional setup batches. In 8,747 the perspective interpolation test failed. The remaining 1,059 fell outside the supported shader or render-state checks. The span list stayed within its allocation limit. Runs and rejected batches are different units and cannot be added to compute pixel coverage.

| Emulated Indy | Ordinary Mesa, median swap interval | Mesa collecting spans, median swap interval |
| --- | ---: | ---: |
| R4400, IRIX 6.5.22f desktop | 619.4 ms (46 intervals) | 758.2 ms (33 intervals) |
| R5000, IRIX 6.5.30f desktop | 608.4 ms (44 intervals) | 767.1 ms (33 intervals) |

Each column used a fresh X server, the existing constant-color and Z32 optimizations, and a roughly 30-second scripted drag. The intervals come from the SGI client's GLX swap requests. Collecting commands adds work while software still shades and presents the whole board. Keep the existing desktop images for play. The largest observed gap is perspective-correct color across a scanline. A useful next test is to split those runs where necessary and check their four-bit colors against Mesa, then measure how much software shading can actually be removed. [Original IRIX visual and full-size comparison](2026-12-13-indy-maze-irix-visual.md)

## Reproduction details

The initial combined build exited during Maze's first redraw on both guests. The stock provider with the candidate Mesa completed a drag. The private provider had omitted the installer's swrast loader fix and advertised image callbacks it did not supply. Applying the existing patch to the private build restored Maze on both releases. [Installer loader patch](../../lab/native-iso/swrast-loader.patch)

Both builds used NetBSD 11.0 xsrc, the Xiri sgimips cross tools and accelerated IRIS `9481766e`. Upstream `3ec0f7dd` was already integrated in fork `xiri` at `46b21ae0`. The workstation's 115 tests and the VC2 table check passed. The local lab bundle is `.work/builds/indy-newport-postdepth-20261213.tar.gz`, SHA-256 `87361a8b4f787c6c0826f890316b08e61ecf81279f2559c795cedec62c676bf5`. Physical Indy testing remains open.
