# Original-IRIX Video-In reference — Indy 6.5.22f (2026-11-28)

Establishes the IRIX **Video In** / VINO capture reference the
[video handover](../INDY-VIDEO-HANDOVER.md) step 1 asks for, on the original
6.5.22f donor under the pinned IRIS emulator. Capture now delivers a correct
640×480 SMPTE frame and Video In maps its preview window — after fixing an
emulator bug that had been silently killing the capture pump.

## Result

| Check | Outcome |
| --- | --- |
| `uname -R` | `6.5 6.5.22f` (R4400, Newport) |
| `hinv` VINO line | `Vino video: unit 0, revision 0, IndyCam connected` |
| `vlinfo` | device `vino 0`, `EXT_camera`, 5 nodes: Digital Video Input (source 0), Analog Video Input (source 1), two Memory Drains |
| `/usr/etc/videod` | running |
| `vidtomem -f /tmp/cap -v 0` | `rc=0`, "saved image to file", **SGI imagelib image 640×480** |
| Two stills, 1 s apart | both 640×480; the saved PNGs differ in 28.90% of their pixels at any level, all in the ramp |
| Colour order | white, yellow, cyan, green, magenta, red, blue, black — textbook SMPTE bars, no red/blue swap |
| Video In (`videoin`) | maps a `"video input"` window (768×576) when launched at the console; two framebuffer samples were identical |

Artifacts: [frame A](2026-11-28-video-reference-frame-a.png) ·
[frame B](2026-11-28-video-reference-frame-b.png) ·
[Video In window](2026-11-28-video-reference-videoin.png) ·
[desktop](2026-11-28-video-reference-desktop.png) ·
[machine-readable record](2026-11-28-indy-video-reference.json)

The decoded frame is the standard SGI test pattern: eight colour bars over a
black→white luma ramp; the ramp is what animates between successive stills.

## The capture bug (fixed in the IRIS fork)

`vidtomem` and `videoin` initially hung with no frame: the VINO registers showed
DMA armed (`CHA_DMA_EN=1`, descriptors valid, IndyCam attach-ID `0x10` read back)
but `field_counter` stayed `0` and no EOF interrupt ever fired, so `videod`
blocked forever in the kernel's `vinoGetFrame`.

Root cause is in iris, not Xiri. `Machine::restart_peripherals()` restarted the
clock, MC, HPC3 and the graphics boards after a `stop()` but **never restarted
VINO's DMA pump thread**, which `stop()` tears down like any other peripheral.
`with_paused()` is `stop()` + `restart_peripherals()`, and the CI scratch
read/write path runs inside it — so **every `iris-ci put`/`get`** killed the
capture pump and left it dead. Because the harness stages a guest script with
`iris-ci put` immediately before each command, every capture ran with no pump.

Fix: restart VINO in `restart_peripherals()`, gated on `has_source()` exactly as
`Machine::start` does — `../iris` (`xiri`) commit `adac5cdd`.

