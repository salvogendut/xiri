#!/bin/sh
set -eu
cd "$(dirname "$0")"
stage=${DESTDIR:-}
build=${BUILDDIR:-build}
xdm=no
case "${1:-}" in '') enable=no;; --enable-services) enable=yes;; --enable-xdm) enable=yes; xdm=yes;; *) echo 'Usage: install.sh [--enable-services|--enable-xdm]' >&2; exit 2;; esac
if test -z "$stage"; then test "$(id -u)" = 0; fi
for dir in /usr/local/bin /usr/local/sbin /usr/local/libexec/xiri /usr/local/share/xiri /usr/libexec /etc/xiri/xdm /etc/rc.d /etc/rc.conf.d; do
    install -d -m 755 "$stage$dir"
done
install -m 444 etc/xdm.xsession "$stage/usr/local/share/xiri/xdm.xsession"
install -m 444 etc/xiri-logo.xpm "$stage/usr/local/share/xiri/xdm-logo.xpm"
install -m 444 etc/desktop-Xresources "$stage/usr/local/share/xiri/desktop-Xresources"
install -m 444 etc/netbsd.ftr "$stage/usr/local/share/xiri/netbsd.ftr"
install -m 444 etc/applications.ftr "$stage/usr/local/share/xiri/applications.ftr"
install -m 444 etc/camera "$stage/usr/local/share/xiri/camera"
install -d -m 755 "$stage/usr/local/share/xiri/evo"
install -m 444 etc/evo-camera "$stage/usr/local/share/xiri/evo/camera"
install -m 444 etc/microphone "$stage/usr/local/share/xiri/microphone"
menu="$stage/usr/local/share/xiri/toolchest.chestrc"
# The original v6 template has POSIX cksum 1301449515 and is 517 bytes.
if test ! -L "$menu" && { test ! -e "$menu" ||
    { test -f "$menu" && test "$(cksum <"$menu")" = '1301449515 517'; }; }; then
    install -m 444 etc/toolchest.chestrc "$menu"
elif ! cmp -s etc/toolchest.chestrc "$menu"; then
    install -m 444 etc/toolchest.chestrc "$menu.example"
fi
install -m 555 sbin/xiri-update-filetypes "$stage/usr/local/sbin/xiri-update-filetypes"
install -m 555 sbin/xiri-sync-users "$stage/usr/local/sbin/xiri-sync-users"
install -m 555 bin/xiri-account-map "$stage/usr/local/bin/xiri-account-map"
install -m 444 libexec/sgi-colours.awk "$stage/usr/local/libexec/xiri/sgi-colours.awk"
for name in Xservers Xresources; do
    install -m 444 "etc/xdm-$name" "$stage/etc/xiri/xdm/$name.example"
    test -e "$stage/etc/xiri/xdm/$name" || install -m 644 "etc/xdm-$name" "$stage/etc/xiri/xdm/$name"
done
for name in xiri-desktop xiri-session videoin mediarecorder mediaplayer xiri-launch xiri-logout xiri-poweroff; do install -m 555 "bin/$name" "$stage/usr/local/bin/$name"; done
for name in session-guard x11-check save-session stop-sessions drop-bridge desktop-sound cdromd; do install -m 555 "$build/$name" "$stage/usr/local/libexec/xiri/$name"; done
install -m 555 "$build/shell-handoff" "$stage/usr/libexec/xiri-shell"
for name in recorder-audio.so videod-local.so videod-peer.so videoin-x11.so; do install -m 555 "$build/$name" "$stage/usr/local/libexec/xiri/$name"; done
for name in desktop-clients.sh setup-pty.sh cd-player.sh recorder-microphone; do install -m 555 "libexec/$name" "$stage/usr/local/libexec/xiri/$name"; done
ln -snf /bin/sh "$stage/usr/local/libexec/xiri/command-shell"
# IRIX scripts can execute native utilities. Those utilities do not apply the
# emulation-root lookup to their pathname arguments (GIMP's user_install uses
# native cp with /usr/freeware sources, Acrobat's native cat with /usr/adobe).
# Publish these otherwise unused prefixes,
# while preserving any administrator-owned directory or link already there.
for prefix in freeware adobe; do
    if test -d "$stage/emul/irix/usr/$prefix" &&
        ! test -e "$stage/usr/$prefix" && ! test -L "$stage/usr/$prefix"; then
        ln -s "/emul/irix/usr/$prefix" "$stage/usr/$prefix"
    fi
done
# The installed-image import resolves colorscheme to the original schemebr
# executable, but Toolchest uses its canonical name. Expose both names without
# replacing either an existing installation or the imported program bytes.
browser="$stage/emul/irix/usr/sbin/schemebr"
if test -f "$stage/emul/irix/usr/sbin/colorscheme" &&
    ! test -e "$browser" && ! test -L "$browser"; then
    ln -s colorscheme "$browser"
fi
for name in xiri_devices xiri_famd xiri_sessions xiri_cdrom xiri_videod; do install -m 555 "rc.d/$name" "$stage/etc/rc.d/$name"; done
for name in session.conf fam.conf Xresources; do
    install -m 444 "etc/$name" "$stage/etc/xiri/$name.example"
    test -e "$stage/etc/xiri/$name" || install -m 644 "etc/$name" "$stage/etc/xiri/$name"
done
if test "$enable" = yes; then
    for name in xiri_devices xiri_famd xiri_sessions xiri_cdrom xiri_videod; do
        if test ! -e "$stage/etc/rc.conf.d/$name"; then
            printf '%s=YES\n' "$name" >"$stage/etc/rc.conf.d/$name"
            chmod 644 "$stage/etc/rc.conf.d/$name"
        fi
    done
    if test ! -e "$stage/etc/rc.conf.d/rpcbind"; then
        printf 'rpcbind=YES\nrpcbind_flags="-h 127.0.0.1"\n' >"$stage/etc/rc.conf.d/rpcbind"
        chmod 644 "$stage/etc/rc.conf.d/rpcbind"
    fi
fi
if test "$xdm" = yes && test ! -e "$stage/etc/rc.conf.d/xdm"; then
    printf 'xdm=YES\nxdm_flags="-server /etc/xiri/xdm/Xservers -resources /etc/xiri/xdm/Xresources"\n' >"$stage/etc/rc.conf.d/xdm"
    chmod 644 "$stage/etc/rc.conf.d/xdm"
fi
# A staged install cannot run foreign binaries. Run this explicitly after
# importing the original compiler, or let a live runtime install refresh it.
if test -z "$stage" && test -x /emul/irix/usr/sbin/fftr &&
    test -s /emul/irix/usr/lib/filetype/desktop.otr; then
    /usr/local/sbin/xiri-update-filetypes
fi
