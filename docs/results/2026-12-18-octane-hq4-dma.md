# Octane IMPACT transfer from NetBSD memory

![Captured Octane scanout with the DMA test pattern](2026-12-18-octane-hq4-dma.png)

The Octane can transfer a 32-bit image from NetBSD memory to IMPACT
through HQ4. The four captures were byte-identical. This establishes
the transfer path in IRIS. The [desktop follow-up](2026-12-18-octane-uploads.md) uses the same
transfer code in the framebuffer driver and compares window redraw times.

## What we learned from the Xorg driver

The [IMPACT driver maintained by René Rebe](https://github.com/rxrbln/xf86-video-impact/blob/88250dcc43a4782835cd23cba7df1071661a5f10/src/impact_shadow.c#L326-L352)
uses DMA for 32-bit Octane updates. Its Indigo2 path selects programmed
I/O for small updates. That distinction suggested testing a single
Octane rectangle with a real source pitch and page list. Our
[diagnostic kernel](https://github.com/salvogendut/NetBSD-xiri/blob/c7ade7a08806da1acb2902443d9c7bea0590b12e/sys/arch/sgimips/dev/hq4_dma_probe.c)
uses NetBSD's existing IMPACT helpers, `bus_dma` and the HQ4 mapping
port. The [IRIS HQ4 test](https://github.com/techomancer/iris/blob/cd6fbc9be254e2b73fee14346568de28564deec2/src/dev/mgras/hq4.rs#L1892-L1939)
provided an independent check on the page table and HEART addressing.
[Other SGI driver references](../SGI-DRIVER-REFERENCES.md)

## Pixel checks

The [earlier PIO test](2026-11-23-octane-rectangle.md) fills a solid
rectangle. Here the kernel first clears the display to `#21354b` with
PIO. It then submits one 394,828-byte DMA upload at (117,203). Each
413-pixel row contains 1,652 bytes of ABGR pixel data and 140 bytes of
padding. Pixel values depend on both coordinates. The first row crosses a
4 KiB page boundary after three pixels. The 106 source pages are mapped
in reverse order to expose a device that ignores the page list.

The checker captures a fresh 1280×1024 frame at the native single-user
prompt. It compares all 98,707 interior pixels against the expected
per-channel values and checks that all 1,212,013 exterior pixels retain
the original background. The serial submission message, the emulator
transfer trace and the pixel comparison are separate observations.

| SCSI root | Solid IMPACT errors inside / outside | High IMPACT errors inside / outside |
| --- | ---: | ---: |
| 6.5.22 | 0 / 0 | 0 / 0 |
| 6.5.30 | 0 / 0 | 0 / 0 |

Without graphics, the control boot reported zero boards and issued no
upload. Both standard PIO checks still passed. Asking the DMA checker
to validate the solid PIO frame flagged every interior pixel. The
reverse check failed in the same way, with zero exterior errors.
[Per-run results and hashes](2026-12-18-octane-hq4-dma.json)

The release labels identify the disk contents. Each test booted a
NetBSD 11.99.11 diagnostic kernel over TFTP on a single R10000 with
512 MiB, mounted the private root read-only and returned to the PROM
after clean shutdown. All checks used [IRIS `4d7666d9`](https://github.com/salvogendut/iris/commit/4d7666d9fe89ac0dcd955368b814309cfc8e563c).
Current IRIS places primary IMPACT at XIO port 12. For older single-board
builds use `--widget 11`. The first trial caught that inventory change
even though the scanout matched.

## Reproduce

Use the NetBSD diagnostic revision above and Python 3.11 or later with
Pillow. Use a short fresh path for the monitor socket and a serial
Octane NVRAM with `console=d`. The two disk paths are the separate
[December 18 desktop bundles](2026-12-18-octane-io.md).

```sh
set -eu
src=$(cd ../NetBSD-xiri && pwd)
tools="$PWD/.work/netbsd-octane-build/tools"
emu="$PWD/.work/emulators/iris-xiri-4d7666d9/accelerated"
firmware="$PWD/.work/octane-m4a-phys-readonly-20261116"
work=$(mktemp -d "$PWD/.work/hq4.XXXXXX")
export IRIS_NO_IDLE=1 IRIS_REX_JIT_PROFILE="$work/rex-profile.bin"
unset IRIS_CHD_DIFF_DIR
sh lab/ip28-kernel/build.sh "$src" "$tools" "$work" \
    "$src/sys/arch/sgimips/conf/XIRI_IP30_HQ4_DMA"
mkdir "$work/tftp"
cp "$work/kernel/netbsd" "$work/tftp/netbsd"
for release in 6.5.22 6.5.30; do
    for board in solidimpact highimpact; do
        python3 lab/ip30-impact/check.py --dma --board "$board" \
            --netbsd "$src" --emulator "$emu" --kernel "$work/tftp/netbsd" \
            --firmware "$firmware" \
            --disk "$PWD/.work/native/xiri-ip30-io-$release-20261218/netbsd-xiri.chd" \
            --output "$work/$release-$board"
    done
done
python3 lab/ip30-impact/check.py --dma --board none --netbsd "$src" \
    --emulator "$emu" --kernel "$work/tftp/netbsd" --firmware "$firmware" \
    --disk "$PWD/.work/m4a-root.chd" --output "$work/no-board"
```

The next performance experiment should compare the same mixed-colour
updates on both paths with a fixed refresh interval. Recheck the
[window raise timings](2026-11-23-octane-redraw.md) before changing any
desktop default. Physical hardware and VPro need separate validation.
