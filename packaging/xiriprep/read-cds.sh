#!/bin/sh
# One-drive source for install-shared.sh. The trusted local
# plans contain only per-record instructions and checksums, no SGI payload.
set -eu
PATH=/bin:/sbin:/usr/bin:/usr/sbin
export PATH
fail() { echo "xiriprep: $*" >&2; exit 1; }
reader=/usr/local/libexec/xiri/xiri-cd-read
software=no
if test "$1" = --software; then software=yes; shift; fi
case $1 in
    --check) plan=$2 ;;
    *) plan=$1 ;;
esac
case ${plan##*/} in
    6.5.22f.cds) expected=aae0bede33d27cb960734560174e4713b27e1cdd71be96ced85b06dbed921c96 ;;
    6.5.30f.cds) expected=bd06b0bedc9128dd30664c2ab81810448d415562a2f8a55aaa5fedfed7350c02 ;;
    *) fail "unknown CD profile" ;;
esac
test -x "$reader" && test -x /usr/local/libexec/xiri/build-cd-filetypes.sh &&
    test -f "$plan" && test "$(sha256 -q "$plan")" = "$expected" ||
    fail "missing CD tools or incorrect CD plan for ${plan##*/}"
if test "$1" = --check; then
    echo 'Original IRIX CDs required for first installation (media checked during import)'
    awk -F '|' -v sw="$software" '$1=="disc" && (sw=="no" || $2~/^(foundation1|overlay[12])$/) {print "  " $3}' "$plan"
    exit 0
fi
tree=$2
if test "$software" = yes; then
    awk -F '|' '$1=="tool" || $1=="part" || ($1=="disc" && $2~/^(foundation1|overlay[12])$/)' \
        "$plan" >"$tree/software.cds"
    plan=$tree/software.cds
fi
device=/dev/cd0h
test -b "$device" || fail "missing EFS CD device $device"
test -t 0 || fail 'use an interactive console for disc changes'
mountpoint=$(mktemp -d /var/run/xiri-cds.XXXXXX)
mounted=no
cleanup() {
    if test "$mounted" = yes; then umount "$mountpoint" || return; fi
    rmdir "$mountpoint"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
while IFS='|' read -r kind key label marker hash; do
    test "$kind" = disc || continue
    while :; do
        printf 'Insert %s in %s and press Return (q to cancel) ' "$label" "$device"
        IFS= read -r reply <&3 || fail 'CD selection cancelled'
        case $reply in
            q|Q) fail 'CD selection cancelled' ;;
        esac
        if ! mount_efs -o ro,nodev,nosuid,noexec "$device" "$mountpoint"; then
            echo "Could not mount $device as EFS. Check the drive and try again." >&2
            continue
        fi
        mounted=yes
        dist=$mountpoint/dist
        if test -d "$dist" && test ! -L "$dist" && test -f "$dist/$marker" &&
            test ! -L "$dist/$marker" && test "$(sha256 -q "$dist/$marker")" = "$hash"; then
            break
        fi
        umount "$mountpoint"
        mounted=no
        echo 'Wrong CD or edition. Try again.' >&2
    done
    "$reader" "$plan" "$key" "$dist" "$tree"
    umount "$mountpoint"
    mounted=no
done 3<&0 <"$plan"
if test "$software" = no; then "$reader" "$plan" tree - "$tree"; fi
