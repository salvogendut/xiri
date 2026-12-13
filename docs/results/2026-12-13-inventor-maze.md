# Open Inventor Maze on the Indy

SGI ships Maze in `inventor_eoe.demo.progs`. On an Indy with the updated Xorg, open **Icon Catalog → Demos → maze** or run `/emul/irix/usr/demos/Inventor/maze` in winterm. Hold the left mouse button and drag to tilt the board.

## What the tests showed

| System | Installation and interaction |
| --- | --- |
| Original IRIX 6.5.22f, emulated Indy | Installed the demo from SGI media. Maze opened a 900×700 window with a gold board. [Original IRIX screenshot](2026-12-13-maze-irix.png) |
| XiriBSD rev04, IRIX 6.5.22f, emulated R4400 Indy | Logged in through xdm as `xiritest`. Maze opened a 900×700, depth-24 window. A left-button drag changed the board. Closing Maze left Icon Catalog running. A separate double-click on **Demos → maze** launched the game as the same user through SGI's catalog link. The board appeared blue. [XiriBSD screenshot](2026-12-13-maze-xiribsd.png) |
| XiriBSD rev04, IRIX 6.5.30f, emulated R5000 Indy | Installed Open Inventor 2.1.7 from the matching SGI media. Maze opened as `xiritest` at 900×700, depth 24. A left-button drag changed the board, and closing the game left Icon Catalog running. After the GUI reinstall, a fresh xdm login showed 11 pages. Double-clicking **Demos → maze** launched the game as `xiritest`. [6.5.30f screenshot](2026-12-13-maze-xiribsd-30.png) |

The two private workstation images have Maze installed. From the Xiri checkout, run one:

```sh
.work/images/indy-inventor-icons-6.5.22f/run-iris.sh
.work/images/indy-inventor-icons-6.5.30f/run-iris.sh
```

Log in as `xiritest`. Each image has its own `local-logins.txt` alongside the launcher. These are manual-test disks for the emulated Indy. The native installer ISO remains a separate artifact.

## Desktop icons and rendering speed

The pre-Inventor 6.5.22f Indy shows the loaded CD drive and microphone. On both original Maze test disks, the installed `desktop.otr` matched the untouched SGI table byte for byte. SGI's file-type library consequently identified both desktop markers as `AsciiTextFile`. The repaired table identified the same markers as `XiriCDROMData` and `XiriAudioMicrophone` on both releases. Double-clicking the disc opened File Manager at `/CDROM`. Double-clicking the microphone opened the original 576×360 Media Recorder as `xiritest`. [Restored icons on 6.5.22f](2026-12-13-maze-device-icons.png)

For an existing Maze disk, attach the local `.work/builds/indy-inventor-20261213/desktop-artwork-update.iso` as the first CD. From the NetBSD root shell run `sh /CDROM/install-entry.sh` (substitute the actual mount point), then log out of 4Dwm and log back in. The update also corrects the root-owned, mode-0755 `/emul/irix/var/tmp` left by the installer. Media Recorder uses that directory for its shared arena and needs the standard sticky mode 1777. The update contains only Xiri scripts.

The graphical installer now recognizes a restored SGI table by comparing it with the original saved at import. On 6.5.22f it reconstructed the previously published table, including the xmahjongg rules, and matched its SHA-256 `0e170458dc917c5c42a96ef67b34b0f0a7cd0adbbef12150e55087bea8aecb22`. On 6.5.30f there were no managed package rules, so it reapplied the Xiri runtime rules and matched the pre-install hash `3d07902cb95f2874531b3e0b5d970f25965f2b867a79bef03a03fd62bcee0213`. Repeating the repair preserved the same table inode and modification time. After a later direct SGI `inst` transaction, root can run `/usr/local/libexec/xiri-software/manage --repair-artwork` to check for the same replacement.

On both test disks, native indirect `glxinfo` reported `softpipe`. Xorg loaded Mesa's `swrast_dri.so`. The Indy Newport driver accelerates 2D operations. Maze's OpenGL drawing runs on the emulated CPU. Drag the bottom-right window frame inward to reduce the rendering area. On the R4400 Indy the 900×700 game resized to 446×358.

## Installing the SGI prerequisites

Start with the SGI installer history bootstrapped on a private copy of the matching desktop. The [original CD procedure](2026-12-12-sgi-install-cds.md) describes the supplement and mounting the media. Use lowercase mount paths when passing distributions to SGI's tools. A source beginning with `/CDROM` can make `inst` attempt to mount an already mounted disc.

| Source | 6.5.22f | 6.5.30f |
| --- | --- | --- |
| Foundation 1 | `dist/desktop_base`, `dist/motif_eoe` | Same Foundation products |
| Overlays 1 of 3 | `dist/desktop_base_6522m`, also `eoe.sw.gfx` for the font library | `dist/desktop_base_6530m`, also `eoe.sw.gfx` |
| Overlays 2 of 3 | `dist/motif_eoe_6522m`, `dist/inventor_eoe` | `dist/motif_eoe_6530m` |
| Overlays 3 of 3 | — | `dist/inventor_eoe` |

