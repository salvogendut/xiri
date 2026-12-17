# Install XiriBSD on an Indy in Prismatic

This installs NetBSD and the Xiri compatibility module on a fresh virtual disk.
Your first login opens the native NetBSD **ctwm** desktop. You can complete
the installation with just the ISO and a blank disk. When you later run
`xiriprep`, it reads the IRIX programs, libraries, fonts and desktop artwork
from either an installed donor image or original SGI installation CDs.
The installer ISO for this build is
`.work/images/xiribsd-11.99.11-08-2026-12-17.iso` in the Xiri checkout.
Revision 08 includes both readers and enables experimental Newport 3D in xdm by default.
Use an emulated Indy with 24-bit Newport. The ISO contains native software
only. Maze and other SGI demos require separate installation from your media.
[Installer checks](results/2026-12-17-indy-installer-08.md)

For an existing Indy, the [tools CD](XIRIPREP.md#use-the-tools-cd-on-an-existing-indy)
updates the importer. It leaves the installed graphics stack in place.

## 1. Attach the disk and CD

Start Prismatic. While paused, open **F9 → General** and select **Indy**,
**R4400** for 6.5.22f or **R5000** for 6.5.30f, and **256 MiB** of RAM. Use the default **Newport** graphics.
Set **PROM boot** to **Keep existing** and use the **Graphics** console to
follow the installation in the Prismatic window.

| In **F9 → Media** | What to attach |
| --- | --- |
| **SCSI ID 1 → New disk…** | Choose **Raw**, enter **6144 MiB**, give it a new filename such as `xiribsd-indy.raw`, then select **Create disk and attach to draft**. The installer will format this disk. |
| **SCSI ID 6 → CD-ROM** | Select `xiribsd-11.99.11-08-2026-12-17.iso`. |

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
The frame is built into the kernel and works before any IRIX import.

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
   Choose **Yes** when asked to add the account to `wheel` if you plan to
   use `su -` or install applications by entering the root password once
   in Software Manager. In revision 08, selecting that account in
   `xiriprep` also enables shutdown from 4Dwm by default.
4. Select **Finished configuring**, then **Exit Install System**. At the
   installer’s `#` prompt, type `halt` and wait for the disk to unmount.

## 4. Boot from disk and log in

Leave the disk at **ID 1**. In **F9 → Media**, replace the installer at
**ID 6** with **IRIX 6.5 Foundation 1** for a CD installation. Keep that
drive configured. Enable **General → Tinker** to access live disc changes.
For a donor, attach its data CD or disconnect the installer and attach
the disk containing the donor file.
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

## 5. Prepare the IRIX desktop

Use a root shell on the installed system. A member of `wheel` can run
`su -` in the ctwm terminal. Choose **one** of the following sources.
New users and the selected `wheel` account join `operator`, which also
permits raw disk reads. Add `--no-shutdown` to skip this change. For other
existing accounts use `--allow-shutdown` to opt in.
If you confirm creation of a missing login, `xiriprep` also adds it to
`wheel` unless you specify `--no-wheel`. This permits a root shell with
the root password. Existing users keep their current `wheel` membership.
[Shutdown permissions](XIRIPREP.md#allow-desktop-shutdown-for-an-existing-account)

* **Donor disk image** — [Mount the filesystem holding the file](XIRIPREP.md#read-a-donor-from-external-media)
  and run `/usr/local/sbin/xiriprep --source /mnt/donors/irix.chd --user alice`
  with the actual path and login.
* **Original CDs** — Leave the drive unmounted and run
  `/usr/local/sbin/xiriprep --cds 6.5.22f --user alice` or substitute
  `6.5.30f`. Press Return for the Foundation 1 disc you attached earlier.
  For each remaining prompt use **F9 → Extensions → Storage → Storage actions…**
  to insert the requested disc at ID 6, apply the change and press Return
  in the guest. Changing **F9 → Media** during the import can restart the
  guest. [Disc list and live changes](../lab/irix-cds/README.md#try-it-on-an-indy)

Replace `alice` with the intended login. Add `--check` to preview either
command. If that login does not exist, review the group permissions and
type `y` to confirm creation. Pressing Return declines. The password
prompt for a new login comes after the shared desktop is ready.

**The first import needs a reboot.** From the root shell run
`shutdown -p now`, wait for power-off, disconnect the media and boot
from disk. Logging out of ctwm leaves the desktop services inactive.

At xdm sign in as the user you selected with `--user`. Use the existing
NetBSD password or the one you just set in `xiriprep`. Open
**Icon Catalog → DesktopTools** and double-click **clock**. A small SGI
Clock should open alongside the session’s xclock.
To power off, choose **Toolchest → System → Shut Down System**.
For software CDs, choose **Toolchest → System → Software Manager**.
The original-CD import includes it. A donor installation needs a
[one-time setup with matching CDs](XIRIPREP.md#install-software-from-4dwm).
[First login and troubleshooting](XIRIPREP.md#check-the-first-login)

## Switch the Newport renderer

On revisions 05 through 08, run `/usr/local/sbin/xiri-newport status` to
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
