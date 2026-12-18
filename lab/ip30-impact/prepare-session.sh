#!/bin/sh
# Sourced by prepare-desktop.sh on a private Octane v6 disk in single-user mode.
guard=/usr/local/libexec/xiri/session-guard
chest=/usr/local/share/xiri/toolchest.chestrc
power=/usr/local/bin/xiri-poweroff
check_stock "$guard" 82a5b3e296e27c2dd7564b48ed87ed6eec3581652587525e511d2eccabd46f64
check_stock "$chest" f390bb6a4a59dfc1b2bfc7ce7db2e9c1a9f5407839ff62a047b314c4fb97d824
test ! -e "$power" && test ! -L "$power" || exit 1
test "$(id -u xiritest)" = 1234
getent group operator >/dev/null
sh install-xorg.sh check
sh -n desktop-clients.sh
sh -n xiri-poweroff

# SHA256 covers every payload and the host-generated list. Do not follow
# links or replace local files under the emulation root.
while read -r mode path; do
    dest=/emul/irix/$path
    parent=${dest%/*}
    while test -n "$parent"; do
        test ! -L "$parent"
        parent=${parent%/*}
    done
    test ! -e "$dest" && test ! -L "$dest" || exit 1
done <savers.list
while read -r mode path; do
    dest=/emul/irix/$path
    mkdir -p "${dest%/*}"
    install -o root -g wheel -m "$mode" "files/$path" "$dest"
done <savers.list
sh install-xorg.sh install

# The regular supervisor waits for session save and client cleanup before
# running /sbin/shutdown with the logged-in user's existing credentials.
install -m 555 session-guard "$guard"
install -m 555 desktop-clients.sh "$clients"
install -m 444 toolchest.chestrc "$chest"
install -m 555 xiri-poweroff "$power"
usermod -G operator xiritest
id -Gn xiritest | tr ' ' '\n' | grep -qx operator
id -Gn xiritest | tr ' ' '\n' | grep -qx xiritest-extra
echo OCTANE_SESSION_INSTALLED