A second, environment-level hazard: a stray `SIGTERM` to the backgrounded
emulator tripped iris's flush-and-exit handler (`exit_on_signal` →
`stop_and_flush` → `vino.stop()`). The lab launchers now start iris with
SIGINT/SIGTERM/SIGHUP set to `SIG_IGN` (iris only installs its handler for
signals that aren't already ignored), so stray signals no longer tear the
machine down mid-run.

## Provenance

- **Emulator:** IRIS fork `0c0e77bb` + the `restart_peripherals` fix `adac5cdd`,
  built `--features jitv2,rex-jit` (same banner as the installer-pinned
  `65039d90`). Both revisions carry the VINO capture code (PR #28 / `751a566`);
  only the restart gap blocked it. Binary at
  `.work/emulators/iris-xiri-0c0e77bb/accelerated/iris`.
- **Donor:** `.work/donors/irix-6.5.22f-original-media` (read through a
  disposable overlay; source CHD/NVRAM unchanged), `chd_sha256`
  `b4fff76ffa0ca00c0…`.
- **Harness:** `scripts/probe-irix-vino-reference.py` (one-shot, writes the JSON
  record) and `scripts/boot-irix-vino-hold.py` (interactive hold used to decode
  frames and drive Video In).

## Physical IndyCam input on December 2

The revision 03 XiriBSD Indy bundle for IRIX 6.5.22f starts with IRIS's `test_pattern`. Both that source and a physical webcam appear as an IndyCam in SGI inventory and as Digital Video Input in Video Panel. The desktop camera icon invokes the donor's Media Recorder action. [Desktop camera qualification](https://github.com/salvogendut/xiri/blob/4494914/docs/results/2026-12-02-indy-camera-desktop.md)

To use a host webcam for one boot, run this from the Xiri checkout on the workstation. `webcam:0` selects the first usable Linux video capture device. On the test workstation this was `/dev/video0`, the Logitech C922. IRIS reported its first live frame at 800×600 YUYV, 24 fps, and scaled it to 640×486 for the emulated NTSC input.

```sh
.work/images/xiribsd-indy-6.5.22f-rev03-20261202/run-iris.sh --device camera@video,backend=webcam:0,standard=ntsc
```

On original IRIX 6.5.22f, `hinv -c video` reported “IndyCam connected”. SGI's `vidtomem` exited zero on two separate captures a second apart. Both images decoded as 640×480 SGI RGB. Of 307,200 pixels, 292,854 changed, including 195,273 in the top 320 rows where the built-in pattern is static. A separate launch of SGI Video In mapped a 768×576 window on Xsgi. Only one window checksum completed within the 30-second probe, so moving preview remains unverified. Camera frames and disposable guest disks were discarded.

On XiriBSD, `xiritest` read three 640×480 UYVY frames from the native guest device. Each was 614,400 bytes. The first two had the same checksum and the third differed. The following command can be run twice, a second apart, in a NetBSD shell to check capture without writing an image.

```sh
dd if=/dev/video0 bs=614400 count=1 2>/dev/null | cksum
```

On XiriBSD, SGI's `vidtomem` printed IDs for the digital source, the memory drain and the path, then exited 1 with `VL: Setup failed`. A repeat with the built-in pattern and `ktrace` attached to the running `videod` showed the server issuing VINO ioctl `0x76690000` on fd 5 and receiving `ENOSYS`. Its next call tried to open `/dev/dms` read/write and received `ENOENT` after looking under both the IRIX emulation root and the native root. The trace identifies two gaps in transfer setup. On original IRIX, the server and client use DMS to share completed frames. [SGI frame-pool trace](https://github.com/salvogendut/xiri/blob/4494914/docs/results/2026-12-02-indy-video-frame-pools.md)

The comparison used disposable copies of the original-media IRIX 6.5.22f donor and the XiriBSD revision 03 Indy disk with Newport graphics and an R4400. IRIS fork build `b5fff198` included upstream `00124b26`, verified on December 2. The 6.5.30f O2 donor uses different video hardware. [IRIS build](https://github.com/salvogendut/iris/commit/b5fff1983faf53d69123edef00d38065d92f8c4a)

## Open items

- **Video In preview tint.** `vidtomem` stills are pixel-correct, but the live
  preview area inside the `videoin` window renders dark red rather than the bars
  in the captured screenshot — likely the preview needs to be started in the UI
  or uses a separate overlay path. The still/capture path (the reference) is
  correct; the GUI preview rendering is unverified.
- **6.5.30f has no original-IRIX VINO reference, by construction.** VINO exists
  only on the Indy/Indigo2 family (IP22/IP24/IP28; `machine.rs`), and the only
  6.5.30f original-IRIX disks in the lab are the **O2** (IP32) and **Octane**
  (IP30) donors — neither has VINO, and iris models no video capture for them.
  No 6.5.30 Indy IRIX install exists. This is not a gap to fill: on XiriBSD the
  IRIX kernel VINO driver is replaced by NetBSD's, so the IRIX 6.5.30 `vino.o`
  never runs there anyway. The 6.5.22f capture above is the baseline for both
  releases; the 6.5.30f path is step 2 (NetBSD VINO driver) + step 3 (XiriBSD).
- **Regression test.** Add a `restart_peripherals` → VINO-DMA-running check to
  `../iris/src/display_stop_tests.rs` to lock the fix in.
- **Next (handover step 2/3).** With a trustworthy original-IRIX reference in
  hand, prove native NetBSD VINO capture, then qualify Video In on XiriBSD.
