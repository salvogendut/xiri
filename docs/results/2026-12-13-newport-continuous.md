# Continuous Newport swaps on the emulated Indy

SGI Inventor Maze now runs its full-size board at about two completed frames per second on the two test Indys. Direct access to Mesa's mapped color tiles accounts for most of the improvement. Newport can now keep an unobscured GL window in its two physical RGB444 buffers across consecutive swaps. Geometry, lighting and depth testing still run in guest Mesa.

## Full-size desktop target

The target is **above 20 sustained FPS** during a 30-second drag under the real 4Dwm desktop. Count completed swaps at the 896×696 drawable, including time lost to slow frames. A 20 FPS frame budget is 50 ms.

| Emulated Indy | Sustained FPS | Median frame | Median presentation | Newport swaps | Intervals under 50 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| R4400, 6.5.22f | **1.68** | 553 ms | 28 ms | 51 of 51 | 0 of 50 |
| R5000, 6.5.30f | **1.75** | 569.5 ms | 29 ms | 47 of 47 | 0 of 46 |

Each desktop logged in through xdm. The test launched the original Inventor Maze as `xiritest`, dragged it under 4Dwm and recorded the interval between completed swaps. Presentation time includes the wait for the graphics engine. A roughly twelvefold increase in delivered throughput is needed. Even eliminating the entire measured presentation cost leaves most of the gap. A subsequent [full-size desktop profile](2026-12-15-indy-maze-profile.md) measured the SGI client and identified the busiest Mesa routines.

Twelve independent monitor samples per desktop showed gold geometry throughout each drag. The sampled board interior changed on 10 of 11 transitions on the R4400 and all 11 on the R5000. The comparison uses the board surface away from the mouse pointer.

On separate X servers without the window manager, full-size Maze improved from 588 to 512 ms on the R4400 and from 587.5 to 547 ms on the R5000. Those numbers compare the previous desktop Mesa with the final color-corrected Mesa and Newport driver. The sustained FPS in the table comes from the actual desktop.

![The gold Inventor Maze board in an ordinary IRIX 6.5.22f desktop session on XiriBSD](2026-12-13-newport-maze-gold.png)

## Full-size SGI Maze during development

The first continuous prototype used the previous GLX visual. The benchmark holds the left button and moves the pointer for 30 seconds. The SGI window is 900×700 with an 896×696 GL drawable. The table gives the median milliseconds between completed swaps within each run. Both guests ran against separate copies of the previous Mesa-tuned desktop with 256 MiB and accelerated IRIS `9481766e`. Xorg waits for the Newport graphics FIFO and engine to drain before timestamping a swap. Reading the window pixels during timing would change the presentation path, so this test issues mouse input alone.

| Guest and IRIX desktop | Previous Mesa and Xorg | Direct Mesa tiles, ordinary Xorg | Direct Mesa tiles and continuous Newport |
| --- | ---: | ---: | ---: |
| R4400, 6.5.22f | 549.5, 576 ms | 527 ms | 506.5, 515.5 ms |
| R5000, 6.5.30f | 542.5, 561 ms | 519.5 ms | 494, 512 ms |

The reference and candidate runs alternated order across the two guests. Both candidate runs submitted every measured swap to Newport. The previous Mesa already included the project's color and depth optimizations. This comparison measures the additional benefit at the original board size. [Previous Mesa work](2026-12-13-indy-maze-color.md)

Mesa now packs or unpacks four-byte normalized color surfaces directly using their mapped row pitch. Deferred clears pack the color once and fill the clipped tile. Xorg compares each new row against the hidden plane's previous contents, skips unchanged blocks at the edges, and uploads adjacent matching-width bands together. It also retains the full RGB888 front image for X11 operations. Covering, moving or closing the window releases the buffers. Drawing falls back to ordinary Xorg for an obscured window or an unsupported display layout.

Two other approaches reached the same pixels. Packing two RGB444 pixels into each host write took 527.5–528.5 ms on the R4400 and 513–515 ms on the R5000. Combining the simple fragment shader with its tile color write took 543–543.5 and 539.5–541 ms respectively. The manual images use the faster single-pixel upload and the existing shader. Replaying a full list of verified REX3 spans also remains a diagnostic mode. With a scanline read during the drag, span replay took about 1.7 seconds per frame on each guest.

## Display checks

The odd-width test uses a 301×300 GL window with padded input rows. The IRIS monitor checks two successive full swaps, a 13×7 partial update, the full-precision restoration after a second client reads, overlap from that client, movement before the first redraw, the new position after a swap, and window destruction. The client also checks full-precision back-buffer samples and X11 window readback. The Mesa color, depth and mixed texture probes produced the same five output hashes as the previous Mesa on both guests, including all 36 depth checkpoints.

