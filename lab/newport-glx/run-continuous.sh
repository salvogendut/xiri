#!/bin/sh
# Run from the serial console of a disposable Indy with xdm stopped.
set -eu
backend=${1:-}; client=${2:-}
usage() {
    echo "usage: $0 software|tiles|spans|fifo window|gears|maze|maze-input|maze-fast|maze-live|pixels" >&2
    exit 2
}
case "$backend" in software|tiles|spans|fifo) ;; *) usage;; esac
case "$client" in window|gears|maze|maze-input|maze-fast|maze-live|pixels) ;; *) usage;; esac
dir=$(cd "$(dirname "$0")" && pwd -P)
export PATH=/usr/X11R7/bin:$PATH DISPLAY=:0
export XIRI_NEWPORT_SWAP_PROBE=1 XIRI_NEWPORT_TIMING=1 SOFTPIPE_CONSTANT_SPANS=true SOFTPIPE_Z32_LEQUAL=true
unset XIRI_NEWPORT_CONTINUOUS XIRI_NEWPORT_POSTDEPTH XIRI_NEWPORT_GEARS_AUDIT
[ "$backend" = software ] || export XIRI_NEWPORT_CONTINUOUS="$backend"
[ "$backend" != spans ] || export XIRI_NEWPORT_POSTDEPTH=1
if [ "$backend" = fifo ]; then
    export XIRI_NEWPORT_POSTDEPTH=1 SOFTPIPE_ROWS=true SOFTPIPE_ROW_FIFO=true SOFTPIPE_TRANSFORM=true
    export SOFTPIPE_ROW_INTERVALS=true SOFTPIPE_ROW_RETAIN=true SOFTPIPE_ROW_COMPOSE=true
    export SOFTPIPE_BATCH=true SOFTPIPE_ROW_STREAM=true
fi
umask 077
work=$(mktemp -d /var/tmp/newport-continuous.XXXXXX)
export XAUTHORITY="$work/auth"
set -- -nolisten tcp
case "$client" in maze|maze-input|maze-fast|maze-live) export DISPLAY=127.0.0.1:0; set --;; esac
touch "$XAUTHORITY"
cookie=$(od -An -N16 -tx1 /dev/urandom | tr -d ' \n')
xauth add "$DISPLAY" MIT-MAGIC-COOKIE-1 "$cookie"
echo "Xorg log in $work/server.log"
Xorg :0 -modulepath "$dir/modules,/usr/X11R7/lib/modules" -config /usr/local/share/xiri/xorg.conf \
    "$@" -noreset -nocursor -dumbSched -auth "$XAUTHORITY" -logfile "$work/server.log" >"$work/server.out" 2>&1 &
server=$!; app=; clientdir=
cleanup() {
    [ -z "$app" ] || kill "$app" 2>/dev/null || true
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
case "$client" in
pixels)
    mkdir "$work/pixels"
    (cd "$work/pixels" && "$dir/glx-color" && "$dir/glx-depth32" && "$dir/glx-mixed" &&
        "$dir/glx-rows" && sha256 back.rgba back.z screen.rgb z32-scenes.bin color-scenes.bin rows.bin)
    exit 0;;
window)
    "$dir/window-cycle"
    if [ "$backend" != software ]; then
        grep -E 'Newport continuous: released after ([3-9]|[1-9][0-9]+) flips' "$work/server.log" | head -1 | grep .
    fi
    exit 0;;
gears)
    LIBGL_ALWAYS_INDIRECT=1 glxgears -info -geometry 300x300+80+64 > "$work/app.log" 2>&1 &
    app=$!
    for i in $(seq 1 60); do
        if grep -q ' FPS$' "$work/app.log"; then break; fi
        kill -0 "$app"; sleep 1
    done
    grep -q ' FPS$' "$work/app.log"
    first=$(wc -c < "$work/server.log")
    echo "Newport glxgears: timing started"
    sleep 30
    last=$(wc -c < "$work/server.log")
    width=300; height=300;;
maze|maze-input|maze-fast|maze-live)
    clientdir=$(mktemp -d /var/tmp/newport-maze.XXXXXX)
    xauth nlist "$DISPLAY" | sed 's/^..../ffff/' | xauth -f "$clientdir/auth" nmerge -
    chown -R xiritest "$clientdir"
    su - xiritest -c "export DISPLAY='$DISPLAY' XAUTHORITY='$clientdir/auth'; exec /emul/irix/usr/demos/Inventor/maze" > "$work/app.log" 2>&1 &
    app=$!
    for i in $(seq 1 60); do
        win=$(xwininfo -root -tree | awk '/"Inventor Maze"/ && !/ 1x1[+-]/ {print $1; exit}')
        [ -n "$win" ] && break
        kill -0 "$app"; sleep 1
    done
    [ -n "$win" ]
    set -- "$win" 900 "$work/server.log"
    if [ "$client" = maze-input ]; then set -- "$@" --input-only; fi
    if [ "$client" = maze-fast ]; then set -- "$@" --input-fast; fi
    if [ "$client" = maze-live ]; then set -- "$@" --input-live; fi
    echo "Newport desktop drag: timing started"
    "$dir/glx-timing" "$@" > "$work/drag.log"
    cat "$work/drag.log"
    first=$(awk '/^drag_begin / {print $2}' "$work/drag.log")
    last=$(awk '/^drag_end / {print $2}' "$work/drag.log")
    width=896; height=696;;
esac
tail -c "+$((first+1))" "$work/server.log" | head -c "$((last-first))" |
    awk -v w="$width" -v h="$height" '/Newport swap complete:/ && $(NF-2)==w && $(NF-1)==h {
        if (n++) print ($(NF-3)-previous+4294967296)%4294967296, $NF
        previous=$(NF-3)
    }' | sort -n > "$work/intervals"
awk -v backend="$backend" '{
    value[NR]=$1; hw+=$2; total+=$1
} END {
    if (!NR || !total || (backend!="software" && !hw)) exit 1
    median=(value[int((NR+1)/2)]+value[int((NR+2)/2)])/2
    printf "Completed swaps: %d intervals, %d hardware, median %.1f ms\n", NR,hw,median
    printf "Elapsed %.3f seconds, %.2f FPS, 95th percentile %.1f ms\n", total/1000,1000*NR/total,value[int((95*NR+99)/100)]
}' "$work/intervals"
