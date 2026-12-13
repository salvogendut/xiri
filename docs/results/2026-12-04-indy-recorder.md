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

## QuickTime export

SGI’s buffer diagnostics separated two failures. With the 64 KiB maximum on FFS, the data writer sometimes queued two buffers and asserted on their sequence. In another run every writer finished and the scratch files contained 37,171,200 bytes of data, 12,288 bytes of chunk descriptions and 4,096 bytes of buffer locations. The exported movie still contained only a 682-byte header.

A file-open trace on original IRIX showed the recorder loading `/usr/lib32/dmedia/imageconverters/libqtvideo.so` when exporting Apple Video (RPZA). On XiriBSD the same lookup failed. The revised Indy recorder supplement follows the original donor link and installs the verified n32 codec at that public path. A second import preserved the inode. The same traced export with the codec present produced a 3,361,406-byte movie.

The FFS compatibility call now reports the 4 MiB maximum observed on IRIX XFS. The 512-byte minimum and alignment are unchanged. NetBSD's `genfs_directio` splits a user request into smaller disk transfers internally. With only the maximum changed in a per-process diagnostic, SGI's three writers completed under tracing and produced a 3,035,790-byte movie. The wider request size lets the recorder queue fewer scratch writes per frame.

### Record and Stop on XiriBSD

The final test used IRIS `d4617493`, kernel `c042916b` (SHA-256 prefix) and the compatibility module built from NetBSD `35c34dd5882` (SHA-256 `8b5fd56549bee137f2b04168952071902e38369553037b1191f0d337ee2659e7`). The 6.5.22f user launched `/usr/local/bin/mediarecorder` with the command above, omitted the four timing switches, then clicked Record and Stop. The take used the synthetic NTSC source and disabled audio. FFmpeg decoded every sample of the finished QuickTime file and the copy matched the guest's SHA-256. [Decoded frame](2026-12-04-xiri-indycam-movie.png) · [NetBSD PR 10](https://github.com/salvogendut/NetBSD-xiri/pull/10)

| Movie | Size in bytes | Duration | Decoded samples | Distinct frame hashes |
| --- | ---: | ---: | ---: | ---: |
| Desktop Record and Stop, final module | 7,367,702 | 19.35 s | 463 | 297 |
| Timed diagnostic, 4 MiB maximum only | 3,035,790 | 8.07 s | 191 | 173 |
| Timed diagnostic, 4 MiB maximum and 4 KiB minimum | 3,361,406 | 8.11 s | 211 | 177 |

All three contain 320×240 Apple Video. The manual movie SHA-256 is `f425adfc04e740d80a38ea69c6ad449ce7cb333ff47dcf5d040c3a4462cc2007`. The updated `recorder-scratch` probe checks one 4 MiB aligned overwrite and read, with a marker in every sector. As an ordinary user, both o32 and n32 passed on each release. The 6.5.30f O2 donor kept its Indy video service disabled.

### Initial failure in the default movie task with audio

On the same XiriBSD desktop, double-clicking **camera** opened the SGI recorder with **Movie / IndyCam / General** selected. Double-clicking **microphone** and choosing **Movie from Connected Source → IndyCam** kept the recorder running. Pressing Record in either General task opened the movie-engine error dialog. A timed General run with only `-movieoptions audioenable=false` changed saved 2,052,998 bytes.

With audio enabled, the XiriBSD client opened `/dev/hdsp/hdsp0r2`, acquired its input ring and then got `ENOSYS` for ioctl 19. SGI’s `alGetFrameTime` uses that selector. Its companion `alGetFrameNumber` uses ioctl 11. A raw ring probe on the matching original IRIX Indy showed both calls writing 24 bytes. The fields were a 64-bit frame counter, two 32-bit ring cursors and a 64-bit timestamp. Five observations showed the counter advancing and the cursors wrapping. In a separate traced run of the original General task the recorder received SIGSEGV before saving a movie. An untraced repeat on original IRIX at the known 320×240 geometry with audio enabled reported `Block flush failed`. Neither run established a working sound-enabled reference. On XiriBSD, opening the camera’s **Tasks → Movie → Custom Settings** dialog once caused Xorg to exit with signal 11 and xdm started a new server. The video-only command above and the saved movie were qualified separately.

