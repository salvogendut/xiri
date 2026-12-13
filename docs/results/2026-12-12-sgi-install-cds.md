# Installing software from the original IRIX CDs

SGI Software Manager 4.1 installed NEdit 5.3 and SGI Desktop Tools on two emulated Indys built from the native XiriBSD installer and prepared with `xiriprep`. NEdit saved a document as the desktop user on both. For Desktop Tools, Software Manager needed the overlay matching the installed release.

## Prepare a desktop for Software Manager

Use a disposable copy for a first install. After `xiriprep`, both test desktops had `/emul/irix/usr/sbin/swmgr`. They still needed SGI’s package history and Xiri’s authenticated **System → Software Manager** launcher. Attach the matching private installer supplement as the first CD. Use a supplement built with the updated launcher, or update the launcher after bootstrapping as described below. The workstation copy is `.work/installers/indy-11.99.11/desktop-software-20261126/<release>.iso`.

As NetBSD root, use a lowercase pathname for the supplement. When the desktop has mounted it at `/CDROM`, run the following. If it is unmounted, use `mount -rt cd9660 /dev/cd0a /cdrom` in place of the null mount.

```sh
mkdir -p /cdrom
mount -rt null /CDROM /cdrom
if test -s /emul/irix/var/inst/hist; then
    sh /cdrom/install-entry.sh
else
    sh /cdrom/prepare-live-base.sh /cdrom
fi
umount /cdrom
```

Passing `/CDROM` directly to the bootstrap made SGI’s installer try to invoke `mount_iso9660`. Using the lowercase alias let the original installer record its Foundation and overlay prerequisites. Keep the existing history on an already prepared desktop.

## Read the Applications disc

| Target | Original SGI Applications CD | SHA-256 of disc image | Product inventories directly under `dist/` |
| --- | --- | --- | ---: |
| 6.5.22f, Indy R4400 | November 2003 | `86c8436199f8487a716c17587c67b99f2fe164f51e07144e16761bbae0adca10` | 49 |
| 6.5.30f, Indy R5000 | August 2006 | `a4e6d5f5c812f399bd560aef9baa1dfedb8555ea098e7f4ba82c6678b2e04798` | 38 |

Both disc images have an SGI volume header and an EFS filesystem in partition 7 (`h` on NetBSD), starting at 512-byte sector 64. With the updated kernel, sgimips `MAKEDEV`, and Software Manager launcher, attach the untouched disc as the second CD and open **System → Software Manager**. The launcher tries ISO-9660 first, then mounts EFS read-only at `/mnt/freeware`. The directory name is historical.

To mount it yourself at a descriptive location on a patched Indy, run the following as NetBSD root. The launcher lists already mounted distributions with a top-level `dist` directory.

```sh
(cd /dev && sh MAKEDEV -u cd1)
mkdir -p /mnt/sgi-apps
mount -rt efs -o nodev,nosuid,noexec /dev/cd1h /mnt/sgi-apps
ls /mnt/sgi-apps/dist/*.idb | wc -l
```

The `MAKEDEV` command needs the updated sgimips script. It creates block and character nodes with the same operator ownership and permissions as the existing optical nodes. Substitute the correct drive number if the Applications disc is elsewhere.

### Workaround for the original rev04 images

The stock rev04 32-bit `mount_efs` returned `EINVAL` on both original discs. As a diagnostic on those kernels, a 64-bit mount call succeeded on the same device. The NEdit product description, inventory and software archive had identical SHA-256 hashes when read from the original disc and the ISO-9660 copy.

The stock-image workaround is to copy the original `dist` tree from your disc into a private ISO-9660 image. For example, on the workstation, using a fresh temporary directory and the Instigator binary built by Prismatic:

```sh
tree=$(mktemp -d)
mkdir "$tree/dist"
../prismatic/target/install-server/instigator dump "$sgi_cd" dist "$tree/dist" &&
    genisoimage -quiet -R -V SGI_APPLICATIONS -o sgi-applications.iso "$tree"
```

Set `sgi_cd` to your original disc image before running the commands. Use a new output filename for each disc. After verifying the ISO, discard the temporary tree. Attach the new ISO as the second CD, then run `mkdir -p /mnt/sgi-apps && mount -rt cd9660 /dev/cd1a /mnt/sgi-apps` as root if the disc is unmounted. Keep the SGI package descriptions, inventories and payloads together.

## Choose a package

On the 6.5.22f manual Indy, the two menu choices correspond to these discs.

