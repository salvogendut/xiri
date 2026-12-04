# SGI still capture on the XiriBSD Indy

SGI’s original 6.5.22f `vidtomem` wrote two 640×480 SGI RGB images on a disposable XiriBSD R4400 Indy. The emulator supplied its synthetic NTSC pattern. The matching original IRIX installation supplied the reference pair. The O2-derived 6.5.30f desktop uses a different capture interface.

## Reproduce the comparison

Use the same IRIS revision and synthetic camera configuration for both guests. On original IRIX, run the following command as the desktop user. On XiriBSD use `/emul/irix/usr/sbin/vidtomem` with the same arguments. Choose a new output prefix for every run and check that the command exits zero.

```sh
/usr/sbin/vidtomem -n 0 -v 0 -o 0 -c 2 -I -f /tmp/camera
```

Copy each pair of files to its own directory on the workstation. The checker uses Pillow to decode the SGI RGB data, compare the eight static bars with the reference, measure motion in the ramp, and check the two black bottom rows.

```sh
python3 lab/sgi-video/compare-stills.py irix/camera-*.rgb xiribsd/camera-*.rgb
```

## Transfer and qualification

On original IRIX the VINO transfer-start request returns to the server, and a second process enters `0x76690003`. It waits while the server receives two `0x40` frame notifications. The worker returns after the final notification. The server issues the separate `0x76690004` call during teardown. The control descriptor keeps its event mask across close and reopen.

The native driver wakes the server after submitting a complete frame to NetBSD video(4). The adapter reads the native UYVY frame, converts it to the ABGR layout expected by the SGI client, enqueues the frame in the authenticated user’s private FIFO and returns the event to the vendor service. SGI's client queries outstanding bytes on its local socket with `0x4004667f`, dequeues the frame and writes the file.

The test used IRIS `b5fff198` and NetBSD `4dd1feef31c`. Both ABIs passed the VINO event-mask, captured-frame notification, pool and large FIFO checks on the R4400. Both release desktops booted with the final module and passed the media-clock and local socket byte-count probes as an ordinary user in o32 and n32. The 6.5.30f Icon Catalog opened and the Indy service remained absent. Module SHA-256 was `aa890ec040801a001178e13a80e701083731b4c6dd84ed103111323c67f62c06`. [NetBSD changes](https://github.com/salvogendut/NetBSD-xiri/pull/5) · [Earlier buffer tests](2026-12-02-indy-video-frame-pools.md)

On the final build, `xiritest` and `native` each completed a two-frame request on the same boot-time SGI server. The first user reopened the camera for a single still and then four stills. All four commands exited zero. An early version could time out after writing the first image when the server queued another frame before the application dequeued the previous one. The finite transfer now checks the private FIFO before publishing the next frame and before finishing the worker.

| Measurement | Original IRIX | XiriBSD |
| --- | ---: | ---: |
| Decoded size of each image | 640 × 480 | 640 × 480 |
| Static bar pixels matching the reference | 204,800 | 204,800 |
| Pixels that changed between frames in rows 320–477 | 88,308 | 87,282 |
| Nonblack pixels in the final two rows | 0 | 0 |

After a cold boot, the XiriBSD 4Dwm desktop displayed the captured image in NetBSD’s `xwud`. The workstation converted the captured SGI RGB file to XWD for this screenshot. [4Dwm screenshot of the saved still](2026-12-02-xiribsd-vidtomem-desktop.png) · [Captured pixels as PNG](2026-12-02-xiribsd-vidtomem.png)

The tested `videod-peer.so` has SHA-256 `202b4264649c92ede509b2a0001158d2ae93b14080057f319e25701c382a9c56`. These tests used a disposable regression disk. The revision 03 installation ISO and the prepared CHDs still contain the earlier runtime.

## Desktop preview

The subsequent desktop build qualified live preview. [Video In results](2026-12-02-indy-live-preview.md)

An experimental continuous transfer opened SGI Video In's 640×476 window. Two screenshots of its interior showed zero changed pixels. A later attempt lost the X connection before the service queued a frame. Original IRIX showed a moving ramp in the same window. The adapter accepts finite 640×480 ABGR requests. Continuous preview and Media Recorder movie capture remain open. Next, trace the first continuous queue registration and the X visual selected by Video In on both systems. [Original IRIX desktop comparison](2026-12-02-indy-video-frame-pools.md)

On the final cold boot the still client again saved both frames and exited zero. Video In reported `videoin(begin transfer): VL: Bad Ioctl` and exited 1. The SGI video service still answered `vlinfo` and Icon Catalog remained open.
