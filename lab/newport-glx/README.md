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

## Perspective and the original SGI board

For the perspective-gradient control, capture `perspective-stock` with the original Mesa and `perspective` with the lab Mesa. Run `check-scanout.py --perspective "$work/perspective" "$work/perspective-stock"`. The right edge of the geometry has four times the clip-space W of the left edge. The client and the host independently calculate the expected colors.

On a prepared Indy with SGI Inventor Maze installed, stop xdm and install the matching lab Mesa as above. Start the workstation watcher with mode `board` and a fresh output directory. In the guest run `./run-probe.sh board`. The runner starts an authenticated X server, runs the SGI executable as `xiritest`, hides the cursor for the pixel comparison and moves the board. Xorg submits the first complete frame that it audits only if it matches Mesa and all batches were recorded. It then restores ordinary presentation. The pauses during this run allow monitor captures.

Use the Xorg log path printed by the runner, or its captured serial output from that single run, to check all four phases. Each visible clip box in physical buffer B must match the checksum from Mesa's RGB444 reference.

```sh
python3 lab/newport-glx/check-scanout.py "$work/board" --board-log "$work/board-Xorg.log"
```

## Moving gears

From winterm in an ordinary desktop session run `LIBGL_ALWAYS_INDIRECT=1 /usr/X11R7/bin/glxgears -info` to exercise the same GLX route as the SGI client. The following diagnostic modes use a disposable Indy's root serial session with xdm stopped, as above.

1. With the guest's original Mesa installed, run `./run-probe.sh gears-stock` for five frame-rate reports. Discard the first report, which includes queued requests.
2. Install the matching lab Mesa and run `./run-probe.sh gears`. It checks the first twelve frames against the software buffer, then finishes the timing run.
3. On the workstation start `python3 lab/newport-glx/capture-scanout.py gears-capture "$serial_log" "$monitor_port" "$work/gears"`. When it reports ready, run `./run-probe.sh gears-capture` in the guest. The driver holds each of eight gear positions for two seconds while the monitor captures the display.
4. On the workstation run `python3 lab/newport-glx/check-scanout.py "$work/gears" --gears-log "$work/gears-Xorg.log"`, using the Xorg or serial log from that capture. The checker verifies each visible window against Mesa's RGB444 reference and compares the surrounding screen across all frames.

Restore the original Mesa before restarting xdm. [Paired results and animations](../../docs/results/2026-12-13-newport-glxgears.md)