| Software Manager source | Disc in the drive | Example product |
| --- | --- | --- |
| `/CDROM` | Xiri installer supplement, SCSI ID 4. Its top-level `dist` contains two products. | `fw_xmahjongg` and `fw_common` |
| `/mnt/freeware` | Original SGI Applications CD, SCSI ID 5 | `acrobat` and `nedit` |

The updated launcher passes the desktop CD to SGI as `/mnt/xiri-cdrom/dist`. Both names refer to the same mounted disc. Passing the uppercase name directly triggered SGI's attempt to run `mount_iso9660` and left **Customize Installation** empty. Leave **Product** blank to browse all products on the selected disc.

Log in to 4Dwm as usual. If your NetBSD login belongs to `wheel`, **System → Software Manager** asks once for the **root password**. A regular user sees **Administrator account** and authenticates first as that account, then as root. To give a particular test login the one-prompt route, run `usermod -G wheel xiritest` as NetBSD root and log out and back in. This grants the account normal NetBSD `su` access to root. Desktop preparation leaves this an administrator's choice.

Acrobat Reader 4.05b appears as **Applications → acroread**. Its SGI install hook calls `/usr/sbin/iconbookedit`, a second name for the original `iconcatalogedit` executable. An earlier launcher omitted this link and SGI recorded a successful installation without creating the icon. Rerunning the updated `install-entry.sh` repairs an already installed Reader and supplies the native `/usr/adobe` path its shell launcher needs. The 6.5.22f check opened Reader's first-run license dialog by double-click and installed xmahjongg 3.6.1 through **Customize Installation** from `/CDROM`. [Reader's Applications icon](2026-12-13-swmgr-acroread.png)

On a separate 6.5.30f Indy, leaving **Product** blank opened the original SGI **Customize Installation** inventory from the matching supplement. It listed Freeware Shared Utilities as **New**. This check covered browsing the disc. The 6.5.22f check above also completed a package installation.

### A newly installed Freeware page is missing

Close Software Manager after the transaction finishes. In the already-open Icon Catalog, choose **Page → Exit** (Ctrl+Q). In Toolchest, choose **Find → Icon Catalog**, then select **Freeware** along the bottom of the reopened window. The Find submenu can also retain its old list of individual pages until the next login. After a GUI installation from the matching supplement, the updated launcher displayed **Freeware** in its new-page notice on both 6.5.22f and 6.5.30f. On 6.5.30f, the Find menu still listed the original ten pages. Choosing **Find → Icon Catalog** opened the updated eleven-page catalog and double-clicking the game on page five launched it as the desktop user.

The saved 6.5.22f test Indy had both SGI subsystems and the game link even though the open Catalog had shown no Freeware tab. In a fresh Catalog, **Freeware** was page 5 of 11. Double-clicking **xmahjongg** opened the 1006×614 game as `xiritest`. An original-media IRIX 6.5.22f desktop behaved the same way when SGI's `iconcatalogedit` created a new system page. Its running Catalog said the page did not exist. Exiting and reopening just the Catalog showed the new page and icon. [Freeware page on the saved XiriBSD Indy](2026-12-13-swmgr-freeware.png)

Open **System → Software Manager**, authenticate, select the Applications disc, and enter `nedit` and `install`. Click **Customize Installation**, review the selection, then **Start**. Exit Software Manager after completion. Check the transaction with `/emul/irix/usr/sbin/versions -r /emul/irix nedit`. The updated launcher can list distributions on either mounted EFS or ISO-9660 media.

| Product | Results on 6.5.22f and 6.5.30f |
| --- | --- |
| NEdit 5.3 | Software Manager recorded `nedit.sw.nedit` and installed the previously missing `/emul/irix/usr/sbin/nc`. The existing editor was already present from the desktop import. The SGI client reported version 5.3. As `xiritest`, the editor saved a 39-byte document in the user's home on each guest. |
| NEdit sources on untouched EFS media | After mounting the original disc with the native-ABI probe, Software Manager installed `nedit.src.nedit` directly from `/mnt/original/dist/nedit`. Both installs returned 0 and wrote the 991,690-byte `/emul/irix/usr/share/src/nedit/nedit-53.tgz`. |
| May 2004 Freeware CD 4 | With the original EFS disc and the Freeware ISO mounted together, the updated launcher listed both. Selecting the Freeware disc and `fw_xmahjongg` installed version 3.6.1 and registered `fw_xmahjongg.sw.xmahjongg` on both guests. |
| Desktop Tools | Selecting `desktop_tools.sw.tools` on the Applications disc alone produced an `eoe.sw.base` version conflict. Supplying the release-matched overlay selected Desktop Tools 6.5.22 or 6.5.30. Both GUI transactions completed with exit status 0, and both installed a previously absent `/emul/irix/usr/sbin/iconsmith`. IconSmith itself failed at graphics startup (`ERR_NOGRAPHICS` on .22f and X `BadMatch` on .30f). |
| Desktop System Monitor | The Applications disc alone had a base-version conflict. A read-only `inst` selection of `sysmon.sw.viewer` with the matching overlay reported no conflicts. Installation and runtime remain untested. |
| WebViewer control panel | The Applications-only selection requested `ViewKit_eoe.sw.base` and `motif_eoe.sw.eoe`. We left the selection uninstalled. |

