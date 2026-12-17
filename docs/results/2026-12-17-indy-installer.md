# Indy installer revision 06

One XiriBSD disc installs `xiriprep` with two ways to prepare the desktop.
Use `--source` for an installed IRIX disk image or `--cds` for original
installation media. The choice happens on the installed machine. The ISO
contains no IRIX software and both import paths work offline.

[Install in Prismatic](../INSTALL-INDY-PRISMATIC.md) · [Choose the media and login](../XIRIPREP.md) · [Exact IRIX CD editions](../../lab/irix-cds/README.md#try-it-on-an-indy)

| Local artifact | Value |
| --- | --- |
| Installer in `.work/images/` | `xiribsd-11.99.11-06-2026-12-17.iso` |
| Size | 361,488,384 bytes, 386 KiB larger than revision 05 |
| SHA-256 | `ac709119d0b4836b4a82e0d2297c2edf87f0a1c146ad8bfe67068144c64265df` |
| Xiri build commit | `c393e21502e8dd083eafb4e79bbe646cdf4ad50d` |
| NetBSD-xiri kernel and module | `060462d9d8ff211afb1facf8ff6e25fbb09ce850` |
| Local records | `.iso.sources.json`, `.iso.qualification.json` and `.iso.sha256` alongside the ISO |

```sh
cd .work/images
sha256sum -c xiribsd-11.99.11-06-2026-12-17.iso.sha256
```

## Build and media verification

The [offline recipe](../XIRI-INSTALLATION.md#build-the-native-indy-iso)
starts with the verified [revision 05 release](2026-12-16-indy-installer.md).
It reuses the release's headers, libraries, XFS code and pinned libchdr
source. The [full source builder](../../scripts/build-xiribsd-iso.py)
uses the same CMake targets. Both builds take the CD record lists from
the repository. Generating new record lists from the original EFS images
reproduced both checked-in files exactly.

* Both SGI volume loaders, all 20 inventory hashes and the MD5 and SHA-512
  entries for all 15 sets passed readback. The 14 sets outside
  `kern-GENERIC32_IP2x.tgz` are byte-identical to revision 05. The
  kernels, module, EFS device nodes, xdm configuration, accelerated
  Newport driver and shared desktop runtime are unchanged.
* The kernel set carries the updated `xiriprep`, shared installer, donor
  reader and source bundle. It adds `xiri-cd-read`, `read-cds.sh`,
  `build-cd-filetypes.sh` and the two `.cds` files. Programs are installed
  as root and wheel with mode 0555, metadata with mode 0444.
* The audit checked 24,864 nonempty files in 18 archives against 2,240
  different file hashes in the CD and donor profiles. The only matches
  were XLogo-color, XSm and Xditview defaults in NetBSD's unchanged
  `xbase` set. There were no matches in the changed set.
* Both NetBSD MIPS readers rebuilt byte for byte from the source bundle
  on the ISO. Modifying the 6.5.30f CD profile stopped the build. Replaying
  revision 05 with the shared ISO writer reproduced all 20 inventory hashes.
  Extracting the tools from revisions 05 and 06 returned 19 and 24 files
  respectively. A fresh [revision 05 supplement](../../lab/irix-cds/README.md#use-a-revision-05-installation)
  built with the same sysroot matched all seven corresponding files in revision 06.

A second offline build used a clean export of the tracked Xiri inputs.
All 28 recipe hashes matched. Of 34 entries in the kernel set, 33
matched byte for byte. The remaining entry, `xiriprep-source.tgz`,
had different archive timestamps. All 229 members matched in content,
order, type, link target, numeric ownership and permissions. The ISO
checksum above identifies the tested file. Expect a different checksum
when rebuilding it.

The workstation test suite passed all 140 tests, including extraction
from older donor-only installers and rejection of incomplete CD tools.
The media audit and guest screenshots are in
`.work/builds/indy-rev06-20261217/` alongside a `SHA256` file.

## Fresh installations

Each test starts with a blank 6 GiB disk at SCSI ID 1, the native ISO at
ID 6, 256 MiB of RAM and 24-bit Newport. The R4400 and R5000 runs use
separate IRIS Indys. The accelerated emulator at `a114c46e` matches the
fork's `xiri` tree at `9ea5dc19`. The December 17 upstream check found
`dc8ec0d9` already covered by [IRIS PR 14](https://github.com/salvogendut/iris/pull/14).

### Original installation CDs

| Source | CPU | Discs | Verified files | Directories and links |
| --- | --- | ---: | ---: | ---: |
| 6.5.22f | R4400 | 4 | 1,488 | 179 |
| 6.5.30f | R5000 | 5 | 1,426 | 166 |

Both guests used the readers installed by sysinst. Before import, each
guest verified the two CD profiles, the absence of an IRIX tree, the
hostname `xiriindy`, the EFS drive and the accelerated Newport setting.
The tests deliberately changed a profile, used the wrong first disc,
cancelled at a prompt and tried a record with an incorrect digest.
The original session, account permissions and installation state survived.
The successful imports used one drive at ID 6 and compiled seven icon
tables with SGI's own compiler. The original SGI desktop table matched
the corresponding donor hash for each release.

The [CD test](../../lab/irix-cds/README.md#test-an-integrated-installer)
repeated setup, checked the saved `.xsession`, X resources and shutdown
permissions, then cold-booted with the drive detached. Both runs opened
Icon Catalog, Toolchest, winterm and xclock at 1280×1024. Qix moved in
Demo and idle modes, woke on Space and worked after another login.
The separate `native` account opened ctwm. Both Indys powered off cleanly.

The selections include audio on both releases and the Indy VINO and
recorder files on 6.5.22f. The [original CD comparison](2026-12-17-irix-original-cds.md#what-differed-from-installing-irix)
describes the differences between distribution records and an installed disk.
The CD profiles cover the exact editions listed in the guide. Other disc
editions, physical optical drives and individual applications need separate tests.
The [JRRA index and part numbers](../IRIX-RESOURCES.md#original-sgi-discs-and-demos)
are references for future tests. All of these CD tests used our existing
original EFS images.

### Creating an account from the CD prompt

A third clean installation used the R4400 and 6.5.22f discs. Start with
only the native login, then run these commands as root.

```sh
/usr/local/sbin/xiriprep --check --cds 6.5.22f --user xiritest
/usr/local/sbin/xiriprep --cds 6.5.22f --user xiritest
```

Previewing, declining creation and answering yes followed by `q` at
the first CD prompt all left the user, home and shared desktop absent.
On the next run we accepted, supplied all four discs and set the password
at NetBSD's prompt. The new user received `/usr/people/xiritest`, the
4Dwm session and `operator` membership. The user could execute
`/sbin/shutdown`.

After rebooting with the drive detached, we selected the same desktop
for an existing second account with `--cds 6.5.22f --user xiritest2`.
It did not gain shutdown permission.
A request for `--check --cds 6.5.30f --user native` failed before
changing the native user's session. The new `xiritest` user logged in
through xdm with the password set during import. Its 4Dwm desktop
passed the same screen saver, wake and login checks as the existing
accounts. The native user retained ctwm.

### Installed disk images

The two [project donors](../../lab/irix-donor/README.md) came from
original SGI media. Each standalone CHD was presented as a file on a
read-only data CD. The [independent SuperIRIX donor](2026-11-27-owner-donors.md)
came from a separate installed system. Its standalone CHD was a file
on a second big-endian FFS disk at SCSI ID 2.

| Donor | Detected profile | First login without donor | Native account |
| --- | --- | --- | --- |
| Indy R4400, 6.5.22f project CHD | `6.5.22f.plan` | 4Dwm, 1280×1024 | ctwm |
| R5000, 6.5.30f project CHD from O2 | `6.5.30f.plan` | 4Dwm, 1280×1024 | ctwm |
| Indy R4400, 6.5.22m independent CHD | `6.5.22m.plan` | 4Dwm, 1280×1024 | ctwm |

All three CHD tests passed Qix, logout, another 4Dwm login and clean
shutdown. The first pair of test controllers stopped after first login.
Both guests powered off through NetBSD. The checks were repeated from
blank disks. The 6.5.30f controller disconnected again after the successful
import, so the test resumed from that guest's serial console. It repeated
the donor import, checked the receipt and set a new password on the
temporary native test account before the graphical tests.

We compared the Icon Catalog Applications area with the original-CD
desktop for each release. The 6.5.22f CHD, raw and new-account runs
differed from the first CD run by the same 44 pixels at the mouse
pointer. The 6.5.30f CHD and raw comparisons were pixel-identical. Two existing
[optional gEdit icon warnings](2026-11-24-indy-fam-service.md) still appear
when compiling Xiri's application rules. They did not prevent login or
change the selected desktop.

### Raw disk images

We exported each project CHD as a whole raw disk with `chdman extracthd`
and checked the result against the
[6.5.22f](../../lab/irix-donor/6.5.22f.json) and
[6.5.30f](../../lab/irix-donor/6.5.30f.json) raw digests.
Each guest read `IRIX donor.img` from an FFS disk at SCSI ID 2. The
6.5.22f disk was 4 GiB and the 6.5.30f disk was 8 GiB. Both identified
the right release and completed two imports. Asking for the CD profile
of the same release for a different account failed before touching that
account.

Each raw import produced the same installation receipt as its release's
CHD. Both guests cold-booted without the donor disk, passed the 1280×1024
4Dwm, Qix, logout, second login and native ctwm checks and powered off
cleanly. The two raw tests bring the total to eight passing installations.

The automatic inode density for the 8 GiB file left insufficient room
on the workstation's FFS image. We set `density=1048576` in the
[test disk builder](../../lab/native-iso/check-desktop.py) and the
[manual recipe](../XIRIPREP.md#chd-or-raw-image-on-a-second-disk).
An interrupted 6.5.30f controller left sysinst at the distribution menu.
We closed that guest and started the test on a new blank disk.

### Reproduce a donor test

From the checkout, use a short output path and a serial-console PROM
file. This example tests the project 6.5.22f CHD.

```sh
python3 lab/native-iso/check-desktop.py \
    --iso .work/images/xiribsd-11.99.11-06-2026-12-17.iso \
    --release 6.5.22f --donor .work/donors/irix-6.5.22f-original-media/irix-donor.chd \
    --emulator .work/emulators/iris-xiri-a114c46e/accelerated \
    --serial-prom .work/indy-netbsd/nvram.bin --output .work/qa-22
```

For 6.5.30f use its own release, donor and output directory. For the raw
test, supply the exported whole disk to `--donor` and add
`--raw --makefs .work/netbsd-irix-build/tools/bin/nbmakefs`. The test
checks the matching raw digest. For the independent 6.5.22m CHD, add
`--makefs` with that same executable, and
`--donor-sha256 f0615ce71308026c1366c289be8de8a640a0ca83ca7b808139acb71f3482a659`.
