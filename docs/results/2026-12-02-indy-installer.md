# XiriBSD Indy installer, December 2, 2026

Revision 03 installs NetBSD 11.99.11, Xorg, the Indy kernel, the matching IRIX compatibility module, and the native tools for configuring a donor-backed desktop. The same ISO serves both supported IRIX releases. Each user supplies a separately installed donor to `xiriprep` after sysinst. [Indy installation guide](../INSTALL-INDY-PRISMATIC.md)

## Media composition

The base media was the qualified revision 02 ISO, SHA-256 `662c110ab5ececd24687c77282041c724e67f63cb13ba0b6774481d611137112`. Revision 03 reuses its thirteen NetBSD and Xorg distribution sets, stock rescue kernel, sysinst image and PROM loaders. The installer records its build inputs and member hashes in `/native-media.json`. The two SGI volume-header loaders are also read back with `nbsgivol`. [Revision 02 provenance](2026-11-29-indy-installer.md)

The IRIX 6.5.22f video manifest installed on the native system identifies the SGI server, its VINO device library, configuration and desktop tools by path and digest. These SGI files come from the donor at preparation time. The ISO carries Xiri's rc.d script, its locally built SGI ABI library and their sources. The service uses the owner's SGI daemon from the donor. The 6.5.30f reference donor came from an O2 and follows its separate preparation plan.

The frozen inputs were Xiri `37b800233c0f4ac0fdc055448c53378992bef746`, NetBSD-xiri `ddc216c453e5296e4fa57b362e55525da0a27860`, and the IRIS test emulator `b5fff1983faf53d69123edef00d38065d92f8c4a`. The current runtime's microphone-recorder source and linker script matched the previous release byte for byte, so this media retained its qualified recorder binary. The new `videod-local.so` was built with the runtime Makefile and compared to the version used in the guest service tests.

| Verified item | SHA-256 |
| --- | --- |
| Installer ISO (357,158,912 bytes) | `4a72edd70be11c2934b0d701d282bf57adbc247d0240a4b025a4c611350508cf` |
| Installed `/netbsd` | `ca53abc8dd0600aad798b77cf7471c0ee69b21aec6b396c9c9a6b598857bf16d` |
| Installed `/netbsd.boot` | `15fe9297032567bee05c8b187b6f1a0e0ccdba3c7b9fe13c54d9afa8c271f8ee` |
| `compat_irix_o32.kmod` | `c63f6bb6e6911db5264ff2bdbd5019833c9476632bfaf6febdb65b044803b9cc` |
| `desktop-runtime.tgz` | `a338aa3cf10c38a25d6080ee58d19eb4f56a8978f33d52bc9fbd88d794c60474` |
| `xiriprep-source.tgz` | `c7f06497d60ebb706924895547971ba95c58e8e24a5f2f3d8fbf8813f501158c` |
| `videod-local.so` | `2a102d730fb8c596f4640988cc010172b0b0901deb3863f053fbd9c50e1f66d9` |

The first candidate exposed a startup dependency on a clean disk. During the first prepared login, the compatibility device service ran before the emulation device directory existed. The corrected service creates that directory before creating the VINO control device. The shipped bytes were tested on a new blank disk for each release.

