# XiriBSD Indy installer, December 5, 2026

The revision 04 installer is `.work/images/xiribsd-11.99.11-04-2026-12-05.iso` (357,201,920 bytes). It installs NetBSD 11.99.11, Xorg, the Indy kernel, its matching IRIX compatibility module and the tools for preparing a desktop from the owner's installed IRIX disk. Both donor releases use this one ISO. Attach it at SCSI ID 6 when installing in Prismatic. [Indy installation guide](../INSTALL-INDY-PRISMATIC.md)

```sh
cd .work/images
sha256sum -c xiribsd-11.99.11-04-2026-12-05.iso.sha256
```

## Contents and provenance

The installer reuses the 13 NetBSD and Xorg distribution sets, stock recovery kernel, sysinst image and PROM loaders from revision 03. The kernel and module were built from NetBSD-xiri `84f1d80340195e2864532d7ea96e65cae2a9a5aa`. Xiri `8be4dee03f5bb94ad197e2fe74d454f0d46b57a3` supplies the importer, runtime and standalone Indy defaults. The `sources.composition` object in `/native-media.json` identifies the replacement inputs. The inherited source lock describes the base distribution. [Revision 03 provenance](2026-12-02-indy-installer.md)

| Item read back from the ISO | SHA-256 |
| --- | --- |
| Installer ISO | `9df23f80648fcd595c198844f13ca0515d409b6c3d87c4d4115dfd2582197fec` |
| Installed `/netbsd` | `fa1260c012285ae09f6a533dc585673956f1b0de3cff6734e6ea9cdaceee9ff3` |
| PROM-loadable `/netbsd.boot` | `7687265af57f584f04a6ea8d1f4b5448b16b45465e9b1eef7fa746153b3f145c` |
| `compat_irix_o32.kmod` | `552683cdcf8b80ba6e3aaee28a146ce9d7f306ee31934b30f6fbe97d71e78fdc` |
| `desktop-runtime.tgz` | `dcd2ffc439a4e4b9ca6c16b0be5f8dbbe3f252e496826455989ed1a2b97d0032` |
| `xiriprep-source.tgz` | `13109671f6a6c5545bbb6f626d71d3f654ec224a4f26ddb0dc745068cc36b983` |

The audit read every ISO file and compared its SHA-256 to the inventory. Only the installed kernel set, module set and their two checksum lists changed from revision 03. Both SGI volume-header loaders were read back independently. The audit unpacked the two changed sets and their nested archives, verified the locally built kernel and module, checked the runtime and importer sources, and compared the nine desktop and supplement plans with the project sources. No nonempty file matched any of the 2,020 distinct file digests in the donor plans.

The 6.5.22f recorder plan lists seven files, including SGI's QuickTime codec and movie rendering and audio libraries. The plan contains paths, permissions and checksums. The files are imported from the owner's Indy donor. The O2-derived 6.5.30f desktop uses its separate plan. [SGI recording and playback checks](2026-12-04-indy-recorder.md)

## Installed desktop results

Each emulated Indy installed from the same ISO on a new blank disk. Both booted as `xiriindy` before the donor import. Each installation rejected a deliberately altered donor plan and preserved the account’s original session settings. After restoring the plan, `xiriprep` imported the matching original-media donor, granted shutdown access to the selected `xiritest` user and successfully ran again. Both prepared systems resolved `xiriindy` to `127.0.0.1`.

| Donor and emulated Indy | Donor CHD SHA-256 | Desktop plan SHA-256 in the installed receipt |
| --- | --- | --- |
| 6.5.22f from an Indy, R4400 test guest | `b4fff76ffa0ca00c0a90da1c94a3eb41f5f6ba4cb13c0af258b4acca4ad95c41` | `5eb259e3059932c4710e4fabd24fd3a02d1a481c5a6d1a9942f72b6d8650a960` |
| 6.5.30f from an O2, R5000 Indy test guest | `339f74457dfbb06813681ab5db2ccfdd29d394e8a02dfcdcd6c6ac7c22a836db` | `1c85f4668fbbf5743fa5b98ea911e601a73645de848eeff88577a871acb38f1f` |