[NEdit after saving on 6.5.22f](2026-12-12-sgi-nedit.png) · [Software Manager after installing from the original EFS disc on 6.5.30f](2026-12-12-sgi-efs-install.png).

For a product needing an overlay, open both the Applications distribution and the product from the matching **Installation Tools & Overlays 1** disc. The desktop wrapper selects one distribution at a time. For the two-source test we ran the vendor program from an authenticated root shell connected to the user's X display:

```sh
part=6522m  # use 6530m for 6.5.30f
/emul/irix/usr/sbin/swmgr -V background:off -r /emul/irix \
    -f /mnt/sgi-apps/dist/desktop_tools \
    -f "/mnt/sgi-overlay/dist/desktop_tools_${part}" \
    -K '*' -I desktop_tools.sw.tools
```

The suffix is SGI's distribution filename. Both test desktops used the Feature stream. Keep all other products unselected and review conflicts before starting the transaction.

## Try the SGI X11 demos

SGI shipped **X11 Unsupported Demos & Gifts** (`x_eoe.sw.Xgifts`) on IRIX 6.5 Foundation 1. Pair the base `dist/x_eoe` with `dist/x_eoe_6522m` or `dist/x_eoe_6530m` from the release’s first overlay disc. The corresponding Indy installer supplement already carries both distributions, copied from the original SGI media. Its normal **Product** prompt searches only the top-level `dist` directory. The following command opens the two distributions directly.

On the prepared 6.5.22f Indy, log in as `xiritest` and run this in winterm. The NetBSD xterm prompts once for the root password and preserves access to the current desktop display. The test Indy already has `xiritest` in `wheel` and a lowercase `/mnt/xiri-cdrom` alias for the mounted supplement.

```sh
/usr/X11R7/bin/xterm -e /usr/bin/su -m root -c 'd=/mnt/xiri-cdrom; exec /emul/irix/usr/sbin/swmgr -V background:off -r /emul/irix -f "$d/foundation/x_eoe" -f "$d/overlay/x_eoe_6522m" -K "*" -I x_eoe.sw.Xgifts'
```

For 6.5.30f, attach its own supplement and substitute `x_eoe_6530m`. On a fresh setup, open **System → Software Manager** and choose the supplement once to create the lowercase alias. In the demo installation window, choose the **Feature** stream if asked, then **Customize Installation → Start**. When SGI reports success, select **Exit, installations completed**. Back in the ordinary user's winterm, run any of the following:

```sh
/emul/irix/usr/bin/X11/puzzle &
/emul/irix/usr/bin/X11/ico &
/emul/irix/usr/bin/X11/xeyes &
```

The absolute paths select the installed IRIX programs. The package supplies no Icon Catalog page. Click tile 15 next to the empty square in `puzzle` to move it. Plain `ico` draws a rotating wireframe.

On the emulated R4400 Indy with 6.5.22f and R5000 Indy with 6.5.30f, the Xgifts-only transaction exited with status 0. SGI’s `versions -r /emul/irix x_eoe.sw.Xgifts` recorded the matching X11 release, and the previously absent `/emul/irix/usr/bin/X11/muncher` appeared. All three demo windows opened under `xiritest` on each release. Clicking tile 15 changed the board on both. [Screenshot of the three demos on 6.5.30f](2026-12-13-sgi-x11-demos.png)

### Other demos on the original CDs

