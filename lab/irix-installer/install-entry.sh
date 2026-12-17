#!/bin/sh
# Register the original desktop menu route after the release's installer bootstrap.
set -eu
export PATH=/bin:/usr/bin:/sbin:/usr/sbin
test "$(id -u)" = 0
cd "$(dirname "$0")"
dest=/usr/local/libexec/xiri-software
entry=/emul/irix/usr/sbin/SoftwareManager
test -s /emul/irix/var/inst/hist && test -x /emul/irix/usr/sbin/swmgr
case ${1:-installed} in
    inputs) read -r release rest </var/db/xiri-install/inputs ;;
    installed) read -r release rest </var/db/xiri-install/installed ;;
    *) exit 2 ;;
esac
case "$release" in
    6.5.22f) original=910a9298ef1e48e5ef64b11dc5385094dc9959fe0b7e8f856e3e642d7c5f9c86 ;;
    6.5.30f) original=bebf4a5be084974868685cdd8ca65c3afe8ddf6f9eaf7a7b48b44d9dc1557990 ;;
    *) exit 1 ;;
esac
test -f "$entry" && test ! -L "$entry"
alias=/usr/sbin/SoftwareManager
if test -e "$alias" || test -L "$alias"; then
    test -L "$alias" && test "$(readlink "$alias")" = "$entry" || {
        echo "Local launcher already occupies $alias" >&2; exit 1;
    }
fi
install -d -m 755 "$dest"
if test ! -e "$dest/SoftwareManager.sgi"; then
    test "$(sha256 -q "$entry")" = "$original"
    install -m 555 "$entry" "$dest/SoftwareManager.sgi.new"
    mv "$dest/SoftwareManager.sgi.new" "$dest/SoftwareManager.sgi"
fi
test "$(sha256 -q "$dest/SoftwareManager.sgi")" = "$original"
current=$(sha256 -q "$entry")
if test "$current" != "$original" && ! cmp -s software-manager "$entry"; then
    test -f "$dest/launcher.sha256" && test "$current" = "$(cat "$dest/launcher.sha256")" || {
        echo "Local changes in $entry" >&2; exit 1;
    }
fi
root=/emul/irix
# inst can create /var/tmp as 0755 in its alternate root. Media Recorder
# creates its shared arena there as the desktop user.
scratch=$root/var/tmp
if test ! -e "$scratch" && test ! -L "$scratch"; then
    mkdir -m 1777 "$scratch"
elif test -d "$scratch" && test ! -L "$scratch" &&
    test "$(/usr/bin/stat -f '%u:%Op' "$scratch")" = 0:40755; then
    chmod 1777 "$scratch"
fi
editor=$root/usr/sbin/iconbookedit
test -x "$root/usr/sbin/iconcatalogedit"
if test ! -e "$editor" && test ! -L "$editor"; then
    ln -s iconcatalogedit "$editor"
fi
test -x "$editor" || { echo "Unusable catalog editor: $editor" >&2; exit 1; }
# The Reader launcher uses native /bin/sh and an absolute Adobe pathname.
# Reserve the same alias that the native desktop installer sets up when a
# donor already contains Reader. This disk may acquire it later from a CD.
if test ! -e /usr/adobe && test ! -L /usr/adobe; then
    if test -d /var/db/xiri-install/created; then mkdir -p /var/db/xiri-install/created/usr/adobe; fi
    ln -s "$root/usr/adobe" /usr/adobe
fi
# An earlier installer could record Reader while silently skipping its hook.
reader=/usr/adobe/Acrobat4.0/bin/acroread
icon=$root/usr/lib/desktop/iconcatalog/pages/C/Applications/acroread
if test -x "$root$reader" && test ! -e "$icon" && test ! -L "$icon" &&
    "$root/usr/sbin/versions" -r "$root" acrobat.sw.reader | grep -Eq '^I[[:space:]]+acrobat\.sw\.reader[[:space:]]'; then
    LANG=C chroot "$root" /usr/sbin/iconbookedit -add "Category:File Name:$reader" -syspage Applications
    test -L "$icon"
fi
for file in authorize manage desktop-artwork.sh; do
    install -m 555 "$file" "$dest/$file.new"
    mv -f "$dest/$file.new" "$dest/$file"
done
install -m 555 software-manager "$entry.xiri-new"
mv -f "$entry.xiri-new" "$entry"
sha256 -q "$entry" >"$dest/launcher.sha256.new"
mv "$dest/launcher.sha256.new" "$dest/launcher.sha256"
if test ! -L "$alias"; then ln -s "$entry" "$alias"; fi
"$dest/manage" --repair-artwork
echo 'Software Manager is ready in Toolchest and the DesktopTools catalog.'