On both systems xdm opened a 1280×1024 4Dwm desktop for `xiritest` with Icon Catalog, Toolchest, xclock and a 24×80 winterm shell running as UID 1001. The Screen Saver ran from its control panel and on idle, woke with Space and kept its settings at the next login. A second account, `native`, logged into the standard NetBSD ctwm desktop. IRIS observed the guest’s soft power-off on each disk.

On the R4400, SGI Video Panel displayed `Video Panel (xiriindy)`. The original Video Library enumerated the emulated VINO input and the service ran under `_xirivideo` on its local socket. Native capture returned five 614,400-byte frames. All five contained the expected color bars and all four consecutive pairs had moving pixels in the brightness ramp. A cold boot with the IndyCam disconnected removed the camera icon and stopped the service while preserving a user-created desktop link. The O2-derived donor imported its audio clients and started 4Dwm with the Indy video service inactive.

Separate boots with emulated HAL2 attached on both systems verified `outputs.master=64,64` and `outputs.master.mute=off`. Both installed kernels, both boot images and both compatibility modules matched the media digests above. All files in the release-specific audio plans matched the donors, as did the seven recorder files and the video supplement on the 6.5.22f Indy.

On the fresh 6.5.22f installation, the desktop launcher opened the original SGI Media Player on a synthetic 320×240 QuickTime movie. Pressing **Play** showed all eight color bars and changed 24,960 pixels in the brightness ramp between consecutive frames. Both output channels carried the movie’s 660 Hz tone on this run. An earlier run of the same clip measured 718 Hz on both channels, consistent with the known 44.1/48 kHz playback clock issue. The signal was measured at the emulator output. These checks used synthetic video and audio. [Playback clock and 44.1 kHz setup](2026-12-04-indy-recorder.md#hal2-playback-clock)

In a separate graphical boot, Prismatic 0.1.6 with IRIS core `cc2e212b` booted the same ISO from SCSI ID 6 at the Indy PROM and reached the NetBSD sysinst welcome screen. This CD-only check used an empty disk slot. The two full installations above ran in standalone IRIS. [Prismatic sysinst screenshot](2026-12-05-prismatic-indy-sysinst.png)

The standalone accelerated IRIS executable had SHA-256 `88dc26471fae2392537b2864f60c6b8628603dc04db937b8062b2dd7e9f79611`. Its source revision `d4617493` has the same Git tree as the merged IRIS `xiri` revision `cc2e212b528d4a14172bb29d61391870dda78d69`.

## Repeat the blank-disk checks

Run from the Xiri checkout with the two original-media donors and the recorded IRIS build. Each run creates a separate 6 GiB disk at SCSI ID 1. It first boots sysinst from CD ID 6, then boots the installed disk with the owner's donor on a separate CD at ID 6. The test removes the donor before the desktop check. Use new output directory names on repeat runs.

```sh
iso=.work/images/xiribsd-11.99.11-04-2026-12-05.iso
emu=.work/emulators/iris-xiri-d4617493/accelerated
prom=.work/indy-netbsd/nvram.bin
python3 lab/native-iso/check-desktop.py --iso "$iso" --emulator "$emu" --serial-prom "$prom" \
  --release 6.5.22f --donor .work/donors/irix-6.5.22f-original-media/irix-donor.chd \
  --check-camera-icon --output .work/indy-rev04-check-22
python3 lab/native-iso/check-desktop.py --iso "$iso" --emulator "$emu" --serial-prom "$prom" \
  --release 6.5.30f --donor .work/donors/irix-6.5.30f-original-media/irix-donor.chd \
  --output .work/indy-rev04-check-30
```
