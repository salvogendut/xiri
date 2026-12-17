# XiriBSD Indy installer, December 16, 2026

Use `.work/images/xiribsd-11.99.11-05-2026-12-16.iso` (361,093,120 bytes)
for a fresh emulated Indy. Attach the CD at SCSI ID 6 and the blank disk
at ID 1. Install all 15 sets. Revision 05 enables the experimental Newport
3D renderer in xdm by default. Check the selection with
`/usr/local/sbin/xiri-newport status` after booting from disk.
[Installation and renderer selection](../INSTALL-INDY-PRISMATIC.md)

```sh
cd .work/images
sha256sum -c xiribsd-11.99.11-05-2026-12-16.iso.sha256
```

The SHA-256 is `40770586d8f78f65d2214f486b14cc6796c63a27d361f3ace881b92883057253`.
The same ISO serves both donor releases. It includes NetBSD and native Xiri
software. The IRIX desktop comes from the owner's installed IRIX disk
through [xiriprep](../XIRIPREP.md). The [Inventor Maze demo](2026-12-13-inventor-maze.md)
is separate SGI software.

## Native inputs and readback

The [workstation instructions](../XIRI-INSTALLATION.md#build-the-native-indy-iso)
use the [revision 05 recipe](../../lab/native-iso/compose-rev05.py). The ISO
was composed at Xiri `02c0c5cf0adb6767d1e63f0b5e690a5e28471cdb`. It reuses
the [revision 04](2026-12-05-indy-installer.md) sysinst, bootloaders,
stock kernel, userland, importer and desktop runtime. The SHA-256 pins
in `native-media.json` under `sources.composition` identify the four inputs.
The adjacent `.iso.sources.json` also records the inherited source lock.

* The [EFS update](2026-12-12-sgi-install-cds.md) supplies the kernel,
  PROM-loadable kernel and MAKEDEV. The kernel and matching
  `compat_irix_o32` module correspond to NetBSD-xiri
  `060462d9d8ff211afb1facf8ff6e25fbb09ce850`. Installed systems have
  `/dev/cd0h` and `/dev/rcd0h`.
* The Xorg update supplies the corrected software rendering loader. The
  [Newport archive](2026-12-15-indy-maze-rows.md#local-reproduction-files)
  adds the matching Mesa, GLX and display driver for accelerated operation.
  The original Mesa and Newport driver remain available. xdm invokes
  [a wrapper](../../lab/native-iso/xorg-newport) that preserves its display
  and authorization arguments and selects modules using the installed
  `swrast_dri.so` link.
* The media check verified both SGI volume-header loaders, all 20 inventory
  hashes, and the MD5 and SHA-512 entries for all 15 sets. Relative to
  revision 04, only the `etc`, `kern-GENERIC32_IP2x` and `xserver` sets
  and their checksum lists changed. The new contents were compared with
  the native build inputs. Existing permissions, ownership and hard links
  were preserved.
* The audit checked 24,874 nonempty files, including nested archives,
  against 2,020 distinct file hashes from nine donor plans. The only
  matches were the X11 application defaults for XLogo-color, XSm and
  Xditview in the byte-identical NetBSD `xbase` set. No donor program,
  library, desktop or disk image was added.

## Fresh installations

The tests use 256 MiB IRIS Indys with 24-bit Newport. Each has a separate
blank 6 GiB disk. The IRIS build at `a114c46e` has the same source tree as
the fork's `xiri` integration at `9ea5dc19`. The December 16 upstream check
found `dc8ec0d9` already covered by the [separate integration](../FORKS.md#iris-upstream-updates).

| Donor and test guest | Donor CHD SHA-256 | Desktop plan SHA-256 installed by xiriprep |
| --- | --- | --- |
| 6.5.22f original-media Indy, R4400 | `b4fff76ffa0ca00c0a90da1c94a3eb41f5f6ba4cb13c0af258b4acca4ad95c41` | `5eb259e3059932c4710e4fabd24fd3a02d1a481c5a6d1a9942f72b6d8650a960` |
| 6.5.30f original-media O2, R5000 Indy guest | `339f74457dfbb06813681ab5db2ccfdd29d394e8a02dfcdcd6c6ac7c22a836db` | `1c85f4668fbbf5743fa5b98ea911e601a73645de848eeff88577a871acb38f1f` |
| 6.5.22m independent SuperIRIX MAME disk, R4400 | `f0615ce71308026c1366c289be8de8a640a0ca83ca7b808139acb71f3482a659` | `a9ded07a99015783363bda8c4726831179d2f5b995ceb00755f7415798ca0c7b` |

All three installations booted as `xiriindy` with `compat_irix_o32`
loaded and `accelerated` selected before the first import. The two
[original-media donors](../XIRI-INSTALLATION.md#our-original-media-installation)
were supplied as CHDs on separate data CDs. The
[independent 6.5.22m disk](2026-11-27-owner-donors.md) was a CHD on a
second FFS volume. Each system identified its release and rejected a
deliberately altered plan without granting shutdown access. After restoring
the plan, two runs of `xiriprep` succeeded. The target user's X resources
and prior session backup were preserved, and only the selected account
gained operator privileges.

After removing all install and donor media, each guest reached xdm and
opened 4Dwm at 1280×1024 with Icon Catalog, Toolchest, winterm and xclock.
The Qix demo and idle activation changed pixels, woke on input and worked
after the next login. A separate native account started ctwm. The O2
donor left the Indy video service disabled.

## Graphics checks

The test starts xdm without a donor attached. Xorg should load the
following files on the first login. The private module path precedes the
normal NetBSD module directory. The Mesa link selects the matching
`xiri-swrast.so.0`.

```text
/usr/local/lib/xiri-newport-glx/modules/extensions/libglx.so
/usr/local/lib/xiri-newport-glx/modules/drivers/newport_drv.so
/usr/X11R7/lib/modules/dri/swrast_dri.so
```

With the greeter visible, the test runs the four indirect GLX probes from
the native Newport archive, copied from a separate read-only CD. The
probes cover color, Z32 depth, mixed drawing, texture updates and X11
window readback. Run them in a writable directory on a disposable test
system with access to the display and the pointer outside the test windows.

```sh
export LIBGL_ALWAYS_INDIRECT=1
./glx-color && ./glx-depth32 && ./glx-mixed && ./glx-rows
sha256 back.rgba back.z screen.rgb z32-scenes.bin color-scenes.bin rows.bin
```

The [renderer switch](../INSTALL-INDY-PRISMATIC.md#switch-the-newport-renderer)
must reject changes during an active xdm display. On NetBSD, `pgrep -x`
can see the full executable pathname in `argv[0]`. Checking only `Xorg`
missed that case in the first build. The shipped selector recognizes both
forms and checks for xdm between server restarts. Stop xdm, select
`standard`, start xdm and repeat the probes. Then restore `accelerated`
with xdm stopped and check `glx-rows` once more.

This acceleration applies to eligible indirect GLX draws on emulated
24-bit Newport. Mesa performs the geometry and depth work. The accelerated
display buffers use RGB444 while X11 readback retains RGB888. Other
operations fall back to ordinary Mesa drawing. The tests do not establish
support for physical Indys, 8-bit Newport or other graphics boards.

## Graphics and CD results

* All three Indys loaded the accelerated GLX, Mesa and Newport components
  after `xiriprep`. Each rejected a change while Xorg was running. In one
  full cycle on each system, the six output files had matching SHA-256 digests
  in accelerated and standard mode. After switching back, the SHA-256
  of `rows.bin` again matched the reference
  `f084bd95c04b9f48b6c6c833c8b8728620dcb131bfee3579bd5a9cc6a722e744`.
* The 6.5.22f and 6.5.30f tests used disposable copies of the installed
  disks. Each received the corresponding SGI Maze program and the missing
  Inventor and font libraries from a read-only copy of its previously
  [prepared demo disk](2026-12-15-indy-maze-rows.md#try-the-lab-images).
  The source filesystem was unmounted before login. No display driver or
  Xorg configuration was copied. The 900×700 game ran under 4Dwm as
  `xiritest`. On each system the board stayed gold in all 12 captures,
  changed between all 11 consecutive pairs and left Icon Catalog running
  after the game closed. These samples check color and interaction. For
  measured frame rates see the [timed lab runs](2026-12-15-indy-maze-rows.md#how-the-runs-were-measured).
* Both systems mounted the original SGI Applications disc read-only as
  EFS on `/dev/cd1h`. They read all 49 November 2003 product inventories
  on the 6.5.22f system and all 38 August 2006 inventories on the 6.5.30f
  system. [Original disc checksums](2026-12-12-sgi-install-cds.md#read-the-applications-disc)
* All 128 host tests passed, including checks for the filename convention,
  set metadata, unexpected inputs and the running X server guard.

## Swap and repeated switches

In an earlier run the host controller exited during a renderer change.
The guests stayed up. After reconnecting and switching to standard mode
a second time in that boot, both reference systems lost the X connection
during `glx-mixed`. Shutdown then stalled at xdm. We stopped both
disposable guests through the emulator. The complete switch cycle above
passed from cold boots.

On each of these cold boots, the four checkpoints before running the GLX
clients showed zero swap use with acceleration. In standard mode the
last checkpoint showed 32,728 of 32,736 KiB of swap in use. This leaves
little room for other applications. The measurements do not identify
the exact cause of the earlier disconnects.

On separate copies of the 6.5.22f and 6.5.30f disks, we added a temporary
256 MiB swap file with `swapctl -a`. Both systems completed two consecutive
cycles from accelerated to standard rendering and back. All six SHA-256
digests matched on every pass. With both swap devices active, `swapctl -sk`
reported either 32,736 or 262,144 KiB of total space at different points,
so those readings cannot establish combined usage. We removed the temporary
swap files after testing. The installer keeps the original partition defaults.
