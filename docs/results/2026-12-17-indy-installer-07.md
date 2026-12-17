# Indy installer revision 07

Use this installer for a fresh Indy. After the first `xiriprep` import,
**reboot before signing in to 4Dwm**. SGI Clock now has its own indexed
fonts on the two reference releases. The native ISO carries the import
instructions and checksums. Owners supply the IRIX files.

[Install in Prismatic](../INSTALL-INDY-PRISMATIC.md) ·
[Change original CDs](../../lab/irix-cds/README.md#try-it-on-an-indy) ·
[Select the user](../XIRIPREP.md) ·
[Previous installer](2026-12-17-indy-installer.md)

| Build | Value |
| --- | --- |
| Local file in `.work/images/` | `xiribsd-11.99.11-07-2026-12-17.iso` |
| Size | 361,494,528 bytes |
| SHA-256 | `6789d7e84b98430516f8b28ebd2330f35f44dfc84ae56845cd68f9c7a286a748` |
| Xiri recipe | `2173a10cf16a3c6780f702fc584374c288dfb6c9` |
| NetBSD-xiri kernel and module | `060462d9d8ff211afb1facf8ff6e25fbb09ce850` |
| Local records | `.iso.sha256`, `.iso.sources.json` and `.iso.qualification.json` beside the ISO |
| Screenshots and media audit | `.work/builds/indy-rev07-20261217/` |

## First desktop login

Revision 06 could finish by recommending another login. A user who did
that immediately returned to xdm. The session log reported
`Start xiri_devices before logging in.` The initial import enables the
desktop services for the next boot. It cannot safely replace the active
PTY setup while the console or a terminal is in use.

Revision 07 gives the reboot instruction at the end of the first import
and when selecting a user again before that reboot. If the user tries xdm
too soon, a dialog explains the missing devices and returns to the greeter
on dismissal. A missing file monitor has its own message.

We repeated the R4400 installation from a blank disk using an ordinary
sysinst user with a home under `/home`. The four 6.5.22f discs were in a
single IRIS queue. After the first prompt we used `scsi eject 6` once for
each change. We checked the final guidance twice, signed in before reboot,
observed the dialog and dismissed it. After a clean shutdown and a boot
with the drive detached, the account opened 4Dwm at 1280×1024. The
session's working directory was the existing home. No second import was
needed. The small SGI Clock opened from DesktopTools and advanced.

## Why SGI Clock failed to open

The original `/usr/sbin/clock` can exit silently if the IRIX Font Manager
cannot find the Iris family. The 22 Scr fonts in the Xorg font path serve
a different purpose. A running `xclock` alone says nothing about SGI Clock.

On disposable revision 06 installs of both releases we double-clicked
**Icon Catalog → DesktopTools → clock** and tried the SGI executable
directly. Neither attempt produced a Clock window. We supplied just the
[four font resources](../../packaging/xiriprep/plans/iris.fonts) from the
corresponding Overlay 1 and ran NetBSD's `mkfontdir` on the three PCFs.
Both existing sessions then opened a ticking Clock from the same icon.
The R4400 test used a new boot with Overlay 1 already attached after one
live drive change failed. The complete revision 07 CD tests changed all
discs live.

The map `ps2xlfd_map` and compressed `misc/iris10.pcf.Z`,
`misc/iris12.pcf.Z` and `misc/iris13.pcf.Z` belong under
`/emul/irix/usr/lib/X11/fonts/`. Their hashes match on both Overlay 1
discs and both reference CHDs. The importer generates `misc/fonts.dir`
in private staging and checks SHA-256
`5aff3ddd1a3b26812f72b7ddd295c2319afc05a7a5238386494afc2c325bd334`
before publication. For custom donors this font product is optional.

Selecting another account on a revision 06 installation reuses the
existing desktop. Updating only the tools does not add fonts to that tree.

## Installation tests

All tests used separate blank 6 GiB disks at SCSI ID 1, 256 MiB RAM,
24-bit Newport and the installer at ID 6. The accelerated Linux IRIS
build at `a114c46e` matches the source tree of the fork's `xiri` branch
at `9ea5dc19`. These are emulation results.

| Original CD set | Indy CPU | Files per disc in prompt order | Files | Directories and links |
| --- | --- | --- | ---: | ---: |
| 6.5.22f | R4400 | 510, 445, 419, 118 | 1,492 | 179 |
| 6.5.30f | R5000 | 476, 393, 420, 109, 32 | 1,430 | 166 |

Both CD checks rejected altered metadata, a wrong disc and a bad record
digest. Cancellation left the desktop unpublished. Each import reproduced
the pinned SGI desktop icon table. Repeating account setup retained the
original preferences and backup, and the same release could be selected
again after reboot with the media detached.

| Installed donor | Guest storage | SGI Clock |
| --- | --- | --- |
| [Project 6.5.22f Indy](../../lab/irix-donor/6.5.22f.json), R4400 | CHD on ISO 9660 and a separate raw image on FFS | Both passed |
| [Project 6.5.30f from O2](../../lab/irix-donor/6.5.30f.json), R5000 | CHD on ISO 9660 and a separate raw image on FFS | Both passed |
| [Independent SuperIRIX 6.5.22m Indy](2026-11-27-owner-donors.md), R4400 | CHD on FFS | Outside the two tested font profiles |

We exported the two project CHDs with `chdman extracthd` and checked
the pinned raw image digests before attachment. The independent CHD
came from a separate installed system with SHA-256
`f0615ce71308026c1366c289be8de8a640a0ca83ca7b808139acb71f3482a659`.
Its detected profile was `6.5.22m.plan`. All five donor installations
reached 4Dwm at 1280×1024 with the donor detached. The independent
donor check covered desktop startup, logout and return to ctwm for
another user.

For each reference release, the Applications and DesktopTools panels
matched pixel for pixel across CD, CHD and raw imports. The comparison
covered the same 878×478 region starting at screen position (380, 450).
The clock face is outside that region.

The [graphical check](../../lab/native-iso/check-desktop.py) double-clicks
the Clock icon, finds the 100×100 window with class `Clock` and compares
two equal-sized X window dumps three seconds apart. This avoids counting
the two 1×1 helper windows. Both CD runs and the donor tests exercised
Qix Demo, idle activation, wake, logout, another login, ctwm for the
native account and clean power-off. The existing optional gEdit icon
warnings remain. These tests cover the selected desktop and SGI Clock.
Other applications require individual checks.

## Build checks

The [offline recipe](../XIRI-INSTALLATION.md#build-the-native-indy-iso)
uses the verified revision 05 native release. Both CD plans regenerated
byte for byte from the original media. The reference installer still
uses the accelerated Newport setting. The new login and filetype scripts
are the only changes among the 71 desktop runtime entries.

* Both PROM boot files and all 20 inventory hashes passed readback.
  The kernel, module, Xorg, Mesa and both MIPS readers match revision 06.
* We scanned 24,866 nonempty files in 18 archives against 2,244 distinct
  resource digests. The only matches were the same three X11 defaults
  in unchanged NetBSD `xbase` as before. No imported payload matched in
  the changed set.
* Both readers rebuilt byte for byte from the ISO source archive. A
  modified 6.5.30f CD profile stopped the build. With the matching
  sysroot all eight files of the rebuilt revision 05 supplement matched
  the integrated tools. Extracting the updater from revisions 05, 06
  and 07 yielded 19, 24 and 25 files respectively.
* A clean source export reproduced all 31 recipe hashes and 34 of 35
  kernel set members byte for byte. All 230 members of the remaining
  source archive matched in data and order. The archive timestamps and
  the source copy of `iris.fonts` differed in metadata. Its source mode
  was 0600 in this build and 0644 on replay. The actual installer plan
  is 0444 in both builds. Use the checksum above for the tested ISO.
* All 143 host tests passed. A separate receipt check covered both source
  types for current and previous CD profiles on each release.

## Repeat the checks

Use the [original CD procedure](../../lab/irix-cds/README.md#test-an-integrated-installer).
For a matching installed donor, run the following from the Xiri checkout.

```sh
python3 lab/native-iso/check-desktop.py \
    --iso .work/images/xiribsd-11.99.11-07-2026-12-17.iso \
    --release 6.5.22f --donor .work/donors/irix-6.5.22f-original-media/irix-donor.chd \
    --emulator .work/emulators/iris-xiri-a114c46e/accelerated \
    --serial-prom .work/indy-netbsd/nvram.bin --output .work/qa-07-22 \
    --check-early-login --check-clock
```

For 6.5.30f change both release strings and use a separate output
directory. To test a raw disk, substitute the matching exported image
and add `--raw --makefs .work/netbsd-irix-build/tools/bin/nbmakefs`.