![Continuous Newport glxgears captured from the emulated R5000 Indy](2026-12-13-newport-continuous.gif)

This animation samples the corrected R5000 physical output every 200 ms during an unpaused 300×300 gears run. All 23 transitions changed over 4.60 seconds on both releases. Gears showed no speedup in the final paired runs. Previous versus candidate median swap intervals were 88 versus 95 ms on the R4400 and 93 versus 97 ms on the R5000. These measurements include host sampling during the candidate run. Earlier runs without capture put both paths near 85–87 ms.

The R4400 slowed in one 30-second test after more than 40 repeated server and module changes. Maze delivered six completed intervals with a median of 5.14 seconds, and a previous-Mesa gears control also slowed. IRIS reported all 4,096 JIT page slots in use and 11,685 slot reuses at the later spot check. The same R4400 recovered within the session to 84 ms for gears with Newport and 86 ms for the previous Mesa with ordinary Xorg. The cause of the outlier remains open.

## Keeping the board gold

The first desktop build sometimes displayed gold and sometimes blue during the same drag. The GLX visual advertised red in bits 23–16. The Newport X screen uses bits 7–0 for red. The RGB444 uploader interpreted the source visual and produced gold, while an ordinary Xorg copy of the same words displayed blue. The X11 client could read back its original words in both cases, which explains how a readback-only comparison missed the error.

The lab GLX loader now checks the root visual's red, green and blue masks and communicates the native layout to Mesa for this Newport screen. Mesa creates matching linear and sRGB visuals and drawables. Both ordinary Xorg uploads and Newport RGB444 flips then receive red in the low byte. The window test independently checks the physical RGB888 channels immediately after a read, with a second window on top, and after moving the GL window.

For an eligible window the **displayed** pixels have four bits per channel. The GLX visual and its software attachments retain eight bits per channel. An X11 read or competing accelerated operation restores the ordinary RGB888 front image. This is an opt-in emulation experiment. The production installer and the physical Indy have separate qualification tracks.

## Run it

From the Xiri checkout, launch one of the local test images.

```sh
toolbox run -c xiri-iris .work/images/indy-maze-native-color-20261213-6.5.22f/run-iris.sh
toolbox run -c xiri-iris .work/images/indy-maze-native-color-20261213-6.5.30f/run-iris.sh
```

Log in through xdm as `xiritest` with that image's `local-logins.txt`. Open **Icon Catalog → Demos → maze** or run `/emul/irix/usr/demos/Inventor/maze` in winterm. Hold the left mouse button and drag the board. To compare a smaller scene, run `LIBGL_ALWAYS_INDIRECT=1 /usr/X11R7/bin/glxgears -info`.

The R5000 image adds a root-only 192 MiB file at `/var/db/xiri-newport.swap` to `/etc/fstab`, alongside its 32 MiB swap partition. A cold boot reported two swap devices and 28,667 pages of 8 KiB (about 224 MiB) in `vmstat -s`. That image’s `swapctl -l` printed a blank second row and underreported the total. Before this change, two qualification attempts reached the desktop and then lost the X display while opening Maze. The instrumented drag passed with the additional swap enabled. A separate cold boot through the regular launcher also passed with timing instrumentation disabled. After xdm login, the full-size board stayed gold in all 12 captures and moved between all 11 pairs. The reason for the earlier Xorg restart remains open. The R4400 completed the checks with the original swap partition.

The test images select a private Xorg module directory via their xdm wrapper. To restore the previous desktop on a test overlay, run these commands as root from a text console.

```sh
/etc/rc.d/xdm stop
cp -p /etc/xiri/xdm/Xservers.pre-newport /etc/xiri/xdm/Xservers
install -m 555 /usr/local/lib/xiri-newport-glx/previous-mesa.so /usr/X11R7/lib/modules/dri/gallium_dri.so.0
/etc/rc.d/xdm start
```

The native-only lab bundle on the workstation is `.work/builds/indy-newport-native-color-20261213.tar.gz`, SHA-256 `cdd9878034a38c0135d4611ff156eb86dcda760b1027b0b581ac639b8357321a`. Its manifest identifies each Xorg module and both Mesa variants. The cycle checked IRIS upstream `3ec0f7dd`, already integrated into fork `xiri` at `46b21ae0`. All 115 Xiri host tests and the display-table test passed. [Build and test commands](../../lab/newport-glx/README.md#continuous-swaps)
