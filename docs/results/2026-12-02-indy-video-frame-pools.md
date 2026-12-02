# How the IRIX Indy delivers a frame to vidtomem

Original IRIX 6.5.22f delivered two different 640×480 images to SGI’s `vidtomem` on an emulated R4400 Indy. XiriBSD can capture the same test pattern through native `/dev/video0`. Delivering those pixels to this SGI client also requires the IRIX digital-media pool device, `/dev/dms`, and notifications from the VINO capture engine. SGI desktop frame delivery is still open. [Native capture qualification](2026-11-29-xiribsd-vino-review.md)

## Reproduce the original capture

Use a disposable copy of the original-media IRIX 6.5.22f Indy installation. The reference used IRIS fork revision `355b1de2`, CPU `r4400`, Newport graphics, and the NTSC `test_pattern` on VINO D1. Boot the graphical desktop and confirm that `hinv -c video` reports a connected IndyCam and `vlinfo` lists VINO. With the original `videod` running, execute the following on IRIX.

```sh
/usr/sbin/vidtomem -n 0 -v 0 -o 0 -c 2 -I -f /tmp/xiri-frame
cksum /tmp/xiri-frame-00000.rgb /tmp/xiri-frame-00001.rgb
```

Each SGI RGB file was 300,848 bytes in this run. Both decoded to 640×480. Comparing the decoded RGB pixels found 90,271 changed pixels, all in rows 320 through 477. The 320 rows of static colour bars matched. The test pattern advances while the emulator runs, so later runs can produce different checksums.

| Reference frame | SHA-256 |
| --- | --- |
| 00000 | `0a108188b6e8cbe47892eb28bc9d1dcdcfad3ba110bd21efe19f8d931b2f7af2` |
| 00001 | `7efbdb80538263274925e71d0d5071a16d73661dd5c89ba29b1ae6c3c9a20b1f` |

## Follow the buffer through the client and server

IRIX’s own syscall tracer reproduces the client-side evidence. A single-frame trace keeps the image writer’s output short.

```sh
/usr/sbin/par -s -i -SS -t 20 /usr/sbin/vidtomem \
    -n 0 -v 0 -o 0 -c 1 -I -f /tmp/vino-par >/tmp/vino-par.log 2>&1
grep -e '/dev/dms' -e '0x6466' -e 'MAP_SHARED' /tmp/vino-par.log
```

The client opens `/dev/dms` three times with `O_RDWR`. It submits `0x64660001` on the pool descriptor. During the two-frame capture the input began with a buffer count of 4, a size of `0x12c000` bytes per buffer and an alignment of `0x1000`. In the single-frame trace, the client waits for a notification on its connection to the SGI video server. It then uses `0x64660205` and `0x64660104`, maps 1,228,800 bytes read/write with `MAP_SHARED` on its first DMS descriptor, writes the image, unmaps the region and releases the block with `0x64660103`. The two-frame trace returned different block IDs to that same client.

