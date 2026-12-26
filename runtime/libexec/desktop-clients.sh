#!/bin/sh
set -eu
job=$(cd "$1" && pwd)
cd "${HOME:?Desktop session needs a home directory.}"
# Original control panels save X server settings as commands, independently
# of Xt resources and 4Dwm's saved windows. Replay them after the session's
# initial xset defaults, inside the user's supervised process group.
panels="$HOME/.desktop-$(hostname)/panelsession"
if test -r "$panels"; then
    # Keyboard also writes SGI repeat timing when its unavailable controls
    # report zero. Xorg has no -art/-ari options; retain its native timing.
    sed -e 's|^/usr/bin/X11/xset -art[[:space:]].*|# Xiri: SGI repeat timing requires XSGI-Misc.|' \
        -e 's|^/usr/bin/X11/xset\([[:space:]]\)|/usr/X11R7/bin/xset\1|' \
        -e 's|^/usr/bin/X11/xlock\([[:space:]]\)|/emul/irix/usr/bin/X11/xlock\1|' \
        -e 's|^/usr/bin/X11/xmodmap\([[:space:]]\)|/usr/X11R7/bin/xmodmap\1|' \
        "$panels" >"$job/panelsession"
    if . "$job/panelsession" >"$job/panelsession.out" 2>"$job/panelsession.err"; then
        :
    else
        echo 'Some saved panel commands failed; see panelsession.err.' >&2
    fi
fi
# The vendor workspace reads Desktop links; the marker selects Dumpster's FTR.
# Seed a new desktop once, preserving later user additions and removals.
if test ! -d "$HOME/Desktop"; then
    mkdir -p "$HOME/Desktop" "$HOME/dumpster"
    touch "$HOME/dumpster/.dumpster"
    ln -s / "$HOME/Desktop/UnixRoot"
    ln -s "$HOME" "$HOME/Desktop/$(id -un)"
    ln -s ../dumpster "$HOME/Desktop/dumpster"
fi
/emul/irix/usr/sbin/bgicons -overlay >"$job/bgicons.out" 2>"$job/bgicons.err"
hosticons="$HOME/.desktophost/$(hostname)"
# The system service updates this file atomically as the optical tray changes.
cdicon="$hosticons/Icons/CDROM"
if test -f /var/run/xiri-cdrom/CDROM; then
    if test ! -e "$cdicon" && test ! -L "$cdicon"; then
        ln -s /var/run/xiri-cdrom/CDROM "$cdicon"
    fi
elif test -L "$cdicon" && test "$(readlink "$cdicon")" = /var/run/xiri-cdrom/CDROM; then
    rm "$cdicon"
fi
# SGI's genDeviceIcons emits this device description for the Indy HAL2.
# Use the native audio inventory for desktop icons across donor machines.
# Give bgicons a separate database so it only reconciles our microphone.
if audiocfg list >"$job/audio-inventory" 2>"$job/device-icons.err"; then
    awk '
        /^[0-9]+:/ { hal2 = / @ haltwo[0-9]+: HAL2([[:space:]]|$)/ }
        hal2 && $1 == "record:" && $2 ~ /^[0-9]+,/ {
            print "1:ImdDeviceModel:C%3a10 T%3a3 S%3a16400 ftr%3amicrophone!o="
            exit
        }
    ' "$job/audio-inventory" >"$job/device-icons"
    # SGI's device model handles double-click internally. Use a filetype
    # action when the local recorder needs an X11 or overlay adapter.
    mic="$hosticons/Icons/microphone"
    marker=/usr/local/share/xiri/microphone
    audio_action=no
    if test -s "$job/device-icons" && test -r "$marker" &&
        /usr/local/libexec/xiri/recorder-microphone --needs-audio-action; then
        audio_action=yes
        : >"$job/device-icons"
    elif test -L "$mic" && test "$(readlink "$mic")" = "$marker"; then
        rm "$mic"
    fi
    if test -s "$job/device-icons" || test -f "$hosticons/XiriMicrophoneDB"; then
        /emul/irix/usr/sbin/bgicons -icondir "$hosticons/Icons" \
            -icondb "$hosticons/XiriMicrophoneDB" <"$job/device-icons" \
            >>"$job/bgicons.out" 2>>"$job/device-icons.err" ||
            echo 'Could not update the microphone desktop icon.' >&2
    fi
    if test "$audio_action" = yes && test ! -e "$mic" && test ! -L "$mic"; then
        ln -s "$marker" "$mic"
    fi
