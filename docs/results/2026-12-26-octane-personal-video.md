# Octane Personal Video on XiriBSD

The **camera** icon on the 6.5.30f Octane desktop opens SGI Video In.
The moving part of this test source is the grey ramp below the bars.
Video Panel also launches a live picture. The 6.5.22f desktop can read
the native video device. Its donor lacks the matching SGI EVO software.

![SGI Video In launched from the XiriBSD Octane camera icon](2026-12-26-octane-personal-video.png)

[Qualification data and hashes](2026-12-26-octane-personal-video.json) ·
[Donor and IRIS configuration](../XIRIPREP.md#octane-personal-video) ·
[Capture and comparison commands](../../lab/ip30-impact/README.md)

## Try the local disks

From the Xiri checkout, launch one of these private regression copies.
They use separate write overlays. Both profiles select the NTSC test
pattern in IRIS and leave the host webcam and sound off.

| Desktop | Graphics | Launcher |
| --- | --- | --- |
| 6.5.30f | High IMPACT | `./.work/native/xiri-ip30-evo-6.5.30-20261226/run-gpu.sh` |
| 6.5.22f | Solid IMPACT | `./.work/native/xiri-ip30-evo-6.5.22-20261226/run-gpu.sh` |

Press **Ctrl-P** if paused. Use `xiritest` for both xdm fields.

1. On 6.5.30f, double-click **camera**. Expect 640 × 486. Close it and
   open it again. Only one capture can be active.
2. Close Video In. Choose **Icon Catalog → ControlPanels → videopanel**
   and **Utilities → Live Video Input**. Digital input 0 opens at 720 × 486.
3. Close the preview. From winterm run `/emul/irix/usr/sbin/vlinfo`.
   Look for `evo 0` with 11 nodes. In a writable directory run
   `/emul/irix/usr/sbin/vidtomem -v 1 -f camera` to save a camera still.
4. On 6.5.22f use `dd if=/dev/video0 of=/dev/null bs=699840 count=5`
   from winterm. The expected total is 3,499,200 bytes. This donor has
   no EVO desktop icon.
5. Use **Toolchest → System → Shut Down System** when finished.

## What supplies the frames

[IRIS PR 23](https://github.com/salvogendut/iris/pull/23) brings in the
upstream Personal Video option. Our R10000 Octane has 512 MiB of RAM,
IMPACT in slot A and Personal Video in slot B.
[NetBSD PR 37](https://github.com/salvogendut/NetBSD-xiri/pull/37) adds
`evo0` to `XIRI_IP30_DESKTOP`. It identifies the board behind a GIO Bridge,
programs VGI1 field DMA and handles the interrupt through HEART. A kernel
thread delivers interleaved UYVY frames through `video(4)`. Native o32
applications can negotiate the single-plane formats on the 64-bit kernel.

The matching `compat_irix_o32` module exposes the inventory record and the
measured n32 board interface. A separate event descriptor lets SGI's
`videod` wait with capture idle. The local adapter associates a transfer
with the initiating client's socket before the SGI worker starts, and
publishes the converted frame through private media buffers. The service
runs under `_xirivideo`. The viewer and still capture run as the desktop
user. The original SGI viewer draws into an X11 window.

## Qualification

The [IRIX reference](2026-12-26-iris-octane.md#original-irix-video-control)
used the same emulated option and pattern. We prepared a private derivative
of the original-media 6.5.30f Octane disk with the EVO update from overlay
disc 2. SGI's installer also requests the Personal Video base CD. We staged
the update for this comparison and kept the original donor unchanged.

For XiriBSD we used copies of the [two GLX test disks](https://github.com/salvogendut/xiri/pull/53).
We installed the matching 11.99.11 IP30 kernel and module on each copy.
On 6.5.30f we set aside the old IRIX tree, receipt, fonts and FAM executable
and ran the packaged `xiriprep --source` with the donor CHD on a data CD.
The check, installation and repeat run selected `6.5.30f-ip30.plan`.
We checked the hashes and executable modes of the five optional files,
removed the temporary backup and booted the resulting standalone CHD.
The 6.5.22f test preserves its own vendor tree and updates the native
runtime. Both CHDs passed raw and overall verification. This exercise
covers the installed-donor path on an existing NetBSD system. A blank
sysinst installation, `--cds` and a new ISO fall outside this test.

- **Native capture** passed 16 frames at each of 720 × 486, 640 × 480
  and 640 × 486 on both releases, 96 frames in total. The reader checked
  both field phases, bar colours, moving luma, idle event polling,
  conflicting opens, changes while streaming and close/reopen. Removing
  the option left neither kernel with a video attachment.
- **Camera and panel** passed on separate cold boots of the final 6.5.30f
  disk. We clicked through 4Dwm as `xiritest`. After each viewer close
  the service answered `vlinfo` with one board and 11 nodes. Starting
  the service again kept its PID. Stopping and restarting it gave a new
  server that answered the same query. With the slot empty the same disk
  reached Icon Catalog without an EVO node, socket, service or icon.
- **Stills** came from four `vidtomem` runs, twice on camera input 1,
  then once each on digital 0 and analog 2. All 881,280 pixels in the
  fixed 324 rows matched the corresponding original IRIX RGB files.
- **Indy controls** passed the n32 semaphore count probe on both releases
  and neither reported EVO. IndyCam on 6.5.22f still produced four
  distinct SGI RGB stills. The same count probe passed on the 6.5.30f
  Octane under both original IRIX and XiriBSD.

Each number below counts changed pixels between two samples of the lower
162 rows. It measures motion in the test pattern. The sample times differ
between guests, so these counts do not measure throughput.

| Samples | Original IRIX | XiriBSD | Pixels in ramp |
| --- | ---: | ---: | ---: |
| Camera preview | 103,645 | 103,680 on both opens | 103,680 |
| Live input from Video Panel | 116,605 | 116,640 | 116,640 |
| Camera stills | 103,680 | 95,985 | 103,680 |
| Digital and analog stills | 116,640 | 105,867 | 116,640 |

## Limits

All results are from emulation with one preconfigured 525-line source.
The input selectors change the requested geometry. They do not prove
physical input switching. Board firmware loading, PAL, an external
camera, video output and Media Recorder movies remain unverified.

SGI logs warnings about `/dev/graphics` and scheduling priority. One
completed SGI transfer worker can appear as `Z` during a preview. It
disappeared after each close, leaving only the server. No worker
accumulated across the tested opens.
