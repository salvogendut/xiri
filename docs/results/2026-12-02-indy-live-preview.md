# Live IndyCam in SGI Video In

On the disposable 6.5.22f R4400 Indy, double-clicking **Icon Catalog → MediaTools → videoin** opened SGI’s original Video In. Closing the window and choosing **Video Panel → Utilities → Live Video Input** opened it again. The same Xorg process continued to serve 4Dwm. From winterm, run `videoin`. The desktop camera icon opens Media Recorder, which uses a separate capture path. [Screenshot of Video In on 4Dwm](2026-12-02-xiribsd-live-indycam.png)

The check used IRIS `b5fff198`, NetBSD `4dd1feef31c`, Newport, 256 MB RAM and the standard swap partition. The original-media IRIX 6.5.22f installation supplied the comparison. The XiriBSD runs used disposable copies of the rev03 regression images. Those distributed images and the revision 03 installer predate this change.

| SGI Video In with synthetic NTSC input | Original IRIX | XiriBSD, opened from Video Panel |
| --- | ---: | ---: |
| Window size | 640 × 476 | 640 × 476 |
| Colour bars in reference order | 8 | 8 |
| Ramp pixels changing between samples | 100,229 | 99,840 |
| Scanlines containing motion, numbered from zero | 316–473 | 316–473 |
| Black scanlines below ramp | 2 | 2 |

The green bar measured RGB (0, 255, 10) on IRIX and (0, 255, 1) on XiriBSD. Compare actual content inside the window using its pixel origin in the PNG. The original guest’s framebuffer placed its first video pixel two columns to the right of the X coordinate reported by `xwininfo`. Keep the cursor outside the sampled rectangle.

```sh
python3 lab/sgi-video/compare-preview.py --irix-origin 66 64 --xiri-origin 96 96 \
    irix-first.png irix-second.png xiri-first.png xiri-second.png
```

With the physical Logitech C922 at `webcam:0`, IRIS received 800×600 YUYV at a reported 24 fps. Two XWD streams from the SGI preview window each contained 1,221,744 bytes and returned different POSIX checksums, 1579577142 and 1118950484. Each stream went directly into `cksum`. The emulator was stopped before the third checksum was collected. The webcam test measures changing window content. The synthetic pattern provides the colour and geometry checks.

## Implementation and release coverage

Original IRIX returned from the continuous VINO start/wait call before delivering its first frame event. The Xiri service follows that sequence, removes the first four scanlines from native 480-line capture, and queues ABGR frames in the authenticated user’s private FIFO. A final cold boot with module `994ba4f8eb2` also produced a moving 640×476 Video In window. Two synthetic in-window XWD checksums were 1730346220 and 336529144. Closing it returned to Icon Catalog. Finite still captures use all 480 lines. After closing the preview, the ordinary user ran `vidtomem -n 0 -v 0 -o 0 -c 2 -I` and wrote two stills with exit status zero. [SGI still capture](2026-12-02-indy-sgi-stills.md)

The local `videoin` launcher selects an Xlib raster adapter for the fingerprinted Indy executable. The client still opens its own window, controls its VL path and consumes the video buffers. The adapter presents those pixels on the default Newport TrueColor visual. Experiments using a full indirect GL context exhausted swap during repeated desktop operations. The catalogue action and Video Panel use the same launcher. Running the donor by absolute path bypasses it. [Indirect OpenGL memory measurements](2026-11-24-indy-glx.md)

On the O2-derived 6.5.30f desktop, Icon Catalog opened, the launcher forwarded the stock program’s help option and the Indy video service stayed stopped. This donor has no VINO plug-in.

## Media Recorder

The later emulator change produced a decoded movie on original IRIX. [December 4 reference and XiriBSD comparison](2026-12-04-indy-recorder.md)

The 6.5.22f camera icon and the microphone’s movie source use SGI Media Recorder. On original IRIX its capture library enumerated `vino` with jacks `indycam`, `yc` and `composite`. Original IRIX defaulted to `yc` on this disk. XiriBSD reported the same entries and defaulted to `indycam`.

