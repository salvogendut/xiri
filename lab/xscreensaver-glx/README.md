# XScreenSaver on NetBSD/sgimips

Ten standalone GLX clients from [XScreenSaver 6.17](https://www.jwz.org/xscreensaver/)
exercise Xorg with native big-endian NetBSD applications on the 4Dwm desktop.
These tests can separate renderer problems from IRIX client compatibility.
The screen saver selected in the SGI Desktop control panel, xdm, authentication
and the idle timer are unaffected by the manual launcher.

[Emulator results and screenshots](../../docs/results/2026-12-21-xscreensaver.md)
 · [Octane GLX](../impact-glx/README.md)
 · [Indy GLX](../newport-glx/README.md)

## Build a local test CD

Start in the Xiri checkout on Linux. Use the same `SDK` and `MIPSEB`
as the [Octane lab](../impact-glx/README.md#build). The SDK contains
the extracted sgimips NetBSD 11.0 `base`, `comp`, `xbase`, `xcomp` and
`xserver` sets. The tools directory has `bin/mipseb--netbsd-gcc`.
The build uses Git, GNU make, GNU tar, gzip, sha256sum, pkg-config,
Perl with XML::Parser, gettext and genisoimage. Use a fresh output directory.

```sh
src=$PWD/.work/xscreensaver-src
media=$PWD/.work/xscreensaver-cd
mkdir -p "$src"
curl -fL https://www.jwz.org/xscreensaver/xscreensaver-6.17.tar.gz \
  -o "$src/xscreensaver-6.17.tar.gz"
curl -fL https://codeload.github.com/pnggroup/libpng/tar.gz/refs/tags/v1.6.59 \
  -o "$src/libpng-1.6.59.tar.gz"
sh lab/xscreensaver-glx/build.sh "$src" "$SDK" "$MIPSEB" "$media"
(cd "$media" && sha256sum -c SHA256)
```

The builder checks [both archive hashes](sources.sha256), builds libpng
statically against the target's zlib and checks the ELF byte order, GL
dependency and X11 runpath for each program. The ten clients use GLX
and the standard `/usr/X11R7` libraries. Translation catalogs, the
daemon, locking, authentication, privileged programs and control panels
are outside this build. Upstream configure can report warnings and return
1 for those omitted targets. The builder checks that the required features
and makefiles were actually produced. Details are in `configure.log`.

A [local change](rgba.patch) in the temporary tree sets the libpng
XImage byte order. The loader packs an integer as `0xAABBGGRR`.
The GL clients need consecutive R, G, B, A bytes at increasing
addresses. Reinitializing the Xlib pixel accessors after setting
`LSBFirst` keeps `XGetPixel` and `XPutPixel` consistent with these bytes
on big-endian MIPS. This also keeps GLMatrix's green-to-alpha conversion
working. The archives in `source/` on the test CD remain untouched.

## Try it

Use a disposable overlay on a GLX-capable XiriBSD system. Older disks with
the stock NetBSD 11.0/sgimips Xorg can lose the entire X session on the
first GL call. Check the [tested combinations](../../docs/results/2026-12-21-xscreensaver.md)
before launching.

```sh
iso="$media/xscreensaver-6.17-sgimips.iso"
"$bundle/run-iris.sh" --device "optical:cdrom@scsi1/t6,path=$iso"
```

Here `bundle` is one of the [private Octane directories](../../docs/results/2026-12-20-octane-raster.md#try-it).
On the 6.5.22 Octane add `--device impact@slot_a,model=high` to try
the same CD with texture RAM. For other SGIs insert the ISO into the
configured CD drive. In winterm, as the normal desktop user, run

```sh
sh /CDROM/run gears
```

Replace `gears` with `pipes`, `morph3d`, `superquadrics`, `rubik`,
`cage`, `stairs`, `moebius`, `hypertorus` or `glmatrix`. Close the
window before launching the next program. Pipes may take several seconds
to build display lists before drawing anything. The launcher forces
indirect rendering for this client, uses a 320×320 window and leaves the
frame-rate overlay off. For a smaller window try `sh /CDROM/run gears
-geometry 200x200`. The output directory also contains `clients.tgz`
for use without an optical drive. Extract it into an empty directory on
the target and run `sh ./run gears` there.

On Octane run `vmstat -ev | grep 'hq4fb0 GE'` before and during the
animation. Changes in **GE frames** and **GE triangles** show that the
board accepted work. **GE textured** distinguishes textured triangles.
XAA or DMA uploads can display software-rendered pixels too.

## Repeat the Octane check

Use Python 3, Pillow, Xvfb with xauth and the Xlib development files.
Set `emulator` to the directory containing the recorded `iris` and
`iris-ci` binaries. Use the lab's unmodified installation bundle.
Run a single guest for comparisons.

```sh
cc -O2 lab/newport-glx/observe-window.c -o "$media/observe" -lX11
IRIS_IDLE=0 IRIS_MGRAS_ENGINES=2 LIBGL_ALWAYS_SOFTWARE=1 \
  xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' \
  python3 lab/xscreensaver-glx/check.py --emulator "$emulator" \
  --bundle "$bundle" --media "$media" --observer "$media/observe" \
  --output "$media/run-1" --require-ge
```

With `--require-ge`, Gears, Pipes, Morph3D, Superquadrics and Rubik must
submit geometry. High IMPACT must also draw textured triangles in Stairs.
Omit that flag to require visible changes alone and record the counters.
Select `--board high` or `--board solid` to override the board. To check a
subset, add `--demos gears stairs`. The checker boots a private copy,
logs the test user into 4Dwm, checks the mounted files and records
screenshots, sampled window hashes and board counters. It closes each
client, halts the guest and verifies the original disk and firmware.
`result.json` reports visible changes and board submissions separately.
Those counters have slightly different time boundaries. Visible changes
can include partial redraws. The observer never sends a GLX request to the
guest. Keep the output private because it contains a copy of the test disk.

## Compare the same scene on High IMPACT and stock Mesa

Gears randomises the number and shape of its gears. A normal cold start
can therefore change the amount of work. For a comparison, build a second
disc with the optional [fixed seed](fixed-scenes.patch). Both
`xlockmore_setup` and the main window loop initialise the generator.
The second call adds to its existing state. The patch passes 617 to
both calls. The ordinary build still chooses a new seed at each launch.

Use a qualified **Octane** bundle with the private IMPACT overlay and
its matching Xorg fallback. Run these checks one at a time on the same
host. Use the same `emulator`, `bundle`, `SDK`, `MIPSEB`, `src` and
`media` variables as above. The paired test uses the same clients, window
size and board in both boots. `--no-delay` passes `-delay 0` to remove
the usual rest between draws.

```sh
fixed=$PWD/.work/xscreensaver-fixed
sh lab/xscreensaver-glx/build.sh --fixed-scenes "$src" "$SDK" "$MIPSEB" "$fixed"
for renderer in stock require-ge
do
  IRIS_IDLE=0 IRIS_MGRAS_ENGINES=2 LIBGL_ALWAYS_SOFTWARE=1 \
    xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' \
    python3 lab/xscreensaver-glx/check.py --emulator "$emulator" \
      --bundle "$bundle" --media "$fixed" --observer "$media/observe" \
      --board high --seconds 14 --no-delay --"$renderer" \
      --output "$fixed/$renderer" --demos gears stairs morph3d || break
done
```

`--stock` selects the documented software fallback on the disposable
overlay and verifies the Xorg module paths. It rejects any geometry
engine work during the sample. `--require-ge` requires the board paths
described above. The fixed seed controls starting geometry. The sample
begins after a window has drawn, so the first sampled image and animation
phase may still differ. Compare the number of visible changes over the
same interval and keep the counters as an independent check.