The SGI `inst` transaction used the alternate root `/emul/irix`, kept all other products and selected `desktop_base.sw.ftrdso`, `desktop_base.sw.ftrdso6_2`, `motif_eoe.sw.eoe`, `inventor_eoe.sw.inventor` and `inventor_eoe.demo.progs`. SGI created `/usr/lib/desktop/iconcatalog/pages/C/Demos/maze` pointing to `/usr/demos/Inventor/maze`. Some broad desktop filetype post-install scripts still report missing commands inside the alternate root, including `sed`, `cp` and `/usr/sbin/ftr2mime`. Keep that transaction on a disposable disk while those hooks are being qualified.

The SGI inventory installs four n32 shared libraries read-only. Xiri's IRIX ELF mapper requires execute permission. The initial loader error went to the controlling terminal. We restored execute permission on these four regular files and installed the release-matched SGI font library. The Desktop Base transaction also installs `internal/libdesktopFileicon.so` read-only. Software Manager needs execute permission on that fifth library to reopen. Extract `usr/lib32/internal/libFL.so` from the owner's overlay 1 media into a private directory. With that directory mounted at `/mnt/resources`, run the following in a NetBSD root shell:

```sh
set -e
lib=/emul/irix/usr/lib32
for f in libInventor.so.3 libInventorXt.so.3 libSgm.so.1 libXm.so.1 internal/libdesktopFileicon.so; do
    test -f "$lib/$f" && test ! -L "$lib/$f" || exit 1
    chmod 555 "$lib/$f"
done
test -d "$lib/internal"
install -m 555 /mnt/resources/usr/lib32/internal/libFL.so "$lib/internal/libFL.so"
if test ! -e "$lib/libFL.so" && test ! -L "$lib/libFL.so"; then
    ln -s internal/libFL.so "$lib/libFL.so"
fi
test "$lib/libFL.so" -ef "$lib/internal/libFL.so"
```

## Installing just the demo in Software Manager

Once the prerequisites are in place, the original graphical Software Manager can install the demo separately. On a wheel-enabled test account, run this from winterm. Set the pathname inside the quoted command to the `dist/inventor_eoe` on your mounted overlay. Use overlay 2 for 6.5.22f and overlay 3 for 6.5.30f.

```sh
/usr/X11R7/bin/xterm -e /usr/bin/su -m root -c 'exec /emul/irix/usr/sbin/swmgr -V background:off -r /emul/irix -f /mnt/sgi-overlay/dist/inventor_eoe -K "*" -I inventor_eoe.demo.progs'
```

To enable the product's own catalog registration hook, confirm `test -x /emul/irix/usr/sbin/iconbookedit` as root. Older supplements lack this alias for SGI's `iconcatalogedit`. Run the [current launcher installer](../../lab/irix-installer/install-entry.sh) from media prepared with its companion files before starting the transaction. Without that alias SGI can report success and leave the Demos page absent.

Choose **Customize Installation → Start**, then **Exit, installations completed** at the completion dialog. SGI's installation history can be checked with `/emul/irix/usr/sbin/versions -r /emul/irix inventor_eoe.demo.progs`. When the installation creates a page, exit the running Icon Catalog with **Page → Exit**. Choose **Find → Icon Catalog** in Toolchest and select **Demos**, or start `/usr/sbin/iconcatalog Demos` from winterm. If the desktop still reports that Demos does not exist, log out and back in. That refreshed the page list in the 6.5.30f test.

In a separate check on each release, we removed only `inventor_eoe.demo.progs`, verified that the Maze executable was absent, and reinstalled it with graphical Software Manager. Both transactions exited with status 0 and restored the 65,336-byte Maze executable and SGI history. [Software Manager completion on 6.5.22f](2026-12-13-maze-swmgr.png)

## Updating Xorg on a rev04 Indy

After the SGI libraries loaded, the original Xorg exited during the first redraw and xdm returned to the greeter. The sgimips build of `xorg-server.old` advertised version 5 of Mesa's `DRI_SWRastLoader` interface but initialized only `getDrawableInfo`, `putImage` and `getImage`. Mesa selected a later readback callback whose address was zero. Advertising version 1 makes Mesa use the callbacks the server implements. The workstation ISO builder applies the [GLX change](../../lab/native-iso/swrast-loader.patch) when preparing X sources.

The local update CD is `.work/builds/indy-inventor-20261213/indy-xorg-swrast-update.iso`, SHA-256 `01ff0f74533ab37b37082af2b63634c43721cd9564014eedabc4301c9f050ac3`. It contains the source-built NetBSD Xorg, its GLX module, and their checksums. The SGI demo and libraries come from the owner's media. The rebuild used the rev04 sysroot, sgimips build rules and NetBSD xsrc revision `7eb4d684d7dd720021df8a6445ac61dbec886b38`.

To update a disposable rev04 Indy, log out of the desktop and mount the update CD. From the NetBSD root console, set `media` to its actual mount point and run:

```sh
set -e
media=/mnt/update
cd "$media"
while read -r hash file; do
    test "$(sha256 -q "$file")" = "$hash"
done < SHA256SUMS
/etc/rc.d/xdm stop
for f in /usr/X11R7/bin/Xorg /usr/X11R7/lib/modules/extensions/libglx.so.0; do
    install -r -m "$(/usr/bin/stat -f %Lp "$f")" -o root -g wheel "${f##*/}" "$f"
done
/etc/rc.d/xdm start
```

IRIS upstream was checked at `3ec0f7dd`. The fork's [integration PR](https://github.com/salvogendut/iris/pull/12) already included that revision. The comparison used the qualified accelerated emulator `9481766e`.