Selecting IndyCam on original IRIX produced a separate 320 × 240 ABGR preview request with a 1,280-byte stride. Recording also requested a 320 × 240 field with a 640-byte stride. Record and Stop produced a 1,113-byte QuickTime file. SGI `dminfo` reported a video track length of zero. A second recording started with explicit device `vino` and jack `indycam` gave the same result. SGI Media Recorder reported that it could not read raw video or audio information from its scratch files.

The XiriBSD camera action reached `VkVideoDevice::drawTestPattern` and faulted while the donor's 320×240 placeholder was missing. The updated 6.5.22f importer reads `/usr/lib/dmedia/NoVideo.rgb` from the owner's CHD. On the disposable Indy the import restored all 93,569 bytes at `/emul/irix/usr/lib/dmedia/NoVideo.rgb` with the donor SHA256. A second import kept the same inode. [Recorder import manifest](../../packaging/xiriprep/plans/6.5.22f.recorder)

With the shipped preview service and module `994ba4f8eb2`, the microphone icon opened the audio recorder. Selecting **Movie from Connected Source → IndyCam** closed that window and the recorder exited. Double-clicking the camera created a 576×360 recorder window briefly. Its X window ID subsequently disappeared and Icon Catalog remained usable. These desktop actions still need movie-field support.

With a diagnostic field service and the artwork, the recorder stayed open long enough to attempt a movie. The service queued one 307,200-byte field. The preview remained blank. On one 256 MB guest swap fell to 8 KiB free and xdm started a new Xorg. The Video In adapter applies only to Video In. Media Recorder still uses its own drawing path.

Pressing Record initially produced “Could not set up recording for video source”. A trace of the two original clients identified the first different return value. Both opened a second VL path. Original IRIX read source format 11 (IndyCam), set the digital input switch (VL control 20) to 0 and read back 0. SGI videod issued board ioctl `0x76690008` with control 15, value 0 and node 0. XiriBSD rejected the switch. The updated module accepts the already-wired IndyCam selection when the camera is present and the caller has write access to its control device. The ordinary user’s selection failed when the device mode was temporarily set to 0444 and succeeded again after its original mode was restored. [NetBSD source selection](https://github.com/salvogendut/NetBSD-xiri/pull/7)

With the switch accepted and the experimental field service active, the XiriBSD client also read back 0, selected the recording geometry, created and registered its six-buffer recording queue and selected its events. It then displayed “Could not set up the movie recording engine”. Original IRIX proceeded to `vlBeginTransfer` on that second path. The current XiriBSD service supports one active capture. The experimental field service is confined to the lab.

To continue, compare the recorder engine initialization between event selection and its second `vlBeginTransfer`. Check the recording worker and scratch files on each guest, then verify the 320×240 path with multiple decoded samples and playback. Exercise both the desktop camera and the microphone’s movie menu. [Indy video handover](../INDY-VIDEO-HANDOVER.md)

### Digital media queue regression

On original IRIX, `dmFifoNfilled` returns the sum of the sample counts stored in the fourth 32-bit word of each queued record. A FIFO holding one zero-sample record is readable and returns a count of zero. Enqueuing a second record with two samples changes the count to two. Removing the first, then the second, gives two and zero.

The same mixed-record probe passed with `camera-o32` and `camera-n32` in both `fifo` and `fifo-large` modes on original IRIX 6.5.22f and both XiriBSD regression Indys. The XiriBSD runs used module `7c6f7172343` and were repeated on `994ba4f8eb2` with an ordinary desktop account. The separate `source-switch` probe passed under both ABIs on the 6.5.22f Indy with the latter module. The O2-derived profile omits the DMS node by default. Its test temporarily created an owner-only DMS node, ran the four checks and removed it. Icon Catalog remained open and the Indy video service stayed stopped. [NetBSD implementation](https://github.com/salvogendut/NetBSD-xiri/pull/6) · [ABI probe](../../lab/sgi-video/dm-pool.c)
