# Boot XiriBSD on an SGI Indy with BlueSCSI v1

For the **SGI IP22 Indy with an R4000 and 192 MiB of RAM**, start with the
**6.5.22f Indy donor**. The installed `/netbsd.boot` targets MIPS III and
includes the R4000 CPU identification entries. NetBSD reports `SGI-IP22`
and identifies the Indy board as `Indy (Guinness)`. IRIS calls that machine
profile `indy_ip24` and offers the R4400 and R5000. The R4400 is the closest
available CPU for this test. The physical R4000, BlueSCSI bus and Newport
still need a hardware run. The separate 6.5.30f desktop uses an O2 donor
and is tested on an emulated R5000 Indy.

## Prepare the SD card

| Setting | Value |
| --- | --- |
| Disk file for the first test | `HD10_512-XiriBSD-6.5.22f.hda` |
| BlueSCSI target | ID 1, LUN 0, writable hard disk |
| Sector size | 512 bytes |
| Disk capacity | 3,758,096,384 bytes (3.5 GiB) |
| SD filesystem | FAT32 or exFAT, with at least 3.5 GiB free for one disk |

Copy **one** release's `.hda` as a regular file onto the mounted SD card.
The image includes the SGI partition table, volume header, boot programs and
NetBSD filesystem. Keep the checksum file and login details on the workstation.
Both release filenames request ID 1. Put only the one you want in the active
image directory.

With the default v1 setup the directory is the card root. If you already use
image-set jumpers, the firmware checks the selected `ImageSetN` directory
when it exists and also scans `ImageSetAll`. Leave `MapLunsToIDs` at its
default of zero. The firmware reads the target and LUN from the filename and
opens hard disks read/write. [BlueSCSI v1 image scanner](https://github.com/salvogendut/BlueSCSI-v1/blob/bf5823468a632553b4fdae91116ea395f0dfcb89/src/BlueSCSI.cpp#L533-L716)

From the Xiri checkout, set `card` to the actual mount point and verify the
copy before ejecting it.

```sh
bundle="$PWD/.work/images/bluescsi-indy-2026-12-12/6.5.22f"
card="/run/media/$USER/BLUESCSI"
(cd "$bundle" && sha256sum -c SHA256SUMS)
cp -i "$bundle/HD10_512-XiriBSD-6.5.22f.hda" "$card/"
sync
(cd "$card" && sha256sum -c "$bundle/SHA256SUMS")
```

Eject the card from the workstation. Power down the Indy before connecting the
BlueSCSI. With the BlueSCSI as the sole disk, leave ID 1 available to it.
For the desktop 50-pin v1 board, fit both TERM jumpers if the board is at
the end of the chain. [BlueSCSI v1 termination instructions](https://github.com/salvogendut/BlueSCSI-v1/blob/bf5823468a632553b4fdae91116ea395f0dfcb89/README.adoc#termination)

## Boot and log in

Press **Esc** during startup, then choose **5 — Enter Command Monitor**.
At the `>>` prompt, `hinv` should list a disk on controller 0, unit 1.
For a one-time boot, specify both the volume-header loader and the kernel.

```text
boot -f scsi(0)disk(1)rdisk(0)partition(8)boot scsi(0)disk(1)rdisk(0)partition(0)netbsd.boot
```

At the xdm screen, log in as **xiritest** for 4Dwm or **native** for the NetBSD
desktop. The initial passwords for these accounts and root are in
`local-logins.txt` alongside the image. The hostname is `xiriindy`.
Log out through Toolchest, or use its shutdown entry before removing power.

To use the disk for subsequent automatic starts, record the old values with
`printenv` and set the following at the PROM:

```text
setenv SystemPartition scsi(0)disk(1)rdisk(0)partition(8)
setenv OSLoadPartition scsi(0)disk(1)rdisk(0)partition(0)
setenv OSLoader boot
setenv OSLoadFilename netbsd.boot
setenv OSLoadOptions auto
boot
```

To return to the original IRIX disk later, reconnect it with the Indy
powered off and restore the PROM values you recorded. The one-time boot
above leaves those settings in place.

If `hinv` cannot see the disk, inspect `LOG.txt` on the SD card for the image
name, HDD, ID 1, LUN 0 and block size 512. If the PROM asks for `sash`, use the
one-time command above. The volume header also carries NetBSD's `aoutboot`
for older PROMs that cannot load ELF. If the disk is visible and the PROM
rejects the loader format, use this command.

```text
boot -f scsi(0)disk(1)rdisk(0)partition(8)aoutboot scsi(0)disk(1)rdisk(0)partition(0)netbsd.boot
```

Both commands booted the 6.5.22f disk through to a login in IRIS.
[NetBSD sgimips installation notes](https://github.com/NetBSD/src/blob/trunk/distrib/notes/sgimips/install)

## Rebuild a card image

Run the workstation builder in the project's IRIS test environment, with the
native installer ISO, original-media IRIX donor CHD, a serial Indy PROM
settings file and the accelerated `iris` and `iris-ci` executables. The
builder installs onto a new blank disk at ID 1 and runs `xiriprep` as root
inside that guest. It cold-boots a disposable copy to verify the installed
loaders and graphical login. Supply a new output directory for each release.

```sh
release=6.5.22f
python3 lab/native-iso/build-bluescsi.py --release "$release" \
  --iso .work/images/xiribsd-11.99.11-04-2026-12-05.iso \
  --donor ".work/donors/irix-${release}-original-media/irix-donor.chd" \
  --emulator .work/emulators/iris-xiri-9481766e/accelerated \
  --serial-prom .work/indy-netbsd/nvram.bin \
  --output ".work/images/my-bluescsi/$release"
```

Use `release=6.5.30f` for the other original-media donor. Each output
directory contains the owner-prepared image, its SHA-256 checksum, local
logins, a desktop screenshot and a qualification record. The raw images
contain the donor's SGI files and are kept in the workstation's private
build area.

## Workstation checks

The December 12 build used XiriBSD 11.99.11 revision 04 and BlueSCSI v1
firmware source `bf582346`. IRIS upstream `64a60e2b` was already integrated
in the fork at `c4b7a8e3`. Both release images were copied to FAT32 under
their full BlueSCSI filenames and read back with matching SHA-256 digests.
Both supplied NetBSD volume-header loaders matched their installed copies.

The Indy PROM loaded the kernel from partition 0 with the one-time command.
The images retain the stock `constty` login so a serial PROM has one login
process on its port. The graphical checks use disposable disk copies. The
R4400 and R5000 runs used 128 MiB of RAM and 24-bit Newport at 1280×1024.
The R4400 also booted with 192 MiB (128 + 64), matching the owner's memory
size, and opened Toolchest, Icon Catalog, winterm and xclock at the same
resolution and depth.
With the stock console settings on the 6.5.22f disk, a keyboard login through
xdm reached 4Dwm and `xiritest` powered the emulated Indy off from winterm.
