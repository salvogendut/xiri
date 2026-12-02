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

Original IRIX returned from the continuous VINO start/wait call before delivering its first frame event. The Xiri service follows that sequence, removes the first four scanlines from native 480-line capture, and queues ABGR frames in the authenticated user’s private FIFO. Finite still captures use all 480 lines. [SGI still capture](2026-12-02-indy-sgi-stills.md)

The local `videoin` launcher selects an Xlib raster adapter for the fingerprinted Indy executable. The client still opens its own window, controls its VL path and consumes the video buffers. The adapter presents those pixels on the default Newport TrueColor visual. Experiments using a full indirect GL context exhausted swap during repeated desktop operations. The catalogue action and Video Panel use the same launcher. Running the donor by absolute path bypasses it. [Indirect OpenGL memory measurements](2026-11-24-indy-glx.md)

On the O2-derived 6.5.30f desktop, Icon Catalog opened, the launcher forwarded the stock program’s help option and the Indy video service stayed stopped. This donor has no VINO plug-in.

## Media Recorder

The 6.5.22f camera icon and the microphone’s movie source use SGI Media Recorder. On original IRIX its capture library enumerated `vino` with jacks `indycam`, `yc` and `composite`. Original IRIX defaulted to `yc` on this disk. XiriBSD reported the same entries and defaulted to `indycam`.

Selecting IndyCam on original IRIX produced a separate 640 × 240, 1,280-byte-stride preview request. Recording also requested a 320 × 240 field with a 640-byte stride. Record and Stop produced a 1,113-byte QuickTime file. SGI `dminfo` reported a video track length of zero. A file appearing in the recorder’s output directory therefore cannot qualify movie capture.

On XiriBSD the desktop camera action reached the capture component. Its core file on this build identified `VkVideoDevice::drawTestPattern` while setting up a preview. The service received the same 307,200-byte digital preview request observed on original IRIX. Movie readiness requires selecting IndyCam from both desktop entry points, saving a clip with multiple real video samples, and reopening it for playback. [Indy video handover](../INDY-VIDEO-HANDOVER.md)
