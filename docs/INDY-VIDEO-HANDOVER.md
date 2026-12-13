# Handover — Indy video capture on XiriBSD

The emulated Indy with the IRIX 6.5.22f desktop passed the manual camera and microphone check. The tester recorded a video while speaking and confirmed both picture and voice on playback. [Manual test result](results/2026-12-05-indy-mic-dumpster.md#manual-camera-and-speech-check)

On the emulated 6.5.22f R4400 Indy, SGI Video In shows live IndyCam input. SGI Media Recorder's **General** task now saves 320×240 stereo movies at 28.7 frames/s from **Camera** and 29.3 frames/s from **Microphone → Movie from Connected Source → IndyCam**. Both files replayed the synthetic 660 Hz tone on both channels. A recorder restored through 4Dwm also showed live IndyCam and saved stereo video at 29.6 frames/s. Its Play button now replays the saved 320×240 picture and stereo sound in the original window. [Playback and screenshot](results/2026-12-04-indy-recorder.md#playback-inside-sgi-media-recorder) The O2-derived 6.5.30f donor passed the shared audio checks and has no Indy VINO software. [Test settings, measurements and reproduction](results/2026-12-04-indy-recorder.md#media-recorder-after-a-saved-4dwm-login)

Double-clicking a saved IndyCam movie in File Manager now opens the original SGI Media Player. A separate live-preview check used the workstation’s Logitech C922. [Standalone playback, screenshot and webcam configuration](results/2026-12-04-indy-recorder.md#opening-a-saved-movie-from-file-manager)

## Starting point as of November 28, 2026

XiriBSD runs NetBSD/sgimips, native Xorg with accelerated Newport graphics, and a loadable IRIX compatibility module. The SGI desktop, Video Library (VL) and applications come from the owner's installed IRIX donor disk. The qualification systems are emulated Indys.

| Xiri system | Last observed Video In result | Last observed Video Panel result |
| --- | --- | --- |
| Indy R4400, 6.5.22f donor | `VL: Failed allocation of resource or memory`; no named window at five seconds | Two 1×1 `vcp` windows |
| Indy R5000, 6.5.30f donor | `videoin: error opening video: InternAtom`; no named window at five seconds | Two 1×1 windows and an information dialog |

These observations came from the November 27 survey. Both launchers returned zero. Recheck the errors on the current installer and identify the first failing operation before attributing either message to a particular subsystem. The NetBSD fork at `b187ffa60fd` has no sgimips VINO capture driver. [Survey and launch logs](results/2026-11-27-indy-media-devices.md) · [Current installer and checksums](results/2026-11-28-indy-installer.md)

## 1. Establish the original IRIX reference

On the shared workstation the Xiri checkout is `~/Dev/xiri`. The original-media Indy is in `.work/donors/irix-6.5.22f-original-media/`. The pinned emulator and its CI client are in `.work/emulators/iris-xiri-65039d90/accelerated/`. The donor CHDs are local artifacts. The 6.5.30f reference donor used for the installer is an **O2** disk. The 6.5.30f **Xiri target** is an Indy R5000.

For a single graphical reference run, start from the Xiri repository root. This copies the standalone CHD, NVRAM and machine configuration into a disposable directory and uses the pinned IRIS binary. The donor configuration uses fixed monitor and serial ports, so give any concurrent reference run its own ports.

```sh
donor=.work/donors/irix-6.5.22f-original-media
iris=$(realpath .work/emulators/iris-xiri-65039d90/accelerated/iris)
run=$(mktemp -d "$PWD/.work/vino-reference.XXXXXX")
cp --reflink=auto "$donor/irix-donor.chd" "$donor/nvram.bin" "$donor/iris.toml" "$run/"
printf '\n[vino]\nsource = "test_pattern"\n' >> "$run/iris.toml"
(cd "$run" && "$iris" --config iris.toml)
```

In the original IRIX guest, record `uname -R`, the VINO/IndyCam line from `hinv`, and the device and nodes reported by `vlinfo`. Check whether `/usr/etc/videod` is running. Start it once if needed. In a guest terminal, take two independent stills before opening the preview, so two clients do not compete for the capture path.

```sh
vidtomem -f /tmp/vino-a -v 0
sleep 1
vidtomem -f /tmp/vino-b -v 0
file /tmp/vino-a-00000.rgb /tmp/vino-b-00000.rgb
```

The IRIS team recorded 640×480 SGI RGB output with this command, and documented limitations in continuous capture at the time. Check the **current run** for both stills and sustained preview. Keep the guest files alongside the screenshot. Decode the images, sample the eight bars across the upper portion, and compare the lower brightness ramp for motion. A changing clock or pointer outside the video area can make whole-screen hashes differ. [IRIS capture notes](https://github.com/salvogendut/iris/blob/0c0e77bb/clanker/video/indycam-end-to-end-capture.md) · [Test-pattern implementation](https://github.com/salvogendut/iris/blob/0c0e77bb/src/video_source.rs)

## 2. Prove native NetBSD capture

Use the same Indy configuration and test pattern. Start with VINO device attachment, selection of the digital IndyCam input and delivery of a frame to a native NetBSD process. Inspect the existing NetBSD video interface before choosing the driver API. The IRIS fork contains the VINO device model, the SGI VINO design specification and a checklist covering input routing, field parity and DMA completion. [NetBSD video interface](https://github.com/salvogendut/NetBSD-xiri/blob/b187ffa60fd/sys/dev/video_if.h) · [VINO device model](https://github.com/salvogendut/iris/blob/0c0e77bb/src/dev/vino.rs) · [SGI design specification](https://github.com/salvogendut/iris/blob/0c0e77bb/docs/datasheets/indy/vino/vino.pdf)

The native milestone is a user-space capture of two correctly sized frames with the same bar order and changing ramp seen on original IRIX. Record pixel format, stride, dimensions, and how fields were combined. If capture stalls, compare a single still and a repeated request on the original guest with the same emulator revision before choosing between emulator and driver work.

## 3. Qualify the SGI application

Install `.work/images/xiribsd-11.99.11-01-2026-11-28.iso` on two blank Indy disks. Boot each installed system, then run `xiriprep --source /path/to/donor.chd --user xiritest` as root with its matching donor. The Prismatic setup uses disk ID 1 and CD-ROM ID 6. Keep separate results for 6.5.22f/R4400 and 6.5.30f/R5000. [Install guide](INSTALL-INDY-PRISMATIC.md) · [Donor import](XIRIPREP.md)

Trace how SGI's VL client discovers the video service, enumerates VINO and requests frames. Compare with original IRIX. If SGI still capture works and the preview fails, investigate the display path separately. The existing Media Recorder microphone workaround applies only to audio. [Media Recorder overlay findings](results/2026-11-28-indy-recorder-overlays.md)

On the 6.5.22f Indy, log in as `xiritest`, open Video In from MediaTools, observe motion inside its window, save and reopen two frames, then close and relaunch the application. Keep a PNG, the frame measurements, the emulator/kernel/module revisions and the outcome for this donor. If the original Video In exposes saving through a companion tool, record the actual UI workflow and use the same one on Xiri. Try the host camera once the synthetic input passes, and report that result separately.

## Working conventions

Keep lab code, results and roadmap updates in [Xiri](https://github.com/salvogendut/xiri) on `main`. Use the `xiri` branches in `../NetBSD-xiri` and `../iris`. At the start of the development cycle fetch and review IRIS `upstream/main` under the fork workflow. The installer was qualified on emulator `65039d90`; the last recorded fork integration was `0c0e77bb`. Preserve detached lab worktrees and user edits. After saving the evidence, power off the test guests and remove their disposable disks and build caches. [Repository instructions](../AGENTS.md) · [Fork workflow](FORKS.md) · [Existing media test harness](../lab/native-iso/check-media-devices.py)
