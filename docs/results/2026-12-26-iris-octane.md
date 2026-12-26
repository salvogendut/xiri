# Octane checks after the IRIS update on 26 December

[IRIS PR 23](https://github.com/salvogendut/iris/pull/23) includes the
snapshot changes from [PR 22](https://github.com/salvogendut/iris/pull/22)
at `54a7fb22` and 73 further commits from
[upstream through 97c9fff7](https://github.com/techomancer/iris/commit/97c9fff77400ac2f199633223c5d87e0385bf9d8).
We built the merge at `00ddee63`. The follow-up `c9d679b2` changes the
Personal Video installation instructions only.

## High IMPACT

Each release used the same disk, kernel, Xorg and guest Mesa binaries
on both IRIS builds. These were the
[GLX memory test disks](https://github.com/salvogendut/xiri/pull/53).
Each row shows one run. The two numbers in each demo column are
**visible changes per second**, first on the previous build and then on
the merge. The pointer rate counts distinct VC3 positions per second
during 80 movements per second under a Shuttle drag.

| IRIX files | Rasterizer | Shuttle | OctaneIntro | Pointer |
| --- | --- | --- | --- | --- |
| 6.5.22f | Radeon Vulkan | 17.21 → 17.46 | 48.12 → 48.04 | 77.76 → 77.14 |
| 6.5.30f | Radeon Vulkan | 17.55 → 17.48 | 47.67 → 47.82 | 76.53 → 76.22 |
| 6.5.22f | CPU | 13.45 → 14.55 | 49.00 → 49.35 | 69.29 → 71.63 |
| 6.5.30f | CPU | 13.35 → 14.50 | 48.95 → 49.75 | 70.82 → 70.10 |

Vulkan performance was similar on both builds. Both CPU Shuttle samples
were faster on the merge. Repeat the comparison before attributing that
difference to any particular upstream change. The 20 changes/s Shuttle
target is still open. On Vulkan all 13 fixed views of Shuttle per release
agreed exactly, including all 5,704,140 compared pixels.
[Measurements, sample intervals, cursor gaps and input hashes](2026-12-26-iris-octane.json)

Start with a private copy of each corresponding qualification bundle and
a matching IRIS pair. Use the same binary hashes as the measurement record
in the copy's `raster_emulator` entry. Leave the original bundle untouched.
Run one test at a time. This example uses the 60-second 6.5.30f Vulkan
interval. The 6.5.22f Vulkan interval was 24 seconds. Both CPU intervals
were 20 seconds.

```sh
IRIS_IDLE=0 IRIS_NO_IDLE=1 IRIS_MGRAS_ENGINES=2 WGPU_BACKEND=vulkan \
python3 lab/ip30-impact/measure-texture.py \
    --emulator "$emulator" --bundle "$bundle" --observer "$observer" \
    --output "$out" --board highimpact --raster wgpu \
    --octane-scenes --shuttle-path orbit --seconds 60 \
    --require-local --require-resident --require-lists --require-strips \
    --cursor-motion --drag-outside
```

For frame comparisons use `--shuttle-poses --require-lists` in place of
the scene and pointer options. Compare the output directories with
`lab/ip30-impact/compare-shuttle.py`. See the
[motion test](2026-12-21-octane-motion.md) for the observer and the
original IRIX comparison.

## Build and regression checks

The Linux release binaries use `jitv2,rex-jit,gr4-jit`. The local copy is
under `.work/emulators/iris-xiri-00ddee63/accelerated` with its checksums.
A locked offline workspace run included GTK and doc tests with GPU work
disabled, using a private Fedora GTK library directory. It passed 6,632
tests with 127 ignored. A separate Vulkan run on the Radeon 780M passed
18 display, 17 IMPACT and 17 Odyssey tests with one ignored. The workspace
run used a separate home and the temporary builds have been removed.

## Original IRIX video control

The emulated R10000 Octane used a private overlay on our original-media
6.5.30f Octane installation. High IMPACT occupied slot A, Personal Video
slot B. The source was the built-in NTSC pattern. The host webcam was off.

On our copy of overlay disc 2, `dist/unbundled` had only `evo_6530m`.
SGI `inst` asked for base `evo.sw.eoe` 1274627333 from **OCTANE Personal
Video for IRIX 6.5** before installing update 1289662620. For the control
we staged the six files from the update's `evo.sw.eoe` on the disposable
IRIX system. These were the IP30 kernel object, three board DSOs and the
master and tuning files. We selected the n32 MIPS IV module, included
`evo` in the guest kernel configuration, ran `autoconfig -f` and rebooted.
This established the hardware and application reference. Installation
through SGI Software Manager with both discs remains untested.

- `hinv` reported Personal Video unit 1 revision 2.0. The inventory record
  had class 12, type 12, controller 0, unit 1 and state 2.
- `vlinfo` listed one device, `evo 0`, with 11 nodes.
- `vidtomem -v 0` and `-v 2` saved 720 × 486 images. The camera node
  `-v 1` saved 640 × 486. The two consecutive analog images differed.
- `videoin` showed moving video at the same camera and analog dimensions.
  Between two samples all 324 rows of fixed bars stayed identical. In
  the lower 162 rows, 103,645 of 103,680 camera pixels and 116,605 of
  116,640 analog pixels changed. Physical board initialization, real
  signal routing and capture from an external camera remain unqualified.

See [Octane Personal Video on XiriBSD](2026-12-26-octane-personal-video.md)
for the native capture results, SGI application comparisons and launchers.
