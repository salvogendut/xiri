#!/bin/sh
# Called on a fresh private IP30 overlay after prepare-disk.sh checks the CD.
set -eu
cd /cdrom
root=/emul/irix
catalog=$root/usr/lib/desktop/iconcatalog/pages/C/Demos
test -L "$catalog/maze"
test -d demos/usr/demos/Inventor
test -d demos/usr/demos/Performer

# Install only the release-specific names in the checked CD manifest.
list=$(mktemp /var/tmp/impact-demos.XXXXXX)
trap 'rm -f "$list"' EXIT
sed -n 's|^SHA256 (demos/\(usr/[^)]*\)) = .*|\1|p' SHA256 >"$list"
test -s "$list"
while IFS= read -r path; do
    file=$root/$path
    if [ -L "$file" ] || { [ -e "$file" ] && ! cmp -s "demos/$path" "$file"; }; then
        echo "Unexpected vendor file $file" >&2
        exit 1
    fi
    case "$path" in
        usr/lib32/*|usr/sbin/*|usr/demos/*/bin/*|usr/demos/Inventor/*|*/sphere_demo) mode=555 ;;
        *) mode=444 ;;
    esac
    mkdir -p "${file%/*}"
    install -m "$mode" "demos/$path" "$file"
done <"$list"

# Performer needs a writable IRIX /usr/tmp. Keep its temporary files inside
# the emulation root. The lab disk has no system-wide /usr/tmp.
mkdir -p "$root/var/tmp"
chmod 1777 "$root/var/tmp"
ln -s ../var/tmp "$root/usr/tmp"

# Inventor's SoText2 path needs the IRIX outline font and iconv table.
modstat | grep -q '^compat_irix_o32 ' || modload compat_irix_o32
(
    cd "$root/usr/lib/iconv"
    test ! -e iconvtab && test ! -L iconvtab || exit 1
    "$root/usr/sbin/iconv_comp" spec/* > iconvtab
    test -s iconvtab
    chmod 444 iconvtab
)

set -- noodle SceneViewer texture perfly
if [ -f demos/usr/demos/OCTANE2/Sphere/sphere_demo ]; then
    set -- "$@" OctaneIntro Shuttle Sphere VKI
fi
bin=$root/usr/demos/xiri
mkdir "$bin"
for name do
    install -m 555 impact/launch-demo "$bin/$name"
    ln -s "/usr/demos/xiri/$name" "$catalog/$name"
done
echo IP30_DEMOS_INSTALLED