On the server side, the original `vino.so` uses `dmPoolAttach`, `dmBlockMap` and `dmFifoEnq`. An ioctl trace during the same capture saw both a VINO control descriptor and separate DMS descriptors. On the VINO descriptor it observed `0x76690002`, then two `0x7669000a` calls returning the words `0x140` and `0x40`, and transfer teardown. The individual event bits still need to be identified. The client imports `vlDMPoolRegister`, `vlDMBufferGetValid` and `dmBufferMapData`. These observations identify the DMbuffer path used on this donor. SGI documents the two buffering APIs and their different ownership rules. [SGI Video Library Programming Guide, chapter 5](https://techpubs.jurassic.nl/library/manuals/3000/007-3595-001/sgi_html/ch05.html)

## What the three desktop actions do

The 6.5.22f Indy comparison used IRIS `b5fff198`, an R4400, and a synthetic NTSC camera. On original IRIX, double-clicking the camera opened SGI Media Recorder in movie mode. With IndyCam selected, **Video Panel → Utilities → Live Video Input** opened SGI Video In. Two samples of the preview changed in 91,168 of 636 × 469 interior pixels. The eight upper colour bars stayed still and the lower ramp moved. The separate two-frame `vidtomem` command exited zero. This run verified the preview and still capture. It did not qualify writing a movie in Media Recorder.

On revision 03 of XiriBSD, the camera desktop action invoked the donor's `mediarecorder -media movie -source video -jack camera`. The process faulted in `Recorder::currentFrameRate` while selecting a movie frame rate. Starting Media Recorder through the microphone and choosing **Movie → IndyCam** reproduced the failure. The Video Panel menu did start `videoin`. It exited during capture setup, before showing a preview.

## Candidate kernel and module

VINO now reserves an exclusive SGI control descriptor and negotiates the requested input channel and an available memory drain. The new compatibility device at `/emul/irix/dev/dms` supports creating a digital-media pool, attaching to it, allocating and mapping a frame, mapping the entire pool and polling for free buffer space. The SGI page fields use the page size returned by `sysmp(MP_PGSIZE)`. Original IRIX returned 4096 bytes and XiriBSD returned 8192 on these guests.

| Test | Result |
| --- | --- |
| Original IRIX R4400 | The o32 and n32 probes passed channel selection and shared frame mapping. Two independent descriptors saw each other's changes through a 1,228,800-byte mapping. |
| XiriBSD R4400, 6.5.22f | As `xiritest`, all six modes below passed in o32 and n32. Two native VINO reads wrote directly into SGI-mapped memory. A second mapping verified every byte of the 320 colour-bar rows and a changing ramp. |
| Two XiriBSD accounts | `xiritest` (uid 1001) opened a live pool across descriptors. `native` (uid 1000) received IRIX `EINVAL` for the same ID in both ABIs. On original IRIX a separate `guest` account could attach to root's live pool given its ID. |
| XiriBSD R5000, O2-derived 6.5.30f donor | The same module cold-booted to 4Dwm and Icon Catalog. Running the device setup twice left both Indy-specific SGI nodes absent. |
| Unmodified 6.5.22f SGI clients on XiriBSD | `vidtomem` obtained a VL path and created a pool but reported `VL: Bad node passed as parameter`. Video In reached `vlCreateBuffer` and reported `VL: Failed allocation of resource or memory`. |

Build the probes with `lab/sgi-video/build-camera-abi.sh` as described in the [ABI check](2026-12-02-xiribsd-video-panel.md#repeating-the-abi-check). On the disposable XiriBSD Indy, stop `xiri_videod` for the exclusive board probes, and run each mode as the desktop user. The last mode expects the IRIS NTSC test pattern.

```sh
for abi in o32 n32; do
    for test in board control connection pool pool-lifetime capture-pool; do
        /var/tmp/camera-"$abi" "$test" || exit 1
    done
done
```

Restart `xiri_videod` before using the desktop. To repeat the ownership check, run `camera-n32 pool-hold` in a terminal and keep it open. Supply the printed ID to `camera-o32 pool-own ID` as the owner and `camera-n32 pool-deny ID` from another account. Press Return in the first terminal to release the pool.

Double-clicking the camera on the candidate again left a Media Recorder core file in the desktop user’s home. The microphone action opened the original recorder in Audio mode. During one combined run the guest console stopped responding with that window open. The saved exception PC resolved to NetBSD’s audio downsampler, `audio_track_freq_down`. The available evidence does not establish a cause for that separate stop.

The kernel and module were built from NetBSD commit `8bc56a3dd33`. [NetBSD changes](https://github.com/salvogendut/NetBSD-xiri/pull/3)

The tested kernel ELF32 SHA-256 was `cb300237f953d9d80ed519b22e4f9cad400042474f5580c8e4f188c0c5e00513`. The module SHA-256 was `af674d5113b7624bb432fa74b408d880c2cca1c9a1bd687bbda61f214efaf4b7`. These checks used private overlays of the revision 03 reference images.

## SGI queue and desktop retest

Original IRIX creates a server FIFO with 100 entries of 264 bytes for the still client. Video In also creates a four-entry FIFO with 128-byte entries. On original IRIX, requests `0x64660201` and `0202` created and attached a FIFO. Requests `0206` and `0207` got and set 160 bytes of FIFO user data. Enqueue (`0204`) made both the FIFO and a registered watcher readable. Dequeue (`0205`) emptied it and a second dequeue returned IRIX `EBUSY`. The dequeue argument contained two 64-bit user addresses, including in n32.

The VINO transfer setup (`0x76690002`) used 27 words, including pool and FIFO IDs. The two-frame still request used a 2,560-byte stride and 1,228,800 bytes per frame. The continuous Video In request used 640 × 476 × 4 bytes. The next implementation must associate the authenticated client with the service's FIFO, pass frame ownership and metadata, and wake the client after capture. Verify pixel order, close and reopen using two decoded SGI stills, then check the Video In window and a movie saved and reopened by Media Recorder. [Video handover](../INDY-VIDEO-HANDOVER.md)

The follow-up module at NetBSD `c85cb27a3a4` implements both queue sizes. Each SGI record contains a 128-byte header in addition to the requested payload. Original IRIX and XiriBSD therefore copied 256 bytes for a 128-byte payload and 392 bytes for a 264-byte payload. The producer released its frame immediately after enqueue. The consumer dequeued the frame, mapped it through the FIFO descriptor, verified the first and last bytes, and released it. The watcher became readable on enqueue and cleared on dequeue. Both ABIs passed both queue sizes on both operating systems. Repeat with `camera-o32 fifo`, `camera-o32 fifo-large` and their n32 counterparts.

The R4400 ran all sixteen checks as `xiritest`. The unmodified SGI Video In client now passed buffer creation and printed `videoin(begin transfer): VL: Buffer allocation failed`. SGI `vidtomem` printed path ID 4194306, followed by `VL: Bad server passed as parameter`. Both exited 1. The R5000 again logged into the O2-derived 4Dwm desktop. The tested module SHA-256 was `bc40569f865d2247ff60b71968b35ebc6a6be360e7dcb40561972278a3002706`.

The selected service model keeps one boot-time SGI service for local users. A frame pool or FIFO belongs to its creating user. The server needs to identify the local peer for a request before receiving access to that peer’s frames. A bare numeric pool ID is insufficient.

## Boot-time service and two local users

On the R4400, the original 6.5.22f `videod` runs as `_xirivideo`. The
native supervisor gives it one root-opened service descriptor. For each
registration the kernel reads the effective UID from the connected Unix
socket. The adapter checks pool and FIFO ownership before the SGI library
can reuse a cached handle. It is enabled for the measured donor executable
with SHA-256 `4dee9248ab6d2ea567947f26aa3ab8c19a7e774c53505e1170a0949c184f03ce`.

Two users held separate pools open at the same time. An unprivileged test
server with the same inherited descriptor checked each requested ID and
then tried to attach to the pool. Both client ABIs were exercised.

| Login | Pool owner | ID check | Attach |
| --- | --- | --- | --- |
| xiritest (n32) | xiritest | passed | passed |
| native (o32) | xiritest | EACCES | EINVAL |
| native (o32) | native | passed | passed |
| xiritest (n32) | native | EACCES | EINVAL |

The ordinary DMS descriptor denied service operations on every request.
The root-owned service node had mode 0600 and neither login had read access. To repeat, run
`camera-n32 pool-hold` as one user and `camera-o32 pool-hold` as the other.
As root, create a temporary socket directory owned by `_xirivideo` with
mode 0755, and start this four-request probe. Supply an unused pathname
in that directory as `$socket`.

```sh
(umask 000; exec chroot -u _xirivideo -g _xirivideo / \
    /var/tmp/camera-n32 peer-server "$socket" 9<>/var/run/xiri-video-peer)
```

Using a separate terminal for each user, run `camera-n32 peer-own SOCKET MY_ID`
and `camera-n32 peer-deny SOCKET OTHER_ID` as the first user, and the same two
commands with `camera-o32` as the second. Keep both pools open until all four
requests have returned zero. The server then exits.

With the actual SGI service running, the original `vidtomem` acquired a
path and attached the server FIFO under both logins. Its new diagnostic
was `VL: Bad Ioctl`. A trace of `videod` showed that the event-mask ioctl
`0x76690009` and transfer-start ioctl `0x76690002` both returned
`ENOSYS`. On original IRIX both succeeded. Original 640×480 SGI stills
mapped four bytes per pixel in A, B, G, R order. The hardware supplies
UYVY. The vendor path still needs format conversion, a completed frame in
the requesting user's queue and the corresponding VINO event. A successful
test must reopen and compare the two SGI stills, observe a moving Video In
window, and save and reopen a Media Recorder movie.

The matching module was built from NetBSD `4abb63d89a6` and has SHA-256
`9be511a5464525bf4d9fd6564d09012e5317377806bd3420dbac712d6f3cf178`.
The 6.5.22f desktop cold-booted with the dedicated account and the SGI server responded to `vlinfo` both before and after a service restart. The O2-derived 6.5.30f desktop started with this module and kept the
Indy service and service node absent. These are regression checks on private
disk overlays. The 6.5.22f run used IRIS’s synthetic NTSC camera. [NetBSD pull request](https://github.com/salvogendut/NetBSD-xiri/pull/4)
