#!/bin/sh
# Run in a private xiritest X session. The host samples IRIS independently.
set -eu
export PATH=/usr/X11R7/bin:/usr/bin:/bin:/usr/sbin:/sbin
ulimit -c 0
/emul/irix/usr/demos/Inventor/maze &
app=$!
trap 'kill "$app" 2>/dev/null || true; wait "$app" || true' EXIT
n=0
while :; do
    win=$(xwininfo -root -tree | awk '/"Inventor Maze"/ && !/ 1x1[+-]/ {print $1; exit}')
    [ -n "$win" ] && break
    kill -0 "$app"
    n=$((n + 1))
    [ "$n" -lt 60 ] || exit 1
    sleep 1
done
sleep 5
xwininfo -id "$win" | grep -E 'Absolute|Width|Height'
/usr/local/lib/xiri-impact-glx/glx-timing "$win" 900 /dev/null --input-live
kill -0 "$app"
echo IMPACT_MAZE_PASS
sleep 9
