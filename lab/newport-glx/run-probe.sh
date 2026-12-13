#!/bin/sh
# Run from a serial login on a disposable Indy after stopping xdm.
set -eu
case ${1:-} in stock|probe) mode=$1;; *) echo "usage: $0 stock|probe" >&2; exit 2;; esac
bundle=$(cd "$(dirname "$0")" && pwd -P)
export PATH=/usr/X11R7/bin:$PATH DISPLAY=:0
umask 077
work=$(mktemp -d /var/tmp/newport-glx.XXXXXX)
export XAUTHORITY=$work/auth
touch "$XAUTHORITY"
cookie=$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')
xauth add "$DISPLAY" MIT-MAGIC-COOKIE-1 "$cookie"
modules=/usr/X11R7/lib/modules
unset XIRI_NEWPORT_SWAP_PROBE
if [ "$mode" = probe ]; then
    export XIRI_NEWPORT_SWAP_PROBE=1
    modules="$bundle/modules,$modules"
fi
echo "Xorg log in $work/server.log"
Xorg "$DISPLAY" -modulepath "$modules" -config /usr/local/share/xiri/xorg.conf \
    -nolisten tcp -noreset -dumbSched -auth "$XAUTHORITY" -logfile "$work/server.log" \
    > "$work/server.out" 2>&1 &
server=$!
tailpid=
cleanup() {
    if [ -n "$tailpid" ]; then kill "$tailpid" 2>/dev/null || true; fi
    kill "$server" 2>/dev/null || true
    wait "$server" 2>/dev/null || true
    rm -f "$XAUTHORITY"
}
trap cleanup EXIT
for i in $(seq 1 60); do
    kill -0 "$server" || exit 1
    if xdpyinfo >/dev/null 2>&1; then break; fi
    sleep 1
done
# Stream subsequent phase markers to the serial terminal.
tail -n 0 -f "$work/server.log" &
tailpid=$!
"$bundle/swap-card"
if [ "$mode" = probe ]; then
    grep -q 'Newport swap probe: RGB888 restored' "$work/server.log"
fi
