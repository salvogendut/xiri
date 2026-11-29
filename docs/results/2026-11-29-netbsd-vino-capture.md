# Native NetBSD VINO capture — Indy (2026-11-29)

[Video handover](../INDY-VIDEO-HANDOVER.md) step 2: a native NetBSD process
captures IndyCam frames through a new `vino(4)` driver. Two 640×480 frames
read from `/dev/video0` show the same SMPTE bars and animated luma ramp as
the [original-IRIX reference](2026-11-28-indy-video-reference.md).

## Result

| Check | Outcome |
| --- | --- |
| Attach | `vino0 at mainbus0 addr 0x1f080000: SGI VINO rev 0` · `video0 at vino0: vino` |
| Capture | `dd if=/dev/video0 bs=614400 count=1`, twice: two complete 614400-byte frames, ~50 ms each |
| Integrity | Frames copied out through the scratch disk; host MD5s match the guest's `md5` |
| Format | 640×480 UYVY (YUV 4:2:2), both interlaced fields present in the active image |
| Bar order | white, yellow, cyan, green, magenta, red, blue, black — identical to IRIX |
| Motion | 0.41% of pixels differ by more than eight levels; 28.87% differ at any level |

[Frame 1](2026-11-29-netbsd-vino-frame-1.png) ·
[Frame 2](2026-11-29-netbsd-vino-frame-2.png) ·
[record](2026-11-29-netbsd-vino-capture.json)

The stored native PNG has green rows at zero-based y=476, 478 and 479. Unwritten UYVY zeros decode as green. The original IRIX RGB still has black rows at 478 and 479. The later XiriBSD driver initializes clipped output to neutral black. [64-bit XiriBSD review and correction](2026-11-29-xiribsd-vino-review.md)

## The driver

`sys/arch/sgimips/dev/vino.c` and `vinoreg.h` in NetBSD-xiri (`xiri`,
`a51c3eb97b3`).

- Attaches on `mainbus` at the GIO alias `0x1f080000`; the match reads the
  revision register, which is VINO (`0xb0`) on the Indy and EISA space on the
  Indigo2.
- One frame per DMA arm: channel A interleaves even and odd fields into a
  descriptor-mapped 150-page buffer, selecting the digital IndyCam input. The
  end-of-field interrupt (IOC LOCAL1 bit 6, level 14) stops DMA after the second
  field and wakes a delivery thread; the thread hands the frame to `video(4)`
  and re-arms. `video(4)`'s stream lock is an adaptive mutex, so it is never
  taken in interrupt context.
- Register programming follows the IRIX 6.5 driver's trace (clip, frame rate,
  FIFO threshold), with UYVY instead of RGBA32.

## Three bugs found on the way

1. **iris — the VINO interrupt line could never drop.** `intr_status_w` cleared
   the status bits and then called `raise_interrupt`, which deasserted only when
   the *previous* status was non-zero — already zero by then. Once raised, a
   guest acknowledgement left IOC LOCAL1 bit 6 high and NetBSD's int2 handler
   looped forever. IRIX escaped by clearing the enables in CONTROL while status
   was still set. Fix: the line follows "any enabled status bit", plus a unit
   test (`irq_level_tests`); iris `xiri` `d9df29db`.
2. **NetBSD `video(4)` — uninitialised buffers.** `video_buffer_alloc()` used
   `kmem_alloc()`, so each buffer's `busy` counter and v4l2 flags were garbage.
   `videoread()` sleeps while `busy` is non-zero; under a DIAGNOSTIC kernel the
   allocator's fill pattern made that permanent even with frames queued. Fix:
   `kmem_zalloc()` (`7df5c3c0857`). It came in with the upstream commit that
   added the busy flag, so it is a candidate for upstreaming.
3. **Driver — no `video(4)` call from interrupt context.** Taking the adaptive
   stream lock in the hard interrupt can preempt `read()` while it holds that
   lock on the uniprocessor Indy. Delivery moved to a kernel thread.

Bug 1 also explains the earlier misleading symptoms (soft interrupts and
callouts that "never ran", a console that froze): the CPU never left the
interrupt handler.

## How to reproduce

```sh
# kernel: release 11.0 tree + the two NetBSD-xiri commits above, GENERIC32_IP2x
#         with "vino0 at mainbus0 addr 0x1f080000" and "video* at videobus?",
#         installed as .work/netbsd-11.0/tftp/netbsd-XIRI_INDY-VINO
python3 scripts/probe-netbsd-vino.py --output-directory .work/netbsd-vino-run
```

The probe boots the installed NetBSD Indy disk through a disposable overlay,
uses `[vino] source = "test_pattern"` on the fixed iris build, captures two
frames, writes them to the scratch disk, and extracts and verifies them on the
host. The kernel was built in the verified 11.0 release tree with those five
files patched in; the tree was then restored and the baseline
`netbsd-XIRI_INDY` rebuilt without VINO.

## Follow-up at the time of this 32-bit run

- Handover step 3: build `vino(4)` into the XiriBSD (NetBSD-xiri) Indy kernel
  and trace how SGI's VL client reaches the video service there.
- Push iris `d9df29db` and the NetBSD-xiri commits; consider sending the `video(4)` fix upstream.
- Capture from a host camera (`[vino] source = "camera"`).
