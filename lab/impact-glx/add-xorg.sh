#!/bin/sh
# Stage the corrected sgimips server pair already used by the Indy installer.
# The graphics media builder independently checks both binary digests.
set -eu
[ "$#" -eq 2 ] || {
    echo "usage: $0 XORG_UPDATE_ISO IMPACT_BUNDLE" >&2
    exit 2
}
test "$(sha256sum "$1" | cut -d' ' -f1)" = 01ff0f74533ab37b37082af2b63634c43721cd9564014eedabc4301c9f050ac3 || {
    echo "Expected the Xiri sgimips swrast loader update CD" >&2
    exit 1
}
test -s "$2/SHA256" && test ! -e "$2/server" || exit 1
mkdir "$2/server"
for f in Xorg libglx.so.0; do
    isoinfo -R -i "$1" -x "/$f" > "$2/server/$f"
    test -s "$2/server/$f"
done
(cd "$2" && sha256sum server/Xorg server/libglx.so.0 >>SHA256 && sha256sum -c SHA256)
