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
