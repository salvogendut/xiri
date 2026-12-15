# Newport double-buffer experiment

This lab exercises indirect GLX on a disposable 24-bit Indy. In `postdepth` mode Mesa records horizontal runs of fragments that pass its depth test. Xorg verifies their colors against the software back buffer, then sends clipped shading commands to Newport REX3. A second X client covers part of the window during the swap. Each display stage lasts three seconds for monitor capture. The earlier `probe` mode derives its commands from the finished image. [Triangle and Maze results](../../docs/results/2026-12-13-newport-postdepth.md) · [Earlier swap experiment and screenshot](../../docs/results/2026-12-13-newport-glx-swap.md)

On the qualified 1280×1024 Newport configuration, the probe can present a 256×96 test card, the first 896×696 SGI Inventor Maze board, or eight frames of a moving 300×300 glxgears window. The Xorg GC supplies the visible region and the GLX provider supplies the color masks and row pitch. Keep the matching Mesa, GLX and Newport modules together on a disposable disk. [Full-size board result and screenshot](../../docs/results/2026-12-13-newport-maze-board.md)

## Build on the workstation

Use the NetBSD fork with its sgimips GLX dispatch changes, the NetBSD 11.0 xsrc release tree, a matching sgimips sysroot with the X11 development sets, and the project's mipseb cross tools. The builder checks the two xsrc files it patches, verifies the prepared DDX against the existing text/texture driver manifest, and writes to a new output directory.

```sh
python3 lab/newport-text/prepare-source.py "$work/newport-src" --cache "$original_newport_sources"
lab/newport-glx/build.sh ../NetBSD-xiri "$xsrc" "$work/newport-src" "$sysroot" "$tooldir" "$work/swap-test"
lab/newport-xaa/build-softpipe.sh --newport-postdepth ../NetBSD-xiri "$xsrc" "$sysroot" "$tooldir" "$work/mesa-test"
cp "$work/mesa-test/gallium_dri.so.0" "$work/swap-test/"
cc -std=c99 -Wall -Wextra -Werror -pedantic lab/newport-glx/check-table.c -o "$work/check-table"
"$work/check-table"
```

The cache argument is optional. The stock NetBSD Xorg executable exports a built-in swrast provider. The lab GLX module registers a separately named provider when started with `XIRI_NEWPORT_SWAP_PROBE=1`. The builder applies the same swrast loader version fix as the installer. Both builders expect clean NetBSD 11.0 xsrc inputs.

## Check the displayed pixels

Copy the built directory onto a disposable Indy, to a directory owned by root with mode 0700. From a root serial login, stop xdm with `/etc/rc.d/xdm stop`. Run each mode on a fresh X server from the serial terminal. The runner sets up X authentication, leaves a private log under `/var/tmp/newport-glx.*` and exits after the test window closes.

First start the following watcher on the workstation. Supply the guest's IRIS serial log and local monitor TCP port. It prints `Ready` before the guest test starts.

```sh
python3 lab/newport-glx/capture-scanout.py stock "$serial_log" "$monitor_port" "$work/stock"
```

In the guest run `./run-probe.sh stock` using the disk's original Mesa. From the root-owned test directory on the disposable guest, save the installed Mesa and install the matching lab build. Start the watcher again with mode `postdepth` and a fresh output directory, then run the triangle test.

```sh
driver=/usr/X11R7/lib/modules/dri/gallium_dri.so.0
test ! -e ./original-gallium.so && cp -p "$driver" ./original-gallium.so &&
    install -m 555 ./gallium_dri.so.0 "$driver"
./run-probe.sh postdepth
./run-probe.sh fallback
```

The fallback run disables the eligible triangle shader. It checks the ordinary RGB888 result and verifies that the probe issued zero hardware draws. Restore the original driver with `install -m 555 ./original-gallium.so "$driver"` before restarting xdm. To repeat the earlier completed-image experiment, use `probe` on both the watcher and guest. Run the pixel comparison on the workstation with Pillow installed.

