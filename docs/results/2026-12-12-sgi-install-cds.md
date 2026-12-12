# Installing software from the original IRIX CDs

SGI Software Manager 4.1 installed NEdit 5.3 and SGI Desktop Tools on two emulated Indys built from the native XiriBSD installer and prepared with `xiriprep`. NEdit saved a document as the desktop user on both. For Desktop Tools, Software Manager needed the overlay matching the installed release.

## Prepare a desktop for Software Manager

Use a disposable copy for a first install. After `xiriprep`, both test desktops had `/emul/irix/usr/sbin/swmgr`. They still needed SGI’s package history and Xiri’s authenticated **System → Software Manager** launcher. Attach the matching private installer supplement as the first CD. The workstation copy is `.work/installers/indy-11.99.11/desktop-software-20261126/<release>.iso`.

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

Both disc images have an SGI volume header and an EFS filesystem in partition 7 (`h` on NetBSD), starting at 512-byte sector 64. On XiriBSD 11.99.11 rev04 the installed 32-bit `mount_efs` returned `EINVAL` on both original discs. On the same guests, a test-only 64-bit mount call mounted the same device read-only and the kernel read all the inventories above. The NEdit product description, inventory and software archive had identical SHA-256 hashes when read from the original disc and the ISO-9660 copy.

The stock-image workaround is to copy the original `dist` tree from your disc into a private ISO-9660 image. For example, on the workstation, using a fresh temporary directory and the Instigator binary built by Prismatic:

```sh
tree=$(mktemp -d)
mkdir "$tree/dist"
../prismatic/target/install-server/instigator dump "$sgi_cd" dist "$tree/dist" &&
    genisoimage -quiet -R -V SGI_APPLICATIONS -o sgi-applications.iso "$tree"
```

Set `sgi_cd` to your original disc image before running the commands. Use a new output filename for each disc. After verifying the ISO, discard the temporary tree. Attach the new ISO as the second CD, then run `mkdir -p /mnt/sgi-apps && mount -rt cd9660 /dev/cd1a /mnt/sgi-apps` as root if the disc is unmounted. Keep the SGI package descriptions, inventories and payloads together.

## Choose a package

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

## Next system change

Add EFS mount-argument translation to `sys/compat/netbsd32/netbsd32_fs.c` in the NetBSD fork. The EFS argument in `sys/fs/efs/efs_mount.h` contains a pointer and a version. The 32-bit caller supplies eight bytes, while `efs_mount` on the 64-bit kernel expects sixteen. Qualify the stock mount command and read-only disc discovery on both release images, including creation of the optical partition device. The native-ABI test above required a lab helper. From a 64-bit NetBSD process, the successful call used `mount("efs", "/mnt/original", MNT_RDONLY | MNT_NODEV | MNT_NOSUID | MNT_NOEXEC, &args, sizeof(args))`, with `struct efs_args args = { .fspec = "/dev/cd1h", .version = EFS_MNT_VERSION }`. Both installed source archives had SHA-256 `fb67a91faa4feae603308b1e1cb201e1d823182ada364cab2528e29137ad4790`.

Both checks used disposable rev04 Indy disks. IRIS upstream `64a60e2b` was already integrated in the fork's `xiri` (`c4b7a8e3`). The guest tests used the previously qualified accelerated IRIS build `9481766e`.
