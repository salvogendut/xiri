# Octane graphics and video tests

For IMPACT rendering and the GPU launcher, see the
[Shuttle and OctaneIntro comparison](../../docs/results/2026-12-26-iris-octane.md).
The tests below exercise the separate Octane Personal Video option (EVO).

## Capture from the test pattern

Start in the Xiri checkout. Use a matching IP30 kernel, a stopped Octane
disk, a directory containing copies of serial-console `nvram.bin` and
`flash.bin`, and the IRIS directory containing both `iris` and `iris-ci`.
The harness uses the IRIS binaries directly. It needs Python with Pillow,
`genisoimage` and GNU `cp`. Give each run a new output directory.

Cross-build the native reader with the o32 sgimips tools and sysroot.
`NETBSD` points at the NetBSD checkout with the EVO driver.

```sh
"$TOOLS32/bin/mipseb--netbsd-gcc" --sysroot="$SYSROOT" -mabi=32 -march=mips3 \
    -static -O2 -Wall -Wextra -Werror -I"$NETBSD/sys/arch/sgimips/dev" \
    lab/ip30-impact/evo-read.c -o "$WORK/evo-read"

python3 lab/ip30-impact/evo_capture.py --emulator "$IRIS_DIR" \
    --firmware "$SERIAL_FIRMWARE" --disk "$DISK" --kernel "$IP30_KERNEL" \
    --output "$WORK/capture" --board highimpact --frames 16 --reader "$WORK/evo-read"
```

For the negative control use `--absent` in place of `--reader "$WORK/evo-read"`
and a fresh output directory. Repeat both runs with the other release.
Use `highimpact` for the 6.5.30 test disk and `solidimpact` for 6.5.22.
The script makes a private copy and overlay. It boots the test kernel over
the isolated IRIS network and writes only to the guest's scratch disk at
target 2. The reader lives on a generated data CD at target 3.

Inspect `result.json` for a clean halt, unchanged inputs, and moving,
correctly interleaved UYVY frames in all three modes. The reader also checks
the idle control descriptor, conflicting opens, format changes during
capture and close/reopen. The empty slot must yield no video devices.
These tests use the emulator's NTSC pattern. They cover neither physical
card initialization nor real camera routing.

## Compare the SGI preview

Use the [Octane donor and service instructions](../../docs/XIRIPREP.md#octane-personal-video).
On disposable IRIX and XiriBSD desktops, open the camera input in SGI
Video In with the same IRIS test pattern. Capture two full PNG screenshots
a couple of seconds apart on each. Keep the 640 × 486 picture unobscured.
Pass each picture's upper-left pixel location, excluding window decorations.
4Dwm can move the next window after a close and reopen.

```sh
python3 lab/sgi-video/compare-preview.py --evo \
    --irix-origin 32 32 --xiri-origin 64 64 \
    irix-first.png irix-second.png xiri-first.png xiri-second.png
```

Use `--evo-wide` for the 720 × 486 digital or analog input.
The check compares all eight bar samples against IRIX and requires motion
in rows 324 through 485. After closing the viewer, check that `vlinfo`
responds, then open the camera again. For the semaphore count test, build
`lab/sgi-video/build-camera-abi.sh` with the MIPS64 tool prefix and an
output directory. Run the resulting `camera-n32 usync-count` in each
guest. Exit status zero means two preposted wakes survived repeated queries,
the adjacent address stayed independent and both wakes were consumed in turn.

For still images, use `vidtomem -v 1 -f camera` twice with distinct output
prefixes on each system. Check the original SGI files without conversion.
The command also accepts a homogeneous set of 720 × 486 stills from the
other two input selectors.

```sh
python3 lab/sgi-video/compare-stills.py --evo \
    irix-first-00000.rgb irix-second-00000.rgb xiri-first-00000.rgb xiri-second-00000.rgb
```
