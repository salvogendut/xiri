#!/bin/sh
# Perform the relevant IRIX filetype post-install work with SGI's own
# compiler, in the precedence order from /usr/lib/filetype/Makefile.
set -eu
export PATH=/bin:/sbin:/usr/bin:/usr/sbin LC_ALL=C LANG=C
umask 022
reference=$1
compiler=/emul/irix/usr/sbin/fftr
types=/emul/irix/usr/lib/filetype
cd "$types"
test -x "$compiler" && test -s "$reference" || exit 1
# As in xiri-update-filetypes, fftr calls this absolute name.
test -e /usr/bin/nawk || test -L /usr/bin/nawk || ln -s awk /usr/bin/nawk
work=$(mktemp -d "$types/.cd-filetypes.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
echo 'Compiling IRIX desktop and device icons'
# The absolute /usr/adm include is outside fftr's visible filetype tree.
# Use a relative include in a private copy and leave the SGI files intact.
mkdir "$work/local"
cp -R local/. "$work/local/"
cp /emul/irix/usr/adm/appletalk/icons/XINETImage.fti "$work/local/iconlib/"
sed 's,/usr/adm/appletalk/icons/XINETImage\.fti,iconlib/XINETImage.fti,g' \
    local/Xinet.image.ftr >"$work/local/Xinet.image.ftr"
(cd "$work/local" && "$compiler" *.ftr -o "$work/local.otr")
for group in install system default; do
    (cd "$group" && "$compiler" *.ftr -o "$work/$group.otr")
done
(cd devices && "$compiler" devices.ftr -o "$work/devices.otr")
(cd vadmin/ports && "$compiler" *.ftr -o "$work/cports.otr")
(cd "$work" && "$compiler" local.otr install.otr system.otr default.otr -o desktop.otr)

# fftr can ignore a missing include and still return success. Check every
# compiled table against the installed-system hashes before replacing any.
tables='local/local.otr install/install.otr system/system.otr default/default.otr devices.otr cports.otr desktop.otr'
for name in $tables; do
    file=$work/${name##*/}
    expected=$(awk -F '|' -v path="/usr/lib/filetype/$name" '$1=="f" && $3==path {print $5}' "$reference")
    if ! test -s "$file" || test "$(sha256 -q "$file")" != "$expected"; then
        echo "xiriprep: unexpected compiled filetype table $name" >&2
        exit 1
    fi
    chmod 555 "$file"
done
for name in $tables; do mv -f "$work/${name##*/}" "$name"; done
