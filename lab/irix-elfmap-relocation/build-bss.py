#!/usr/bin/env python3
"""Package unprivileged o32 and n32 SGI_ELFMAP checks for a XiriBSD guest."""
import argparse
from pathlib import Path
import struct
import tarfile
import tempfile


ROOT = Path(__file__).resolve().parents[2]
DATA = 0x0e020000
# Name, initialized bytes, RW bytes, address, expected success.
CASES = (
    ('partial', 4, 0x2015, DATA, True),
    ('performer', 0x201000, 0x2207229, 0x0e800000, True),
    ('max-rw', 4, 0x3000000, DATA, True),
    ('too-big', 4, 0x3000001, DATA, False),
    ('file', 0x1000001, 0x1000001, DATA, False),
    ('gap', 4, 0x2207229, 0x10100000, False),
    ('badspan', 4, 0x3000000, 0x0f008000, False),
    ('overflow', 4, 0x2207229, 0x7fff0000, False),
    ('no-bss-text', 4, 0x2015, DATA, False),
    ('new-zero', 4, 0x1000001, DATA, True),
    ('small-gap-budget', 4, 0x2015, 0x10000000, False),
    ('max-file', 0x1000000, 0x3000000, DATA, True),
)

CHECK = """set -eu
check() {
    cp "$1" elfmap-input
    chmod 755 elfmap-input
    ./"$abi" > receipt
    test "$(wc -c < receipt)" -eq 48
    fields=$(od -An -tx4 -v receipt | awk '
        NR == 1 && $1 == "58494531" { v0=$3 }
        NR == 2 { print v0,$1,$2 }')
    echo "$abi $1 $fields"
    test "$fields" = "$2"
}
for abi in n32 o32; do
"""


def build(probes, output):
    # Keep the original relocation checkpoint and its manifest intact.
    # Reuse the known function, headers and probe controls in its first page.
    template = (probes/'elfmap-partial').read_bytes()[:0x4000]
    if (struct.unpack_from('>8I', template, 84) !=
            (1, 0x4000, DATA, DATA, 4, 0x2015, 6, 0x4000)
            or struct.unpack_from('>I', template, 388)[0] != 1):
        raise ValueError('unexpected elfmap-partial fixture')
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        lines = [CHECK]
        for name, filesz, memsz, address, valid in CASES:
            data = bytearray(template)
            struct.pack_into('>4I', data, 92, address, address, filesz, memsz)
            if name == 'no-bss-text':
                struct.pack_into('>I', data, 72, 0x1400)
            if not valid:
                # Return the syscall result without touching the mapping.
                struct.pack_into('>I', data, 388, 0)
            with (root/name).open('wb') as stream:
                stream.write(data)
                stream.write(b'\x3c' * filesz)
                stream.write(b'\xa5' * 256)  # must never appear in the BSS
            expected = '0e000000 00000000 00000001' if valid else '00000008 00000001 00000000'
            lines.append(f'    check {name} "{expected}"\n')
        (root/'check.sh').write_text(''.join(lines) + 'done\necho ALL_PASS\n')
        with tarfile.open(output, 'x:gz') as archive:
            for abi in ('n32', 'o32'):
                archive.add(probes/('elfmap-' + abi), arcname=abi)
            for path in sorted(root.iterdir()):
                archive.add(path, arcname=path.name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probes', type=Path, default=ROOT/'.work/irix-elfmap-relocation/probes')
    parser.add_argument('output', type=Path, help='new .tgz file')
    args = parser.parse_args()
    build(args.probes, args.output)
