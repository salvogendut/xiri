#!/bin/sh
# Build the two modules and client for a disposable NetBSD/sgimips X server.
set -eu
[ "$#" -eq 6 ] || { echo "usage: $0 NETBSD_SRC XSRC NEWPORT_SRC DESTDIR TOOLDIR NEW_OUTPUT" >&2; exit 2; }
directory() { (cd "$1" && pwd -P); }
lab=$(directory "$(dirname "$0")")
NETBSDSRCDIR=$(directory "$1")
xsrc=$(directory "$2")
ddx=$(directory "$3")
sdk=$(directory "$4")
TOOLDIR=$(directory "$5")
python3 - "$lab/../newport-text/build.json" "$ddx" <<'PY'
import hashlib, json, sys
from pathlib import Path
for name, expected in json.loads(Path(sys.argv[1]).read_text())['prepared_files_sha256'].items():
    if hashlib.sha256((Path(sys.argv[2]) / name).read_bytes()).hexdigest() != expected:
        raise SystemExit('Incorrect Newport driver input: ' + name)
PY
mkdir "$6"
out=$(directory "$6")
tmp=$(mktemp -d "$out/build.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/xsrc/external/mit" "$tmp/glx" "$tmp/ddx"
cp -R "$ddx" "$tmp/newport"
ddx="$tmp/newport"
(cd "$ddx" && GIT_CEILING_DIRECTORIES="$tmp" git apply "$lab/continuous-ddx.patch")
stage="$tmp/xsrc/external/mit"
cp -R "$xsrc/external/mit/xorg-server.old" "$stage/"
cp "$lab/postdepth.h" "$lab/postdepth-dri.h" "$stage/xorg-server.old/dist/glx/"
ln -s "$xsrc/external/mit/MesaLib.old" "$stage/MesaLib.old"
(
    cd "$stage/xorg-server.old/dist"
    sha256sum -c "$lab/glx-inputs.sha256"
    GIT_CEILING_DIRECTORIES="$stage/xorg-server.old" git apply -p5 "$lab/../native-iso/swrast-loader.patch"
    GIT_CEILING_DIRECTORIES="$stage/xorg-server.old" git apply "$lab/swap-probe.patch"
    GIT_CEILING_DIRECTORIES="$stage/xorg-server.old" git apply "$lab/native-color-glx.patch"
    GIT_CEILING_DIRECTORIES="$stage/xorg-server.old" git apply "$lab/row-glx.patch"
)
export NETBSDSRCDIR TOOLDIR MAKEOBJDIR="$tmp/glx" MAKE_OBJDIR_CHECK_WRITABLE=no
export MACHINE=sgimips MACHINE_ARCH=mipseb MAKEWRAPPERMACHINE=sgimips
export MKUNPRIVED=yes HOST_SH=/bin/sh
"$TOOLDIR/bin/nbmake" -m "$NETBSDSRCDIR/share/mk" \
    -C "$NETBSDSRCDIR/external/mit/xorg/server/xorg-server.old/hw/xfree86/dixmods/glx" \
    -j "${JOBS:-6}" X11SRCDIR="$tmp/xsrc" DESTDIR="$sdk" MKX11=yes MKDEBUG=no \
    MKPROFILE=no MKPICLIB=no MKLINT=no DPADD= libglx.so.0
cc="$TOOLDIR/bin/mipseb--netbsd-gcc"
inc="$sdk/usr/X11R7/include"
for name in newport_accel newport_cmap newport_cursor newport_driver newport_regs newport_shadow newport-swap-probe newport-present; do
    src="$ddx/$name.c"
    case "$name" in newport-swap-probe|newport-present) src="$lab/$name.c";; esac
    "$cc" --sysroot="$sdk" -std=gnu99 -O2 -fPIC -D_NETBSD_SOURCE -DHAVE_CONFIG_H \
        -I"$ddx" -I"$inc/xorg" -I"$inc" -I"$inc/pixman-1" -c "$src" -o "$tmp/ddx/$name.o"
done
"$cc" --sysroot="$sdk" -shared -Wl,-soname,newport_drv.so -o "$tmp/newport_drv.so" "$tmp"/ddx/*.o
"$cc" --sysroot="$sdk" -std=c99 -O2 -Wall -Wextra -Werror -I"$inc" -L"$sdk/usr/X11R7/lib" \
    -Wl,-rpath-link,"$sdk/usr/X11R7/lib" -Wl,-rpath,/usr/X11R7/lib "$lab/swap-card.c" \
    -lGL -lX11 -o "$tmp/swap-card"
"$cc" --sysroot="$sdk" -std=c99 -D_NETBSD_SOURCE -O2 -I"$inc" -L"$sdk/usr/X11R7/lib" \
    -Wl,-rpath-link,"$sdk/usr/X11R7/lib" -Wl,-rpath,/usr/X11R7/lib \
    "$lab/../newport-xaa/glx-timing.c" -lGL -lX11 -lXtst -o "$out/glx-timing"
for client in window-cycle glx-rows glx-color glx-depth32 glx-mixed; do
    src="$lab/../newport-xaa/$client.c"
    case "$client" in window-cycle|glx-rows) src="$lab/$client.c";; esac
    "$cc" --sysroot="$sdk" -std=c99 -D_NETBSD_SOURCE -O2 -Wall -Wextra -Werror \
        -I"$inc" -L"$sdk/usr/X11R7/lib" -Wl,-rpath-link,"$sdk/usr/X11R7/lib" \
        -Wl,-rpath,/usr/X11R7/lib "$src" -lGL -lX11 -lm -o "$out/$client"
done
cp "$lab/run-continuous.sh" "$out/"
mkdir -p "$out/modules/drivers" "$out/modules/extensions"
cp "$tmp/glx/libglx.so.0" "$out/modules/extensions/libglx.so"
cp "$tmp/newport_drv.so" "$out/modules/drivers/"
cp "$tmp/swap-card" "$lab/run-probe.sh" "$out/"