```sh
python3 lab/newport-glx/check-scanout.py "$work/postdepth" "$work/stock"
```

The comparison checks the full scanout in each phase, including the occluder, the depth-tested patch and pixels outside the GL window. It also compares ordinary presentation after the probe with the stock control. The client separately checks its GL back buffer and X11 window readback. To return to the desktop on the disposable machine, run `/etc/rc.d/xdm start`.

### Check REX3 visibility masks

Start a fresh `postdepth` watcher with a new capture directory named `masked`. With the post-depth driver installed on the disposable guest, run `XIRI_NEWPORT_ZPATTERN=1 ./run-probe.sh postdepth`. Keep the unmodified stock captures for comparison. On the workstation run

```sh
python3 lab/newport-glx/check-scanout.py "$work/masked" "$work/stock" --zpattern
```

Seven short test rows in hidden B exercise `ZPATTERN`. The host checks both enabled and skipped pixels of a second color ramp against the ordinary triangle underneath it. Six rows span 65 pixels and the last stops after 27 pixels. The rest of the screen and ordinary X11 readback must still match. This checks REX3's response to a supplied visibility mask. It does not generate depth values.

## Perspective and the original SGI board

For the perspective-gradient control, capture `perspective-stock` with the original Mesa and `perspective` with the lab Mesa. Run `check-scanout.py --perspective "$work/perspective" "$work/perspective-stock"`. The right edge of the geometry has four times the clip-space W of the left edge. The client and the host independently calculate the expected colors.

On a prepared Indy with SGI Inventor Maze installed, stop xdm and install the matching lab Mesa as above. Start the workstation watcher with mode `board` and a fresh output directory. In the guest run `./run-probe.sh board`. The runner starts an authenticated X server, runs the SGI executable as `xiritest`, hides the cursor for the pixel comparison and moves the board. Xorg submits the first complete frame that it audits only if it matches Mesa and all batches were recorded. It then restores ordinary presentation. The pauses during this run allow monitor captures.

Use the Xorg log path printed by the runner, or its captured serial output from that single run, to check all four phases. Each visible clip box in physical buffer B must match the checksum from Mesa's RGB444 reference.

```sh
python3 lab/newport-glx/check-scanout.py "$work/board" --board-log "$work/board-Xorg.log"
```

## Time a prepared Newport board

Use the post-depth Mesa and the same `board` watcher as above. Run these on separate X servers, starting a fresh watcher for each run. Give each capture directory its matching Xorg log.

```sh
XIRI_NEWPORT_BOARD_TIMING=idle ./run-probe.sh board
XIRI_NEWPORT_BOARD_TIMING=fifo ./run-probe.sh board
```

Both replay the audited first frame once to warm up, then ten more times into the hidden plane. `idle` waits for REX3 before every span. `fifo` reserves space in the graphics FIFO for the eight register writes of a span. Each replay includes the clear and waits for REX3 to drain. The log gives microseconds, excluding command generation, verification, flip and capture pauses. The watcher sees the last replay. `check-scanout.py --board-log` checks the displayed pixels and reports the median and range from the ten samples. Reverse the order on a repeat run. Without the variable the probe still draws once.

