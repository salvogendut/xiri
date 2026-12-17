#!/bin/sh
# One-drive source for install-shared.sh. The trusted local
# plans contain only per-record instructions and checksums, no SGI payload.
set -eu
PATH=/bin:/sbin:/usr/bin:/usr/sbin
export PATH
fail() { echo "xiriprep: $*" >&2; exit 1; }
reader=/usr/local/libexec/xiri/xiri-cd-read
case $1 in
    --check) plan=$2 ;;
    *) plan=$1 ;;
esac
case ${plan##*/} in
    6.5.22f.cds) expected=544340ccb2100220e54143c762e17ded3b30821aa1bef3ee26060cc6eebbb3d7 ;;
    6.5.30f.cds) expected=3601e0b1c4f770b6af4cbacd0f5de2354595e9e051032522988d5fcda3d08736 ;;
    *) fail "unknown CD profile" ;;
esac
test -x "$reader" && test -x /usr/local/libexec/xiri/build-cd-filetypes.sh &&
    test -f "$plan" && test "$(sha256 -q "$plan")" = "$expected" ||
    fail "missing CD tools or incorrect CD plan for ${plan##*/}"
if test "$1" = --check; then
    echo 'Original IRIX CDs required for first installation (media checked during import)'
    awk -F '|' '$1 == "disc" {print "  " $3}' "$plan"
    exit 0
fi
tree=$2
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
"$reader" "$plan" tree - "$tree"
