# Install XiriBSD on an Indy in Prismatic

This installs NetBSD and the Xiri compatibility module on a fresh virtual disk.
Your first login opens the native NetBSD **ctwm** desktop. You can complete
the installation with just the ISO and a blank disk. When you later run
`xiriprep`, it reads the IRIX programs, libraries, fonts and desktop artwork
from your donor image. The installer ISO for this build is
`.work/images/xiribsd-11.99.11-05-2026-12-16.iso` in the Xiri checkout.
Revision 05 enables the experimental Newport 3D path in xdm by default.
Use an emulated Indy with 24-bit Newport. The ISO contains native software
only. Maze and other SGI demos require separate installation from your media.
[Installer checks](results/2026-12-16-indy-installer.md)

For an existing Indy, the [tools CD](XIRIPREP.md#use-the-tools-cd-on-an-existing-indy)
updates the importer. It leaves the installed graphics stack in place.

## 1. Attach the disk and CD

Start Prismatic. While paused, open **F9 → General** and select **Indy**,
**R4400** or **R5000**, and **256 MiB** of RAM. Use the default **Newport** graphics.
Set **PROM boot** to **Keep existing** and use the **Graphics** console to
follow the installation in the Prismatic window.

| In **F9 → Media** | What to attach |
| --- | --- |
| **SCSI ID 1 → New disk…** | Choose **Raw**, enter **6144 MiB**, give it a new filename such as `xiribsd-indy.raw`, then select **Create disk and attach to draft**. The installer will format this disk. |
| **SCSI ID 6 → CD-ROM** | Select `xiribsd-11.99.11-05-2026-12-16.iso`. |

## 2. Boot the CD

Save with **F9** and start the Indy with **Ctrl+P**. Click the guest display,
press **Esc** during startup and choose **5 — Enter Command Monitor**.
If the blank disk gives an “Unable to boot” message first, press **Enter**
to reach the menu. At the Indy’s `>>` prompt, enter

```text
boot -f scsi(0)cdrom(6)rdisk(0)partition(8)ip2xboot
```

The `6` in `cdrom(6)` is Prismatic’s usual CD-ROM slot. If you attached
the ISO at ID 4, use `cdrom(4)` instead.

The CD installer uses Newport’s black-to-green gradient. On the first boot
from disk, the installed kernel should draw the SGI-style frame around the
boot messages on the 1280×1024 graphics console, before xdm starts.
The frame is built into the kernel and works before any IRIX donor import.

## 3. Install NetBSD

1. In **sysinst**, choose **Install NetBSD to hard disk**. Confirm that
   `sd0` is the new **6 GiB** disk. The default partition sizes worked
   for the accelerated desktop. For repeated OpenGL tests with the standard
   renderer, allow extra swap space. We tested with an additional 256 MiB.
   [Memory measurements](results/2026-12-16-indy-installer.md#swap-and-repeated-switches)
2. Choose **Full installation** and **CD-ROM / DVD**. If asked for the set
   directory, use `sgimips/binary/sets`. Wait for all **15 sets** to unpack.
3. Set the root password. In the configuration menu, set **Enable xdm
   (X Display Manager)** to **YES** and create your regular login account.
4. Select **Finished configuring**, then **Exit Install System**. At the
   installer’s `#` prompt, type `halt` and wait for the disk to unmount.

## 4. Boot from disk and log in

In **F9 → Media**, disconnect the CD at **ID 6** and leave the disk at **ID 1**.
For future starts, select **F9 → General → PROM boot → NetBSD**, save, and
start the Indy. If the PROM menu appears, choose **Start System**.

For a manual disk boot, enter these commands at the Indy’s `>>` prompt.

```text
setenv OSLoader boot
setenv OSLoadFilename netbsd.boot
setenv OSLoadOptions auto
boot
```

The first boot builds the font cache. When **xdm** appears, log in with the
account you created. You should see a **1280×1024 ctwm desktop** with a terminal.
[Screenshot of the installed desktop](results/2026-11-27-native-indy-ctwm.png)

The standalone Indy starts with hostname `xiriindy`. When preparing the
desktop, `xiriprep` makes sure that name resolves locally so SGI File Manager
can move files between the home folder and the Dumpster. If an earlier
installation has an empty hostname, set it before starting 4Dwm.
[Hostname setup and verification](IRIX-FILEMANAGER.md#host-configuration)

The installed system includes `xiriprep`. Run it as root with your donor
image and the login you want to use for 4Dwm.
[Import a CHD from CD or a raw image from disk](XIRIPREP.md#read-a-donor-from-external-media)

## Switch the Newport renderer

On a revision 05 installation, run `/usr/local/sbin/xiri-newport status` to
see which renderer xdm will use. The initial setting is `accelerated`. The
fast path applies to eligible indirect GLX draws. Mesa still handles other
draws. The [Newport tests](results/2026-12-15-indy-maze-rows.md) describe
the color precision and window visibility limits.

If rendering causes trouble, log out of the desktop first. From a text or
serial console as root, stop xdm before changing the setting. Stopping xdm
ends any active desktop session.

```sh
/etc/rc.d/xdm stop
/usr/local/sbin/xiri-newport standard
/etc/rc.d/xdm start
```

To switch back, repeat those steps with `accelerated` in place of
`standard`. The selection survives restarts. The standard path keeps
the Xorg software rendering fix for Open Inventor.
