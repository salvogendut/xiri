#!/bin/sh
# Build all three modules against the same NetBSD/sgimips headers and DRI ABI.
set -eu
[ "$#" -eq 5 ] || {
    echo "usage: $0 NETBSD_SRC XSRC DESTDIR TOOLDIR NEW_OUTPUT" >&2
    exit 2
}
directory() { (cd "$1" && pwd -P); }
lab=$(directory "$(dirname "$0")")
netbsd=$(directory "$1")
xsrc=$(directory "$2")
sdk=$(directory "$3")
tools=$(directory "$4")
dev="$netbsd/sys/arch/sgimips/dev"
ws="$xsrc/external/mit/xf86-video-wsfb"
server="$xsrc/external/mit/xorg-server.old"
if ! grep -Eq '^#define[[:space:]]+HQ4IO_CAPS[[:space:]]' "$dev/hq4io.h" ||
   ! grep -Eq '^#define[[:space:]]+HQ4_LIST_VERSION[[:space:]]+5$' "$dev/hq4io.h" ||
   ! grep -Eq '^#define[[:space:]]+HQ4IO_STRIPS[[:space:]]' "$dev/hq4io.h" ||
   ! grep -Eq '^#define[[:space:]]+HQ4_STRIP_VERSION[[:space:]]+6$' "$dev/hq4io.h"; then
    echo "Build with NetBSD-xiri headers for HQ4 v5 lists and v6 strips." >&2
    exit 1
fi
(cd "$ws" && sha256sum -c "$lab/wsfb-inputs.sha256")
(cd "$server/dist" && sha256sum -c "$lab/../newport-glx/glx-inputs.sha256")
(cd "$server/dist" && sha256sum -c "$lab/glx-inputs.sha256")
mkdir "$5"
out=$(directory "$5")
tmp=$(mktemp -d "$out/build.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
stage="$tmp/xsrc/external/mit"
mkdir -p "$stage" "$tmp/glx" "$tmp/ddx"
cp -R --reflink=auto "$server" "$stage/"
ln -s "$xsrc/external/mit/MesaLib.old" "$stage/MesaLib.old"
cp "$lab/impact-loader.h" "$lab/impact-dispatch.h" "$lab/impact-run.h" \
    "$dev/hq4io.h" "$stage/xorg-server.old/dist/glx/"
(
    cd "$stage/xorg-server.old/dist"
    export GIT_CEILING_DIRECTORIES="$stage/xorg-server.old"
    git apply -p5 "$lab/../native-iso/swrast-loader.patch"
    git apply "$lab/impact-xorg.patch"
)
sh "$lab/../newport-xaa/build-softpipe.sh" --impact \
    "$netbsd" "$xsrc" "$sdk" "$tools" "$tmp/mesa"
export NETBSDSRCDIR="$netbsd" TOOLDIR="$tools" MAKEOBJDIR="$tmp/glx"
export MACHINE=sgimips MACHINE_ARCH=mipseb MAKEWRAPPERMACHINE=sgimips
export MKUNPRIVED=yes MAKE_OBJDIR_CHECK_WRITABLE=no HOST_SH=/bin/sh
# NetBSD's Xorg also exports the GLX extension and dispatch tables. Keep
# the private module's entry points, tables and context state together.
# Render payloads need only four-byte alignment. The R10000 can load
# matrices with ldc1, so enable Xorg's native and swapped double fixups.
CPPFLAGS="-D__GLX_ALIGN64" "$TOOLDIR/bin/nbmake" -m "$NETBSDSRCDIR/share/mk" \
    -C "$NETBSDSRCDIR/external/mit/xorg/server/xorg-server.old/hw/xfree86/dixmods/glx" \
    -j "${JOBS:-6}" X11SRCDIR="$tmp/xsrc" DESTDIR="$sdk" MKX11=yes MKDEBUG=no \
    MKPROFILE=no MKPICLIB=no MKLINT=no DPADD= LDADD.libglx=-ljemalloc LDFLAGS.libglx=-Wl,-Bsymbolic \
    COPTS.glxcmds.c="-Werror=implicit-function-declaration -O3 -march=r10000 -mtune=r10000 -mno-madd4 -mabi=32 -ffp-contract=off" \
    libglx.so.0
"$TOOLDIR/bin/mipseb--netbsd-readelf" -d "$tmp/glx/libglx.so.0" | grep -q SYMBOLIC
cc="$TOOLDIR/bin/mipseb--netbsd-gcc"
inc="$sdk/usr/X11R7/include"
ddx="$ws/dist/src"
cp "$ddx/wsfb_driver.c" "$ddx/wsfb_cursor.c" "$tmp/ddx/"
(cd "$tmp/ddx" && GIT_CEILING_DIRECTORIES="$tmp" git apply "$lab/impact-wsfb.patch")
for name in wsfb_driver wsfb_cursor impact-present; do
    src="$tmp/ddx/$name.c"
    if [ "$name" = impact-present ]; then src="$lab/$name.c"; fi
    "$cc" --sysroot="$sdk" -std=gnu99 -O2 -fPIC -D_NETBSD_SOURCE -DHAVE_CONFIG_H \
        -include xorg-server.h -I"$ddx" -I"$dev" -I"$ws/include" -I"$inc/xorg" \
        -I"$inc" -I"$inc/pixman-1" -c "$src" -o "$tmp/ddx/$name.o"
done
"$cc" --sysroot="$sdk" -shared -Wl,-soname,wsfb_drv.so \
    -o "$tmp/wsfb_drv.so" "$tmp"/ddx/*.o
mkdir -p "$out/modules/dri" "$out/modules/drivers" "$out/modules/extensions"
cp "$tmp/wsfb_drv.so" "$out/modules/drivers/"
cp "$tmp/mesa/gallium_dri.so.0" "$out/modules/dri/swrast_dri.so"
cp "$tmp/glx/libglx.so.0" "$out/modules/extensions/libglx.so"
# The native probes use the same release headers as the modules.
mkdir "$out/checks"
"$cc" --sysroot="$sdk" -std=c99 -D_NETBSD_SOURCE -O2 -Wall -I"$inc" \
    -L"$sdk/usr/X11R7/lib" -Wl,-rpath-link,"$sdk/usr/X11R7/lib" \
    -Wl,-rpath,/usr/X11R7/lib "$lab/launch-demo.c" -lX11 -o "$out/checks/launch-demo"
for name in glx-timing glx-color glx-depth32 glx-mixed glx-rows glx-materials glx-packed window-cycle gamma-ramp; do
    case "$name" in
        glx-materials|glx-packed|gamma-ramp) src="$lab/$name.c" ;;
        glx-rows|window-cycle) src="$lab/../newport-glx/$name.c" ;;
        *) src="$lab/../newport-xaa/$name.c" ;;
    esac
    "$cc" --sysroot="$sdk" -std=c99 -D_NETBSD_SOURCE -O2 -Wall -I"$inc" \
        -L"$sdk/usr/X11R7/lib" -Wl,-rpath-link,"$sdk/usr/X11R7/lib" \
        -Wl,-rpath,/usr/X11R7/lib "$src" -lGL -lX11 -lXtst -lm -o "$out/checks/$name"
done
(cd "$out" && sha256sum modules/*/*.so checks/* > SHA256 && sha256sum -c SHA256)
