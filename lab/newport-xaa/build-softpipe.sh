#!/bin/sh
# Cross-build Mesa in a separate object tree on the Linux workstation.
set -eu
direct=false
if [ "${1:-}" = --direct-tiles ]; then
    direct=true
    shift
fi
vertex=false
if [ "${1:-}" = --vertex-fetch ]; then
    vertex=true
    shift
fi
postdepth=false
if [ "${1:-}" = --newport-postdepth ]; then
    postdepth=true
    shift
fi
if [ "$#" -ne 5 ]; then
    echo "usage: $0 [--direct-tiles] [--vertex-fetch] [--newport-postdepth] NETBSD_SRC XSRC DESTDIR TOOLDIR OUTPUT" >&2
    exit 2
fi
absolute_dir() { (cd "$1" && pwd -P); }
script_dir=$(absolute_dir "$(dirname "$0")")
NETBSDSRCDIR=$(absolute_dir "$1")
xsrc=$(absolute_dir "$2")
sysroot=$(absolute_dir "$3")
TOOLDIR=$(absolute_dir "$4")
mkdir -p "$5"
MAKEOBJDIR=$(absolute_dir "$5")
export NETBSDSRCDIR TOOLDIR MAKEOBJDIR
vendor="$xsrc/external/mit/MesaLib.old"
case "$MAKEOBJDIR/" in "$vendor/"*) echo "Choose an output directory outside the Mesa sources." >&2; exit 2;; esac
(cd "$vendor/dist/src/gallium" && sha256sum -c "$script_dir/softpipe-inputs.sha256")
# Keep generated and vendor headers together for NetBSD's .PATH rules.
# Use a fresh private source copy so a second build can apply the same patch.
stage=$(mktemp -d "$MAKEOBJDIR/xsrc.XXXXXX")
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/external/mit"
cp -R --reflink=auto "$vendor" "$stage/external/mit/MesaLib.old"
gallium="$stage/external/mit/MesaLib.old/dist/src/gallium"
(cd "$gallium" && GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply \
    "$script_dir/softpipe-constant-spans.patch" "$script_dir/softpipe-z32-lequal.patch")
if "$vertex"; then
    (cd "$gallium" && GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply \
        "$script_dir/softpipe-vertex-fetch.patch")
fi
if "$direct"; then
    probe="$script_dir/../newport-glx"
    (cd "$gallium" && sha256sum -c "$probe/tile-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/direct-tiles.patch")
    (cd "$gallium/.." && sha256sum -c "$probe/native-color-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/native-color.patch")
fi
if "$postdepth"; then
    probe="$script_dir/../newport-glx"
    (cd "$gallium" && sha256sum -c "$probe/mesa-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/postdepth-mesa.patch")
    cp "$probe/postdepth.h" "$probe/postdepth-mesa.h" "$probe/postdepth-dri.h" "$gallium/include/"
fi
export MACHINE=sgimips MACHINE_ARCH=mipseb MAKEWRAPPERMACHINE=sgimips
export MKUNPRIVED=yes MAKE_OBJDIR_CHECK_WRITABLE=no HOST_SH=/bin/sh
# The release sets provide linked dependencies directly in the sysroot.
"$TOOLDIR/bin/nbmake" -m "$NETBSDSRCDIR/share/mk" \
    -C "$NETBSDSRCDIR/external/mit/xorg/lib/gallium.old" -j "${JOBS:-6}" \
    X11SRCDIR="$stage" DESTDIR="$sysroot" MKX11=yes MKLLVMRT=no \
    MKDEBUG=no MKPROFILE=no MKPICLIB=no MKLINT=no DPADD= gallium_dri.so.0
