# Octane HQ4 desktop uploads

The NetBSD framebuffer driver can now send a rectangle of pixels to
IMPACT through HQ4 DMA. A 640×384 colour image reached the screen in
about half the time on both emulated Octanes. Raising winterm in 4Dwm
took about 23% less time. File Manager took about the same time as before.
The driver keeps the existing polling interval.

For the latest Octane launchers including 3D, see [IMPACT and Inventor Maze](2026-12-18-octane-glx.md).
The disks below remain the 2D comparison point.

## Try the private disks

Run one of these commands from the Xiri checkout on the test workstation.

| Desktop | IRIS launcher | Screenshot |
| --- | --- | --- |
| 6.5.22 on Solid IMPACT | `.work/native/xiri-ip30-hq4-6.5.22-20261218/run-iris.sh` | [4Dwm](2026-12-18-octane-uploads-6.5.22.png) |
| 6.5.30 on High IMPACT | `.work/native/xiri-ip30-hq4-6.5.30-20261218/run-iris.sh` | [4Dwm](2026-12-18-octane-uploads-6.5.30.png) |

Press **Ctrl+P** if IRIS starts paused. At xdm, enter `xiritest` for both
fields to use 4Dwm or `netbsdtest` for both to use ctwm. Try covering and
uncovering winterm with File Manager, then moving a window over the
textured desktop. Run `vmstat -ev | grep '^hq4fb0 '` in a terminal before
and after to see what the driver sent. An individual fill or a small
cursor change can leave both DMA counters unchanged.

The [previous launchers and their manual overlays](2026-12-18-octane-session.md)
are still available. Keep each overlay with its own disk. The new disks
use the same parent CHDs, native Xorg, SGI files, desktop configuration
and loader as the previous pair. The kernel and matching
`compat_irix_o32` module are the only changed components in the installation
records. These are private lab upgrades. The installer ISO targets Indy.

## What changed

