# Newport double-buffer experiment

This lab exercises the Xorg GLX swap path and the Newport Xorg driver on a disposable 24-bit Indy. The client draws into an indirect GLX back buffer. A second X connection places an opaque window over it. On one swap, the driver converts the visible Mesa pixels into horizontal runs with a constant RGB increment, sends those runs to REX3 and selects each physical RGB444 buffer for display. It holds each stage for three seconds so the emulator monitor can capture it. [Results and screenshot](../../docs/results/2026-12-13-newport-glx-swap.md)

The probe accepts a single 256×96 test drawable on the qualified 1280×1024 Newport configuration. The Xorg GC supplies its visible region. The GLX provider supplies its color masks. Other drawables use the installed server's ordinary presentation path. Keep these modules in a private test directory. Both modules load inside the X server, which owns the device registers.

## Build on the workstation

Use the NetBSD fork with its sgimips GLX dispatch changes, the NetBSD 11.0 xsrc release tree, a matching sgimips sysroot with the X11 development sets, and the project's mipseb cross tools. The builder checks the two xsrc files it patches, verifies the prepared DDX against the existing text/texture driver manifest, and writes to a new output directory.

```sh
python3 lab/newport-text/prepare-source.py "$work/newport-src" --cache "$original_newport_sources"
lab/newport-glx/build.sh ../NetBSD-xiri "$xsrc" "$work/newport-src" "$sysroot" "$tooldir" "$work/swap-test"
cc -std=c99 -Wall -Wextra -Werror -pedantic lab/newport-glx/check-table.c -o "$work/check-table"
"$work/check-table"
```

The cache argument is optional. The stock NetBSD Xorg executable exports a built-in swrast provider. The lab GLX module registers a separately named provider when started with `XIRI_NEWPORT_SWAP_PROBE=1`. Rebuilding and loading a module that retains only the stock provider name still dispatches swaps into the executable's built-in provider on these images.

## Check the displayed pixels

Copy the built directory onto a disposable Indy, to a directory owned by root with mode 0700. From a root serial login, stop xdm with `/etc/rc.d/xdm stop`. Run each mode on a fresh X server from the serial terminal. The runner sets up X authentication, leaves a private log under `/var/tmp/newport-glx.*` and exits after the test window closes.

First start the following watcher on the workstation. Supply the guest's IRIS serial log and local monitor TCP port. It prints `Ready` before the guest test starts.

```sh
python3 lab/newport-glx/capture-scanout.py stock "$serial_log" "$monitor_port" "$work/stock"
```

In the guest run `./run-probe.sh stock`. Repeat with `probe` as the mode in both commands, giving the host watcher `"$work/probe"` as its output directory. Then run the pixel comparison on the host with Pillow installed.

```sh
python3 lab/newport-glx/check-scanout.py "$work/probe" "$work/stock"
```

The comparison checks the full scanout in each phase, including the occluder, the depth-tested patch and pixels outside the GL window. It also compares ordinary presentation after the probe with the stock control. The client separately checks its GL back buffer and X11 window readback. To return to the desktop on the disposable machine, run `/etc/rc.d/xdm start`.
