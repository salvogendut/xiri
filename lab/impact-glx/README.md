# Octane IMPACT and indirect GLX

This lab pairs a native IP30 kernel with private copies of wsfb, GLX and
Mesa. IRIX clients still use their original OpenGL libraries. Xorg runs
the server side of indirect GLX. The renderer submits eligible triangles
through the emulated Octane's HQ4 interface. This is specific to the
single-CPU IRIS Octane and its Solid and High IMPACT models.

[Results, test disks and limitations](../../docs/results/2026-12-18-octane-glx.md)
 · [Triangle and depth diagnostic](../../docs/results/2026-12-18-octane-geometry.md)

## Build

Start in the Xiri checkout. Use a new private work directory. Set
`NETBSD` to the matching NetBSD fork, `XSRC` to the NetBSD 11.0
`xsrc` root with `external/mit`, `SDK` to the extracted sgimips
`base`, `comp`, `xbase`, `xcomp` and `xserver` sets, and
`MIPSEB` and `MIPS64EB` to the corresponding NetBSD tools directories.
The kernel and Xorg modules use different ABIs.
Set `XORG_FIX` to the [sgimips software loader update CD](../../docs/results/2026-12-13-inventor-maze.md#updating-xorg-on-a-rev04-indy)
used for the Indy installer. The same NetBSD X server and GLX pair run
on Octane. The old server crashes on Maze readback if IMPACT is turned
off. The CD contains only the native server, GLX library and checksums.

```sh
umask 077
work=$(mktemp -d "$PWD/.work/impact.XXXXXXXX")
lab="$PWD/lab/ip30-impact"
sh lab/ip28-kernel/build.sh "$NETBSD" "$MIPS64EB" "$work/kernel" \
    "$NETBSD/sys/arch/sgimips/conf/XIRI_IP30_DESKTOP"
sh lab/ip28-kernel/build-module.sh "$NETBSD" "$MIPS64EB" "$work/kernel"
mkdir "$work/tftp"
cp "$work/kernel/kernel/netbsd" "$work/tftp/netbsd"
sh lab/impact-glx/build.sh "$NETBSD" "$XSRC" "$SDK" "$MIPSEB" "$work/glx"
sh lab/impact-glx/add-xorg.sh "$XORG_FIX" "$work/glx"
cc -O2 lab/newport-glx/observe-window.c -o "$work/observe" -lX11
```

The builder checks the wsfb and GLX source inputs, reuses the existing
softpipe setup and span patches, and adds the IMPACT patches to a temporary
source tree. Keep the three modules together. The probe clients under
`checks/` are native NetBSD executables. The helper adds the
matching base Xorg and GLX loader. Both host and guest check this pair
against known hashes before installing the privileged executable. The
default Mesa driver and wsfb module remain on disk for software mode.

Use the IRIS revision linked in the results. Build both binaries from that
checkout with `cargo +nightly build --locked --release --features
jitv2,rex-jit,gr4-jit --bin iris --bin iris-ci`. Set `IRIS_BIN` to the
directory containing both. The GR4 raster JIT speeds up the emulated
board. The launcher selects two host raster threads, one for even and
one for odd scanlines. The guest still has one R10000. Use
`IRIS_MGRAS_ENGINES=1 ./run-iris.sh` to compare with the default
single-thread renderer on these boards. IRIS emulates the board without
exposing the host GL API to guest programs.

## Check a disposable overlay

Set `SERIAL_FW` to a private directory containing the Octane `flash.bin`
and `nvram.bin` saved with PROM `console=d`. Set `BOARD` to `solidimpact`
for the 6.5.22 reference or `highimpact` for 6.5.30. Set `PARENT` to the
corresponding [HQ4 DMA desktop directory](../../docs/results/2026-12-18-octane-uploads.md).
Use a new work directory or unique output names for each run. The harness
copies the disk and firmware and uses an ephemeral write overlay.

```sh
export IRIS_NO_IDLE=1 IRIS_MGRAS_ENGINES=2
python3 "$lab/check.py" --xorg --present --check-frame --impact-glx "$work/glx" \
    --netbsd "$NETBSD" --board "$BOARD" --kernel "$work/tftp/netbsd" \
    --firmware "$SERIAL_FW" --emulator "$IRIS_BIN" \
    --disk "$PARENT/netbsd-xiri.chd" --output "$work/native-check"
```

This tests the MIPS delay slot, negative ioctl cases, the genfb mapping,
whole-screen flips, a stock Mesa comparison, eight window states and
moving gears. It then runs the ordinary Xorg input test and returns to
the framed console. For a separate 2D regression, substitute
`--uploads dma` for `--present --impact-glx "$work/glx"`.

For a visible rate as well as a motion test, add
`--gears-observer "$work/observe"` to the GLX check. Run it on a private
X display as in the login check below. The host samples the 300×300 gears
window, checks for all three colours and counts changes that persist for
two polls over eight seconds. Keep the emulator at 1:1 scale.

## Make a private test disk

Use an already qualified reference with its `qualification.json` beside
the base CHD. The workflow below upgrades a private regression disk.
The [XiriBSD installer](../../docs/XIRI-INSTALLATION.md) still targets
Indy. The private overlay and its owner-supplied software stay local.

Set `RELEASE` to `6.5.22` or `6.5.30`, `LOADER` to the matching
`ip30boot` and `VENDOR` to the root containing the owner's demo files
listed in [maze.json](maze.json). Use that release's own installed
[Inventor demo](../../docs/results/2026-12-13-inventor-maze.md) and font
library. The packaging step checks each digest and keeps the existing
desktop copies of Motif and the SGI widget library. Omit `--inventor`
for a driver-only install and omit `--maze-observer` for that login test.

```sh
python3 "$lab/disk.py" install --board "$BOARD" --emulator "$IRIS_BIN" \
    --firmware "$SERIAL_FW" --kernel "$work/tftp/netbsd" \
    --module "$work/kernel/module/compat_irix_o32.kmod" --loader "$LOADER" \
    --disk "$PARENT/netbsd-xiri.chd" --impact-glx "$work/glx" --inventor "$VENDOR" \
    --output "$work/install"
python3 "$lab/package-disk.py" "$work/install" "$work/desktop" --release "$RELEASE"
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' \
    python3 "$lab/disk.py" qualify --board "$BOARD" --emulator "$IRIS_BIN" \
    --firmware "$work/desktop" --kernel "$work/tftp/netbsd" \
    --module "$work/kernel/module/compat_irix_o32.kmod" --loader "$LOADER" \
    --disk "$work/desktop/netbsd-xiri.chd" --frame-netbsd "$NETBSD" \
    --maze-observer "$work/observe" --measure-redraw --output "$work/login"
python3 lab/newport-glx/check-scanout.py --observer "$work/login/observed"
```

The xdm check uses a private, unscaled X display without a host window
manager. For the published timings we used `LIBGL_ALWAYS_SOFTWARE=1`
and `LP_NUM_THREADS=2` on the host. Unset `WAYLAND_DISPLAY` and
`WAYLAND_SOCKET` for X11 when running under Wayland.
The observer checks the colour and continuity of a strip away from the
pointer. It counts only changes seen on consecutive polls during 30 seconds
of movement. Report the visible rate independently of the GE counters.
Run timing comparisons one at a time.

Repeat `disk.py qualify` with `--maze-software` and a fresh output directory
to compare the same disk with the stock Xorg modules. This switches the
private overlay to software at the greeter and requires both GE counters
to stay at zero. The normal check requires hardware submissions.

## Exercise Icon Catalog and the rest of the desktop

```sh
python3 "$lab/check_io.py" --bundle "$work/desktop" --emulator "$IRIS_BIN" \
    --size-mib 32 --require-dma --output "$work/io"
```

This uses three cold boots with a separate write overlay. On a disk
with the Inventor files it double-clicks **Demos → maze**, waits for the
gold board and drags it with the emulated PS/2 mouse. The test requires
visible motion away from the mouse and an increase in `hq4fb0 GE triangles`.
It also exercises Clock, CD-ROM, Qix, menu shutdown, the serial port, disk
persistence, RTC, Ethernet, 4Dwm and ctwm. Keep the resulting `result.json`
as the disk's `qualification.json` only after all three boots pass.

## Rendering and fallback

* [impact-mesa.h](impact-mesa.h) records complete opaque, depth-tested
  triangle frames after softpipe vertex setup. Only private 32-bit
  colour and Z32 attachments with a full clear and simple colour shader
  qualify. The batch limit is 8,192 triangles.
* Mesa keeps the original edge and interpolation data until both buffers
  are cleared. A read, partial update, texture operation or declined swap
  can resolve the deferred pixels using software. Mesa can reuse an
  unchanged frame for a repeated swap.
* [The GLX loader](impact-xorg.patch) supplies a private extension to
  [the matching driver](impact-mesa.patch). The [wsfb callback](impact-present.c)
  requires the active screen, a complete window clip and a direct genfb
  mapping. It uses X damage handling for the software cursor. Covered or
  redirected windows use ordinary Xorg clipping.
* NetBSD validates the window and vertex data, manages depth strips,
  restores the desktop outside the window, copies the result to genfb
  and switches the visible page. No GLX client can program DMA or map
  registers through this interface.

The [xdm wrapper](xorg-impact) selects the private modules. To return to
stock rendering, create `/etc/xiri/disable-impact-glx` as root and restart
xdm after logging out. Remove the flag and restart xdm to enable IMPACT
again. The pre-install `Xservers` and `xorg.conf` are preserved with
`.before-impact` suffixes.
