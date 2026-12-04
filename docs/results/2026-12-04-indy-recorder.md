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

NetBSD commit `76e7b5e67b1` supplies a 32-bit software counter in microsecond units. Its read-only page refreshes on the 100 Hz kernel clock. The ordinary user could read advancing values after closing the descriptor. Writable and executable mappings, a mapping at a second page offset and a later attempt to grant write access were rejected. The original SGI image library got past its timer initialization. [NetBSD PR 8](https://github.com/salvogendut/NetBSD-xiri/pull/8)

The same module translates IRIX `O_DIRECT` and answers `F_DIOINFO` on ordinary FFS files. Media Recorder created `.chunkdesc`, `.bufferloc` and `f` in its scratch directory and successfully queried the alignment of all three descriptors. The four combinations of o32/n32 and 6.5.22f/R4400 or 6.5.30f/R5000 passed the clock and aligned scratch I/O probes as `xiritest`. The latter guest started X and kept its O2 donor profile without an Indy video service. [SGI fcntl manual](https://help.graphica.com.au/irix-6.5.30/man/2/fcntl)

## Remaining movie failure

A diagnostic Xlib renderer opened the original 576×360 Media Recorder window on the 6.5.22f desktop. Clicking Record still reported “Cannot open scratch files containing raw data for movie creation.” In the syscall trace the first shared I/O worker started successfully. It then requested `prctl(PR_TERMCHILD)`, which returned `ENOSYS`. A separate isolation run let that single request return success for diagnosis. The worker attempted to grow the shared heap to `0x1014e000` and start another worker with `sproc(entry, 0x7f, arg)`. Both returned `EOPNOTSUPP`. The video service trace in that run showed channel B accepting the original 153,600-byte UYVY recording queue, entering its wait and then stopping without a saved movie. The diagnostic override cannot deliver the requested parent-death signal. [SGI prctl manual](https://techpubs.jurassic.nl/manpages_0530/cat2/standard/prctl.html)

The current compatibility module represents a share group as two members. Supporting this worker tree requires preserving private PRDA and local mappings, propagating shared heap changes to every member, and releasing them correctly on exit. Test the original recorder again when these operations and parent-death notification are available. One automatic attempt also returned the desktop to xdm with an Xorg signal 11. The manual check displayed the SGI error dialog.

On the revised emulator and experimental service, SGI Video In displayed a changing 640×476 window on XiriBSD. Two XWD captures of the window, each 1,221,744 bytes, returned checksums 954492283 and 3204529314. SGI `vidtomem` saved two 298,208-byte 640×480 images with checksums 3452151824 and 226992892. These regression tests used the synthetic input.

The kernel boot file SHA-256 was `f56a328ba203663708956cd8e12197087e1645b3620a1ce61b097634dacc7a55`. The tested compatibility module SHA-256 was `e2f14cd38e637b4b75c020cdd11dacac2afc6f2a5a9f61722bb1d1883b9e9973`.
