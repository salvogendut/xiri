#!/bin/sh
# Build freestanding original-IRIX ABI probes with NetBSD's MIPS toolchain.
set -eu
prefix=${1:?Usage: build-camera-abi.sh MIPS-tool-prefix OUTPUT-DIR}
out=${2:?}
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$out"
for name in o32 n32; do
    case $name in
        o32) abi=32; ld=elf32btsmip; flags=0x20000101 ;;
        n32) abi=n32; ld=elf32btsmipn32; flags=0x20000021 ;;
    esac
    "$prefix-as" -EB -mabi="$abi" -mips3 -msoft-float -G0 \
        -o "$out/start-$name.o" "$src/../irix-hdsp/start.S"
    "$prefix-gcc" -EB -mabi="$abi" -mips3 -msoft-float -mno-abicalls -fno-pic \
        -G0 -O2 -ffreestanding -fno-builtin -fno-stack-protector \
        -fno-tree-loop-distribute-patterns -Wall -Wextra -Werror \
        -c "$src/camera-abi.c" -o "$out/camera-$name.o"
    exe=$out/camera-$name
    "$prefix-ld" -EB -m "$ld" --build-id=none -T "$src/../irix-o32/probe.ld" \
        -o "$exe" "$out/start-$name.o" "$out/camera-$name.o"
    python3 - "$exe" "$flags" <<'PY'
from pathlib import Path
import struct
import sys
exe = Path(sys.argv[1])
data = bytearray(exe.read_bytes())
data[7] = 0
struct.pack_into('>I', data, 36, int(sys.argv[2], 0))
exe.write_bytes(data)
PY
done
