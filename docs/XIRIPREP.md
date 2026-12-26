# Prepare an IRIX desktop account on XiriBSD

Run `/usr/local/sbin/xiriprep` **as root inside the installed XiriBSD system**.
[Indy revision 08](INSTALL-INDY-PRISMATIC.md) includes both readers.
Choose one source for the shared desktop on this system disk.

| What you have | Option | Release |
| --- | --- | --- |
| [Installed IRIX disk image](#read-a-donor-from-external-media) | `--source /path/to/irix.chd` or `--source /path/to/irix.img` | Detected from the donor, including the independent SuperIRIX 6.5.22m Indy |
| [Original installation CDs](#read-original-irix-cds) | `--cds 6.5.22f` or `--cds 6.5.30f` | Select the edition that matches the discs |

Use your ordinary NetBSD login in place of `xiritest`. If it is missing,
`xiriprep` offers to create it. Add `--check` to preview either selection.
In revision 08, confirming creation gives the new user `wheel` for
[Software Manager](#install-software-from-4dwm) and `operator` for desktop
shutdown. These also allow `su -` with the root password and raw disk reads.
An existing `wheel` user gains `operator`. Other existing users keep their
groups. [Options to change these defaults](#allow-desktop-shutdown-for-an-existing-account)

After the first successful import, [reboot and log in](#check-the-first-login).
For another user, repeat the same method and release with a different
`--user`. Keep separate system disks for different releases or sources.

## Read original IRIX CDs

Start with a fresh installation. Leave one CD-ROM drive attached and
unmounted. No donor image, previously installed IRIX system or additional
tools CD is needed. Use **R4400** with the 6.5.22f set or **R5000** with
6.5.30f for the tested Indy configurations.

```sh
/usr/local/sbin/xiriprep --check --cds 6.5.22f --user xiritest
/usr/local/sbin/xiriprep --cds 6.5.22f --user xiritest
```

For 6.5.30f, change the release in both commands. The first command checks
the local profile and lists the discs. The second prompts for Foundation 1,
the matching Applications disc and the required overlays. It reads four
discs for 6.5.22f and five for 6.5.30f. Press Return after each disc
change. A wrong disc prompts again. Type `q` at a prompt to cancel.
[Exact editions and Prismatic tray controls](../lab/irix-cds/README.md#try-it-on-an-indy) ·
[SGI disc part numbers and demo sources](IRIX-RESOURCES.md#original-sgi-discs-and-demos)

The reader mounts `/dev/cd0h` read-only and verifies the selected records
before publishing them. The guest builds the icon tables with the imported
SGI compiler. Revision 08 also sets up SGI Software Manager from the
same discs. Later users can reuse this installation with
`--cds` and the same release with the media detached.

## Install software from 4Dwm

On a fresh revision 08 **`--cds`** installation, reboot after the import
and go straight to the desktop steps below. The SGI program, its
prerequisites and package history come from your discs. The XiriBSD ISO
contains the readers and launch scripts.

**Installed donor or earlier desktop.** On a prepared 6.5.22f or 6.5.30f
system with [revision 08 tools](#use-the-tools-cd-on-an-existing-indy),
leave one CD drive available and run these
commands as root. The first lists the required CDs. The second prompts for
Foundation 1 and the matching first and second overlays. It keeps the
desktop, accounts and existing installation receipt.

```sh
/usr/local/sbin/xiriprep --check --software-cds
/usr/local/sbin/xiriprep --software-cds
```

`--software-cds` is a system operation. Omit `--user`. It reuses a
registered installation on repeat runs and refuses to replace an unknown
SGI history. Keep a separate disk for 6.5.22m. There is no matching
Software Manager profile for that donor. Complete any pending first reboot
before using the desktop.

1. Insert an IRIX or Freeware CD with a `dist` directory and wait for
   `/CDROM` to appear. Use trusted media since installation hooks run as root.
2. Choose **Toolchest → System → Software Manager**. As a `wheel` user,
   enter the **root password once** in the authorization terminal. Other
   users need a `wheel` administrator to authenticate first. No additional
   account or passwordless root access is needed for a `wheel` login.
3. If prompted, select the drive by number. Press Return at **Product** to
   browse the disc. To try the tested example on SGI Freeware May 2004 CD 4,
   enter `fw_xmahjongg`, then `install`. Review the selection in Software
   Manager and click **Start**. Close Software Manager after completion.
4. If this creates the **Freeware** page, choose **Page → Exit** in the
   running Icon Catalog, then **Toolchest → Find → Icon Catalog**. Open
   **Freeware** and double-click **xmahjongg**. The game runs as the
   desktop user.

See [software installation and maintenance](IRIX-SOFTWARE.md) for product
dependencies and known limitations. The initial import records only the
verified prerequisite subsystems. It never imports a donor's entire package
history.

## Use the tools CD on an existing Indy

On a **revision 07 desktop**, keep a snapshot of the stopped disk. Build
the current tools CD on the workstation from the native revision 08 ISO.

```sh
python3 scripts/package-xiriprep-tools.py \
  .work/images/xiribsd-11.99.11-08-2026-12-17.iso \
  .work/images/xiriprep-indy-rev08-tools.iso
```

Attach the tools CD at ID 6. If the desktop service mounted it at
`/CDROM`, run `(cd / && tar -xzpf /CDROM/xiriprep.tgz)` as root.
Otherwise use the manual mount commands below. Eject the tools CD,
then [add Software Manager](#install-software-from-4dwm). Selecting an
account again with the original import command reuses the shared desktop.
The tools update by itself leaves group memberships and SGI history alone.

### Earlier donor installations

On a fresh **revision 05** installation the
[supplemental CD](../lab/irix-cds/README.md#use-a-revision-05-installation)
can add original CD support. Earlier kernels need the EFS optical drive
support as well. Revisions 06 through 08 have the CD reader built in.

For a **donor import on an earlier installation**, boot your existing
system disk at SCSI ID 1. In Prismatic, attach
`.work/images/xiriprep-indy-operator-tools.iso` at **F9 → Media → SCSI ID 6 → CD-ROM**.
In a root shell on the guest, mount the CD, install the tools and unmount it.

```sh
mkdir -p /cdrom
mount -r -t cd9660 /dev/cd0a /cdrom
(cd / && tar -xzpf /cdrom/xiriprep.tgz)
umount /cdrom
```

Eject the tools CD. You can now attach your donor media to the same Indy.

### Revert the tools update

To return to the donor-profiles tools, reinstall
`xiriprep-indy-donor-profiles-tools.iso` using the same commands.
Account group memberships are stored in NetBSD's `/etc/group` separately
from the installer tools.

On an Indy that previously used `xiriprep-indy-desktop-tools.iso`, reattach
that previous CD and repeat the mount and extraction above. If you customized
any installed tools, restore those files from your own pre-update backup.
The update also adds three profiles. Check their shipped hashes before removing
them on rollback. The commands below run on the guest as root.

```sh
cd /usr/local/share/xiri/plans
test "$(sha256 -q 6.5.22f-ip28.plan)" = 9a0a4f901784bec6b68e75074c5b1f9ab05493f4ae30d6395c222d3d3547202a && rm 6.5.22f-ip28.plan
test "$(sha256 -q 6.5.30f-ip30.plan)" = 108da12f14bf458cb738b0b6c91a3cfff9da5deea42efafaf80ebee2ddf2aa93 && rm 6.5.30f-ip30.plan
test "$(sha256 -q 6.5.22m.plan)" = a9ded07a99015783363bda8c4726831179d2f5b995ceb00755f7415798ca0c7b && rm 6.5.22m.plan
```

This procedure was tested on systems prepared with each original reference
donor. The existing 4Dwm account and its preferences survived the round trip.

## Read a donor from external media

Supply the path to an image **file** as seen by the guest. Use a standalone
export of an installed IRIX system. If the emulator stores changes in an overlay,
stop it and export the merged disk first. The raw base can be several GiB yet
have an empty SGI volume header when the installed system lives in its overlay.
[Exporting a donor](../profiles/README.md)

### CHD on a data CD

On your **workstation**, place the donor CHD inside a data ISO. Choose a new
output filename and substitute the path to your standalone CHD on the right
of the equals sign. The file on the CD will be named `IRIX donor.chd`.

```sh
genisoimage -R -V OWNER_DONOR -o irix-donor.iso -graft-points \
  'IRIX donor.chd=/absolute/path/to/standalone.chd'
```

Attach `irix-donor.iso` to Prismatic’s CD-ROM slot (normally SCSI ID 6).
In the **guest root shell**, mount it read-only. The optional `--check` identifies
the release, reports the selected profile and checks any installed release
receipt. The install command verifies every selected file before publishing
the shared desktop.

```sh
mkdir -p /cdrom
mount -r -t cd9660 /dev/cd0a /cdrom
/usr/local/sbin/xiriprep --check --source '/cdrom/IRIX donor.chd' --user xiritest
/usr/local/sbin/xiriprep --source '/cdrom/IRIX donor.chd' --user xiritest
```

Once `xiriprep` reports that the desktop is selected, run `umount /cdrom`
and eject the CD.

### CHD or raw image on a second disk

The tested setup used a second disk at SCSI ID 2 with an FFS filesystem on
`/dev/sd1c` containing the exported IRIX disk as a regular file. Use the
device and filename that match your disk. In the **guest root shell**, run

```sh
mkdir -p /mnt/donors
mount -r -t ffs /dev/sd1c /mnt/donors
/usr/local/sbin/xiriprep --check --source '/mnt/donors/IRIX backup.img' --user xiritest
/usr/local/sbin/xiriprep --source '/mnt/donors/IRIX backup.img' --user xiritest
```

After a successful import, run `umount /mnt/donors`. The reader detects the
format by content, so either medium can hold a CHD or a raw whole-disk image.
It reads the mounted file directly, including compressed CHD data.

For the **SuperIRIX 6.5.22m Indy**, extract `irix65.chd` from
`irix65_chd.rar` and put the CHD on the second disk. Its 5.3 GiB file
exceeds the single-file limit of the data-CD command above. If the file is
at the root of the mounted disk, use the following commands before unmounting.

```sh
/usr/local/sbin/xiriprep --check --source /mnt/donors/irix65.chd --user xiritest
/usr/local/sbin/xiriprep --source /mnt/donors/irix65.chd --user xiritest
```

Look for `Identified IRIX 6.5.22m` and `Desktop profile: 6.5.22m.plan`.
Select the operating-system CHD from the archive. The second, Freeware CHD
supplies optional package media. [Archive checksums and provenance](IRIX-RESOURCES.md#provenance-of-the-downloads-images)

To make a second disk for Prismatic on the workstation, give NetBSD’s
`nbmakefs` a directory containing only the standalone CHD or raw file.
Run the commands below from the Xiri checkout with a new work directory
and output file. Substitute your image for `irix65.chd` as needed.

For a large single file, specify `density=1048576`. With the 8 GiB
6.5.30f raw donor, the automatic estimate allocated so much space for
inodes that the file could not fit in the resulting FFS image.

```sh
mkdir .work/superirix-media
cp --reflink=auto "$HOME/Downloads/irix65_chd/irix65.chd" .work/superirix-media/
.work/netbsd-irix-build/tools/bin/nbmakefs -t ffs -B be -o version=2,density=1048576 \
  .work/superirix-donor.ffs .work/superirix-media
```

Attach `.work/superirix-donor.ffs` as a **hard disk at SCSI ID 2** and mount
it read-only as above. Only the standalone base file is copied in this example.
To import your own changes from a writable emulator overlay, export the
stopped donor first.

## Check the first login

**Reboot after the first import.** XiriBSD configures the IRIX devices
early in the boot sequence. Logging out or restarting xdm leaves them
unprepared. As root, run `shutdown -p now`, detach the import media, then
boot the installed disk. If the media are already detached, use
`shutdown -r now`. The user you created in sysinst can keep a home under
`/home` and the same password.

If you sign in too early, revision 07 or later displays **IRIX desktop unavailable**.
Dismiss the message and reboot. If it persists after reboot, check
`~/.xsession-errors`, `/var/run/xiri-pty-ready` and the boot messages for
`xiri_devices`, `rpcbind` and `xiri_famd`. Selecting another user on a
running, prepared machine does not require another reboot.

At xdm, use the selected account’s usual credentials. On both tested
Indys, 4Dwm opened at 1280×1024 with Toolchest, Icon Catalog, winterm
and xclock. To check the
Screen Saver, open its control panel, select Qix and click **Demo**. Press
Space to return. Logging in as a user who kept the default XiriBSD session
opens ctwm. [Revision 08 test results](results/2026-12-17-indy-installer-08.md) ·
[Reference screenshots for both releases](results/2026-11-27-xiriprep-desktop.md) ·
[Start a tested Indy image](XIRI-IMAGE.md#indy-images-created-with-xiriprep)

### Verify SGI Clock

In **Icon Catalog → DesktopTools**, double-click **clock**. Look for a
second, smaller clock whose hands move. The default `xclock` window uses
different resources. The SGI program is `/emul/irix/usr/sbin/clock`.

On fresh 6.5.22f and 6.5.30f Indy installations, revision 07 or later reads
`ps2xlfd_map` and `misc/iris{10,12,13}.pcf.Z` from Overlay 1 or from
the matching installed donor. It generates `misc/fonts.dir` and checks
its digest. These files live under `/emul/irix/usr/lib/X11/fonts/`.
A donor without this optional font set can still provide the desktop.
The installer warns if the set is unavailable. Repeating account selection
on an existing revision 06 desktop leaves its shared tree unchanged.

## What gets installed

With `--source`, the reader locates the SGI volume’s root XFS filesystem and identifies the
release and profile from the combined fingerprints of its shell, 4Dwm and
Toolchest. The shell and 4Dwm alone are identical on the tested 6.5.22f and
6.5.22m disks. Independently installed systems can have different libraries
or optional components. [Donor comparison](results/2026-11-27-owner-donors.md)

Both import paths verify the executables, shared libraries, fonts,
desktop resources and original catalog links inside private staging directories.
The published trees are `/emul/irix` and `/usr/local/share/xiri/fonts`. Allow
208 MiB free for CDs or 192 MiB for a donor on the filesystem containing
`/var/db`, 184 MiB on the destination
filesystem for `/emul`, and 8 MiB under `/usr/local/share/xiri`. On a typical
single-filesystem Indy install, the staging tree is renamed into place.

XiriBSD supplies the session launcher, native FAM daemon and service scripts.
The first import builds the font index and filetypes, synchronizes account
lookups and sets up rpcbind, desktop devices, session shutdown and xdm for
the next boot. If verification fails, check the selected media or free the requested
space and rerun. A matching installation is reused for later logins. Use a
separate system disk for the other IRIX release.

The base profiles omit the optional gEdit icons. SGI's filetype compiler
can print [two warnings](results/2026-11-24-indy-fam-service.md) about
`gedit.open.fti` and `gedit.closed.fti`. Wait for the desktop selection
message before rebooting. A digest error or an unexpected compiled table
is a failed import.

### Audio and camera files

The CD profiles include the matching audio files in the initial import.
The 6.5.22f set also includes the Indy camera and recorder files below.
With `--source`, the importer installs those files as supplements to the
reference donor profiles. On an existing donor installation, rerunning
`xiriprep` with that donor can add missing supplements.

Both reference releases supply SGI’s `/usr/sbin/sfrecord`,
`/usr/sbin/sfplay` and their two converters from
`/usr/lib32/dmedia/audioconverters` at the same paths under `/emul/irix`.
If an independently installed donor omits these optional files,
the installer reports that and continues preparing the desktop. Recording
requires the capture-capable Indy kernel, module and IRIS
binary. [Record and play a sample](results/2026-11-27-indy-microphone.md)

For the original-media **6.5.22f Indy** profile, the camera supplement
imports the SGI video server (`/usr/etc/videod`), its VINO defaults and n32
board library, and `genDeviceIcons`, `vlinfo` and `vidtomem` from
`/usr/sbin`. All six files come from the owner's media and retain their
IRIX paths under `/emul/irix`. Running the updated `xiriprep` a second time
checks existing copies and preserves conflicting local files. The 6.5.30f
O2 donor uses its own video hardware and skips this supplement.
[File list, modes and SHA256 checksums](../packaging/xiriprep/plans/6.5.22f.video)

The 6.5.22f Indy profile imports three files for the placeholder that SGI
Media Recorder displays while opening the camera. The image is
`/usr/lib/dmedia/NoVideo.rgb`. SGI’s Image Format Library looks up the
RGB reader in `/usr/lib/ifl/ifl_database` and loads `/usr/lib32/libiflSGI.so`.
For QuickTime movie export, the recorder also opens
`/usr/lib32/dmedia/imageconverters/libqtvideo.so` to encode Apple Video
(RPZA) samples. The importer follows the donor's library link, verifies the
target's SHA-256, and installs the file at the path SGI opens under
`/emul/irix`. The recorder supplement also imports the movie ports
`mvaudio.so`, `mvrenderGL.so` and `mvopenglx.so` under
`/emul/irix/usr/lib32/dmedia/movie/`. These libraries need mode 0555.
[Recorder files and checksums](../packaging/xiriprep/plans/6.5.22f.recorder) · [Movie capture checks](results/2026-12-04-indy-recorder.md)

After rebooting with an IndyCam attached, the desktop's `camera` icon uses
SGI's original device artwork. Double-click it to open SGI Media Recorder.
With the matching kernel and module, its **General** task records QuickTime
video with sound to the desktop user's home directory. Double-click the
saved file in File Manager to open SGI Media Player.
[Standalone playback, audio clock and host webcam](results/2026-12-04-indy-recorder.md#opening-a-saved-movie-from-file-manager)
[Recorder checks and required revisions](results/2026-12-04-indy-recorder.md#indycam-with-stereo-sound)

Run `/emul/irix/usr/sbin/vlinfo` as the desktop
user to check the video server connection. On the reference Indy it reports
one `vino` device with the `EXT_camera` extension and five nodes.
[Service configuration](../runtime/README.md#build-and-install) · [Guest results](results/2026-12-02-indy-camera-desktop.md)

The optional browser, freeware and additional audio applications have
separate installation procedures.
[Desktop software](IRIX-SOFTWARE.md)

### Octane Personal Video

For SGI Video In, use the IP30 desktop kernel and its matching Xiri
module with an installed IRIX 6.5.30f **Octane** donor containing SGI
Personal Video. A stock O2 donor uses different video libraries. The
Octane files are optional and specific to the installed-image path.
The IRIX overlay update alone expects a separate Personal Video base CD.
[Donor details and original IRIX check](results/2026-12-26-iris-octane.md#original-irix-video-control)

On a fresh system run `xiriprep --source /path/to/irix.chd --user xiritest`
as root, substituting the donor path and desktop login. Look for
`Desktop profile: 6.5.30f-ip30.plan`. The importer checks the installed
profile and Video Library before adding
[five matching files](../packaging/xiriprep/plans/6.5.30f-ip30.video).
Presenting an Octane donor to an existing O2 setup leaves its Video
Library alone. This supplement does not apply to `--cds` or to IndyCam.

In IRIS, add these devices after the High IMPACT graphics configuration.
The test pattern requires no host camera access.

```toml
[[devices]]
type = "personal_video"
at = "slot_b"

[[devices]]
type = "camera"
at = "slot_b/video"
backend = "test_pattern"
standard = "ntsc"
```

Reboot and log in through xdm. Double-click **camera** to open the
original SGI Video In on camera input 1. From winterm run
`/emul/irix/usr/sbin/vlinfo` to check for `evo 0` and 11 nodes.
`/usr/local/bin/videoin` opens the same preview. To save one still, close
the viewer and run `/emul/irix/usr/sbin/vidtomem -v 1 -f camera`
in a writable directory. Keep only one capture open at a time.
[Emulated hardware, checks and limits](results/2026-12-26-octane-personal-video.md)

## Account and session behavior

- **Inspect first.** `--check` identifies the donor or lists the requested
  CDs. It also reports whether the account exists and which groups it
  would join. It leaves the media, account and session unchanged.
- **Existing account.** Omit `--check` to prepare the user. Their native
  home and password are preserved. When the matching shared desktop is
  installed, xiriprep writes the session as the user and saves a previous
  `~/.xsession` as `~/.xsession.before-xiriprep`. Repeating the command
  preserves that backup. Restore it to return to the previous session.
  Other logins retain their current desktops.
- **Missing account.** After selecting the source, xiriprep asks whether
  to create the user. Enter accepts the default **No**. If you answer **Yes**,
  xiriprep verifies the shared desktop, creates the user with home
  `/usr/people/<login>` and prompts for a password. The prompt describes
  the group privileges before you confirm. Use `--no-wheel` and
  `--no-shutdown` together for a new account with neither privilege.
  NetBSD can prompt again for an all-lowercase password. In a
  non-interactive run, create the account first.

### Allow desktop shutdown for an existing account

NetBSD uses `wheel` for `su -`. A member can open **a full root shell**
with the root password, including outside Software Manager. The `operator`
group permits both `/sbin/shutdown` and **reading raw disk devices**.
Starting with revision 08, both source methods use the following rules.

| Account selected by `--user` | Default | Override |
| --- | --- | --- |
| Existing member of `wheel`, including a sysinst user | Add `operator` and keep `wheel` | `--no-shutdown` skips the addition |
| Other existing account | Keep current groups | `--allow-shutdown` adds `operator` |
| New account created by `xiriprep` | Add `wheel` and `operator` on confirmed creation | `--no-wheel` skips `wheel`. `--no-shutdown` skips `operator`. |

Other accounts are unaffected. The options never remove a group.
`--no-wheel` only affects account creation. An existing operator keeps
that access even with `--no-shutdown`. To keep a `wheel` user out of
`operator`, include `--no-shutdown` each time you select that user.

For example, the following command enables desktop shutdown for `xiriman`
if you added that account to `wheel` in sysinst.

```sh
/usr/local/sbin/xiriprep --cds 6.5.22f --user xiriman
```

For an existing user outside `wheel`, request the grant explicitly.

```sh
/usr/local/sbin/xiriprep --allow-shutdown --source '/cdrom/IRIX donor.chd' --user xiritest
```

The same flag works with `--cds`. Revisions 06 and 07 require it for
existing users even when they belong to `wheel`.

For an already prepared desktop, including the November 27 SuperIRIX CHD,
run these commands in a **NetBSD root shell inside the guest**. This repair
works with the original tools and the donor detached.

```sh
usermod -G operator xiritest
/usr/local/sbin/xiri-sync-users
```

After a group change, log out of 4Dwm and back in at xdm. For the first
import, [reboot first](#check-the-first-login). In winterm, run `id -Gn`
to check that the new session includes `operator`. Open **Toolchest →
System → Shut Down System** and choose **Shut Down** to confirm.

## Rebuild the tools CD

To extract the native tools from a trusted installer on the workstation, run
`python3 scripts/package-xiriprep-tools.py installer.iso tools.iso`. Both
images contain only native components and the release inventories. The installed
readers' source archive is at `/usr/local/share/xiri/xiriprep-source.tgz`.
The resulting `xiriprep.tgz` includes the readers in that installer.
This only updates userspace files. It leaves the kernel, device nodes and
graphics stack in place.

## Upgrade or roll back the Indy kernel, module and desktop runtime

Use this procedure for the native components on a disk already prepared
with `xiriprep`. The disk can keep its installed IRIX release and user homes.
Use a matched update CD for the two system generations. The workstation
packager requires two distinct desktop runtimes with the same installed
file layout, NetBSD kernel release and module path. Other NetBSD
distribution sets have their own upgrade procedure.

1. Shut down the target Indy cleanly. Keep a backup of its **complete**
   stopped disk, including emulator writes. Boot a separate NetBSD/sgimips
   maintenance disk at SCSI ID 1. Attach the inactive target read/write at
   ID 2 and the update CD at ID 6. Use the same writable target disk and
   overlay throughout recovery and subsequent boots.
2. From a native root shell on the maintenance system, identify the disks
   with `sysctl hw.disknames` and `disklabel sd1`. For the tested single-FFS
   layout, mount the target and the CD as follows. Confirm that the receipt
   names the IRIX desktop you intend to update.

   ```sh
   mkdir -p /mnt/target /cdrom
   mount /dev/sd1a /mnt/target
   mount -rt cd9660 /dev/cd0a /cdrom
   cat /mnt/target/var/db/xiri-install/installed
   sh /cdrom/update-system.sh /mnt/target
   ```

3. After the completion message, run `umount /mnt/target`, then
   `shutdown -p now`. Return the target to ID 1, detach the maintenance
   disk and update CD, and boot normally. Check `modstat` for
   `compat_irix_o32` and log in at xdm.
4. If interrupted, boot the **maintenance disk** again. After an unclean
   power loss, check the inactive target filesystem with NetBSD's normal
   `fsck` procedure before mounting it. Repeat the same command with the
   same CD and direction. The updater verifies each file before resuming.
   An interrupted target can contain a mixture of the two boot sets.
5. To roll back a **completed** update, use the same maintenance disk,
   target and CD. Run `sh /cdrom/update-system.sh --rollback /mnt/target`,
   unmount and boot as in step 3. This restores native files in place and
   keeps changes made to user documents since the upgrade.

To build an update CD on the workstation from two trusted native installer
ISOs, use `python3 scripts/package-xiriprep-update.py previous.iso current.iso update.iso`.
The CD carries both generations of the changed native files, the boot set,
and checksums. Each imported tree keeps its release and donor plan identity.
