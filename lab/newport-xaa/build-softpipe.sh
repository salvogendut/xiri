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
transform=false
if [ "${1:-}" = --transform ]; then
    transform=true
    shift
fi
postdepth=false
if [ "${1:-}" = --newport-postdepth ]; then
    postdepth=true
    shift
fi
rows=false
impact=false
if [ "${1:-}" = --impact ]; then
    impact=true
fi
if [ "${1:-}" = --raster-spans ] || "$impact"; then
    direct=true
    transform=true
    postdepth=true
    rows=true
    shift
fi
if [ "$#" -ne 5 ]; then
    echo "usage: $0 [--direct-tiles] [--vertex-fetch] [--transform] [--newport-postdepth] [--raster-spans|--impact] NETBSD_SRC XSRC DESTDIR TOOLDIR OUTPUT" >&2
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
    if "$rows"; then
        (cd "$gallium" && sha256sum -c "$probe/row-inputs.sha256")
    fi
    (cd "$gallium" && sha256sum -c "$probe/tile-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/direct-tiles.patch")
    (cd "$gallium/.." && sha256sum -c "$probe/native-color-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/native-color.patch")
fi
if "$transform"; then
    probe="$script_dir/../newport-glx"
    (cd "$gallium" && sha256sum -c "$probe/transform-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/transform.patch")
    cp "$probe/transform.h" "$gallium/include/"
fi
if "$postdepth"; then
    probe="$script_dir/../newport-glx"
    (cd "$gallium" && sha256sum -c "$probe/mesa-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply "$probe/postdepth-mesa.patch")
    cp "$probe/postdepth.h" "$probe/postdepth-mesa.h" "$probe/postdepth-dri.h" "$gallium/include/"
fi
if "$rows"; then
    (cd "$gallium" && GIT_CEILING_DIRECTORIES="$(dirname "$gallium")" git apply \
        "$probe/row-raster.patch" "$probe/vertex-batch.patch" "$probe/texture-storage.patch")
    cp "$probe/vertex-batch.h" "$gallium/include/"
    cp "$probe/row-depth.h" "$probe/row-raster.h" "$probe/row-queue.h" "$probe/row-constant.h" "$gallium/include/"
    cp "$probe/row-visibility.h" "$probe/row-compose.h" "$gallium/include/"
fi
if "$impact"; then
    hq4="$script_dir/../impact-glx"
    (cd "$gallium/.." && sha256sum -c "$hq4/mesa-inputs.sha256")
    cp "$hq4/impact-loader.h" "$hq4/impact-mesa.h" "$hq4/impact-texture.h" \
        "$hq4/impact-words.h" "$hq4/impact-geometry.h" "$hq4/impact-limits.h" \
        "$hq4/impact-object.h" \
        "$hq4/impact-vbo.h" "$hq4/impact-light.h" "$hq4/impact-polygons.h" \
        "$NETBSDSRCDIR/sys/arch/sgimips/dev/hq4io.h" "$gallium/include/"
    (cd "$gallium/.." && GIT_CEILING_DIRECTORIES="$stage" git apply "$hq4/impact-mesa.patch")
    (cd "$gallium/.." && sha256sum -c "$hq4/list-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$stage" git apply "$hq4/impact-lists.patch")
    (cd "$gallium/.." && sha256sum -c "$hq4/plan-inputs.sha256" &&
        GIT_CEILING_DIRECTORIES="$stage" git apply "$hq4/impact-plans.patch")
    cp "$hq4/impact-plan.h" "$hq4/impact-pairs.h" \
        "$hq4/impact-bounds.h" "$hq4/impact-store.h" "$hq4/impact-list.h" "$hq4/impact-replay.h" \
        "$gallium/include/"
fi
export MACHINE=sgimips MACHINE_ARCH=mipseb MAKEWRAPPERMACHINE=sgimips
export MKUNPRIVED=yes MAKE_OBJDIR_CHECK_WRITABLE=no HOST_SH=/bin/sh
set --
if "$rows"; then
    # Keep binary32 rounding between multiply and add. Only the private
    # Octane driver can assume MIPS IV. The shader does not inspect errno.
    arch="-march=mips2 -mtune=r4000"
    sources="sp_setup sp_tile_cache sp_clear draw_vs_exec draw_pt_fetch_shade_pipeline u_surface u_format_table"
    if "$impact"; then
        # GCC can still combine MIPS IV operations with -ffp-contract=off.
        # NetBSD's FP exception path cannot complete COP1X multiply-adds
        # with tiny operands. Both MSUB.S and MADD.S killed Xorg in perfly.
        arch="-march=r10000 -mtune=r10000 -mno-madd4 -fno-math-errno"
        sources="$sources draw_pt sp_prim_vbuf sp_state_derived draw_pt_post_vs draw_pt_vsplit"
        sources="$sources translate_generic draw_pipe_vbuf draw_pipe_cull sp_draw_arrays st_atom st_draw"
        # Indirect GL alternates display lists, immediate draws and
        # fixed-function state updates. Keep the tuning local to IP30.
        sources="$sources vbo_exec_api vbo_exec_draw vbo_save_draw vbo_exec vbo_context vbo_save_api"
        sources="$sources dlist context state light enable texobj"
        sources="$sources st_atom_array st_atom_constbuf st_atom_texture st_atom_shader st_atom_sampler"
        sources="$sources st_atom_blend st_atom_rasterizer st_atom_depth st_cb_texture st_program"
        sources="$sources sp_context sp_flush sp_texture sp_buffer sp_state_shader"
        sources="$sources draw_pt_emit draw_pt_fetch draw_pipe draw_context draw_vs"
        sources="$sources draw_pt_fetch_shade_emit draw_pt_fetch_emit"
    fi
    for src in $sources; do
        set -- "$@" "COPTS.$src.c=$arch -mabi=32 -ffp-contract=off -O3"
    done
fi
# The release sets provide linked dependencies directly in the sysroot.
"$TOOLDIR/bin/nbmake" -m "$NETBSDSRCDIR/share/mk" \
    -C "$NETBSDSRCDIR/external/mit/xorg/lib/gallium.old" -j "${JOBS:-6}" \
    X11SRCDIR="$stage" DESTDIR="$sysroot" MKX11=yes MKLLVMRT=no \
    "$@" MKDEBUG=no MKPROFILE=no MKPICLIB=no MKLINT=no DPADD= gallium_dri.so.0
if "$impact"; then
    "$TOOLDIR/bin/mipseb--netbsd-objdump" -d "$MAKEOBJDIR/gallium_dri.so.0" >"$stage/isa"
    if LC_ALL=C grep -E '[[:space:]]n?m(add|sub)\.[sd][[:space:]]' "$stage/isa" >&2; then
        echo "Unexpected COP1X multiply-add in the Octane driver" >&2
        exit 1
    fi
fi
