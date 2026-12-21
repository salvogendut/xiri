#!/bin/sh
# Build windowed clients only. Nothing here installs or starts a screen locker.
set -eu
fixed=no
if [ "${1:-}" = --fixed-scenes ]; then
    fixed=yes
    shift
fi
[ "$#" -eq 4 ] || {
    echo "usage: $0 [--fixed-scenes] ARCHIVE_DIR DESTDIR TOOLDIR NEW_OUTPUT" >&2
    exit 2
}
umask 022
export LC_ALL=C
directory() { (cd "$1" && pwd -P); }
lab=$(directory "$(dirname "$0")")
archives=$(directory "$1")
sdk=$(directory "$2")
tools=$(directory "$3")
(cd "$archives" && sha256sum -c "$lab/sources.sha256")
mkdir "$4"
out=$(directory "$4")
case "$out$tools$sdk" in
    *[[:space:]]*) echo 'Use paths without spaces for the cross build.' >&2; exit 1 ;;
esac
stage=$(mktemp -d "$out/build.XXXXXX")
trap 'rm -rf "$stage"' EXIT
cd "$stage"
xs=xscreensaver-6.17
png=libpng-1.6.59
tar --no-same-owner -xzf "$archives/$xs.tar.gz"
tar --no-same-owner -xzf "$archives/$png.tar.gz"
(cd "$xs" && GIT_CEILING_DIRECTORIES="$stage" git apply --unidiff-zero "$lab/rgba.patch")
if [ "$fixed" = yes ]; then
    # Match the starting geometry across independent renderer tests.
    (cd "$xs" && GIT_CEILING_DIRECTORIES="$stage" git apply --unidiff-zero "$lab/fixed-scenes.patch")
fi
tool=$tools/bin/mipseb--netbsd
export PATH="$tools/bin:$PATH" AR="$tool-ar" RANLIB="$tool-ranlib" NM="$tool-nm"
export CC="$tool-gcc --sysroot=$sdk"
inc=$sdk/usr/X11R7/include
lib=$sdk/usr/X11R7/lib
export PKG_CONFIG_LIBDIR="$lib/pkgconfig:$sdk/usr/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$sdk"

# libpng is absent from the base sgimips sets. Keep it private and static.
mkdir png
(
    cd png
    cp "../$png/png.h" "../$png/pngconf.h" .
    cp "../$png/scripts/pnglibconf.h.prebuilt" pnglibconf.h
    set --
    for part in png pngerror pngget pngmem pngpread pngread pngrio pngrtran \
        pngrutil pngset pngtrans pngwio pngwrite pngwtran pngwutil; do
        set -- "$@" "../$png/$part.c"
    done
    "$tool-gcc" --sysroot="$sdk" -I. -O2 -D_NETBSD_SOURCE \
        -DPNG_MIPS_MSA_OPT=0 -DPNG_MIPS_MMI_OPT=0 -c "$@"
    "$AR" rcs libpng.a ./*.o
)
mkdir obj
cd obj
export CFLAGS="-O2 -std=gnu99 -D_NETBSD_SOURCE -fcommon -ffile-prefix-map=$stage=."
export CPPFLAGS="-I$stage/png -I$inc -I$inc/freetype2"
export LDFLAGS="-L$stage/png -L$lib -Wl,-rpath-link,$lib -Wl,-rpath,/usr/X11R7/lib"
export LIBS="-lz -lm"
# No translation, authentication or control-panel targets are built.
export INTLTOOL_UPDATE=/usr/bin/false INTLTOOL_MERGE=/usr/bin/false INTLTOOL_EXTRACT=/usr/bin/false
rc=0
"$stage/$xs/configure" --build="$(sh "$stage/$xs/config.guess")" \
    --host=mipseb--netbsd --prefix=/usr/local --x-includes="$inc" --x-libraries="$lib" \
    --disable-nls --disable-locking --with-glx --without-gles --without-gle \
    --without-gtk --without-motif --without-pam --without-shadow --without-kerberos \
    --without-jpeg --with-png --without-pixbuf --with-xft --without-record-animation \
    --without-wayland --without-systemd --without-elogind --without-setuid-hacks \
    > "$out/configure.log" 2>&1 || rc=$?
# 6.17 returns 1 for warnings about omitted features after creating the
# makefiles. Reject failed probes, stale output and a switch to EGL.
if [ "$rc" -gt 1 ] || ! grep -q '^config.status: creating config.h$' "$out/configure.log" ||
    grep -q '^configure: error:' "$out/configure.log" || [ ! -s hacks/glx/Makefile ] ||
    grep -q '^#define HAVE_EGL ' config.h; then
    tail -25 "$out/configure.log" >&2
    exit 1
fi
for feature in GL GLXGETPROCADDRESSARB LIBPNG XFT; do
    grep -qx "#define HAVE_$feature 1" config.h || {
        echo "Missing required XScreenSaver feature $feature" >&2
        exit 1
    }
done
demos="gears pipes morph3d superquadrics rubik cage stairs moebius hypertorus glmatrix"
make -C hacks/images _gen
make -C utils doubletime.o xft.o
# Limit the link search and the ELF runpath to the target X11 libraries.
make -C hacks/glx -j"${JOBS:-4}" X_LIBS="-L$lib" \
    XFT_LIBS="-lXft -lfontconfig -lfreetype" LDFLAGS="$LDFLAGS" $demos

mkdir "$out/disc"
for demo in $demos; do
    dest=$out/disc/$demo
    "$tool-strip" -o "$dest" "hacks/glx/$demo"
    chmod 755 "$dest"
    "$tool-readelf" -h "$dest" | grep -q 'big endian'
    "$tool-readelf" -h "$dest" | grep -q 'Machine:.*MIPS'
    "$tool-readelf" -d "$dest" > "$stage/dynamic"
    grep -Fq '[libGL.so.3]' "$stage/dynamic"
    grep -Eq '(RUNPATH|RPATH).*\[/usr/X11R7/lib\]$' "$stage/dynamic"
    if grep -Eq 'libpng|libEGL|libGLES' "$stage/dynamic"; then
        echo "Unexpected dependency for $demo" >&2
        exit 1
    fi
done
cd "$out/disc"
cp "$lab/run" "$lab/README.txt" .
chmod 755 run
# Keep the original copyright notices, licenses and complete sources with
# the private test CD. One can transfer just the client tarball to the guest.
mkdir source
cp "$archives/$xs.tar.gz" "$archives/$png.tar.gz" "$lab/sources.sha256" source/
cp "$lab/rgba.patch" source/
if [ "$fixed" = yes ]; then
    cp "$lab/fixed-scenes.patch" source/
    printf '\nThis comparison build starts every scene with seed 617.\n' >>README.txt
fi
cp "$stage/$png/LICENSE" LICENSE.png
# Preserve guest readability and tar modes even with a private checkout.
chmod 644 README.txt LICENSE.png source/*
sha256sum run README.txt LICENSE.png $demos >SHA256
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 \
    -czf ../clients.tgz SHA256 run README.txt LICENSE.png $demos
genisoimage -quiet -V XIRI_GLX_617 -R -J -o "../$xs-sgimips.iso" .
cd ..
sha256sum clients.tgz "$xs-sgimips.iso" > SHA256
cat SHA256
