# SGI Video Panel on the XiriBSD Indy

On December 2, 2026, an `xiritest` user double-clicked **videopanel** in Icon Catalog’s **ControlPanels** page and opened SGI’s original Video Panel on a 6.5.22f desktop. The panel identified IndyCam as the default input. Its **Pro → IndyCam → Signal Controls** window could change the emulated camera’s automatic gain and gain register.

![SGI Video Panel, the ControlPanels page and the desktop camera icon on XiriBSD](2026-12-02-xiribsd-video-panel.png)

## Comparison with original IRIX

Both runs used an emulated R4400 Indy with a test-pattern camera. The baseline was a disposable original-media IRIX 6.5.22f installation. The XiriBSD test used a private copy of the prepared Indy regression disk with the candidate NetBSD kernel, compatibility module and the matching owner-donated video files.

| Observation | Original IRIX 6.5.22f | XiriBSD with the 6.5.22f donor |
| --- | --- | --- |
| SGI hardware inventory | Class 12, type 3, controller 0, unit 0, state 0x10 | Same camera record |
| SGI `vlinfo` | One `vino 0` device with `EXT_camera` | Same device, extension and five node names |
| SGI Video Panel | `Video Panel (IRIS)`, class `Vcp`, 425×342 | `Video Panel ()`, class `Vcp`, 421×342. The hostname field was empty. |
| SGI frame capture | `vidtomem -n 0 -v 0 -o 0 -c 1 -I -f /tmp/ref.sgi` wrote a 640×480 SGI RGB image | Vendor buffer transfer remains open. Native capture uses `/dev/video0`. |

On XiriBSD, the vendor server ran as an unprivileged user with `-pn` and the local-transport adapter. `netstat` showed the Unix socket `/tmp/.vs-unix/vs0`. TCP port 8000 had no listener. The unmodified client connected with its default server setting. The sleeping server showed 0.0% CPU at the idle sample.

The SGI panel’s **AGC Enable** checkbox changed `videoctl -d /dev/video0 ctrl.autogain` from 1 to 0. Dragging its **Gain** slider changed `ctrl.gain` from 128 to 196. The test restored both original values. Closing the vendor window and double-clicking its icon again opened a fresh window without the missing-daemon dialog.

The three translated digital controls are automatic gain, automatic white balance and manual gain. The panel logged unsupported reads for red and blue balance, saturation and analog-decoder controls. The five nodes in SGI’s published device list also include the analog input and memory drains. Vendor applications that transfer frames need additional buffer-pool and event interfaces. [Frame transfer investigation](2026-12-02-indy-video-frame-pools.md)

## Driver and protocol checks

SGI `videod` opens `/dev/vino` read-only and polls it for **control events**. XiriBSD gives it a separate `vinoctl` character device. Its idle descriptor allows the daemon to sleep while native programs stream frames from `/dev/video0`. Writing a supported control through a read-only SGI descriptor also requires the caller to have write permission on the control device node.

SGI’s `VID_GETBOARDINFO` returns the number of bytes copied, up to 32. The video status reply is five bytes. The local VL handshake uses IRIX `writev` (1182) in the server and `readv` (1181) in the panel. Without these calls, opening the Unix socket could succeed before the server closed the connection or the panel reported a fatal I/O error after 15 requests.

The qualification build used NetBSD fork commit `ddc216c453e`, ELF32 kernel SHA-256 `15fe9297032567bee05c8b187b6f1a0e0ccdba3c7b9fe13c54d9afa8c271f8ee` and module SHA-256 `c63f6bb6e6911db5264ff2bdbd5019833c9476632bfaf6febdb65b044803b9cc`. The control readback test used IRIS `355b1de2`. A second cold boot used the combined IRIS build `b5fff198` and the installed rc.d service. After NetBSD cleared `/tmp`, the server started as `nobody`, slept in `select`, accepted connections at `/tmp/.vs-unix/vs0` and restarted successfully. The screenshot above is from that boot, after an Icon Catalog double-click. The O2-derived 6.5.30f donor uses a different capture subsystem.

## Repeating the ABI check

Build the two freestanding probes from the Xiri checkout with a NetBSD MIPS cross-tool prefix.

```sh
lab/sgi-video/build-camera-abi.sh /path/to/bin/mips64--netbsd .work/camera-probes
```

Copy `camera-o32` and `camera-n32` to the guest with execute permission. Each probe gathers reads from `/dev/zero` into two buffers, writes two vectors to stdout, checks the short board reply and its untouched trailing byte, and checks the five-byte input status. Run with a camera attached.

| Argument | Additional check | Verified |
| --- | --- | --- |
| `board` | Board identity, interface version and live digital input | Both ABIs on original IRIX and XiriBSD. The original SGI driver requires the test process to own the device exclusively, so its video server was stopped for the direct probes. |
| `control` | Read gain, program a different value, read it back and restore it | Both ABIs on XiriBSD as `xiritest` with write access to the node |
| `readonly` | Read gain and check that changing it returns IRIX `EACCES` | Both ABIs on XiriBSD as `native` with read access only |

On the private XiriBSD disk, the read-only case used a root-owned control node with mode 0644. The test restored the original group and mode afterwards. Each probe exited with status zero.
