# IndyCam movie on IRIX 6.5.22f

SGI Media Recorder saved a changing synthetic NTSC pattern on an emulated R4400 Indy running original IRIX 6.5.22f. With IRIS `b5fff198`, Stop produced a 682-byte QuickTime file with zero frames. IRIS `86703861` produced a 2,220,082-byte QuickTime movie using the same donor and source. SGI `dminfo` reported a track length of 240 at 29.97 Hz. FFmpeg decoded 137 video samples over 8.04 seconds. There were 128 distinct frame hashes. [Decoded movie frame](2026-12-04-indycam-movie-frame.png) · [IRIS pull request](https://github.com/salvogendut/iris/pull/4)

From a terminal on the original IRIX desktop, choose a fresh writable output filename and run

```sh
/usr/sbin/mediarecorder -media movie -source video -device vino -jack indycam \
    -movieoptions format=qt,framesize=half,audioenable=false,droppedframeserror=false \
    -delay 3 -duration 8 -start -exitdone -fixedfile -outputfile /var/tmp/indycam.mov
/usr/sbin/dminfo /var/tmp/indycam.mov
```

With a copy of the movie on the workstation, `ffmpeg -v error -i indycam.mov -map 0:v:0 -fps_mode passthrough -f framemd5 frames.md5` decodes every sample. Repeated samples and variable sample durations account for the difference between decoded samples and SGI’s track length. This run used the emulator’s synthetic camera and disabled audio.

| Original SGI transfer | VINO channel | Image | Bytes per row | Bytes per frame |
| --- | --- | --- | ---: | ---: |
| Recorder preview | A | 320 × 240 ABGR | 1,280 | 307,200 |
| Recorder movie input | B | 320 × 240 UYVY | 640 | 153,600 |

The input clip spans 640 pixels before decimation. Each channel has its own queue. On the observed IRIX descriptor chains, the final image descriptor group ended 0x1e0 bytes from the start for preview and 0xf0 for recording. SGI stopped channel B before channel A. Both sampled the same camera field.

On the same emulator, SGI Video In showed a changing 640×476 window. Two full-window XWD captures two seconds apart had checksums 2946647778 and 3377904447. SGI `vidtomem` wrote two RGB stills of 298,256 and 284,834 bytes. The IRIS library suite passed 5,950 tests with 63 ignored.

## XiriBSD desktop

On the disposable 6.5.22f Indy, `xiriprep`’s recorder supplement extracted SGI’s IFL database and n32 SGI image reader from the donor CHD. The reader needs mode 0555. Repeating the import preserved both inodes. SGI Media Recorder then decoded the header and pixel data of its placeholder. The next request in SGI’s image library was `syssgi(SGI_QUERY_CYCLECNTR)`. Original IRIX returned the opaque mapping offset 0xaddac004, a period of 26,666 picoseconds and a 32-bit counter. The client opened `/dev/mmem` read-only.

A NetBSD module experiment exposes a single read-only page backed by a monotonic software counter. On that guest the timer error disappeared. The normal indirect render path then terminated Xorg while drawing the recorder preview. A private Xlib raster experiment kept both 4Dwm and the SGI recorder open. Pressing Record reported that it could not open the scratch files. The process trace showed three rejected opens with flags 0x8302. The donor’s installed header identifies 0x8000 as `O_DIRECT`.
