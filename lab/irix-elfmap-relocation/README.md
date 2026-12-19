# ELF-map collision relocation

This checkpoint adds bounded relocation to `SGI_ELFMAP`. Original xclock asks
for libXmu addresses occupied by libXaw. The mapper keeps requested load
addresses when free; otherwise it finds one free span for the two segments and
applies a common displacement. It leaves caller headers and existing mappings
unchanged. The runtime performs ELF symbol relocations itself.

The historical NetBSD topic branch was `xiri/irix-elfmap-relocation`, based on the SIOCNREAD
checkpoint. Existing file, permission, segment, address-range, resource-limit
and single-thread restrictions remain. The search starts at `0x04000000` and
ends at `0x40000000`; gaps remain unmapped. Occupation of only the original
inter-segment gap does not force relocation. A failed insertion still rolls
back only newly owned mappings; an arbitrary ENOMEM does not trigger a retry.

The original assembly fixtures cover o32 and n32, root and uid 1234. They check
executable bytes, initialized data, partial/full/pure BSS, RX/RW/BSS collisions,
repeated competing maps, an occupied fallback address, gap-only occupation,
header immutability, preserved sentinels, differing alignments, upper addresses,
text/gap faults, and the preceding mapper's rejection cases. Records include
alignment residue rather than assuming the original kernel obeys our stricter
rule. See [reference.json](reference.json) for the original-system observations.

```sh
PYTHONDONTWRITEBYTECODE=1 python3 scripts/build-irix-elfmap-relocation.py
PYTHONDONTWRITEBYTECODE=1 python3 scripts/probe-irix-reference-elfmap-relocation.py
```

Build LP64 and o32 kernels **sequentially**, with two compiler jobs. Use the
[SIOCNREAD build procedure](../irix-siocnread/README.md), substituting
`netbsd-irix-elfmap-relocation-build`, `XIRI_IRIX_ELFMAP_RELOCATION` and
`mips64eb`; for o32 substitute `netbsd-irix-elfmap-relocation-o32-build`,
`XIRI_IRIX_ELFMAP_RELOCATION_O32` and `mipseb`. The two baseline JSON files pin
clean source, configuration, emulator and kernel bytes.

```sh
PYTHONDONTWRITEBYTECODE=1 python3 scripts/probe-irix-elfmap-relocation.py \
  --seed-directory .work/irix-xclock/runs/ci-0xaicapn
# Repeat with --mode ordinary and, separately, --kernel-abi o32.
# Focused RLIMIT_AS checks can be repeated with --limits-only.
```

The harness clones a stopped SIOCNREAD xclock disk, verifies inherited inputs,
installs the matching kernel, and brackets tests with native and original
vendor runtime controls. LP64 runs try original analog/digital xclock as both
identities with native X controls. Ten-second termination is intentional.
Window trees and XWD frames are captured inside the guest before downloading.
Vendor bytes, raw traces and screenshots remain in ignored `.work`.

The original IRIX guest cannot establish the 960 MiB `/dev/zero` mapping used
by the no-free-span case. That setup failure is retained and excluded from ABI
comparison. NetBSD can establish it and test its bounded search. RLIMIT_AS
checks must account for the reserved stack span, including inaccessible stack
pages: 120 MiB on the LP64 kernel and 32 MiB on o32. The native limit helper
allows 8 MiB above that reservation, then attempts a 16 MiB ELF data mapping.

Keep at most four IRIS instances and stop all owned instances afterward. No
leaked IRIX source is used: the evidence comes from original binaries and original
synthetic fixtures, plus the licensed historical NetBSD mapper and current UVM.

## Mapping while an n32 worker runs

[threaded.c](threaded.c) creates a worker through the IRIX ABI. Parent and
worker each load the same synthetic library four times at the same preferred
address. The parent calls the mapped code, examines the data and BSS, and
sets a different marker in each mapping. All eight markers must survive a
rejected request whose file offset is past EOF.

Build the probe from the Xiri checkout with the NetBSD sgimips cross tools.

```sh
tc="$tools/bin/mips64--netbsd"
"$tc-gcc" -std=c11 -O2 -Wall -Wextra -Werror -EB -march=mips3 -mabi=n32 \
    -mno-abicalls -fno-pic -G0 -ffreestanding -fno-stack-protector \
    -c lab/irix-elfmap-relocation/threaded.c -o threaded.o
"$tc-ld" -EB -m elf32btsmipn32 --build-id=none -z max-page-size=8192 \
    -T lab/irix-prda/probe.ld threaded.o -o thread-map
```

Copy `thread-map` and the executable `elfmap-full-and-tail` from the existing
fixture builder into the same guest directory. From that directory run
`timeout -k 2 20 ./thread-map` as an ordinary user. A pass prints the
eight-map result and exits zero. Exit 5 means at least one map failed. Exit
9 means a previous mapping lost its marker.

The optional `-DTEST_READ_ERROR` build also checks rollback after the text
and anonymous data tail have already been mapped. It needs a separate test
module. In a private build of `irix_o32_elfmap`, return `EIO` in place of
the `vmcmd_readvn` call when `cmd->ev_len == 0x1003`. The fixture first
requests this tail and checks the error, then requests the full 0x1004-byte
tail at the same preferred address. If either extent leaked, the second
request relocates and the test exits 11.


Qualification: [576 checks and original xclock windows](../../docs/results/2026-10-31-irix-elfmap-relocation.md).

## Large writable segments in Performer

The [Octane demos](../../docs/results/2026-12-19-octane-materials.md)
use a newer mapper. The 6.5.30 `libpf.so.9` segment contains about 2 MiB
of initialized data and just over 32 MiB of BSS. The old `oversized`
case has four initialized bytes and a memory size of 16 MiB plus one
byte. It now succeeds. The historical manifests above retain their
original expectations.

Generate the relocation probes as above, then build a separate archive
using those two executables and the header from `elfmap-partial`.

```sh
python3 lab/irix-elfmap-relocation/build-bss.py .work/bss.tgz
```

Copy the archive to a disposable XiriBSD guest with the matching module
loaded. From a normal account, extract it into an empty directory on
an executable filesystem with 64 MiB free and run `sh check.sh`.
Expect 12 results per ABI and `ALL_PASS`. The probe executes the mapped
text, checks every initialized byte and reads every byte of the zero
tail. Invalid inputs must return `ENOEXEC`. Cases cover both size limits,
file bytes versus zero fill, excessive gaps, address overflow and an
invalid zero tail on executable text.
The checked runs include both NetBSD kernel ABIs, eight original clock windows,
and six separately repeated resource-limit cases. Timekeeping was open at
this checkpoint; the later [time lab](../irix-time/README.md) now qualifies
current UTC time, advancement and redraw with the original xclock.

The later [subpage mapper](../irix-elfmap-subpage/README.md) retains these fixtures and qualifies the additional 4 KiB data boundaries encountered by original 4Dwm.

Active development now uses the consolidated [`xiri` branches](../../docs/FORKS.md).
The former topic names in this lab are historical labels; fetch `xiri` and
check out the exact pinned commit to reproduce this checkpoint.
