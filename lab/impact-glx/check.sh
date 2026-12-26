#!/bin/sh
# Single-user qualification on a disposable disk, before the stock Xorg test.
set -eu
exec >/dev/ttyC0 2>&1
export LIBGL_ALWAYS_INDIRECT=1
cd /cdrom
sh impact/install.sh
cd - >/dev/null
work=$(pwd)
dir=/cdrom/impact
server=
app=
stop() {
    if [ -n "$app" ]; then kill "$app" 2>/dev/null || true; wait "$app" || true; app=; fi
    if [ -n "$server" ]; then kill "$server" 2>/dev/null || true; wait "$server" || true; server=; fi
}
trap stop EXIT
counts() {
    vmstat -ev | awk '/^hq4fb0 GE blended / {b=$4} /^hq4fb0 GE textured / {t=$4}
        END {if (b=="" || t=="") exit 1; print b,t}'
}
object_counts() {
    vmstat -ev | awk '/^hq4fb0 GE / {n[$3]=$4}
        END {if (!("plays" in n)) exit 1
            print n["lit"],n["retained"],n["listed"],n["builds"],n["plays"]}'
}
transfer_counts() {
    vmstat -ev | awk '/^hq4fb0 GE / {n[$3]=$4}
        END {if ("deferred" in n)
            print n["frames"],n["deferred"],n["superseded"],n["downloads"],n["faults"]}'
}
cursor_test() {
    # Use an asymmetric coloured shape. The two-byte rows catch bit and
    # byte reversal. The hotspot should remain anchored at the top left.
    for kind in source mask empty; do
        case "$kind" in
            source) row='0x31, 0x84' ;;
            mask)   row='0x7f, 0xc6' ;;
            empty)  row='0x00, 0x00' ;;
        esac
        cat >"$kind.xbm" <<EOF
#define shape_width 16
#define shape_height 4
#define shape_x_hot 3
#define shape_y_hot 1
static unsigned char shape_bits[] = {
    $row, $row, $row, $row };
