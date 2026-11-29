# XiriBSD Indy installer, November 29, 2026

Installer revision **02** adds native IndyCam capture to the NetBSD 11.99.11 Indy kernel. The ISO installs the native system, Xorg, the IRIX compatibility module and `xiriprep`. SGI desktop software comes from the owner's donor disk after installation. The single ISO serves both donor releases. The VINO capture qualification uses the 6.5.22f Indy donor. The 6.5.30f reference donor came from an O2. [Prismatic installation guide](../INSTALL-INDY-PRISMATIC.md) · [Video In findings](2026-11-29-xiribsd-vino-review.md)

The local image is `.work/images/xiribsd-11.99.11-02-2026-11-29.iso`. It is 357,150,720 bytes and its SHA256 is `662c110ab5ececd24687c77282041c724e67f63cb13ba0b6774481d611137112`. Verify the image from the Xiri checkout.

```sh
(cd .work/images && sha256sum -c xiribsd-11.99.11-02-2026-11-29.iso.sha256)
```

Attach the disk at SCSI ID 1 and the ISO at ID 6. For IRIS use the `xiri` branch at `355b1de2` or a build containing its VINO DMA restart and interrupt acknowledgement fixes. The qualified local emulator is `.work/emulators/iris-xiri-355b1de2/accelerated/iris`. Prismatic embeds IRIS, so its build must include those fixes for capture.

## Try native video capture

Select the Indy, Newport and the NTSC VINO test pattern. An IRIS TOML configuration uses the following values.

```toml
[vino]
source = "test_pattern"
standard = "ntsc"
```

After boot, run these commands as an ordinary user.

```sh
dd if=/dev/video0 of="$HOME/indycam.uyvy" bs=614400 count=1
wc -c "$HOME/indycam.uyvy"
```

Expect 614,400 bytes of packed UYVY, 640×480, with a stride of 1,280 bytes. After copying the file to a workstation with FFmpeg, view it with `ffplay -f rawvideo -pixel_format uyvy422 -video_size 640x480 indycam.uyvy`. Sysinst installs the native driver. The SGI Video In menu entry still needs its video service and a working preview.

## Installer composition

The build uses the verified November 28 ISO for the 13 NetBSD/Xorg distribution sets, sysinst kernel, disk loaders and native desktop runtime. The installed N64 kernel, its PROM image and the matching module were built from NetBSD-xiri `7cec0e84f3d`. The module has the same digest as the previous version. The assembler read back every ISO file and both SGI volume-header loaders. A second comparison checked every file inside the native kernel set against November 28. Only `netbsd` and `netbsd.boot` changed there. [Previous media composition](2026-11-28-indy-installer.md)

## Blank-disk qualification

Two emulated Indys installed all 15 sets onto separate blank 6 GiB disks. Each booted with the installer detached, imported its original-media donor with `xiriprep`, logged into 4Dwm at 1280×1024, and logged into ctwm with the native account. Both powered off. The shared host suite passed all 108 tests.

| Indy and donor | Capture result |
| --- | --- |
| R4400, IRIX 6.5.22f Indy donor | As `xiritest`, four consecutive native reads and a separate reopen produced five 614,400-byte frames. The guest and host checksums agreed, every frame had 320 correct colour-bar rows, and the ramp moved between all five. [Captured frame](2026-11-29-xiribsd-indycam.png) |
| R5000, IRIX 6.5.30f O2 donor | Qualified installation, import and both desktops. The O2 donor is outside the IndyCam test. |

The qualification script accepts `--check-vino` for the Indy capture run. It enables the NTSC test pattern, reads the device as the logged-in user, and verifies the guest's capture on the host. [Qualification script](../../lab/native-iso/check-desktop.py) · [Measurements and source hashes](2026-11-29-indy-installer.json)
