# Newport double-buffer experiment

This lab exercises indirect GLX on a disposable 24-bit Indy. In `postdepth` mode Mesa records horizontal runs of fragments that pass its depth test. Xorg verifies their colors against the software back buffer, then sends clipped shading commands to Newport REX3. A second X client covers part of the window during the swap. Each display stage lasts three seconds for monitor capture. The earlier `probe` mode derives its commands from the finished image. [Triangle and Maze results](../../docs/results/2026-12-13-newport-postdepth.md) · [Earlier swap experiment and screenshot](../../docs/results/2026-12-13-newport-glx-swap.md)

The probe accepts a single 256×96 test drawable on the qualified 1280×1024 Newport configuration. The Xorg GC supplies its visible region. The GLX provider supplies its color masks. Other drawables use the installed server's ordinary presentation path. Keep these modules in a private test directory. Both modules load inside the X server, which owns the device registers.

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