fi
# IRIX uses the generic camera rule for Personal Video. Limit it to a
# live EVO service. Indy requires the more specific populated-jack rule.
genicons=/emul/irix/usr/sbin/genDeviceIcons
rules=/emul/irix/var/X11/xdm/DefaultDeviceList
camera="$hosticons/Icons/camera"
evo_marker=/usr/local/share/xiri/evo/camera
if test -x "$genicons" && test -f /emul/irix/usr/lib32/dmedia/video/evo.so; then
    if /usr/local/bin/videoin --xiri-evo-camera && test -r "$evo_marker" &&
        awk '$1 == 12 && $2 == -1 && $3 == -1 && $4 == "camera" {print; found=1}
            END {exit !found}' "$rules" >"$job/camera-rule" &&
        "$genicons" "$job/camera-rule" >"$job/camera-icons" 2>"$job/camera-icons.err" &&
        test -s "$job/camera-icons"; then
        if test ! -e "$camera" && test ! -L "$camera"; then
            ln -s "$evo_marker" "$camera"
        fi
    elif test -L "$camera" && test "$(readlink "$camera")" = "$evo_marker"; then
        rm "$camera"
    fi
elif test -x "$genicons" && test -f /emul/irix/usr/lib32/dmedia/video/vino.so; then
    if awk '$1 == 12 && $2 == 3 && $3 == "0x10" && $4 == "camera" {print; found=1}
            END {exit !found}' "$rules" >"$job/camera-rule" &&
        "$genicons" "$job/camera-rule" >"$job/camera-icons" 2>"$job/camera-icons.err"; then
        marker=/usr/local/share/xiri/camera
        camera_action=no
        if test -s "$job/camera-icons" && test -r "$marker" &&
            /usr/local/bin/mediarecorder --xiri-indy-raster; then
            camera_action=yes
            : >"$job/camera-icons"
        elif test -L "$camera" && test "$(readlink "$camera")" = "$marker"; then
            rm "$camera"
        fi
        if test -s "$job/camera-icons" || test -f "$hosticons/XiriCameraDB"; then
            /emul/irix/usr/sbin/bgicons -icondir "$hosticons/Icons" \
                -icondb "$hosticons/XiriCameraDB" <"$job/camera-icons" \
                >>"$job/bgicons.out" 2>>"$job/camera-icons.err" ||
                echo 'Could not update the IndyCam desktop icon.' >&2
        fi
        if test "$camera_action" = yes && test ! -e "$camera" && test ! -L "$camera"; then
            ln -s "$marker" "$camera"
        fi
    fi
fi
# Keep each vendor logout entry and place the workstation action alongside it.
sed '/f\.exec.*\/usr\/bin\/X11\/endsession/ {
    s|/usr/bin/X11/endsession|/usr/local/bin/xiri-logout|
    a\
        "Shut Down System"              f.exec "/usr/local/bin/xiri-poweroff"
}' \
    /emul/irix/usr/lib/X11/system.4Dwmrc >"$job/4Dwmrc"
observe()
{
    name=$1
    shift
    "$@" >"$job/$name.out" 2>"$job/$name.err" &
    child=$!
    printf '%s\n' "$child" >"$job/$name.pid"
    if wait "$child"; then status=0; else status=$?; fi
    printf '%s\n' "$status" >"$job/$name.exit"
}
if test -r /usr/local/share/xiri/sounds/effects && test -x /usr/local/libexec/xiri/desktop-sound; then
    observe desktop-sound /usr/local/libexec/xiri/desktop-sound &
fi
if test "${XIRI_DROP_BRIDGE:-yes}" = yes; then
    observe drop-bridge /usr/local/libexec/xiri/drop-bridge &
