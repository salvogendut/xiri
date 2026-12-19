#!/bin/sh
# For the project's qualified private Octane disks, on a fresh install overlay.
set -eu
cd /cdrom
test "$(sysctl -n hw.model)" = IP30
root=/usr/local/lib/xiri-impact-glx
server=/etc/xiri/xdm/Xservers
conf=/usr/local/share/xiri/xorg.conf
wrapper=/usr/local/libexec/xiri/xorg-impact
for name in "$root" "$wrapper" "$server.before-impact" "$conf.before-impact"; do
    if [ -e "$name" ] || [ -L "$name" ]; then
        echo "Refusing to overwrite $name" >&2
        exit 1
    fi
done
grep -Eq '^:0[[:space:]]+local[[:space:]]+/usr/X11R7/bin/Xorg ' "$server"
grep -q 'Driver "wsfb"' "$conf"
# Indirect GLX also needs a correct loader when hardware is disabled.
# Replace only the exact old server pair on a disposable disk. Check the
# installation media again before installing the privileged executable.
xorg=/usr/X11R7/bin/Xorg
glx=/usr/X11R7/lib/modules/extensions/libglx.so.0
verify() {
    if [ -L "$1" ] || [ ! -f "$1" ] || [ "$(sha256 -q "$1")" != "$2" ]; then
        echo "Unexpected IP30 graphics file $1" >&2
        exit 1
    fi
}
verify "$xorg" 860032d8f89f1301f189280091493d529a9f794c636c96d15cf0806a58ad76bc
verify "$glx" c276e620c2555f4d2094ac61518dfb8aac28200d111fd4dbeb528aa7c45e5370
verify Xorg 71009b86fe997eda7e6d8c25a516c077ddc817f760c85dcd333189658806e2c5
verify libglx.so.0 8f7b74aa4e364e2dfc9e6bfd51dd7e653029d992d46ff098ce94cebd2665f617
install -r -m 4511 -o root -g wheel Xorg "$xorg"
install -r -m 444 -o root -g wheel libglx.so.0 "$glx"
mkdir -p "$root/modules/dri" "$root/modules/drivers" "$root/modules/extensions"
install -m 444 impact/swrast_dri.so "$root/modules/dri/"
install -m 444 impact/wsfb_drv.so "$root/modules/drivers/"
install -m 444 impact/libglx.so "$root/modules/extensions/"
install -m 555 impact/xorg-impact "$wrapper"
cp -p "$conf" "$conf.before-impact"
sed -e '/^[[:space:]]*Option "ShadowFB"/d' \
    -e '/Driver "wsfb"/a\
    Option "ShadowFB" "false"
' "$conf.before-impact" >"$conf"
cp -p "$server" "$server.before-impact"
sed "s|/usr/X11R7/bin/Xorg |$wrapper |" "$server.before-impact" >"$server"
grep -q "$wrapper " "$server"

# Owner-supplied test files are kept off the public XiriBSD installer.
if [ -f inventor/usr/demos/Inventor/maze ]; then
    install -m 555 impact/glx-timing impact/maze-check.sh "$root/"
    irix=/emul/irix
    demos=$irix/usr/lib/desktop/iconcatalog/pages/C/Demos
    mkdir -p "$demos" "$irix/usr/demos/Inventor" "$irix/usr/lib32/internal"
    # Keep the qualified desktop's existing Motif and SGI widget libraries.
    for lib in libSgm.so.1 libXm.so.1; do
        test -f "$irix/usr/lib32/$lib" && test -x "$irix/usr/lib32/$lib" || exit 1
    done
    for file in usr/demos/Inventor/maze usr/lib32/libInventor.so.3 \
        usr/lib32/libInventorXt.so.3 \
        usr/lib32/internal/libFL.so; do
        if [ -L "$irix/$file" ] || { [ -e "$irix/$file" ] && ! cmp -s "inventor/$file" "$irix/$file"; }; then
            echo "Unexpected vendor file $irix/$file" >&2
            exit 1
        fi
        install -m 555 "inventor/$file" "$irix/$file"
    done
    if [ ! -e "$irix/usr/lib32/libFL.so" ]; then
        ln -s internal/libFL.so "$irix/usr/lib32/libFL.so"
    fi
    cmp -s "$irix/usr/lib32/libFL.so" "$irix/usr/lib32/internal/libFL.so"
    ln -s /usr/demos/Inventor/maze "$demos/maze"
    if [ -f impact/install-demos.sh ]; then
        sh impact/install-demos.sh
    fi
fi
echo IP30_IMPACT_GLX_INSTALLED