The on-disc audit compared the set and loader digests against revision 02. Only the installed kernel set, module set and their two checksum lists changed. It unpacked the native tool archives, compared every installed runtime script or source to the project tree and verified the locally built library. The source archive retained the prior libchdr and XFS source trees. [ISO assembler](../../scripts/xiri_lab/native_iso.py) · [Workstation builder](../XIRI-INSTALLATION.md#build-the-native-indy-iso)

## Installed desktop results

Both original-media donors passed profile identification, a deliberate import failure with rollback, and a successful import and rerun as root. On each newly installed disk, `xiritest` logged into xdm and started a 1280×1024 4Dwm desktop with Toolchest, Icon Catalog, winterm and xclock. The winterm shell acquired a 24×80 controlling terminal as UID 1001. The screen saver animated on demand and following idle time, woke with Space, and retained its settings across logout and login. The separate `native` account opened NetBSD ctwm. Both disks powered off cleanly.

| Original-media donor | Indy CPU | Donor CHD SHA-256 |
| --- | --- | --- |
| IRIX 6.5.22f, Indy | R4400 | `b4fff76ffa0ca00c0a90da1c94a3eb41f5f6ba4cb13c0af258b4acca4ad95c41` |
| IRIX 6.5.30f, O2 | R5000 | `339f74457dfbb06813681ab5db2ccfdd29d394e8a02dfcdcd6c6ac7c22a836db` |

On the first prepared 6.5.22f login with the digital camera attached, the desktop installed the IndyCam icon. SGI's `vlinfo` enumerated `vino 0` and its digital input as `xiritest`. The unmodified SGI Video Panel mapped its `Vcp` window. The SGI daemon ran as `nobody`, listened on the local socket `/tmp/.vs-unix/vs0`, and left TCP port 8000 closed on IPv4 and IPv6. [Video Panel screenshot](2026-12-02-xiribsd-video-panel.png)

The same login wrote and read back gain values 86, 87 and 255, then restored the original gain, auto-gain and auto-white-balance settings. Capture through `/dev/video0` yielded five 614,400-byte frames, including one after reopening the device. All five contained 320 rows matching the expected colour bars. Consecutive pairs contained 92,708, 92,708, 92,708 and 93,324 changed brightness-ramp pixels. A cold boot with the camera disconnected removed the managed icon and preserved an unrelated hand-made desktop link.

## Manual desktop images

The desktop bundles have separate writable overlays. Each launcher uses the accelerated emulator tested with the installer. From the Xiri checkout, run one of these commands.

```sh
.work/images/xiribsd-indy-6.5.22f-rev03-20261202/run-iris.sh
.work/images/xiribsd-indy-6.5.30f-rev03-20261202/run-iris.sh
```

The 6.5.22f launcher selects the VINO NTSC test pattern for the IndyCam. Log in at xdm as `xiritest` with password `xiritest`. The native NetBSD account is listed in the bundle's private `local-logins.txt`. Verify a halted bundle's base disk and its initial PROM settings before first use with `sha256sum -c SHA256` in the bundle directory. The emulator saves subsequent guest writes in the bundle and can update the PROM settings.

| Prepared desktop CHD | Bytes | SHA-256 |
| --- | ---: | --- |
| 6.5.22f | 497,336,414 | `d63ffd402900a965104ed0da16851c81b1fc69f6512304569ff214821bb7c2b4` |
| 6.5.30f | 492,489,443 | `dd2b7c3230d8409c834f1ec3d79590b3806afb10a4d770aabd0ee1e788f9343a` |

For each packaged CHD, `chdman verify` checked the overall and raw SHA-1, and its reported data SHA-1 matched the independently hashed raw sysinst disk. Each bundle records the blank-install checks in `qualification.json` and the separate CHD boot in `chd-boot.json`. These boots used disposable copies of the PROM settings and private disk overlays.

Cold-booting the 6.5.22f CHD with its manual camera configuration restored the icon after the preceding disconnected session, started the local service and opened SGI Video Panel. The `chd-video-panel.png` screenshot in the bundle records this boot. On the next cold boot with the camera disconnected, the managed icon disappeared, the unrelated desktop link survived and both the daemon and local socket were absent. The vendor executable remained installed. The 6.5.30f CHD booted to 4Dwm with its O2 donor profile. Its guest had no Indy `videod` executable, running service, pidfile or socket. All three CHD sessions powered down cleanly.

## Repeat the blank-disk checks

Run these commands from the Xiri checkout with the two recorded original-media donors and the combined IRIS build available. Each check starts with a new 6 GiB sparse disk at SCSI ID 1, installs from CD ID 6 and prepares the desktop inside the installed guest. Use a fresh output directory for each run. The two releases use separate user homes on separate disks.

```sh
iso=.work/images/xiribsd-11.99.11-03-2026-12-02.iso
emu=.work/emulators/iris-xiri-b5fff198/accelerated
prom=.work/indy-netbsd/nvram.bin
(cd .work/images && sha256sum -c xiribsd-11.99.11-03-2026-12-02.iso.sha256)
python3 lab/native-iso/check-desktop.py --iso "$iso" --emulator "$emu" --serial-prom "$prom" \
  --release 6.5.22f --donor .work/donors/irix-6.5.22f-original-media/irix-donor.chd \
  --check-camera-icon --output .work/indy-rev03-check-22
python3 lab/native-iso/check-desktop.py --iso "$iso" --emulator "$emu" --serial-prom "$prom" \
  --release 6.5.30f --donor .work/donors/irix-6.5.30f-original-media/irix-donor.chd \
  --output .work/indy-rev03-check-30
```
