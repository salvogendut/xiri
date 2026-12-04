#!/bin/sh
# Run in the Xiri build Toolbox with a mips64--netbsd tool directory.
set -eu
tools=$(cd "${1:?NetBSD tool directory required}" && pwd)
out=${2:?output ELF path required}
probe=${3:-fullshare}
case "$probe" in
    fullshare|recorder-workers) ;;
    *) echo "Unknown sproc probe: $probe" >&2; exit 2 ;;
esac
case "${4:-o32}" in
    o32) abi=32; n32=0; ld=elf32btsmip; flags=0x20000101 ;;
    n32) abi=n32; n32=1; ld=elf32btsmipn32; flags=0x20000021 ;;
    *) echo "Expected o32 or n32" >&2; exit 2 ;;
esac
src=$(CDPATH='' cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0
for file in "$src/../irix-mmap-local/start.S" "$src/../irix-mmap-local/call.S" \
    "$src/spawn.S" "$src/entry.S" "$src/$probe.c"; do
    "$tools/bin/mips64--netbsd-gcc" -EB -mabi="$abi" -mips3 -msoft-float -mno-abicalls \
        -fno-pic -G0 -ffreestanding -fno-builtin -fno-stack-protector -O2 -Wall -Wextra \
        -Werror -DN32="$n32" -DINDIRECT=0 -c "$file" -o "$tmp/$(basename "$file").o"
done
"$tools/bin/mips64--netbsd-ld" -EB -m "$ld" --build-id=none -z max-page-size=8192 \
    -T "$src/../irix-mmap-local/probe.ld" -o "$tmp/probe" "$tmp"/*.o
# Use the SGI header flags for the selected ABI.
python3 - "$tmp/probe" "$out" "$flags" <<'PY'
from pathlib import Path
import struct
import sys
data = bytearray(Path(sys.argv[1]).read_bytes())
data[7] = 0
struct.pack_into('>I', data, 36, int(sys.argv[3], 0))
p = Path(sys.argv[2])
p.write_bytes(data)
p.chmod(0o755)
PY
