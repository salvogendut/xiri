#!/bin/sh
# Install into the private release overlay from a single-user Octane boot.
set -eu
cd /cdrom
test "$(sysctl -n hw.model)" = IP30
ifconfig iec0 >/dev/null
sha256 -c SHA256
mount -u -w /
install -m 444 netbsd /netbsd.ip30
install -m 444 ip30boot /usr/mdec/ip30boot
/usr/mdec/sgivol -q -w boot /usr/mdec/ip30boot /dev/rsd0c
module_dir="$(sysctl -n kern.module.path)/compat_irix_o32"
mkdir -p "$module_dir"
install -m 444 compat_irix_o32.kmod "$module_dir/compat_irix_o32.kmod"
grep -qx compat_irix_o32 /etc/modules.conf
grep -qx 'xdm=YES' /etc/rc.conf.d/xdm
grep -q 'Driver "wsfb"' /usr/local/share/xiri/xorg.conf
# Update only the stock v6 greeter. Preserve locally managed X resources.
greeter=/etc/xiri/xdm/Xresources
logo=/usr/local/share/xiri/xdm-logo.xpm
v6=21b104d6a6b310a1633cf8e44b6088f170865593cb5b7e235c861ef6545d1919
if [ -f "$greeter" ] && [ ! -L "$greeter" ] && [ "$(sha256 -q "$greeter")" = "$v6" ] &&
    [ ! -e "$logo" ] && [ ! -L "$logo" ]; then
    install -m 444 xdm-logo.xpm "$logo"
    install -m 444 xdm-Xresources "$greeter"
fi
# The Octane admin port is IOC3 com0. Screen 0 belongs to wsdisplay/Xorg.
sed -e '/^ttyC0[[:space:]]/s/[[:space:]]off[[:space:]]/ on /' \
    -e '/^ttyZ0[[:space:]]/s/[[:space:]]on[[:space:]]/ off /' /etc/ttys >/etc/ttys.ip30
grep -Eq '^ttyC0[[:space:]].*[[:space:]]on[[:space:]]' /etc/ttys.ip30
mv /etc/ttys.ip30 /etc/ttys
# Replace the Indy sq0 setting. Keep local xdm independent of link and DHCP.
printf '%s\n' dhcpcd=YES 'dhcpcd_flags="-q -4 -b iec0"' >/etc/rc.conf.d/dhcpcd
if test -f desktop.sh; then
    sh ./desktop.sh
fi
if test -f impact/install.sh; then
    sh ./impact/install.sh
fi
cd /
sync
echo OCTANE_DISK_INSTALLED
