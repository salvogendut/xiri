#!/bin/sh
# Run from prepare-disk.sh in single-user mode, on a private v6 overlay only.
set -eu
cd /cdrom
clients=/usr/local/libexec/xiri/desktop-clients.sh
rules=/usr/local/share/xiri/applications.ftr
fonts=/emul/irix/usr/lib/X11/fonts
server=/usr/X11R7/bin/Xorg
glx=/usr/X11R7/lib/modules/extensions/libglx.so.0
check_stock() {
    if test -L "$1" || test "$(sha256 -q "$1")" != "$2"; then
        echo "Unexpected IP30 base file $1" >&2
        exit 1
    fi
}
check_stock "$clients" bbd1b4dbeb1b8efb376159f65e213080c0992888336a08ecc06ba1fccb4f0be2
check_stock "$rules" 5cd4d964f292e59f690d31ecf1cea730010fdba22d7789590faa8c89639caf1f
check_stock "$server" 48a4a07110209f604e75bd03f82494be838a80d51d12492769b323f3a1595ee4
check_stock "$glx" 654aa0c3e0668da4fa28b291afafef24efefc88993ef3c6402ca110e23d1fab6
for target in "$fonts" /usr/local/libexec/xiri/cdromd /etc/rc.d/xiri_cdrom /etc/rc.conf.d/xiri_cdrom; do
    test ! -e "$target" && test ! -L "$target" || exit 1
done
install -m 4511 Xorg "$server"
install -m 444 libglx.so.0 "$glx"
mkdir -p "$fonts/misc"
install -m 444 ps2xlfd_map "$fonts/"
install -m 444 iris*.pcf.Z fonts.dir "$fonts/misc/"
install -m 555 cdromd /usr/local/libexec/xiri/cdromd
install -m 555 xiri_cdrom /etc/rc.d/xiri_cdrom
echo xiri_cdrom=YES >/etc/rc.conf.d/xiri_cdrom
if test -f session.sh; then
    . ./session.sh
else
    sed '/^\/emul\/irix\/usr\/sbin\/bgicons -overlay /r /cdrom/cd-icon.sh' "$clients" >"$clients.ip30"
    grep -q '^cdicon=' "$clients.ip30"
    sh -n "$clients.ip30"
    chmod 555 "$clients.ip30"
    mv "$clients.ip30" "$clients"
fi
cat "$rules" cdrom.ftr >"$rules.ip30"
chmod 444 "$rules.ip30"
mv "$rules.ip30" "$rules"
# The vendor filetype compiler is an IRIX program. Single-user boot precedes
# the normal /etc/modules.conf load.
if ! modstat | grep -q '^compat_irix_o32 '; then
    modload compat_irix_o32
fi
/usr/local/sbin/xiri-update-filetypes
echo OCTANE_DESKTOP_INSTALLED
