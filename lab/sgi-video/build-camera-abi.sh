#!/bin/sh
# Build freestanding original-IRIX ABI probes with NetBSD's MIPS toolchain.
set -eu
prefix=${1:?Usage: build-camera-abi.sh MIPS-tool-prefix OUTPUT-DIR}
out=${2:?}
src=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$out"
for name in o32 n32; do
    case $name in
        o32) abi=32; n32=0; ld=elf32btsmip; flags=0x20000101 ;;
        n32) abi=n32; n32=1; ld=elf32btsmipn32; flags=0x20000021 ;;
    esac
    "$prefix-as" -EB -mabi="$abi" -mips3 -msoft-float -G0 \
        -o "$out/start-$name.o" "$src/../irix-hdsp/start.S"
    for source in camera-abi.c dm-pool.c dm-peer.c ../irix-mmap-local/call.S; do
        object=$(basename "$source")
        "$prefix-gcc" -EB -mabi="$abi" -mips3 -msoft-float -mno-abicalls -fno-pic \
            -G0 -O2 -ffreestanding -fno-builtin -fno-stack-protector \
            -fno-tree-loop-distribute-patterns -Wall -Wextra -Werror -DN32="$n32" -DINDIRECT=0 \
            -c "$src/$source" -o "$out/$object-$name.o"
    done
    exe=$out/camera-$name
    "$prefix-ld" -EB -m "$ld" --build-id=none -T "$src/../irix-o32/probe.ld" \
        -o "$exe" "$out/start-$name.o" "$out/camera-abi.c-$name.o" "$out/dm-pool.c-$name.o" "$out/dm-peer.c-$name.o" "$out/call.S-$name.o"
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