The [earlier diagnostic](2026-12-18-octane-hq4-dma.md) proved that HQ4 can
read through a page list on XIO. The [desktop driver](https://github.com/salvogendut/NetBSD-xiri/blob/79c72e675119a92e197e3c31a2fcdc72d0dd6585/sys/arch/sgimips/dev/hq4fb.c)
now shares that transfer code. It compares 32-pixel spans across 16 rows
at a time. At least four spans must have changed, and they must cover
at least half their bounding rectangle. This avoids copying large clean
areas between isolated changes.

The worker takes a snapshot and issues one hardware fill if the rectangle
is uniform. Otherwise it converts XRGB to ABGR in a private 80 KiB band.
A 4 KiB page list maps the band to HQ4. The worker waits for the FIFO,
host and raster interfaces before reusing the band. It compares the
next frame with the snapshot it actually submitted, so updates from Xorg
during the transfer remain detectable. Xorg and wscons still map only the
ordinary framebuffer.

Startup, tiny changes and sparse updates retain programmed I/O (PIO).
If the DMA pool cannot be set up, the driver continues with individual
spans. If the device stops responding after a submission, the worker
stops and leaves its buffer wired. Use the serial console to shut down.
[NetBSD driver notes](https://github.com/salvogendut/NetBSD-xiri/blob/9d4b5a778a3d4921386c4ed67ff99eef6e0f203c/xiri/platforms/ip30/HQ4-DMA) ·
[Issue 22](https://github.com/salvogendut/NetBSD-xiri/issues/22)

## Pixel and timing checks

[Mixed-colour test frame](2026-12-18-octane-uploads.png) ·
[Samples, counters and hashes](2026-12-18-octane-uploads.json)

The [guest program](../../lab/ip30-impact/uploads.c) writes through
`/dev/ttyE0` in the same mapped mode as wsfb. The [host checker](../../lab/ip30-impact/uploads.py)
constructs its own RGB reference and compares fresh IRIS scanout with
it. Eight complete 1280×1024 frames per timing run matched on the original
kernel, the PIO control and the DMA kernel on both boards. The 413×239
upload at (117,203) also produced the exact PNG from the independent
page-list test. Further operations changed the first and last pixels,
a 13-pixel strip, a rectangle ending at the bottom right and a solid
640×64 region. This checks both changed pixels and previously drawn
areas outside each update.

A [follow-up test](https://github.com/salvogendut/xiri/commit/fde0c218a19a835004595841f301c37ff3f00561)
adds a ninth frame after timing. It changes pixels 0, 426, 853 and
1279 on row 128. Four changed spans meet the count threshold but
cover only a tenth of the row. Each new driver run used four PIO
spans and zero DMA bytes for this update. All nine frames matched the
original driver on both boards with DMA enabled and disabled.

The timed test alternates a colour image and its inverse. Each sample
starts at the serial trigger, after the guest has prepared the image.
It ends when all 245,760 pixels in the captured rectangle match. The
first upload warms the path. The table gives medians of the next seven.

| 640×384 update | Original kernel | PIO control | DMA |
| --- | ---: | ---: | ---: |
| 6.5.22, Solid IMPACT | 211.39 ms | 208.87 ms | 104.47 ms |
| 6.5.30, High IMPACT | 213.24 ms | 211.58 ms | 103.18 ms |

Including warm-up, each control issued 61,440 PIO spans. Each DMA run
sent 7,864,320 bytes in 192 transfers. That reduces FIFO readiness
checks from 7,680 to 24 per image. The FIFO never needed a delayed
retry in these runs. The DMA completion loop recorded 363 delayed polls
on Solid and 358 on High. The solid rectangle used four hardware fills,
and the three tiny changes each used one PIO span.

The [4Dwm test](../../lab/ip30-impact/redraw.py) raises each window
seven times after warming up both. It measures button-down to at least
99% coverage of the same 304×40 overlap. This includes scheduling, the
window manager, Xorg, driver polling and host capture.

| Window | Original kernel | DMA kernel |
| --- | ---: | ---: |
| Solid IMPACT, File Manager | 207.14 ms | 205.45 ms |
| Solid IMPACT, winterm | 273.69 ms | 212.29 ms |
| High IMPACT, File Manager | 208.32 ms | 207.74 ms |
| High IMPACT, winterm | 273.20 ms | 210.71 ms |

All paths sleep for `max(1, hz / 10)` ticks after each pass. The tests
use the same IRIS build, one R10000, 512 MiB and the same desktop layout
per release. The samples include host polling and scheduling noise.
Some guest boots overlapped. These are wall-clock observations on one
host. Physical hardware, VPro, 3D rendering and refresh tuning remain
outside this comparison.

## Recovery and desktop checks

The standalone fill and DMA diagnostics passed on both boards. The DMA
diagnostic also reached the serial shell and halted with no IMPACT widget.
The installed disks repeated all eight full-frame comparisons with the
same hashes. Each run checked 8,944 Xlib pixels, typing, motion, all
three mouse buttons, console restoration and scrolling. In the separate
window timings the framed console had zero mismatched border pixels,
and both desktop sessions returned to xdm.

We checked each packaged disk on three consecutive boots with a
private overlay. Each boot verified the installed kernel, loader and
module, a clean root filesystem, the xdm logo and completed DMA transfers.
Here are the upload counts at the greeter.

| Board | First boot | Reboot with Ethernet | Reboot without Ethernet |
| --- | ---: | ---: | ---: |
| Solid IMPACT | 1,334 | 1,377 | 1,213 |
| High IMPACT | 1,263 | 1,370 | 1,295 |

* On first boot we opened SGI Clock, used the CD-ROM icon, ran Qix in
  Demo and on idle, woke the display and checked Qix at the next login.
  As `xiritest` we cancelled shutdown from one menu and confirmed from
  the other. IRIS recorded both power-offs.
* The two connected boots each transferred 32 MiB in each direction
  without interface errors. The second verified the file from the first.
  All six boots tested serial input at three speeds.
* Both reboots retained the clock setting without network time service.
  The connected and disconnected tests each ran 4Dwm and native ctwm
  at 1280×1024, logged out to the greeter and halted cleanly.

The original and replacement disks both logged the
`savecore` warning `_dumpdev not in namelist`. No kernel panic or
graphics timeout occurred during these desktop checks.

Two disposable builds exercised failures. On Solid IMPACT we forced the
pool setup to fail after the page table was synchronized. The kernel
unwound the mapping and completed the same pixel tests, Xorg input and
console checks entirely in PIO. On High IMPACT we forced the DMA busy
test to keep returning busy. IRIS logged one submission. After 10,000
failed polls the worker stopped with zero completed transfers. The
serial shell remained available for shutdown. Neither fault is present
in the packaged kernel.

The first serial test reported no UART receive interrupts. The original
desktop kernel reproduced that result. The combined wsdisplay and
serial console can poll the UART. The updated NetBSD probe opens
`/dev/ttyC0` directly on these systems before checking the receive and
transmit interrupt counts. It still tests writing to `/dev/console`.

## Reproduce the comparison

Use the [Xiri lab tools](https://github.com/salvogendut/xiri/commit/fde0c218a19a835004595841f301c37ff3f00561),
the [NetBSD changes](https://github.com/salvogendut/NetBSD-xiri/blob/9d4b5a778a3d4921386c4ed67ff99eef6e0f203c/xiri/platforms/ip30/HQ4-DMA),
the existing sgimips cross-toolchain and [IRIS `4d7666d9`](https://github.com/salvogendut/iris/commit/4d7666d9fe89ac0dcd955368b814309cfc8e563c)
with `jitv2,rex-jit`. The following commands use the owner's workstation
paths. They require Python 3.11 or later with Pillow, `genisoimage`,
GNU `cp`, local sockets and a serial Octane NVRAM with `console=d`.
Use a short work path for the monitor socket. Each test copies the
disk and firmware and uses its own writable overlay. The commands
assume the two checkouts contain the linked changes. The host checks
passed all 165 Xiri tests and 18 NetBSD platform tests.

```sh
set -eu
src=$(cd ../NetBSD-xiri && pwd)
tools="$PWD/.work/netbsd-octane-build/tools"
emu="$PWD/.work/emulators/iris-xiri-4d7666d9/accelerated"
fw="$PWD/.work/octane-m4a-phys-readonly-20261116"
base="$PWD/.work/octane-io-20261218"
work=$(mktemp -d "$PWD/.work/hq4.XXXXXX")
export IRIS_NO_IDLE=1 IRIS_REX_JIT_PROFILE="$work/rex-profile.bin"
unset IRIS_CHD_DIFF_DIR
conf="$src/sys/arch/sgimips/conf"
printf '%s\n' 'include "arch/sgimips/conf/XIRI_IP30_DESKTOP"' \
    'no options IMPACT_DMA' >"$work/PIO"
sh lab/ip28-kernel/build.sh "$src" "$tools" "$work/dma" "$conf/XIRI_IP30_DESKTOP"
sh lab/ip28-kernel/build-module.sh "$src" "$tools" "$work/dma"
sh lab/ip28-kernel/build.sh "$src" "$tools" "$work/pio" "$work/PIO"
sh lab/ip28-kernel/build.sh "$src" "$tools" "$work/probe" "$conf/XIRI_IP30_HQ4_DMA"
sh lab/ip28-kernel/build.sh "$src" "$tools" "$work/fill" "$conf/XIRI_IP30_HQ4_FILL"
mkdir "$work/legacy"
cp "$base/netbsd" "$work/legacy/netbsd"
for mode in pio dma probe fill; do
    cp "$work/$mode/kernel/netbsd" "$work/$mode/netbsd"
done
for release in 6.5.22 6.5.30; do
    case "$release" in
        6.5.22) board=solidimpact ;;
        6.5.30) board=highimpact ;;
    esac
    disk="$PWD/.work/native/xiri-ip30-session-$release-20261218/netbsd-xiri.chd"
    for mode in fill probe legacy pio dma; do
        case "$mode" in
            fill) set -- --rectangle ;;
            probe) set -- --dma ;;
            *) set -- --xorg --check-frame --uploads "$mode" ;;
        esac
        python3 lab/ip30-impact/check.py "$@" --netbsd "$src" \
            --emulator "$emu" --kernel "$work/$mode/netbsd" --firmware "$fw" \
            --board "$board" --disk "$disk" --output "$work/$release-$mode"
    done
done
python3 lab/ip30-impact/check.py --dma --netbsd "$src" --emulator "$emu" \
    --kernel "$work/probe/netbsd" --firmware "$fw" --board none \
    --disk "$PWD/.work/native/xiri-ip30-session-6.5.22-20261218/netbsd-xiri.chd" \
    --output "$work/no-impact"
```

For the optional fault checks, work in **separate disposable builds**.
In `hq4fb_dma_init` replace the `!hq4_dma_pool(...)` condition with
`true` and run `--xorg --check-frame --uploads pio`. For the other fault,
make the success condition in `hq4_wait` additionally require
`reg != IMPACTSR_DMABUSY`. Use `check.py` with the same High IMPACT inputs
and no drawing or Xorg option so the serial shell can still be checked.
Check the timeout message in `serial.log` and count `mgras: DMA write`
lines in `emulator.log`. Discard both fault builds.

## Build and check the desktop disks

To rebuild the disks, prepare a directory with the new kernel and
matching module alongside the original loader. The variables here
continue from the comparison above.

```sh
mkdir "$work/parts"
cp "$work/dma/netbsd" "$work/dma/module/compat_irix_o32.kmod" \
    "$base/ip30boot" "$work/parts/"
export IP30_BUILD="$work/parts"
```

Run the [session rebuild](2026-12-18-octane-session.md#rebuild-on-the-test-workstation)
in a subshell with that environment so that its `work` variable stays
local. Use the same two Octane I/O parents and the matching SGI media.
Record the resulting disk directories before exiting the subshell.

To retest the packaged disks on this workstation, run the commands below
from Xiri. For a fresh build, set `parts` to the directory you passed as
`IP30_BUILD` and `new` to the release's new disk directory. Each kernel
and module must match the hashes in its disk's `installation.json`.

```sh
set -eu
src=$(cd ../NetBSD-xiri && pwd)
emu="$PWD/.work/emulators/iris-xiri-4d7666d9/accelerated"
base="$PWD/.work/octane-io-20261218"
parts="$PWD/.work/octane-hq4-uploads-20261218"
work=$(mktemp -d "$PWD/.work/hq4-check.XXXXXX")
export IRIS_NO_IDLE=1 IRIS_REX_JIT_PROFILE="$work/rex-profile.bin"
unset IRIS_CHD_DIFF_DIR
for release in 6.5.22 6.5.30; do
    case "$release" in
        6.5.22) board=solidimpact ;;
        6.5.30) board=highimpact ;;
    esac
    old="$PWD/.work/native/xiri-ip30-session-$release-20261218"
    new="$PWD/.work/native/xiri-ip30-hq4-$release-20261218"
    for mode in legacy dma; do
        if [ "$mode" = legacy ]; then
            bundle="$old"
            kernel="$base/netbsd"
            module="$base/compat_irix_o32.kmod"
        else
            bundle="$new"
            kernel="$parts/netbsd"
            module="$parts/compat_irix_o32.kmod"
        fi
        python3 lab/ip30-impact/disk.py qualify --measure-redraw \
            --frame-netbsd "$src" --board "$board" --emulator "$emu" \
            --firmware "$bundle" --disk "$bundle/netbsd-xiri.chd" \
            --kernel "$kernel" --module "$module" --loader "$base/ip30boot" \
            --output "$work/windows-$mode-$release"
    done
    python3 lab/ip30-impact/check_io.py --bundle "$new" --emulator "$emu" \
        --size-mib 32 --require-dma --output "$work/io-$release"
done
```
