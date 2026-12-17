# Indy installer revision 08

The original-CD import prepares SGI Software Manager with 4Dwm. A selected
sysinst account in `wheel` now gets shutdown from the desktop. On a
prepared 6.5.22f or 6.5.30f donor installation, root can add Software
Manager once with `xiriprep --software-cds`.

All 148 host tests and 11 emulated Indy runs passed. Ten runs installed
xmahjongg through the vendor Software Manager on 6.5.22f or 6.5.30f.
The remaining run checked the independent 6.5.22m desktop.

[Install in Prismatic](../INSTALL-INDY-PRISMATIC.md) ·
[Disc order](../../lab/irix-cds/README.md#try-it-on-an-indy) ·
[Install an application](../XIRIPREP.md#install-software-from-4dwm) ·
[Revision 07](2026-12-17-indy-installer-07.md)

| Build | Value |
| --- | --- |
| File in `.work/images/` | `xiribsd-11.99.11-08-2026-12-17.iso` |
| Size | 361,523,200 bytes |
| SHA-256 | `d02c5657c84939937da06c35ae74f3e6e57933bedd30f4b17efe88a7d230fd42` |
| Xiri recipe | `097151efecc1307b5ded9c341235e8558e09af31` |
| [Guest regression checks](../../lab/irix-cds/README.md) | `9d2d3ca` |
| NetBSD-xiri kernel and module | `060462d9d8ff211afb1facf8ff6e25fbb09ce850` |
| IRIS Linux build | [`fcd23b91`](../FORKS.md#iris-upstream-updates), accelerated Newport |
| Local records beside the ISO | `.iso.sha256`, `.iso.sources.json` and `.iso.qualification.json` |
| Local screenshots and checks | `.work/builds/indy-rev08-20261217/` |

## Desktop privileges

The two actions use separate NetBSD permissions. On the test Indy,
`/sbin/shutdown` belongs to `root:operator` with mode `4554`. A login in
`wheel` alone could use `su -` and could not execute shutdown. Selecting
that account now adds `operator` unless root specifies `--no-shutdown`.
This also permits raw disk reads. The new groups take effect at the next
login. Reboot after the first desktop import.

The account creation prompt defaults to **No**. If root confirms,
`xiriprep` adds both `wheel` and `operator`. A `wheel` member who knows the
root password can run Software Manager or open a full root shell. Use
`--no-wheel` to skip this group on creation. Neither switch revokes an
existing privilege. [All account options](../XIRIPREP.md#allow-desktop-shutdown-for-an-existing-account)

## Installation media

The IRIS Indy had 256 MiB RAM, 24-bit Newport, a 6 GiB disk at SCSI
ID 1 and one CD drive at ID 6. Each fresh installation started with a
blank disk. Upgrade tests used disposable copies of two revision 07
lab installations. These are emulation results. The original SGI
media and donor images stay outside the ISO.

| CD set | Indy CPU | Verified entries in prompt order | Files including seven installer tools | Directories and links |
| --- | --- | --- | ---: | ---: |
| 6.5.22f | R4400 | 532, 445, 437, 129 | 1,499 | 179 |
| 6.5.30f | R5000 | 498, 393, 438, 120, 32 | 1,437 | 166 |

The per-disc counts include 44 additional SHA-256 checks for each
release's SGI installer records. The reader stages product descriptors,
IDBs and the needed ranges of sparse software archives. Those ranges use
7,216,831 bytes on 6.5.22f and 6,936,288 on 6.5.30f. The guest supplies
the native null and zero devices in the emulation tree before the first
boot of the desktop services. Otherwise the initial SGI installation
stops at `mknod /emul/irix/dev/null`.

The original `usr/sbin/swmgr` and `usr/sbin/SoftwareManager` already
belonged to the desktop selection. The following additions use the
same relative locations under `/emul/irix` on both releases.

| Source | Added files |
| --- | --- |
| Foundation 1 | `usr/sbin/iconcatalogedit` |
| Overlay 1 | `sbin/stat`, `usr/sbin/inst`, `usr/sbin/showfiles`, `usr/sbin/showprods`, `usr/sbin/versions`, `var/inst/machfile` |

The [6.5.22f](../../packaging/xiriprep/plans/6.5.22f.cds) and
[6.5.30f](../../packaging/xiriprep/plans/6.5.30f.cds) plans pin the
file hashes and offsets. The launcher retains the original entry as
`/usr/local/libexec/xiri-software/SoftwareManager.sgi`. The authorization
terminal calls NetBSD `su` and runs the vendor program against
`/emul/irix`. Native `/sbin/stat` remains untouched.

SGI `inst` uses [13 selected paths](../../lab/irix-installer/base-paths)
to initialize eight prerequisite subsystems. The guest checks the
history with `versions` before registering the launcher. This history
describes the prerequisites and subsequent installations. It does not
claim every desktop product on the original donor is installed.

## Account checks on each CD set

In sysinst we created `xiriman` in `wheel` with a home under `/home`.
The preview left `/etc/group` unchanged. The actual import added
`operator` and preserved `wheel`. Repeating the selection and then
specifying `--no-shutdown` left the groups unchanged. A different
selected `wheel` member with `--no-shutdown` and an unrelated `wheel`
member both kept only their previous groups. An ordinary existing
login gained shutdown only when explicitly selected with
`--allow-shutdown`.

With the installation media ejected, we checked the interactive prompt.
Pressing Return left the account, home directory and group file untouched.
Each confirmed login received its own session under `/usr/people`.

| Options passed on creation | Extra groups | Can run shutdown |
| --- | --- | --- |
| Default | `wheel` and `operator` | Yes |
| `--no-wheel` | `operator` | Yes |
| `--no-shutdown` | `wheel` | No |
| `--no-wheel --no-shutdown` | Neither | No |

### Creating the user during the first import

On two more blank installations, we left `xiriman` out of sysinst and
ran `xiriprep --cds` with `--user xiriman`. We confirmed the new account
and then cancelled at the Foundation 1 prompt. The login, home, desktop
and lock were absent and the group file kept its checksum.

On retry we accepted the same prompt and supplied all the discs.
After verifying the desktop, `xiriprep` prompted for a password and
advised a reboot. Both systems gave `xiriman` the two requested groups
and an executable `/usr/people/xiriman/.xsession`. The native account
kept its original session and could not run shutdown.

We booted with the Freeware CD in the drive and signed in with the new
password. On both desktops `xiriman` installed the game after one root
password prompt, opened it from **Freeware** and quit. Cancelling
shutdown from Toolchest kept 4Dwm running. Confirming the desktop
menu request powered off both machines. The local `n22` and `n30`
records include `first-login.png`, `manager-game.png` and both
confirmation dialogs.

## Application installation

In the `xiriman` desktop we inserted SGI Freeware May 2004 CD 4 and
opened **Toolchest → System → Software Manager**. The test used a
nonempty temporary root password, verified that NetBSD `su` was running,
then entered the password once. It selected `fw_xmahjongg`, chose
`install` and clicked **Start** in SGI Software Manager 4.1.

On each release, `versions` reported both `fw_common.sw.index` and
`fw_xmahjongg.sw.xmahjongg`. The Freeware artwork and executable link
were present. We closed Icon Catalog with **Page → Exit**, reopened it
from Toolchest, and double-clicked the game. The window appeared and
the process belonged to `xiriman`. Repeating account selection and
`--software-cds` preserved the package history, installed executable,
group file and user session script.

We closed the game from its **Quit** button. On the R4400 we used the
4Dwm desktop menu and on the R5000 **Toolchest → System**. Cancelling
**Shut Down System** left each session active. Confirming it on the next
attempt powered off each virtual Indy. Both reported a clean root
filesystem when booted again without the disc. Rechecking the four
checksums after reboot confirmed that the installation persisted.

### Additional accounts and failed imports

The [automated CD checks](../../lab/irix-cds/README.md#test-an-integrated-installer)
repeated the installation on a second pair of blank disks. The guest
rejected a changed disc plan, the wrong CD, a bad file digest and a bad
digest for an SGI installer archive range. Cancelling preserved the
original session and permissions. After the successful import, trying
xdm before reboot displayed **IRIX desktop unavailable** and the reboot
instructions.

After reboot, `xiritest` reached 4Dwm, ran SGI Clock and Qix and logged
out. The native login opened ctwm. We then created `deskadm` with the
defaults, logged in through xdm and installed and launched xmahjongg
as that user. The R4400 test finished with 4Dwm shutdown and the
R5000 test with a console shutdown. Repeating `xiriprep` after the
installation preserved the game, its history, user groups and session.

## Donor installations

We imported the two project CHDs with `--source`, then used
`--software-cds` on the same installed systems. The donors were built
from [6.5.22f original media](../../lab/irix-donor/6.5.22f.json) and
[6.5.30f original media](../../lab/irix-donor/6.5.30f.json). Each test
used a fresh disk and the matching CPU. The second step verified 22
entries on Foundation 1, 18 on Overlay 1 and 11 on Overlay 2. It kept the
original desktop receipt, `/etc/group` and `~/.xsession` intact.

On both systems, `xiritest` opened 4Dwm at 1280×1024, launched a moving SGI
Clock from DesktopTools, ran Qix and returned through xdm. A separate
native login opened ctwm. With the Freeware CD in the drive, `xiritest`
installed and launched the same game using the one-password procedure.
Its executable had SHA-256
`35253008a6d31ad6c4589c622146bcd0ae781488bc5d7872a4114b888e1edb59`
on both CD installations and both donor systems.

### Independent donor

We also installed revision 08 on another R4400 disk. The independently
supplied [SuperIRIX CHD](2026-11-27-owner-donors.md) was read from FFS
and identified as 6.5.22m. Its SHA-256 was
`f0615ce71308026c1366c289be8de8a640a0ca83ca7b808139acb71f3482a659`.
The first 4Dwm login reached 1280×1024. The selected `wheel` user gained
shutdown, Qix ran, the native user reached ctwm and the machine powered
off. There is no matching 6.5.22m CD profile for Software Manager.

## Updating the tools on revision 07

We [built a tools CD](../XIRIPREP.md#use-the-tools-cd-on-an-existing-indy)
from revision 08 and updated copies of the 6.5.22f and 6.5.30f lab
disks. Cancelling `--software-cds` at the first disc prompt removed the
installation lock and restored the automatic CD mount. Neither system
had written an SGI history. A second attempt with the three matching
discs completed. The old desktop receipt, group file and session script
still had their original checksums.

Selecting the existing `wheel` user again granted shutdown. On each
release we created a second user, `deskadm`, with the defaults and
tested both opt-outs independently and together. As `deskadm` we
installed xmahjongg from Toolchest with one root password prompt,
launched it from Icon Catalog and quit. Cancelling shutdown in
Toolchest left the user signed in. Confirming shutdown in the desktop
menu powered off the Indy.

## Offline build and payload checks

Both CD profiles regenerated byte for byte from the original media.

The [offline build](../XIRI-INSTALLATION.md#build-the-native-indy-iso)
used the verified revision 05 ISO and the NetBSD cross tools. We checked
the 20 inventory checksums, both volume header loaders and 40 recipe
inputs. Compared with revision 07, only the installer kernel set and the
two set checksum lists changed. Rebuilding with the sources on revision
08 reproduced all 32 installed tool files byte for byte, including both
native readers. The repacked source archive had the same 203 files and
modes. We also built and read back a separate tools CD.

The media audit compared 24,884 nonempty files in 18 archives against
2,313 distinct hashes from the IRIX profiles and CD records. No new
matches appeared. The existing matches were three application defaults
in the stock X11 set, `XLogo-color`, `XSm` and `Xditview`.