fi
# 4Dwm derives this directory from the display host, display and screen.
# Under xdm our TCP display is normally 127.0.0.1:0, not hostname:0.
display_host=${DISPLAY%%:*}
test -n "$display_host" || display_host=$(hostname)
display_screen=${DISPLAY#*:}
case "$display_screen" in *.*) ;; *) display_screen=$display_screen.0;; esac
saved="$HOME/.desktop-$display_host/$display_screen/4Dwmsession"
restore=no
if test -f "$saved"; then
    restore=yes
    # SGI's recorder advertises its executable alone in WM_COMMAND. On
    # Newport a direct restart bypasses the launcher's local X11 renderer.
    recorder_command='^[[:blank:]]*command[[:blank:]]*"/emul/irix/usr/sbin/mediarecorder[[:blank:]]*"[[:blank:]]*$'
    if test ! -L "$saved" && grep -q "$recorder_command" "$saved" &&
        /usr/local/bin/mediarecorder --xiri-indy-raster; then
        sed -i -e "\|$recorder_command|s|/emul/irix/usr/sbin/mediarecorder|/usr/local/bin/mediarecorder|" \
            "$saved" || echo 'Could not update the saved Indy recorder command.' >&2
    fi
    # Media Player includes the movie pathname after its executable in WM_COMMAND.
    player_command='^[[:blank:]]*command[[:blank:]]*"/emul/irix/usr/sbin/mediaplayer["[:blank:]]'
    if test ! -L "$saved" && grep -q "$player_command" "$saved" &&
        /usr/local/bin/mediaplayer --xiri-indy-raster; then
        sed -i -e "\|$player_command|s|/emul/irix/usr/sbin/mediaplayer|/usr/local/bin/mediaplayer|" \
            "$saved" || echo 'Could not update the saved Indy player command.' >&2
    fi
fi
printf 'mode=%s file=%s\n' "$restore" "$saved" >"$job/restore"
observe wm /emul/irix/usr/bin/X11/4Dwm -launch -display "$DISPLAY" \
    -xrm "*configFile: $job/4Dwmrc" \
    -xrm '*SG_useBackgrounds: true' &
tries=0
until /usr/local/libexec/xiri/x11-check ready; do
    tries=$((tries+1))
    if test "$tries" -ge 60 || test -f "$job/wm.exit"; then
        echo '4Dwm did not publish its root-window property.' >&2
        touch "$job/logout"
        exit 1
    fi
    sleep 1
done
tries=0
# A solid background publishes its description but has no backdrop pixmap.
until xprop -display "$DISPLAY" -root _SGI_DESKS_BACKGROUND _SGI_DESKS_BACKGROUND_DESCRIPTION >"$job/backdrop-ready.txt" 2>&1 &&
    grep -Eq 'pixmap id # 0x[1-9a-f][0-9a-f]*|_SGI_DESKS_BACKGROUND_DESCRIPTION\(STRING\) = "-solid ' "$job/backdrop-ready.txt"; do
    tries=$((tries+1))
    if test "$tries" -ge 60 || test -f "$job/wm.exit"; then
        echo '4Dwm did not publish its background; check the saved background and its resources.' >&2
        touch "$job/logout"
        exit 1
    fi
    sleep 1
done
observe background /emul/irix/usr/sbin/fm -b &
observe toolchest /emul/irix/usr/bin/X11/toolchest -display "$DISPLAY" \
    -geometry +10+10 \
    /usr/local/share/xiri/toolchest.chestrc &
# Toolchest and fm -b are desktop services, not restorable applications.
# Seed application windows only when there is no managed saved session.
if test "$restore" = no || ! /emul/irix/usr/bin/X11/tellwm -t end_session; then
    observe winterm /bin/sh /emul/irix/usr/sbin/winterm -name winterm \
    -title winterm -geometry 80x24+10+180 \
    -e /usr/libexec/xiri-shell &
    observe xclock /emul/irix/usr/bin/X11/xclock -display "$DISPLAY" \
    -update 1 -geometry 180x180+820+20 -bg gray -fg black -bd black -hd black -hl black &
    observe iconcatalog /emul/irix/usr/sbin/iconcatalog -geometry 600x300+400+450 &
fi
wait
