#!/bin/sh
# Add the SGI package tools to a prepared desktop without importing a second
# desktop or copying the donor's list of installed products.
set -eu
PATH=/bin:/usr/bin:/sbin:/usr/sbin
export PATH
umask 022
state=/var/db/xiri-install
root=/emul/irix
reader=/usr/local/libexec/xiri/read-cds.sh
fail() { echo "xiriprep: $*" >&2; exit 1; }
test "$(id -u)" = 0 && test -f "$state/installed" &&
    test "$(stat -f '%u:%Lp' "$state")" = 0:700 &&
    cmp -s "$state/installed" "$state/inputs" &&
    cmp -s "$state/installed" "$root/.xiri-install-inputs" &&
    cmp -s "$state/installed" /usr/local/share/xiri/fonts/.xiri-install-inputs ||
    fail 'prepare the shared desktop first'
read -r release rest <"$state/installed"
case $release in 6.5.22f|6.5.30f) ;; *) fail "no matching Software Manager CD set for $release" ;; esac
if test -s "$root/var/inst/hist" && test -e /usr/local/libexec/xiri-software/manage; then
    test -x /usr/local/libexec/xiri-software/manage &&
        test /usr/sbin/SoftwareManager -ef "$root/usr/sbin/SoftwareManager" ||
        fail 'preserving an existing SGI package database without a registered launcher'
    echo 'Software Manager is already installed.'
    exit 0
fi
if test -s "$root/var/inst/hist" && test ! -f "$root/var/inst/xiri-base/commands"; then
    fail 'preserving an existing SGI package database'
fi
plan=/usr/local/share/xiri/plans/$release.cds
"$reader" --software --check "$plan"
test "$1" = no || exit 0
shlock -f "$state/lock" -p $$ || fail 'another desktop installation is running'
work=
restart=no
cleanup() {
    if test -n "$work"; then rm -rf "$work"; fi
    rm -f "$state/lock"
    if test "$restart" = yes; then /etc/rc.d/xiri_cdrom start; fi
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
for marker in removing upgrading cd-inst; do
    test ! -e "$state/$marker" && test ! -L "$state/$marker" || fail "pending operation: $marker"
done
for dir in sbin usr usr/sbin var var/inst; do
    test ! -L "$root/$dir" || fail "unexpected directory link: $root/$dir"
done
work=$(mktemp -d "$state/software.XXXXXX")
if /etc/rc.d/xiri_cdrom status >/dev/null 2>&1; then
    /etc/rc.d/xiri_cdrom stop
    restart=yes
fi
"$reader" --software "$plan" "$work"
# Preflight all destinations before adding a single file. Retry can reuse
# byte-identical tools from an interrupted import.
tools() {
    while IFS='|' read -r kind disc image start size stored name hash mode dest; do
        test "$kind" = tool || continue
        if test -e "$dest" || test -L "$dest"; then
            test -f "$dest" && test ! -L "$dest" && cmp -s "$dest" "$work$dest" ||
                fail "preserving local file $dest"
        elif test "$1" = install; then
            mkdir -p "${dest%/*}"
            install -m "$mode" "$work$dest" "$dest"
        fi
    done <"$work/software.cds"
}
tools check
tools install
cp "$state/inputs" "$work/inst/.xiri-install-inputs"
/bin/sh /usr/local/libexec/xiri/software/prepare-live-base.sh --staged "$work/inst"