## IndyCam with stereo sound

The 6.5.22f **General** task recorded sound and moving video through both desktop icons at the default 48 kHz HAL2 setting, with the recorder acquiring a 44.1 kHz input port. The guest ran the donor's SGI Media Recorder under the ordinary desktop login. IRIS `d4617493` supplied an NTSC test pattern and a synthetic stereo microphone tone. The XiriBSD movies contain 320×240 Apple Video (RPZA) and signed 16-bit big-endian stereo PCM at 44,100 Hz. The tests copied each file out of the guest, checked its SHA-256, decoded every video sample and measured the tone on each channel. [Recorder on the XiriBSD desktop after Stop](2026-12-04-indycam-general-desktop.png) · [Decoded camera frame](2026-12-04-xiri-indycam-sound.png)

| System and action | Video duration | Decoded / distinct frames | Audio duration | PCM frames | Tone, left / right |
| --- | ---: | ---: | ---: | ---: | --- |
| Original IRIX, timed General task | 6.874 s | 125 / 122 | 6.824 s | 300,918 | 660 / 660 Hz |
| Original IRIX, Microphone → IndyCam, Record and Stop | 4.805 s | 96 / 93 | 4.765 s | 210,128 | 660 / 660 Hz |
| XiriBSD, default 48 kHz hardware, Camera | 7.808 s | 14 / 14 | 7.765 s | 342,452 | 660 / 660 Hz |
| XiriBSD, default 48 kHz hardware, Microphone → IndyCam | 14.982 s | 26 / 26 | 14.933 s | 658,561 | 660 / 660 Hz |
| XiriBSD, 44.1 kHz hardware control, Camera | 6.073 s | 11 / 11 | 6.037 s | 266,240 | 660 / 660 Hz |
| XiriBSD, 44.1 kHz hardware control, Microphone → IndyCam | 6.073 s | 11 / 11 | 6.037 s | 266,240 | 660 / 660 Hz |

To repeat, boot the matching test kernel and module with the IndyCam attached and log in to 4Dwm as the desktop user. Double-click **camera**, or double-click **microphone** and select **Movie from Connected Source → IndyCam**. Leave **General** selected, click **Record**, allow several seconds and click **Stop**. The resulting `movie*.mov` appears in the user's home. The regular NetBSD audio configuration works as installed. The 44.1 kHz control runs used `audiocfg set 0 r slinear_be 16 2 44100` and a tone generated for that clock. All these recordings used synthetic inputs.

SGI's original `genDeviceIcons` identifies the connected IndyCam. The Xiri desktop uses the donor's camera artwork and opens the recorder through the local X11 preview wrapper for the matching Indy recorder. The filetype also supplies the alternate open action. On the next cold boot with the camera disconnected, the camera icon disappeared and the test user's unrelated desktop link survived.

