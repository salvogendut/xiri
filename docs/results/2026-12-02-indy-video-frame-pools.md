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

## Next implementation check

Implement one bounded DMS pool shared between the SGI video service and an authorized client. Test acquisition, frame-sized mapping, release, pool teardown and rejection of stale or unrelated handles before attaching a DMA producer. Then feed a completed native frame into that pool, determine its pixel layout from the client’s negotiated format, and signal completion only after the data is ready. The end-to-end check is the same two-frame `vidtomem` command, decoded and compared as above, followed by close and reopen. Media Recorder will need its own transfer trace and acceptance test. [Video handover](../INDY-VIDEO-HANDOVER.md)
