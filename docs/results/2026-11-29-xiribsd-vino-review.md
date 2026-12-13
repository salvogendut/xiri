# Indy video capture on XiriBSD

The initial NetBSD driver attached and returned full-sized reads on both XiriBSD Indys. Decoding those reads exposes a DMA descriptor error in the 64-bit kernel. The corrected driver delivers moving native frames on the 6.5.22f Indy. SGI Video In still fails to display a preview.

## What was tested

The review used private overlays of the prepared 6.5.22f/R4400 and 6.5.30f/R5000 Xiri desktops, Newport graphics, NTSC and the IRIS digital IndyCam test pattern. Both booted NetBSD 11.99.11 with the project's `XIRI_IRIX_MODULE` kernel and matching `compat_irix_o32` module built from NetBSD-xiri `a51c3eb97b3`. The installed kernel and module were compared against the build before testing. Both logged into xdm and 4Dwm as `xiritest`.

### Native capture

On both systems, `dmesg` reported `video0 at vino0: vino`. The existing `/dev/video0` was readable by the desktop user. Four successive frame reads on one open returned 2,457,600 bytes. A separate open returned another 614,400 bytes. The first frame on each system contained only **30 of the expected 320 complete colour-bar rows**.

VINO consumes one descriptor per 4,096 bytes. The driver calculates its descriptor count and address increment using NetBSD's `PAGE_SIZE`. Both XiriBSD guests reported 8,192 bytes, so the driver supplies 75 descriptors where VINO needs 150 and skips the second 4 KiB of each VM page. There is a second issue with lines the clipping registers leave unwritten. The driver gives the application the entire frame buffer without initializing those pixels. [Driver allocation and descriptor construction](https://github.com/salvogendut/NetBSD-xiri/blob/a51c3eb97b3/sys/arch/sgimips/dev/vino.c#L222) · [IRIS descriptor advancement](https://github.com/salvogendut/iris/blob/d9df29db/src/dev/vino.rs#L588)

### SGI Video In

Both desktops include the original executable and the MediaTools link to `/usr/sbin/videoin`. Launches from the user's winterm were traced with `ktrace -di`, and the named X windows were checked after launch. The launcher returned zero on both systems.

| Donor | What happened in the desktop session |
| --- | --- |
| 6.5.22f | The forked SGI client repeatedly looked for the video server socket at `/tmp/.vs-unix/vs0`, including under `/emul/irix`. No preview window appeared. The installed desktop lacks `/usr/etc/videod` and `/usr/sbin/vlinfo` from the reference Indy. |
| 6.5.30f | The client looked for `/usr/lib32/dmedia/video` and printed `videoin: error opening video: InternAtom`. No preview window appeared. This donor came from an O2. The trace establishes a different discovery path. The error alone does not identify an Xorg defect. |

Double-clicking **videoin** on the 6.5.22f MediaTools page started the process named `/usr/lib/desktop/iconcatalog/pages/C/MediaTools/videoin`. The selection reached the intended executable. Work on the original Indy client can start with the missing VL server socket and the `videod` protocol. The 6.5.30f observation predates the decision to exclude the O2 donor from VINO qualification.

### Original IRIX control

On a disposable original-media 6.5.22f Indy, `hinv` detected the IndyCam and `vlinfo` enumerated VINO. Two independent `vidtomem` captures decoded as 640×480 SGI RGB images. Their lower ramps differed. These captures succeeded across the CI scratch-disk transfers that exercise the emulator's pause/resume fix. The original `videoin` mapped a 768×576 window. Its two framebuffer samples, taken two seconds apart, were identical and showed tinted desktop contents inside the window. Moving still-image data is verified. A visible moving SGI preview remains open even on this original-IRIX control. [Original IRIX reference and screenshots](2026-11-28-indy-video-reference.md)

### Qualification gap

The earlier NetBSD result used a 32-bit NetBSD 11.0 kernel. Its saved PNGs contain the expected eight bars and a changing ramp. The original probe compared guest and host hashes and accepted malformed or repeated full-sized frames. Both probes now check row contents and motion. The fresh-install check also captures four frames on one open and one after reopening the device. [Earlier capture](2026-11-29-netbsd-vino-capture.md) · [Pattern checks](../../scripts/xiri_lab/vino.py) · [Blank-disk desktop test](../../lab/native-iso/check-desktop.py)

## Correction and retest

NetBSD-xiri `7cec0e84f3d` uses one descriptor per 4 KiB of DMA storage and initializes the capture buffer to neutral UYVY black. On the 6.5.22f R4400, the same native four-frame read and separate reopen produced **320/320** correct bar rows in each of five frames, with motion in the ramp between captures. The uncorrected kernel on the same emulator produced **30/320** on every frame and zero ramp motion. This test used the generated NTSC pattern. A physical camera and composite input remain unqualified. [Installer and manual capture instructions](2026-11-29-indy-installer.md)

IRIS `adac5cdd` restarts the VINO worker after paused operations. The IRQ acknowledgement fix from `d9df29db` was refined in `355b1de2`. The emulator now compares the previous and new pending masks before changing the IOC line. Acknowledging one of two pending channels keeps the line asserted until the last channel clears. IRIS upstream `9c0d4bf8` was integrated in `b3b9e2d5`. [VINO interrupt regression](https://github.com/salvogendut/iris/blob/355b1de2/src/dev/vino.rs#L1930)

## Desktop camera icon and Video Panel

On the original 6.5.22f R4400 Indy with the digital test pattern enabled, `hinv` reported an attached IndyCam and 4Dwm displayed **camera** at the upper right. The login's `DefaultDeviceList` maps VINO inventory class 12, type 3, state 0x10 to the filetype `camera`. The host icon directory contained the following SGI device-model link.

```text
camera -> 1:ImdDeviceModel:C%3a12 T%3a3 S%3a16 ftr%3acamera!o=
```

The donor's `devices.ftr` defines double-click as `/usr/sbin/mediarecorder -media movie -source video -jack camera`. The separate **ControlPanels → Video Panel** entry opened a 425×342 window with VINO device controls, IndyCam white balance and analog input settings. On this boot, `inetd` started `/usr/etc/videod` for SGI RPC program 391011, version 1. The guest had the local socket `/tmp/.vs-unix/vs0`, the character device `/dev/vino` and SGI's board module `vino.so`. [Original IRIX desktop and working Video Panel](2026-11-29-irix-indy-video-panel.png)

On a private copy of the revision 02 CHD, `video0` attached to `vino0` and the device node existed. Starting Video Panel from `xiritest`'s winterm produced repeated pathname lookups for `/emul/irix/tmp/.vs-unix/vs0` and `/tmp/.vs-unix/vs0`. Both paths and the daemon executable were absent. At eight seconds the client had two 1×1 helper windows. The user observed the subsequent missing-daemon dialog during manual testing. The 6.5.22f import includes the client and its VINO panel resources and omits the daemon and board module. [6.5.22f import plan](../../packaging/xiriprep/plans/6.5.22f.plan)

Xiri's desktop login publishes device icons for audio and optical media and has no VINO camera record. The NetBSD driver advertises an input named IndyCam without checking for an attached camera. Desktop parity needs a connection check, a corresponding per-user camera icon, and SGI Video Library support for the panel and recorder. Verify those with the camera enabled and disconnected, then double-click the icon and save a recording as the desktop user. [Desktop login](../../runtime/libexec/desktop-clients.sh) · [VINO driver](https://github.com/salvogendut/NetBSD-xiri/blob/7cec0e84f3d/sys/arch/sgimips/dev/vino.c)
