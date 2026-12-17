# Original IRIX CDs on an emulated XiriBSD Indy

On December 17, 2026, two fresh XiriBSD systems reached 4Dwm from
original IRIX installation CDs. Neither installation used a donor disk.
These initial tests used [revision 05 and a supplemental tools CD](../../lab/irix-cds/README.md#use-a-revision-05-installation).
For new installations [revision 06](2026-12-17-indy-installer.md) includes
both source options directly.

| Test | 6.5.22f | 6.5.30f |
| --- | ---: | ---: |
| IRIS Indy with 256 MiB RAM and Newport | R4400 | R5000 |
| Foundation 1 files | 510 | 476 |
| Applications files | 445 | 393 |
| Overlay 1 files | 415 | 416 |
| Overlay 2 files | 118 | 109 |
| Overlay 3 files | Not needed | 32 |
| Files read from original CDs | 1,488 | 1,426 |
| Total uncompressed bytes | 171,275,709 | 159,091,571 |
| Directory and symbolic link entries | 74 and 105 | 72 and 94 |
| Additional tables compiled on the Indy | 7 | 7 |

Each test ran sysinst on a blank 6 GiB disk at ID 1. The native
installer, tools and original media all used the same CD-ROM at ID 6.
The tests rejected a modified profile, a wrong first disc and an
incorrect file digest. Cancelling left no mounted CD, IRIX tree,
installation receipt or account changes. A second successful invocation
preserved the user's X resources, the backup of the previous session
and the requested group membership.

On another 6.5.22f copy, declining account creation and cancelling the
first media prompt both left the login absent. Accepting both prompts
created `xiritest` with its home under `/usr/people` and enabled
shutdown via `operator`. After reboot, the CD installation rejected an
attempt to select the same release from a donor. A second existing
user selected 4Dwm without reading the discs or gaining shutdown access.

After removing the drive, both systems started xdm. The selected user
opened Icon Catalog, Toolchest, winterm and xclock at 1280×1024.
The screen saver moved in demo and idle modes, woke on Space and worked
again after logout and a second login. The separate `native` user still
started ctwm. Both systems powered off through NetBSD.

The [Newport captures](../NEWPORT.md) include two overscan columns, so
the PNGs are 1282×1024. The Applications page matched the separately
installed donor desktop pixel for pixel on each release. The entire
6.5.22f capture matched.
The 6.5.30f captures differed by 230 pixels along winterm's left edge.
Individual application behavior still needs separate testing.

## What differed from installing IRIX

* The workstation indexes original `dist` archives. Existing Xiri paths,
  permissions and hashes select the desktop. No raw image, CHD, or copy
  of an installed IRIX tree is needed to generate or use the CD plans.
* The same filename can denote several architectures or products. For
  instance, 6.5.30f needs the Applications `sysadmdesktop` build of
  `libsaauth.so`. Taking the last overlay would pick a different library.
  The selected audio converters use MIPS III on the R4400 and MIPS IV
  on the R5000.
* Each set had 167 selected files whose bytes differed from the installed
  reference. Comparing the ELF `.text` sections gave 165 matches on
  6.5.22f and 166 on 6.5.30f, with no code mismatches. Installed library
  metadata can change during IRIX installation. In both sets
  `libmovie.so` has no `.text` section and differed only in `.dynamic`
  and `.liblist`. This comparison used separate reference copies after
  selecting the CD files.
* The remaining 6.5.22f difference is the IFL image-format database.
  The disc lists the 20 bundled formats including SGI images. The
  installed database also registers Cosmo Player's GZIP handler. That
  optional handler is outside the desktop selection.
* SGI packages include generic icon tables. Copying these alone left
  application icons looking like generic files. The guest compiles
  `local`, `install`, `system` and `default` rules in that order, combines
  them, and compiles the device and port rules. The Xinet rules need
  artwork from the Applications disc and a relative include in a scratch
  copy. All seven files matched the corresponding installed IRIX hashes.
  The four sets of generated Makefiles and file lists are unnecessary
  for this direct compilation.
* The existing Xiri rules warn about two missing optional gEdit icons on
  both installation paths. The final desktop tables including Xiri rules
  matched between the CD and donor runs.

## Existing image imports

The same tools CD also passed `--source` on clean copies of the native
installation. Each [original-media reference CHD](../../lab/irix-donor/README.md)
was presented as a file on a separate ISO. Both 6.5.22f and 6.5.30f
passed identification, rejection of a damaged plan, first import,
repeat setup, cold 4Dwm login, screen saver checks and native ctwm
login. Both refused to switch to a CD profile of the same release.

The [independent SuperIRIX Indy](2026-11-27-owner-donors.md) was a
separate control on an R4400. Its 5.3 GiB CHD was supplied as a file
on a second FFS disk, mounted read-only. The tool identified 6.5.22m
and selected `6.5.22m.plan`. The same desktop checks passed after
detaching that disk. This release remains an installed-image profile.

## Reproduction details

Rebuilding each profile independently produced the same hashes. The
single-release and combined tools CDs contained identical reader and
script bytes. Only the combined disc was used for the guest tests.
The builder rejects changed profiles and an existing output file.
The reader cross-compiled with warnings treated as errors, and all
133 host tests passed.

| Input or result | SHA-256 |
| --- | --- |
| `xiribsd-11.99.11-05-2026-12-16.iso` | `40770586d8f78f65d2214f486b14cc6796c63a27d361f3ace881b92883057253` |
| `xiriprep-indy-cd-tools-2026-12-17.iso` | `d9f08fbfad72eed8c87817711a652cf5a0de293785b94c2ce616e8648bcfffc3` |
| Instigator helper | `7dc546c0bdcac813ba18c704625e9c0bc490f81d005519cdd9db2a8b1dfc8334` |
| IRIS accelerated executable | `edcd3f53c124d0c2821c9c03ad267f5453650984717b35835917020952fead77` |
| `6.5.22f.cds` | `544340ccb2100220e54143c762e17ded3b30821aa1bef3ee26060cc6eebbb3d7` |
| `6.5.30f.cds` | `3601e0b1c4f770b6af4cbacd0f5de2354595e9e051032522988d5fcda3d08736` |

The December 16 and 17 checks found IRIS upstream at `dc8ec0d9`.
[IRIS PR 14](https://github.com/salvogendut/iris/pull/14) already
contains that revision at `8c70c17a`. No further integration was needed.
The Indy tests used the qualified accelerated build from `a114c46e`,
whose source tree matches the fork's `xiri` at `9ea5dc19`.
[Fork validation](../FORKS.md#iris-upstream-updates)