The NetBSD changes implement HDSP selectors 19 and 11 for the converter frame/time pair and audio ring position. The SGI poll threshold is exclusive and is stored as the complement of the requested number of sample words. The SGI worker also needs shared descriptors after opening the audio device. Closing a temporary native close-on-fork descriptor leaves a hint in the descriptor table, so the compatibility module now checks for an actual live entry. On original IRIX and both XiriBSD donor lines, the o32 and n32 audio probes passed in both directions. The 6.5.30f O2 donor kept its video service disabled. [Probes and reproduction](../../lab/irix-hdsp/README.md) · [NetBSD changes](https://github.com/salvogendut/NetBSD-xiri/pull/11)

A separate native regression buffered three blocks before reading. With 48 kHz hardware and a 44.1 kHz track, the old kernel reported 22,584 readable bytes and returned 7,528. The corrected sample-rate converter returned 22,580. In the reverse direction it returned 26,752 of 26,760 nominal bytes. Both donor lines passed both directions. Fractional block boundaries account for the small difference between actual and nominal bytes. Kernel SHA-256 `6999ffebfad7a310a34908d1b886b4f9d33658ba049fc73d7c0f36269a6e55a5`, module `0b3776b289308bcea8d8665ca0c3d2899200823321c76bea2c53cb5f13dccb40`.

The initial module multiplied each block by its rounded frame count. With 48 kHz hardware feeding the 44.1 kHz SGI input, the recorder saw 54,578 frames in its clock while only 54,568 had reached the ring. NetBSD reported zero dropped bytes. SGI stopped by itself and saved only 1.195 seconds of audio. The final module counts frames read from the native converter, accounts for actual input overruns, and keeps the clock running while the SGI ring is full. The full-ring probe also passed on original IRIX.

The final default-clock takes used NetBSD `c82d248f226`. The Camera export has SHA-256 `feb622e8682f7e5cfff8476aaeeb77fdc21b00f756b025586b7de79cfbd169a1`. The Microphone export has SHA-256 `da60ce4a87703ac3799dabe70641a2ce682a05e39f104aec87ef0491531b696b`. Sound-enabled video delivered 1.7–1.8 frames/s against 20 frames/s for the original IRIX microphone route. [Default-clock fix](https://github.com/salvogendut/NetBSD-xiri/pull/12)

Restoring a saved 4Dwm session can also invoke the vendor executable directly and bypass the X11 preview wrapper. Compare freshly launched and restored windows separately.

## Stereo movie frame rate

At the default 48 kHz HAL2 setting, both SGI desktop routes now save moving video near the 29.97 Hz NTSC rate. An ordinary `xiritest` user double-clicked each device, used the original General task and clicked Record and Stop. Both movies contain 320×240 RPZA video and 44.1 kHz stereo PCM. Each channel reproduced the 660 Hz test tone. These runs used IRIS `d4617493` with its advancing NTSC test pattern and synthetic audio.

| Emulated 6.5.22f Indy | Video seconds | Decoded frames | Distinct images | Frames/s | Stereo sample frames |
| --- | ---: | ---: | ---: | ---: | ---: |
| XiriBSD before the fix, timed General | 8.508 | 15 | 15 | 1.76 | 372,736 |
| Original IRIX, timed General with SGI timing diagnostics | 7.808 | 135 | 130 | 17.29 | 342,606 |
| XiriBSD with the module fix, Camera | 9.176 | 263 | 191 | 28.66 | 402,494 |
| XiriBSD with the module fix, Microphone → IndyCam | 9.209 | 270 | 231 | 29.32 | 403,408 |

### Cause and controls

SGI's recorder requests the analog input rate, selected input and digital input rate together through the older `ALgetparams` API. XiriBSD was missing master-device ioctl 5. The call failed, and the recorder read an untouched value as a sample rate. Its own diagnostic printed 269,577,456 Hz on XiriBSD and 44,100 Hz on original IRIX. The manual describes this same three-parameter query. [SGI Digital Media Programming Guide, example 6-4](https://techpubs.jurassic.nl/library/manuals/1000/007-1799-040/sgi_html/ch06.html)

The camera path kept up even in a slow take. The producer delivered all 285 incoming frames to SGI's movie queue, and the export contained 17. Increasing the queue depth yielded the same sample count as the baseline. The original SGI recorder also logged large video sequence jumps. Changing those jumps in isolation left the sound-enabled rate low. With the production video service in place, supplying the real audio rate in a disposable diagnostic raised the export to 271 frames in 9.91 seconds.

The module implements the packed query against the same analog clocks as the newer AL interface. Original IRIX preserved an unknown parameter's value and the words after the request. The o32 and n32 probes passed on original IRIX. Both XiriBSD donor lines passed the clock and port-count probes for record and playback at 44.1 and 48 kHz. The O2-derived donor ran the shared audio checks with its Indy video service absent. A separate 6.5.22f video-only take decoded 217 frames, 184 distinct, in 8.11 seconds. [NetBSD implementation and validation](https://github.com/salvogendut/NetBSD-xiri/pull/13)

### Reproduce the movie check

Use an emulated 6.5.22f Indy with the NTSC test pattern and the matching kernel and module. In 4Dwm, double-click **Camera**, press Record, wait several seconds and press Stop. Repeat from **Microphone → Movie from Connected Source → IndyCam**. Copy the completed movies to the workstation. Run this from the Xiri checkout with FFmpeg and ffprobe installed.

```sh
lab/sgi-video/check-sound-movie.py --min-fps 12 camera.mov
lab/sgi-video/check-sound-movie.py --min-fps 12 microphone.mov
```

The check fully decodes both tracks, counts distinct video images and divides decoded frames by video track duration. The 12 frames/s threshold separates the recorded regression from the original IRIX controls in these tests. The QuickTime nominal frame rate can still read as 29.97 for a movie with only two actual samples per second.

The candidate used NetBSD `fcc39d75080` and the previously qualified kernel. The kernel SHA-256 is `6999ffebfad7a310a34908d1b886b4f9d33658ba049fc73d7c0f36269a6e55a5` and the module SHA-256 is `4fa26cdc0e6c5dee2c1c83f3593ff512391d764161e7859337577d5b05ca9731`. The Camera export SHA-256 is `015e62ebd4ce658ce95e3d5201977fd0c911fe8ceb7a69b05f363faebd01947f` and the Microphone export SHA-256 is `4046caf4061370afadad490e6d7834e20121063175b58590def8bac5159c9b9d`.

## Media Recorder after a saved 4Dwm login

On the emulated 6.5.22f Indy, log in as `xiritest`, open **Camera**, leave the recorder open, log out with session saving enabled, then log back in through xdm. One Media Recorder window returned. Its IndyCam preview showed the eight bars in the same order as the original IRIX control. The moving lower third changed 24,960 pixels between XiriBSD screenshots and 24,926 on IRIX. The reference recorder was set explicitly to IndyCam. Its default after restore was Y/C. [Restored recorder after Stop](2026-12-04-restored-indycam.png)

Clicking Record and Stop after a cold boot and login saved a 7.207-second, 320×240 RPZA movie. FFmpeg decoded 213 frames, 184 distinct, at 29.55 frames/s. The two 44.1 kHz PCM channels contained 315,957 sample frames and each reproduced the 660 Hz test tone. Xorg kept PID 1947 through capture, export and the subsequent Play attempt. These checks used synthetic video and audio in IRIS `d4617493`.

| Check | Finding |
| --- | --- |
| 4Dwm restart command | SGI saves only the executable path on both systems. On XiriBSD the vendor path bypassed the local renderer. The baseline movie decoded, then Xorg exited with signal 11. The updated desktop redirects the saved bare command through the same launcher as Camera. |
| Live preview | Both fresh and restored windows originally showed a blank pane. Xt uses `select()` to wait for a queued frame. NetBSD asks for `POLLRDNORM` on a read set. The previous digital-media FIFO accepted only `POLLIN`, leaving the recorder asleep with a frame already queued. Both attached FIFOs and watcher descriptors now wake for the requested read events. [NetBSD PR 14](https://github.com/salvogendut/NetBSD-xiri/pull/14) |
| ABI controls | The o32 and n32 probes checked empty, populated and drained FIFOs with 128- and 264-byte payloads. All four passed on original IRIX. On the preceding XiriBSD module all four failed at the populated read set. Both XiriBSD donor lines passed with the updated module. The O2-derived 6.5.30f control used a temporary FIFO device private to the test account. Its VINO node and Indy video service were absent. |
| Play in the SGI recorder | Selecting the exported movie and pressing Play showed “Error while opening port for movie playback.” The loader requested `/usr/lib32/dmedia/movie/mvrenderGL.so`. The prepared guest lacked that directory. The workstation decoded the same movie successfully. |

For a repeatable preview check, capture two desktop PNGs one second apart on each system with the pointer outside the image. Take immediate screenshots while the pattern moves. Pass the top-left pixel of each **320×240 raster** to the comparison. The origins below are from this run.

```sh
python3 lab/sgi-video/compare-preview.py --recorder \
    --irix-origin 102 120 --xiri-origin 36 64 \
    irix-a.png irix-b.png xiri-a.png xiri-b.png
python3 lab/sgi-video/check-sound-movie.py --min-fps 12 restored.mov
```

The boot kernel SHA-256 was `6999ffebfad7a310a34908d1b886b4f9d33658ba049fc73d7c0f36269a6e55a5`, the module was `63ebc20969e9dff025f017a45ec1bdd54923d65ee85d68caeca82e9857500f1b` and the exported movie was `17efb1648d1b969741da7b1e63e67d6d68a58ac09b74810f695852ddbea4dbd1`.

## Playback inside SGI Media Recorder

On December 5 the emulated R4400 Indy running XiriBSD with the 6.5.22f donor recorded a 7.11-second movie as `xiritest`. Selecting the saved clip and pressing **Play** twice reproduced the whole picture and stereo sound inside Media Recorder. After each play the original recorder returned to live preview. Xorg kept PID 1758. The input was the emulator’s synthetic NTSC pattern and a 660 Hz stereo tone.

![SGI Media Recorder playing the saved movie on XiriBSD](2026-12-05-indy-recorder-playback.png)

| Check | Observation |
| --- | --- |
| Original IRIX 6.5.22f | The same Play action showed eight color bars over a moving grayscale ramp and produced stereo DAC output. Between two screenshots, 25,296 ramp pixels changed. The HAL2 inventory record was class 10, type 3, unit and controller zero, state 0x4010 (revision 4.1.0). |
| XiriBSD recorder window | All eight bar colors matched the original. Between two screenshots from each play, 24,960 pixels changed in the lower ramp. Each screenshot pair was taken while the recorder displayed “Playing movie clip”. |
| Saved movie | The 320×240 QuickTime file decoded to 166 RPZA frames, 148 distinct, and 311,458 stereo PCM frames at 44.1 kHz. |
| XiriBSD audio output | The emulated HAL2 DAC ran at 48 kHz. Both channels reproduced 660 Hz in 29 quarter-second windows on each play. The movie SHA-256 was `6ee9246328b19db4cdfae125a6fc50909cad719bf0cf0f50073f1d60aa4639d9`. |
| ABI controls | Run `camera-o32 indy-playback-devices` and `camera-n32 indy-playback-devices` to check the emulated Indy's HAL2 inventory and the ordinary caller's read-only scheduling-priority query. Both passed on original IRIX and the 6.5.22f XiriBSD desktop. On the R5000 Indy with the 6.5.30f donor, both ABIs passed as `xiritest` with HAL2 attached. With emulator audio disabled, the native driver did not attach and both `indy-no-audio` probes passed. Neither 6.5.30f control had an Indy VINO device. |

The 6.5.22f recorder supplement imports SGI’s `mvaudio.so`, `mvrenderGL.so` and `mvopenglx.so` from the owner’s donor into `/emul/irix/usr/lib32/dmedia/movie/`. The recorder loads them locally before it creates workers that share its address space. The native HAL2 driver publishes its measured revision, and the compatibility module reports it to SGI applications. The local Xlib renderer advertises the ABGR format it draws and applies the recorder's viewport and orthographic transforms for playback. The O2-derived 6.5.30f donor has its own import plan and supplies no Indy VINO software. [NetBSD playback changes](https://github.com/salvogendut/NetBSD-xiri/pull/15)

To repeat the desktop check, open Camera, record several seconds with the General task, press Stop and wait for the clip to appear. Select that clip and press Play. Watch the moving ramp during the **Playing movie clip** caption and measure the speaker output during that interval. Let the recorder return to preview and press Play on the same clip again. For the framebuffer comparison use `lab/sgi-video/compare-preview.py --recorder` with the top-left corner of the movie raster on each system.

## Opening a saved movie from File Manager

Double-clicking a QuickTime file in SGI File Manager launches SGI Media Player. The earlier **Play** check covered the separate player embedded in Media Recorder. On original IRIX 6.5.22f, the standalone player opened the reference camera movie, displayed the moving grayscale ramp and played its 660 Hz tone on both channels. The same file on XiriBSD initially produced the reported loader error for `//usr/lib32/dmedia/movie//mvrenderGL.so`.

On the local 6.5.22f Indy, the desktop now starts the original Media Player through `/usr/local/bin/mediaplayer`. Its Xlib adapter opens SGI’s movie ports and the RPZA codec before the playback workers share the address space. The SGI graphics port’s `MVGFX_DRAW_IMMEDIATELY` setting displays each decoded frame on the front buffer. The wrapper also accepts the space escapes SGI File Manager supplies in its QuickTime file action. Restored 4Dwm sessions use the same local launcher for this player. The O2-derived 6.5.30f donor has a different Media Player executable and no VINO. Its launcher passed the arguments through to the original executable.

The desktop test double-clicked `/var/tmp/Xiri Movie Test/Indy Test.mov` as `xiritest`, then clicked **Play**. The seven-second, 320×240 RPZA file had SHA-256 `17efb1648d1b969741da7b1e63e67d6d68a58ac09b74810f695852ddbea4dbd1`. Its eight bar colors matched the original IRIX playback. Comparing two frames found 24,960 changed pixels on XiriBSD and 24,804 on IRIX, in the moving ramp. Xorg retained its PID through playback.

![SGI Media Player displaying the synthetic reference movie at 5.072 seconds on XiriBSD](2026-12-05-indy-mediaplayer.png)

### HAL2 playback clock

The reference movie has 44.1 kHz stereo audio. On a freshly booted Indy at the default 48 kHz, Media Player opened its output port and called the older `ALsetparams` to select 44.1 kHz. That request failed and `ALgetparams` still reported 48 kHz. The nominal 660 Hz tone measured about 718 Hz on both channels. Starting with HAL2 at 44.1 kHz produced the original 660 Hz on both speakers in 30 quarter-second windows, with 24,960 pixels changing between two displayed frames.

The manual webcam test image sets the following line in `/etc/rc.local`, before desktop clients acquire the audio device. This Indy reported 44.1 kHz for both playback and capture. Its synthetic microphone fixture uses the same rate. Other installations retain their existing defaults. Runtime switching through the older IRIX audio call is still open.

```sh
/usr/bin/audiocfg set 0 p slinear_be 16 2 44100
```

A cold boot of a copy of the finished manual image confirmed the setting survived restart. SGI Media Recorder saved a fresh 5,231,889-byte movie from synthetic IndyCam and microphone input as `xiritest` (SHA-256 `112798bad392a0b93daebec92a00f4468419cb72633b3e35014b58e7a69ee332`). Double-clicking it in File Manager and pressing **Play** changed 24,960 pixels in the video pane and reproduced 660 Hz on both channels in 33 quarter-second windows. Xorg kept PID 2611 through recording and playback.

### Using a host webcam

The earlier recorder test launcher selected the emulator’s synthetic pattern. To use the host’s first V4L2 webcam on this version of IRIS, select the camera in the machine configuration.

```toml
[[devices]]
type = "camera"
at = "video"
backend = "webcam:0"
```

On this workstation, IRIS `d4617493` identified the Logitech C922 at `/dev/video0`, opened 800×600 YUYV at 24 fps and reported receipt of its first frame. SGI Video In displayed a changing 640×476 preview under XiriBSD. Two XWD streams from the window went directly to `cksum` and returned 4105251645 and 3328074922 for 1,221,744 bytes each. No webcam image or recording was retained. The standalone playback test and its screenshot used synthetic video and audio. The manual bundle selects the C922 for video and a synthetic microphone for sound.
