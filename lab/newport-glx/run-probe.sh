#!/bin/sh
# Run from a serial login on a disposable Indy after stopping xdm.
set -eu
case ${1:-} in stock|probe|postdepth|fallback) mode=$1;; *) echo "usage: $0 stock|probe|postdepth|fallback" >&2; exit 2;; esac
bundle=$(cd "$(dirname "$0")" && pwd -P)
export PATH=/usr/X11R7/bin:$PATH DISPLAY=:0
umask 077
work=$(mktemp -d /var/tmp/newport-glx.XXXXXX)
export XAUTHORITY=$work/auth
touch "$XAUTHORITY"
cookie=$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')
xauth add "$DISPLAY" MIT-MAGIC-COOKIE-1 "$cookie"
modules=/usr/X11R7/lib/modules
unset XIRI_NEWPORT_SWAP_PROBE XIRI_NEWPORT_POSTDEPTH
if [ "$mode" != stock ]; then
    export XIRI_NEWPORT_SWAP_PROBE=1
    modules="$bundle/modules,$modules"
fi
if [ "$mode" = postdepth ] || [ "$mode" = fallback ]; then
    export XIRI_NEWPORT_POSTDEPTH=1 SOFTPIPE_CONSTANT_SPANS=true SOFTPIPE_Z32_LEQUAL=true
fi
if [ "$mode" = fallback ]; then
    export SOFTPIPE_CONSTANT_SPANS=false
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
if [ "$mode" = postdepth ] || [ "$mode" = fallback ]; then
    "$bundle/swap-card" --triangles
else
    "$bundle/swap-card"
fi
if [ "$mode" = postdepth ]; then
    grep -q 'Mesa spans to REX3' "$work/server.log"
fi
if [ "$mode" = fallback ]; then
    grep -q 'spans=0 skipped=[1-9]' "$work/server.log"
    if grep -q 'Newport swap probe: A visible' "$work/server.log"; then exit 1; fi
elif [ "$mode" != stock ]; then
    grep -q 'Newport swap probe: RGB888 restored' "$work/server.log"
fi