EOF
    done
    xset m 1/1 0
    xsetroot -solid black
    xsetroot -cursor source.xbm mask.xbm -fg '#e12349' -bg '#16a7cb'
    echo IMPACT_CURSOR_READY
    read -r reply </dev/ttyC0
    test "$reply" = continue
    xsetroot -cursor empty.xbm empty.xbm
    grep -q 'HW cursor enabled' Xorg.log
    vmstat -ev | awk '/^hq4fb0 VC3 moves / {n=$4}
        END {if (n < 2) exit 1; print "IMPACT_CURSOR_PASS",n}'
}
for mode in stock legacy impact; do
    mkdir "$mode"
    cd "$work/$mode"
    bin=/usr/X11R7/bin/Xorg
    cursor=-nocursor
    if [ "$mode" != stock ]; then
        bin=/usr/local/libexec/xiri/xorg-impact
        export XIRI_IMPACT_TIMING=1
        initial=$(transfer_counts)
        if vmstat -ev | grep -q '^hq4fb0 VC3 moves '; then cursor=; fi
    fi
    if [ "$mode" = legacy ]; then export XIRI_IMPACT_LISTS=0; else unset XIRI_IMPACT_LISTS; fi
    "$bin" :0 -config /usr/local/share/xiri/xorg.conf -nolisten tcp -noreset \
        $cursor -dumbSched -logfile "$work/$mode/Xorg.log" >server.out 2>&1 &
    server=$!
    n=0
    until xdpyinfo >/dev/null 2>&1; do
        kill -0 "$server" || { tail -30 server.out; exit 1; }
        n=$((n+1)); test "$n" -lt 60 || exit 1; sleep 1
    done
    xset s off
    if [ "$mode" = legacy ]; then
        # The previous GE path culls faces without a sample on the CPU.
        # Keep its exact counts and back-buffer checks independently.
        old_before=$(object_counts)
        XIRI_OBJECT_PROBE=1 "$dir/glx-materials" || { tail -15 server.out; exit 1; }
        old_after=$(object_counts)
        cmp ../stock/objects.bin objects.bin
        stop
        cd "$work"
        continue
    fi
    if [ "$mode" = impact ]; then
        if [ -z "$cursor" ]; then cursor_test; else echo IMPACT_CURSOR_UNAVAILABLE; fi
    fi
    for test in glx-mixed glx-color glx-depth32 glx-rows; do
        "$dir/$test"
    done
    before=$(counts)
    "$dir/glx-materials" || { tail -15 server.out; exit 1; }
    after=$(counts)
    "$dir/glx-packed" || { tail -15 server.out; exit 1; }
    lit_before=$(object_counts)
    XIRI_OBJECT_PROBE=1 XIRI_REPLAY_PROBE=1 "$dir/glx-materials" >objects.log || {
        cat objects.log
        tail -15 server.out
        exit 1
    }
    lit_after=$(object_counts)
    XIRI_MAPPED_PROBE=1 "$dir/glx-materials" || { tail -15 server.out; exit 1; }
    mapped_after=$(object_counts)
    XIRI_STRIP_PROBE=1 "$dir/glx-materials" || { tail -15 server.out; exit 1; }
    strip_after=$(object_counts)
    if [ "$mode" = stock ]; then
        test "$before" = "$after"
        test "$lit_before" = "$lit_after"
        test "$lit_after" = "$mapped_after"
        test "$mapped_after" = "$strip_after"
    fi
    if [ "$mode" = impact ]; then
        # A stock Xorg can otherwise shadow the private module's decoder
        # while still loading our DRI provider and passing the pixel checks.
        grep -q 'IMPACT GLX vector dispatch active' server.out || {
            echo 'Private GLX vector decoder was never used'
            exit 1
        }
        grep -q 'IMPACT GLX interleaved vertices active' server.out || {
            echo 'Private GLX vertex stream was never used'
            exit 1
        }
        echo IMPACT_VECTOR_DISPATCH_PASS
        echo IMPACT_VERTEX_STREAM_PASS
        # glx-materials exercises all six positional-light variants.
        # A silent fallback could also match the stock GLX readbacks.
        for program in 1 2 3 4 5 6; do
            grep -q "IMPACT GLX lighting program $program$" server.out || {
                echo "Missing IMPACT lighting program $program"
                exit 1
            }
        done
        echo IMPACT_LIGHTING_PASS
        for path in 'cull ' 'face batch 0 ' 'face batch 1 ' 'strip group ' \
                    'strip restart active' 'shared strip setup active' \
                    'two-light strips active' 'shared quad setup active'; do
            grep -q "IMPACT GLX $path" server.out || {
                echo "Missing IMPACT GLX $path"
                grep 'IMPACT GLX' server.out
                exit 1
            }
        done
        echo IMPACT_MOTION_PASS
        grep -q 'IMPACT GLX polygon batch ' server.out || {
            echo 'Private GLX polygon batch was never used'
            exit 1
        }
        echo IMPACT_POLYGON_PASS
        grep -q 'IMPACT GLX triangle prefix 4095 of ' server.out || {
            echo 'Private GLX triangle batch was never split'
            exit 1
        }
        echo IMPACT_SPLIT_PASS
        echo "$before $after" | awk '{print "IMPACT_MATERIALS", $3-$1, $4-$2}'
        # Two complete frames in the first window and one in the second.
        # Stencil writes, a depth-only clear and an oversized batch must fall back.
        awk '/IMPACT swap / {
            sub(/^.*IMPACT swap /, "")
            if ($2==240 && $3==184) {
                if ($4>2) accelerated++
                if ($4==0) software++
            }
        } END {
            print "IMPACT_PACKED", accelerated+0, software+0
            if (accelerated!=3 || software!=3) exit 1
        }' server.out
        echo "$mapped_after $strip_after" | awk 'NF != 10 {exit 1}
            {print "IMPACT_STRIPS", $8-$3, $9-$4, $10-$5}'
        echo "$lit_after $mapped_after" | awk 'NF != 10 {exit 1}
            {print "IMPACT_MAPPED", $8-$3, $9-$4, $10-$5}'
        probes=$(awk '/^IMPACT_CENTRES / { print $2 }' objects.log)
        echo "$lit_before $lit_after $probes" | awk 'NF != 11 {exit 1}
            {print "IMPACT_LISTS", $6-$1, $7-$2, $8-$3, $9-$4, $10-$5, $11}'
        echo "$old_before $old_after" | awk '$8 != $3 || $9 != $4 || $10 != $5 {exit 1}
            {print "IMPACT_OBJECTS", $6-$1, $7-$2}'
        for file in back.rgba back.z screen.rgb z32-scenes.bin color-scenes.bin rows.bin materials.bin packed.bin motion.bin objects.bin mapped.bin strips.bin; do
            test -s "$file"
            cmp "../stock/$file" "$file"
            sha256 "$file"
        done
        # Exercise removal of the context before its window on disconnect.
        # Alternate a live XID and an explicit destroy of the current context.
        for run in 1 2 3 4 5; do
            XIRI_DISCONNECT_PROBE=1 "$dir/glx-materials"
            XIRI_DISCONNECT_PROBE=1 XIRI_DELETE_CURRENT=1 "$dir/glx-materials"
        done
        echo IMPACT_DISCONNECT_PASS
        echo IMPACT_READBACK_PASS
        "$dir/gamma-ramp"
        echo IMPACT_GAMMA_DEFAULT
        sleep 3
        xgamma -rgamma 1.7 -ggamma 1.2 -bgamma 2.0
        echo IMPACT_GAMMA_CUSTOM
        sleep 3
        xgamma -gamma 1.0
        echo IMPACT_GAMMA_RESET
        sleep 3
        xsetroot -solid black
        XIRI_WINDOW_STREAM=1 "$dir/window-cycle"
        echo IMPACT_GEARS_START
        glxgears -geometry 300x300+80+64 >gears.log 2>&1 &
        app=$!
        sleep 12
        kill -0 "$app"
    fi
    stop
    if [ "$mode" = impact ]; then
        if [ -n "$initial" ]; then
            echo "$initial $(transfer_counts)" | awk 'NF != 10 {exit 1}
                {print "IMPACT_TRANSFERS",$6-$1,$7-$2,$8-$3,$9-$4,$10-$5}'
        else
            echo IMPACT_TRANSFERS unavailable
        fi
        # The zero-triangle path is the normal software swap, e.g. under
        # another client's window. Count both from Xorg's own log.
        awk '/IMPACT swap / {
            sub(/^.*IMPACT swap /, "")
            if (($2==300 && $3==300 && $4>0)) { gears++; triangles+=$4 }
            if ($2==301 && $3==300 && $4==2) window++
            if ($2==304 && $3==300 && $4==0) clipped++
        } END {
            if (gears<2 || !window || !clipped) exit 1
            print "IMPACT_GLX_PASS",gears,triangles,window,clipped
        }' server.out
    fi
    cd "$work"
done