| SGI subsystem | Where to find it | XiriBSD result |
| --- | --- | --- |
| Open Inventor demo programs (`inventor_eoe.demo.progs`) | Base on Foundation 2. Updated on 6.5.22 Overlays 2 of 3 or 6.5.30 Overlays 3 of 3. Includes Maze, Noodle and SceneViewer. | In a separate 6.5.22f trial, SGI installed the files and registered entries on the **Demos** page. Some post-install commands failed and Software Manager exited on SIGBUS. The [Maze follow-up](2026-12-13-inventor-maze.md) identifies the loader and Xorg fixes and records the interactive test. |
| OpenGL Performer demos (`performer_demo.sw.demo`) | Overlays 3 of 3 for both releases, including the `perfly_N32` fly-through. | Located in the original disc inventories. Installation and rendering remain untested. |
| Display PostScript demos (`dps_eoe.sw.dpsdemo`) | 6.5.22 Applications, November 2003. Includes `texteroids` and `dpsclock`. | Selecting this disc alone produced prerequisite conflicts. Runtime remains untested. |

## Native EFS verification

The NetBSD kernel change translates the device pointer and version from the eight-byte `netbsd32` EFS structure to the sixteen-byte native structure. `MNT_GETARGS` translates the result back to the caller's layout. The matching change to sgimips `MAKEDEV` adds `cdNh` and `rcdNh` when creating an optical drive. [NetBSD PR #16](https://github.com/salvogendut/NetBSD-xiri/pull/16).

Both guests booted the candidate Indy kernel with its matching Xiri module and the existing 32-bit userland. The stock `/sbin/mount_efs -o ro,nodev,nosuid,noexec /dev/cd1h /mnt/sgi-apps` succeeded. The two discs exposed the inventories listed above. Both copies of `dist/nedit.sw` had SHA-256 `5ad0263a6c3a7c57525164d40949e565c6ae9af205d817d389bf22780d63ab2b`.

To check the argument layout independently, compile the [EFS argument check](../../lab/irix-installer/efs-getargs.c) as a 32-bit NetBSD program and run it against the mounted directory as root. The explicit length of eight and the historical zero-length convention both returned eight bytes, a null device pointer and version zero.

With the EFS disc unmounted, the updated launcher discovered and mounted it at `/mnt/freeware`. The unmodified SGI Software Manager then installed `nedit.sw.nedit` directly from each original disc, and the newly installed `nc` reported version 5.3. [6.5.22f installation screenshot](2026-12-12-sgi-native-efs.png).

After another reboot, both guests retained the SGI history and the installed NEdit client. Replacing the optical media with May 2004 Freeware CD 4 exercised ISO-9660 discovery on the same drive. Software Manager installed xmahjongg 3.6.1 and registered `fw_xmahjongg.sw.xmahjongg` on both releases.

### Try the native update on an existing rev04 Indy

The local test medium is `.work/builds/indy-efs-20261212/indy-efs-update.iso` (SHA-256 `a6cac0b4274dab29fcad247a059560c9d76e91dd5abb20b1acd18790d79a9417`). It contains the candidate Indy kernel, its matching module, sgimips `MAKEDEV`, the Xiri launcher and the native test program. It is an update CD for an installed Indy. Both releases use the same CD.

On a disposable copy of a rev04 Indy with the matching SGI installer supplement bootstrapped, attach the update CD as the third optical drive. Run these commands from the NetBSD root console.

```sh
set -e
mkdir -p /mnt/efs-update
(cd /dev && sh MAKEDEV -u cd2)
mount -rt cd9660 /dev/cd2a /mnt/efs-update
cd /mnt/efs-update
moddir="$(sysctl -n kern.module.path)/compat_irix_o32"
test -f "$moddir/compat_irix_o32.kmod"
test -x /usr/local/libexec/xiri-software/manage
install -r -m 444 netbsd /netbsd
install -r -m 444 netbsd.boot /netbsd.boot
install -r -m 444 module "$moddir/compat_irix_o32.kmod"
install -r -m 555 MAKEDEV /dev/MAKEDEV
(cd /dev && sh MAKEDEV -u cd0 cd1 cd2)
install -r -m 555 manage /usr/local/libexec/xiri-software/manage
cd /
umount /mnt/efs-update
shutdown -r now
```

After reboot, attach the original Applications disc as the second optical drive and use **System → Software Manager**. Reinstalling the launcher from an older supplement also restores that supplement's older media handling.

Both checks used disposable rev04 Indy disks. IRIS upstream `64a60e2b` was already integrated in the fork's `xiri` (`c4b7a8e3`). The guest tests used the previously qualified accelerated IRIS build `9481766e`.