Use this to measure submission cost alone. For completed frames during a real drag use the continuous test below. [Results and comparison with NetBSD's hardware OpenGL drivers](../../docs/results/2026-12-15-netbsd-3d-acceleration.md)

## Moving gears

From winterm in an ordinary desktop session run `LIBGL_ALWAYS_INDIRECT=1 /usr/X11R7/bin/glxgears -info` to exercise the same GLX route as the SGI client. The following diagnostic modes use a disposable Indy's root serial session with xdm stopped, as above.

1. With the guest's original Mesa installed, run `./run-probe.sh gears-stock` for five frame-rate reports. Discard the first report, which includes queued requests.
2. Install the matching lab Mesa and run `./run-probe.sh gears`. It checks the first twelve frames against the software buffer, then finishes the timing run.
3. On the workstation start `python3 lab/newport-glx/capture-scanout.py gears-capture "$serial_log" "$monitor_port" "$work/gears"`. When it reports ready, run `./run-probe.sh gears-capture` in the guest. The driver holds each of eight gear positions for two seconds while the monitor captures the display.
4. On the workstation run `python3 lab/newport-glx/check-scanout.py "$work/gears" --gears-log "$work/gears-Xorg.log"`, using the Xorg or serial log from that capture. The checker verifies each visible window against Mesa's RGB444 reference and compares the surrounding screen across all frames.

Restore the original Mesa before restarting xdm. [Paired results and animations](../../docs/results/2026-12-13-newport-glxgears.md)

## Continuous swaps

Build the GLX/DDX directory as above. Build a second Mesa with `build-softpipe.sh --direct-tiles` and copy its `gallium_dri.so.0` into the guest test directory as `direct.so`. With the lab GLX loader, `direct.so` selects Mesa surfaces matching the Newport root visual and uses the mapped stride for color tiles. The `--newport-postdepth` build records spans for the slower diagnostic backend. Keep a copy of the Mesa that was installed before testing.

On the disposable guest, stop xdm and run these commands from the root-owned test directory. The software control uses the previous desktop Mesa. For a paired physical scanout check, install `direct.so` for both window runs so both use Newport’s red-low visual. Start the workstation watcher in `window` mode before each window test and give each capture its own directory.

```sh
driver=/usr/X11R7/lib/modules/dri/gallium_dri.so.0
test ! -e previous.so && cp -p "$driver" previous.so
./run-continuous.sh software gears
./run-continuous.sh software maze-input
install -m 555 direct.so "$driver"
./run-continuous.sh software window
./run-continuous.sh tiles window
./run-continuous.sh tiles pixels
./run-continuous.sh tiles gears
./run-continuous.sh tiles maze-input
install -m 555 previous.so "$driver"
/etc/rc.d/xdm start
```

`maze-input` drags the full-size SGI Maze for 30 seconds, waiting 100 ms after each input synchronization. `maze-fast` uses the same motion sequence with a 10 ms wait (`glx-timing --input-fast` in place of `--input-only`). Record the delay and actual input count with each result. `maze` also samples the window using XGetImage, which forces the driver to restore RGB888. Xorg times swaps after the Newport graphics FIFO drains. The harness reports the median interval between completed swaps and counts how many used the two physical buffers. To compare the diagnostic span backend, install the post-depth Mesa and run the same commands with `spans`.

To isolate the cost of the application, GLX and the Mesa pipeline before rasterization, compare `./run-continuous.sh tiles maze-fast` with `SOFTPIPE_NO_RAST=true ./run-continuous.sh tiles maze-fast` on separate servers. The second command skips clears and primitive rasterization. Its swaps have no rendered scene and must never count toward the FPS target. This is a per-command diagnostic on a disposable system.

For the optional vertex test, build `lab/newport-xaa/build-softpipe.sh --direct-tiles --vertex-fetch ../NetBSD-xiri "$xsrc" "$sysroot" "$tooldir" "$work/vertex"`. Copy its `gallium_dri.so.0` to the guest test directory as `vertex.so`. With xdm stopped and the original saved as above, alternate `direct.so` and `vertex.so` using `install -m 555` between runs. Check all five `tiles pixels` digests first. Run each comparison in both orders, with and without drawing. Restore the original driver before starting xdm. [Controls, timing and interpretation](../../docs/results/2026-12-15-indy-maze-vertices.md)

To see the programs created by Mesa, run `GALLIUM_DUMP_VS=true SOFTPIPE_DUMP_FS=true ./run-continuous.sh tiles maze-fast` separately. Read `server.out` beside the printed `server.log`. Count `VERT` sections and inspect their operands. The fragment program list also includes Mesa's built-in blitters. Keep diagnostic output and monitor captures out of timed comparisons.

On the workstation, compare the eight window stages and check the unpaused gear animation. Start the `gears-live` watcher **before** the guest's `tiles gears` test. For a timing comparison, also run gears once without capturing.

```sh
python3 lab/newport-glx/check-scanout.py --native-window "$work/tiles-window" "$work/software-window"
python3 lab/newport-glx/capture-scanout.py gears-live "$serial_log" "$monitor_port" "$work/live-gears"
python3 lab/newport-glx/check-scanout.py --gears-live "$work/live-gears"
```

With `XIRI_NEWPORT_TIMING=1` in the Xorg server environment, save the Xorg log and the output of `glx-timing WINDOW 900 /var/log/Xorg.0.log --input-only`. On the workstation run `python3 lab/newport-glx/report-swaps.py Xorg.0.log --drag-log drag.log` to report sustained FPS, median frame and presentation times, and the count of intervals under 50 ms.

To sample the actual 4Dwm board, start the watcher in `maze-live` mode. From the authorized guest serial shell, run `echo 'Newport desktop drag: timing started'; ./glx-timing "$win" 900 /var/log/Xorg.0.log --input-only`. Get the top-level window's absolute X and Y coordinates with `xwininfo -id "$win"`. Supply them to `check-scanout.py CAPTURE_DIR --maze-drag X Y` to check twelve physical samples for moving gold geometry.

[Full-size Maze measurements and manual desktop launchers](../../docs/results/2026-12-13-newport-continuous.md)

## Generate visible rows during rasterization

This lab path uses the 24-bit Indy, the matching MesaLib.old build and both
Xorg modules from the same checkout. Keep each release on its own disposable
image. Follow the [build steps](#build-on-the-workstation) above for Xorg,
then build Mesa into a fresh directory. An existing object directory can
contain a different softpipe resource layout.

```sh
lab/newport-xaa/build-softpipe.sh --raster-spans ../NetBSD-xiri "$xsrc" "$sysroot" "$tooldir" "$work/mesa-rows"
cp "$work/mesa-rows/gallium_dri.so.0" "$work/swap-test/rows.so"
cc -std=c11 -O3 -ffp-contract=off -Wall -Wextra -Werror -pedantic lab/newport-glx/check-rows.c -lm -o "$work/check-rows"
"$work/check-rows"
```

In the guest, stop xdm and use the serial console in the copied test
directory. Preserve the reference Mesa first. Use the same native-color
visual for both sides of the comparison. The following assumes the
December 13 native-color image as the starting point.

```sh
driver=/usr/X11R7/lib/modules/dri/gallium_dri.so.0
test ! -e native-color.so && cp -p "$driver" native-color.so
./run-continuous.sh tiles pixels
install -m 555 rows.so "$driver"
./run-continuous.sh fifo pixels
XIRI_WINDOW_STREAM=1 ./run-continuous.sh fifo window
./run-continuous.sh fifo window
./run-continuous.sh fifo gears
./run-continuous.sh fifo maze-fast
```

Match all six SHA-256 values across the two pixel runs. The extra rows
client includes interleaved depth and color clears, repeated swaps, readback,
lighting, scissor, stipple and ordinary fallback drawing. It also checks
texture samples against the uploaded bytes at texel centers. Require
`Texture bind, rebind and subimage readbacks passed` on both drivers.
This tests the [deferred texture initialization](texture-storage.patch)
with a first bind, a partial tile, reuse of the first texture and an
update spanning four tiles. The stream window
test omits the GL back read, so the first X11 read exercises a retained
command list. The ordinary window test still checks the GL back buffer.
Both exercise an adjacent client, a screen copy, the last window pixel,
cover, move and close.

Run diagnostics separately from timing. Use the printed server directory
for each test and inspect `server.out` as well as `server.log`.

```sh
SOFTPIPE_TRANSFORM_AUDIT=true ./run-continuous.sh fifo maze-fast
XIRI_NEWPORT_ROW_AUDIT=1 ./run-continuous.sh fifo maze-fast
SOFTPIPE_ROW_STATS=true XIRI_NEWPORT_ROW_AUDIT=1 ./run-continuous.sh fifo pixels
```

The first audit compares both vertex programs against the interpreter
and checks the packed vertex batches after normal Mesa viewport conversion.
Require both kinds, zero errors and no missed batches. The second forces
the linear color image and independently replays the commands in RGB888.
Require zero differing pixels. Check for actual `Newport FIFO: stream`
records in a separate normal timed run. A hardware flip alone can also
mean an ordinary image upload. Use `maze-live` to queue input with XFlush
instead of the synchronized `maze-fast` test.

For xdm, install the matching driver and GLX module in the private module
path used by the native-color Xorg wrapper. Add the following exports
before its final `exec` and cold-boot the disposable system.

```sh
export XIRI_NEWPORT_SWAP_PROBE=1 XIRI_NEWPORT_CONTINUOUS=fifo XIRI_NEWPORT_POSTDEPTH=1
export SOFTPIPE_ROWS=true SOFTPIPE_ROW_FIFO=true SOFTPIPE_TRANSFORM=true SOFTPIPE_BATCH=true
export SOFTPIPE_ROW_INTERVALS=true SOFTPIPE_ROW_RETAIN=true SOFTPIPE_ROW_COMPOSE=true SOFTPIPE_ROW_STREAM=true
```

Add `export XIRI_NEWPORT_TIMING=1` only for measurements. Use the desktop
procedure below with `--input-fast` and without the CPU sampler. Run the
scanout watcher on a separate drag. Restore the original Mesa, both Xorg
modules and the saved wrapper together with xdm stopped, or discard the
test disk. [Measurements and limitations](../../docs/results/2026-12-15-indy-maze-rows.md)

To compare startup memory, cold-boot a clean copy of each version with
the same RAM, virtual disks and desktop windows. Before the first drag,
read the resident sizes in KiB and the system swap counters.

```sh
ps axo pid,state,vsz,rss,wchan,ucomm | grep -E 'Xorg|4Dwm|maze|fm'
getconf PAGESIZE
vmstat -s | grep -E 'swap|free|pagein|pageout'
```

The test guests use 8 KiB pages. The texture patch reserves the same
address space up front and touches the texels only when first bound.
Check resident size and swap use separately from virtual size.

### Check what reaches the IRIS window

Use `capture-scanout.py maze-live SERIAL_LOG MONITOR_PORT CAPTURE_DIR --extended`
on a separate 30-second drag. It takes 72 unpaused screenshots. The
ordinary 12-sample check is still available. Run
`check-scanout.py CAPTURE_DIR --maze-drag X Y` on either set. The center
and six horizontal bands have to stay gold. A partial redraw can pass
a test confined to the center.

To check the actual desktop after the drag, let the board settle. From
a second connection to the same X server, use `xwininfo -root -tree`
to find the 896×696 GL child. Run `xwd -id "$child" -silent -out /dev/null`.
Save a monitor screenshot as `maze-readback.png`. Cover the board with
`xmessage -geometry 180x80+300+265 'Overlap test'`, capture
`maze-covered.png`, close the dialog and capture `maze-uncovered.png`.
Keep the pointer still during these three captures. Move the window by
its 4Dwm title bar and capture `maze-moved.png` with the pointer still
on the title bar. Use the original and new absolute positions of the
900×700 window reported by `xwininfo`.

```sh
python3 lab/newport-glx/check-scanout.py "$captures" --maze-restore 32 32 182 132
```

The checker compares all 896×696 pixels at RGB444 precision. A title
drag can remove the red and white pointer from the board. The moved
comparison allows just those pointer colors inside one 16×16 box.

The optional host sampler measures visible changes independently of
the guest's swap count. Use the same private Xvfb display as IRIS, with
no window manager, a scale of one and the 16-pixel status bar enabled.
The sampler selects the emulator by its host PID. It hashes a vertical
strip left of the simulated pointer and retains only timestamps, hashes
and color counts. It sends no requests to guest Xorg.

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -pedantic lab/newport-glx/observe-window.c -lX11 -o "$work/observe-window"
"$work/observe-window" "$iris_pid" 32 32 37 > "$work/maze.seen"
python3 lab/newport-glx/check-scanout.py "$work/maze.seen" --observer
```

Replace `32 32` with the absolute guest window origin. Start on a
stationary, fully visible board and trigger the drag from a second shell
as soon as the log has a header. The input helper waits three seconds
before moving. The checker counts each new image only after two consecutive
polls agree, over a fixed 30 seconds starting with the first change. It
reports the sampling gaps. A short-lived frame can fall between polls.
Keep this run separate from the unobserved timing runs.

## Profile a full-size desktop drag

On the workstation, cross-build the optional Xorg sampler for a disposable sgimips guest. Place the resulting library in a mode-0700 directory owned by root on the guest.

```sh
"$tooldir/bin/mipseb--netbsd-gcc" --sysroot="$sysroot" -O2 -Wall -Wextra -Werror \
    -shared -fPIC lab/newport-glx/sample-xorg.c -o "$work/sample.so"
```

For one xdm session, add the following exports before the final Xorg invocation in the test image’s Newport server wrapper. Start with a new PC filename. The sampler records one big-endian 32-bit instruction address per delivered 10 ms process CPU timer signal. The sampled PC belongs to Xorg. The SGI client has separate CPU accounting.

```sh
export XIRI_NEWPORT_TIMING=1
export LD_PRELOAD=/root/mazeprof/sample.so
export XIRI_MAZE_PC_FILE=/root/mazeprof/server.pcs
```

Log in through xdm, open Inventor Maze, and use an X-authorized root shell with the same display. Record the server map after the board appears and retain the unstripped modules from the exact build. Run one drag with the Xorg log as its trace, then a second drag with the sample file as its trace. The byte offsets from each drag refer to that file alone.

```sh
cd /root/mazeprof
xp=$(ps -axww -o pid,args | awk '$2=="/usr/X11R7/bin/Xorg" { print $1; exit }')
if ! pmap -l "$xp" > server.maps || ! grep -q gallium_dri server.maps; then
    cat "/proc/$xp/maps" > server.maps
fi
win=$(xwininfo -root -tree | awk '/"Inventor Maze".*900x700/ { print $1; exit }')
tool=/usr/local/lib/xiri-newport-glx/glx-timing
"$tool" "$win" 900 /var/log/Xorg.0.log --input-only > timed.drag
ps -axww -o pid,utime,stime,time,comm > sampled.before
"$tool" "$win" 900 /root/mazeprof/server.pcs --input-only > sampled.drag
ps -axww -o pid,utime,stime,time,comm > sampled.after
```

For Mesa function names, build the matching driver with `MKSTRIPSYM=no OBJCOPYLIBFLAGS=-X` in the builder environment to retain local symbols. Use the same binary on the guest and for symbol lookup when preparing a new test build.

Copy the samples, map, drag reports, and corresponding Xorg log to the workstation. Compare the same PIDs across the two process lists. Their deltas include the timing helper’s three-second setup pause. Symbol percentages use all Xorg samples strictly within the second drag’s byte range. Remove the diagnostic exports and restart xdm before measuring normal performance.

```sh
python3 lab/newport-glx/report-swaps.py Xorg.0.log --drag-log timed.drag
python3 lab/newport-glx/report-profile.py server.pcs server.maps sampled.drag \
    --object gallium_dri.so.0=direct.so --object newport_drv.so=modules/drivers/newport_drv.so \
    --object libglx.so=modules/extensions/libglx.so
```
