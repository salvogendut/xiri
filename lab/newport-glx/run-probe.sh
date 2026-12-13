#!/bin/sh
# Run from a serial login on a disposable Indy after stopping xdm.
set -eu
mode=${1:-}
bundle=$(cd "$(dirname "$0")" && pwd -P)
export PATH=/usr/X11R7/bin:$PATH DISPLAY=:0
modules=/usr/X11R7/lib/modules
unset XIRI_NEWPORT_SWAP_PROBE XIRI_NEWPORT_POSTDEPTH XIRI_NEWPORT_BOARD_SWAP XIRI_NEWPORT_GEARS_AUDIT
set -- -nolisten tcp
case "$mode" in
    stock|perspective-stock|gears-stock) ;;
    probe|postdepth|fallback|perspective|board|gears|gears-capture)
        export XIRI_NEWPORT_SWAP_PROBE=1
        modules="$bundle/modules,$modules"
        if [ "$mode" != probe ]; then
            export XIRI_NEWPORT_POSTDEPTH=1 SOFTPIPE_CONSTANT_SPANS=true SOFTPIPE_Z32_LEQUAL=true
        fi
        if [ "$mode" = fallback ]; then export SOFTPIPE_CONSTANT_SPANS=false; fi
        if [ "$mode" = gears ]; then export XIRI_NEWPORT_GEARS_AUDIT=1; fi
        if [ "$mode" = gears-capture ]; then
            export XIRI_NEWPORT_GEARS_AUDIT=capture
            set -- -nolisten tcp -nocursor
        fi
        if [ "$mode" = board ]; then
            export XIRI_NEWPORT_BOARD_SWAP=1 DISPLAY=127.0.0.1:0
            set -- -nocursor
        fi
        ;;
    *) echo "usage: $0 stock|probe|postdepth|fallback|perspective|perspective-stock|board|gears|gears-stock|gears-capture" >&2; exit 2;;
esac
umask 077
work=$(mktemp -d /var/tmp/newport-glx.XXXXXX)
export XAUTHORITY=$work/auth
touch "$XAUTHORITY"
cookie=$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')
xauth add "$DISPLAY" MIT-MAGIC-COOKIE-1 "$cookie"
echo "Xorg log in $work/server.log"
Xorg :0 -modulepath "$modules" -config /usr/local/share/xiri/xorg.conf \
    "$@" -noreset -dumbSched -auth "$XAUTHORITY" -logfile "$work/server.log" \
    > "$work/server.out" 2>&1 &
server=$!
tailpid=
clientdir=
cleanup() {
    if [ -n "$tailpid" ]; then kill "$tailpid" 2>/dev/null || true; fi
    kill "$server" 2>/dev/null || true
    wait "$server" 2>/dev/null || true
    rm -f "$XAUTHORITY"
    if [ -n "$clientdir" ]; then rm -rf "$clientdir"; fi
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
if [ "$mode" = gears ] || [ "$mode" = gears-stock ] || [ "$mode" = gears-capture ]; then
    export LIBGL_ALWAYS_INDIRECT=1
    glxgears -info -geometry 300x300+80+64 > "$work/gears.log" 2>&1 &
    client=$!
    for i in $(seq 1 60); do
        periods=$(grep -c ' FPS$' "$work/gears.log" || true)
        if [ "$mode" = gears-capture ]; then
            restored=$(grep -c 'Newport swap probe: RGB888 restored' "$work/server.log" || true)
            [ "$restored" -eq 8 ] && break
        elif [ "$periods" -ge 5 ]; then
            break
        fi
        kill -0 "$client" || exit 1
        sleep 1
    done
    kill "$client" 2>/dev/null || true
    wait "$client" 2>/dev/null || true
    if [ "$mode" = gears-capture ]; then
        [ "$restored" -eq 8 ] && grep -q 'Newport gears: frame 8 visible' "$work/server.log"
        exit $?
    fi
    grep -E 'GL_RENDERER|frames in' "$work/gears.log"
    [ "$periods" -ge 5 ]
    if [ "$mode" = gears ]; then
        [ "$(grep -c 'Newport gears frame .*matched=1 skipped=0' "$work/server.log")" -eq 12 ]
    fi
    exit 0
elif [ "$mode" = board ]; then
    # The SGI application uses TCP and a different Xauthority address family.
    clientdir=$(mktemp -d /var/tmp/newport-maze.XXXXXX)
    xauth nlist "$DISPLAY" | sed 's/^..../ffff/' | xauth -f "$clientdir/auth" nmerge -
    chown -R xiritest "$clientdir"
    su - xiritest -c "export DISPLAY='$DISPLAY' XAUTHORITY='$clientdir/auth'; exec /emul/irix/usr/demos/Inventor/maze" > "$work/maze.log" 2>&1 &
    client=$!
    for i in $(seq 1 60); do
        win=$(xwininfo -root -tree | awk '/"Inventor Maze"/ && !/ 1x1[+-]/ {print $1; exit}')
        [ -n "$win" ] && break
        kill -0 "$client" || exit 1
        sleep 1
    done
    [ -n "$win" ]
    "$bundle/glx-timing" "$win" 900
    grep -q 'differing_pixels=0 total=623616' "$work/server.log"
    grep -q 'Mesa spans to REX3' "$work/server.log"
elif [ "$mode" = perspective ] || [ "$mode" = perspective-stock ]; then
    "$bundle/swap-card" --perspective
elif [ "$mode" = postdepth ] || [ "$mode" = fallback ]; then
    "$bundle/swap-card" --triangles
else
    "$bundle/swap-card"
fi
if [ "$mode" = perspective ]; then
    grep -q 'skipped=0 overflow=0 .*projective=[1-9]' "$work/server.log"
fi
if [ "$mode" = postdepth ] || [ "$mode" = perspective ]; then
    grep -q 'Mesa spans to REX3' "$work/server.log"
fi
if [ "$mode" = fallback ]; then
    grep -q 'spans=0 skipped=[1-9]' "$work/server.log"
    if grep -q 'Newport swap probe: A visible' "$work/server.log"; then exit 1; fi
elif [ "$mode" != stock ] && [ "$mode" != perspective-stock ]; then
    grep -q 'Newport swap probe: RGB888 restored' "$work/server.log"
fi
