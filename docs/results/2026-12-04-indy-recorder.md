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

## Initial recorder worker trace

A diagnostic Xlib renderer opened the original 576×360 Media Recorder window on the 6.5.22f desktop. Clicking Record still reported “Cannot open scratch files containing raw data for movie creation.” In the syscall trace the first shared I/O worker started successfully. It then requested `prctl(PR_TERMCHILD)`, which returned `ENOSYS`. A separate isolation run let that single request return success for diagnosis. The worker attempted to grow the shared heap to `0x1014e000` and start another worker with `sproc(entry, 0x7f, arg)`. Both returned `EOPNOTSUPP`. The video service trace in that run showed channel B accepting the original 153,600-byte UYVY recording queue, entering its wait and then stopping without a saved movie. The diagnostic override cannot deliver the requested parent-death signal. [SGI prctl manual](https://techpubs.jurassic.nl/manpages_0530/cat2/standard/prctl.html)

The module in this first run represented a share group as two members. One automatic attempt also returned the desktop to xdm with an Xorg signal 11. The manual check displayed the SGI error dialog.

On the revised emulator and experimental service, SGI Video In displayed a changing 640×476 window on XiriBSD. Two XWD captures of the window, each 1,221,744 bytes, returned checksums 954492283 and 3204529314. SGI `vidtomem` saved two 298,208-byte 640×480 images with checksums 3452151824 and 226992892. These regression tests used the synthetic input.

The kernel boot file SHA-256 was `f56a328ba203663708956cd8e12197087e1645b3620a1ce61b097634dacc7a55`. The tested compatibility module SHA-256 was `e2f14cd38e637b4b75c020cdd11dacac2afc6f2a5a9f61722bb1d1883b9e9973`.

## Nested workers and movie output

The recorder now creates its I/O process and three child writers on the 6.5.22f XiriBSD Indy. The matching kernel and module support parent-death SIGHUP, a shared heap across nested full-share workers, counted wait/wake operations on a shared arena, and the MIPS cache-flush call. The module limits a full-share group to eight processes. Its priority-ordered semaphore path supports a single blocked waiter per gate. [NetBSD PR 9](https://github.com/salvogendut/NetBSD-xiri/pull/9) · [Worker probes and commands](../../lab/irix-sproc/README.md)

| Control | Original IRIX 6.5.22f | XiriBSD 6.5.22f | XiriBSD 6.5.30f |
| --- | --- | --- | --- |
| n32 parent-exit signal and noninheritance | Pass | Pass | Pass |
| n32 counted waits across workers | Pass | Pass | Pass |
| n32 and o32 nested shared heap and cache flush | Pass | Pass | Pass |
| Existing o32 Sound Editor full-share control | Previously qualified | Pass | Pass |

Both XiriBSD tests used a matched boot kernel and module. IRIS revision `d4617493` includes the upstream settings changes and the Indy VINO fix. The XiriBSD 6.5.30f Indy used the O2-derived donor with its video service disabled. The 6.5.22f R4400 test used an IRIS synthetic NTSC camera and disabled recording audio. [IRIS PR 5](https://github.com/salvogendut/iris/pull/5)

On a fresh copy of the prepared 6.5.22f desktop, the ordinary user launched `/usr/local/bin/mediarecorder` with the movie, source and output options above, omitting `-delay -duration -start -exitdone` for the manual test. Clicking the red Record button started four workers. Clicking Stop produced a 682-byte QuickTime file. A separate timed run also produced 682 bytes. FFprobe rejected both headers. The same Xorg PID served both manual actions. On an earlier disposable desktop, 4Dwm restored another recorder on login and Xorg exited during the test. Check for an existing recorder before comparing traces.

A traced take wrote 4,521,984 bytes to the recorder's scratch file `f`. Its aligned 65,536-byte writes and 30 cache flushes succeeded. FFmpeg decoded the first and tenth 153,600-byte blocks as 320×240 UYVY frames with distinct hashes, `6733afd9f938de6716ad86e036479519` and `08b6437c2c020202a3831b940fed7fac`. The first decoded image shows the synthetic color bars and the moving ramp. This locates working capture inside SGI's own recorder. [Frame from the XiriBSD scratch file](2026-12-04-xiri-recorder-raw.png)

The writer reported `buf->number == usg->totalwritesissued` in `movierecord.c` at line 1045. Both scratch indexes, `.chunkdesc` and `.bufferloc`, were empty. Compare the first buffer submitted to each of the three writer queues with original IRIX, including the buffer number and the next expected write number. Acceptance requires a saved movie with multiple decoded, changing samples after Record and Stop.

On the same desktop, SGI Video In displayed a 640×476 window. Two captures of that window two seconds apart were 1,221,744 bytes each with checksums 1686461463 and 3323756390. After the viewer closed, SGI `vidtomem` saved two 282,296-byte still images, with checksums 2689915117 and 3638195296.

### Controls on the matching original Indy

On the same emulator revision, the packaged SGI recorder produced a 2,799,306-byte RPZA movie with 173 distinct decoded frames as root. The ordinary `guest` login produced 176 decoded frames, 154 distinct, in a 2,855,870-byte movie. Both used the same synthetic source and 320×240 recording geometry.

The direct-I/O query on the original XFS scratch directory returned a 128-byte buffer alignment, 4,096-byte minimum and 4 MiB maximum. NetBSD FFS reported 512, 512 and 65,536 bytes respectively. A per-process diagnostic requesting the larger maximum on XiriBSD also produced a 682-byte file. The diagnostic was confined to the lab.

With `MVRERRORSPEW=1`, XiriBSD's recorder also reported that it could not raise its scheduling priority or pin its buffers. The packaged IRIX executable carried `CAP_SCHED_MGT`. A capability-free copy reported a block-flush failure on one attempt. A later repeat of the packaged executable in the same session also failed to create a movie. These later runs did not isolate a privilege dependency. Use a fresh login for each side of the next comparison.

| Qualified worker-test artifact | SHA-256 |
| --- | --- |
| Kernel boot file | `c042916b0ae2d6b18c49d811a457bdfec93f06e191f1859f24352b674eb79db3` |
| IRIX compatibility module | `382aaa353ad2c3a8b1fb45239bda445629b2d664120073a6b442fae2a0d73f80` |
