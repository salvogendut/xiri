# Prepare 4Dwm from original IRIX installation CDs

[Indy installer revision 08](../../docs/results/2026-12-17-indy-installer-08.md)
includes the reader and both release profiles. Install XiriBSD, then run
`xiriprep` on the Indy with your original SGI media. You can skip the
separate IRIX installation, donor export and tools CD. The native ISO
contains no IRIX software.

Use a fresh disk or snapshot. Keep one release and one source per system.
If you have an installed image, including a SuperIRIX 6.5.22m donor,
[use the same program with `--source`](../../docs/XIRIPREP.md).

## Try it on an Indy

1. [Install XiriBSD](../../docs/INSTALL-INDY-PRISMATIC.md) using
   `xiribsd-11.99.11-08-2026-12-17.iso` on a blank disk at SCSI ID 1.
   Use 256 MiB of RAM and one CD-ROM drive at ID 6. Use an R4400 for
   6.5.22f or an R5000 for 6.5.30f.
2. Before booting the installed system, keep the CD drive configured.
   In Prismatic, select **F9 → Media → SCSI ID 6 → CD-ROM** and attach
   **IRIX 6.5 Foundation 1**. Enable **General → Tinker** to show
   **Extensions**. Optionally queue the remaining CDs in the order
   below with **Extensions → Storage → Add CD to changer…** on the
   same drive. Save these settings and boot from disk. Leave the CD
   unmounted. From the native ctwm desktop, a member of `wheel` can
   run `su -` in the terminal to get a root shell.

3. Select the release and login. Replace `6.5.22f`
   with `6.5.30f` for the other set. The first command checks the local
   profile, account and any existing receipt and lists the required CDs.
   The second checks the media as you insert each disc.

   ```sh
   /usr/local/sbin/xiriprep --check --cds 6.5.22f --user xiritest
   /usr/local/sbin/xiriprep --cds 6.5.22f --user xiritest
   ```

4. At the first prompt, press Return with **Foundation 1** still in
   the drive. For later discs, open **F9 → Extensions → Storage**. Set **Storage
   action target** to the CD drive at ID 6 and choose **Storage actions…
   → Insert CD**. Pick the requested disc, confirm **Apply now**, return
   to the guest and press Return. If you queued the discs, use **Next CD**
   to advance one disc at a time. **F9 → Media** changes the saved
   machine configuration and can restart the guest. Use the live tray
   action throughout the import.

   With the standalone IRIS monitor and a queued drive, enter
   `scsi eject 6` once per subsequent prompt in the host terminal.
   Confirm the next disc name there before pressing Return in the guest.

   Wait for the next prompt before changing discs. The reader
   mounts the EFS partition on `/dev/cd0h` read-only and unmounts it.
   Leave the last disc in place until the command finishes.

   | Order | IRIX 6.5.22f | IRIX 6.5.30f |
   | --- | --- | --- |
   | 1 | IRIX 6.5 Foundation 1 | IRIX 6.5 Foundation 1 |
   | 2 | IRIX 6.5.22 Applications November-2003 | IRIX 6.5 Applications August 2006 |
   | 3 | IRIX 6.5.22 Overlay 1 of 3 | IRIX 6.5.30 Installation Tools and Overlays (1 of 3) |
   | 4 | IRIX 6.5.22 Overlay 2 of 3 | IRIX 6.5.30 Overlays (2 of 3) |
   | 5 | Done | IRIX 6.5.30 Overlays (3 of 3) |

5. **Reboot after the first import.** As root run `shutdown -p now` and
   wait for power-off. Eject the last CD, boot from disk and log in through
   xdm. The selected user gets 4Dwm. Other users keep their normal
   sessions. Run the same command with another login
   to reuse the installed desktop without reading the discs again.

A missing user triggers the usual account creation prompt. Revision 08
adds new accounts and the selected `wheel` user to `operator` for shutdown
and raw disk access. Add `--no-shutdown` to skip this grant. Other existing
accounts need `--allow-shutdown` to opt in. Confirming a new account
also grants `wheel` for Software Manager and a root shell with the root
password. Add `--no-wheel` to skip that grant.
[Shutdown permissions](../../docs/XIRIPREP.md#allow-desktop-shutdown-for-an-existing-account)

After reboot, insert an application CD and open **Toolchest → System →
Software Manager**. A `wheel` member enters the root password once.
[Install xmahjongg and open the Freeware page](../../docs/XIRIPREP.md#install-software-from-4dwm)

A wrong disc prompts again. Type `q` at a disc prompt to cancel. A record
or digest failure stops the import. The shared installer stages all media
before publishing any IRIX files or changing the user's session. Retry
with the same release after correcting the input. If icon compilation
fails after publication, a retry can reuse the matching published files.
Restore the pre-installation snapshot to start over or switch sources.

For the SGI part numbers, see the [media and demo index](../../docs/IRIX-RESOURCES.md#original-sgi-discs-and-demos).
The tested editions are identified by their hashes.

## What the importer does

The [workstation planner](build_plan.py) starts from Xiri's desktop paths,
links, modes and known file hashes. It selects records from original
media by product, release, architecture and content. Both sets include
the audio selection and four SGI Iris font files on Overlay 1.
The guest generates and verifies the index used by
[SGI Clock](../../docs/XIRIPREP.md#verify-sgi-clock) before publishing
the shared desktop. Only 6.5.22f includes the Indy video and recorder
selections. The 6.5.30f test uses the R5000 selection. The supported sets
are pinned to the [6.5.22 media audit](../../docs/results/2026-11-14-irix-donor-audit.json)
and [6.5.30 media audit](../../docs/results/2026-11-14-irix-6.5.30-audit.json).

The guest checks a disc identification file in `dist` and verifies the
record path, length and SHA-256 for each requested file in its expected archive.
It decodes the single `compress` layer used by SGI archives, preserving
any compression inside the file. It creates links last from trusted
metadata. The native installer then calls SGI's
`fftr` to build the desktop and device icon tables and adds Xiri's local
rules. The desktop uses the same service, font and login setup as
`--source`.

Revision 08 imports [seven additional SGI files](../../docs/results/2026-12-17-indy-installer-08.md#installation-media).
It also checks 44 ranges
of installation metadata and archive data per release, using under 8 MiB
of temporary payload for the installer. SGI `inst` reads these files in a
private directory and initializes `/emul/irix/var/inst/hist` with eight
prerequisite subsystems. The [path list](../irix-installer/base-paths)
limits which files it installs. The guest verifies the result with
`versions`, registers the launcher, and removes the staging directory
after a successful import. Repeat runs preserve installed products.

On a prepared 6.5.22f or 6.5.30f donor desktop with the current tools,
`xiriprep --software-cds` reads just Foundation 1 and overlays 1 and 2
to perform this step. Other CD editions, CPU selections and physical
drives still need testing.

## Use a revision 05 installation

The [earlier test](../../docs/results/2026-12-17-irix-original-cds.md)
used revision 05 and the separate `xiriprep-indy-cd-tools-2026-12-17.iso`.
On a fresh revision 05 disk, attach that disc at ID 6 and run the following
as root before step 3. This updates `xiriprep` and the shared installer
and adds the native reader, scripts and metadata. Skip this step on
revisions 06 through 08.

```sh
mkdir -p /cdrom
mount -r -t cd9660 /dev/cd0a /cdrom
(cd / && tar -xzpf /cdrom/cd-tools.tgz)
umount /cdrom
```

## Verify the CD profiles

The installer build uses the checked-in profiles. To verify them against
your discs, run from the Xiri checkout with an Instigator build with
`extract --path` and `dump`. Put the original EFS images under `common/`,
`6.5.22/` and `6.5.30/` using the names in the table with the `.iso`
extension. The plan builder checks the full image digests, uses temporary
extraction directories and retains only instructions and checksums.

```sh
media="$HOME/Downloads/IRIX media"
plans=.work/irix-cd-plans
for version in 6.5.22f 6.5.30f; do
    python3 lab/irix-cds/build_plan.py --release "$version" --media "$media" \
        --instigator ../prismatic/target/release/instigator --output-dir "$plans" || break
    cmp "$plans/$version.cds" "packaging/xiriprep/plans/$version.cds" || break
done
```

## Rebuild the revision 05 supplement

To create a separate tools CD for an older system, use `genisoimage`,
the NetBSD mipseb cross compiler and matching sysroot. The default inputs
are the two checked-in profiles.

```sh
tools=.work/images/indy-cd-tools-rebuild.iso
python3 lab/irix-cds/build_tools.py \
    --cc .work/netbsd-irix-build/tools/bin/mipseb--netbsd-gcc \
    --sysroot .work/fam/sysroot --output "$tools"
```

To use a regenerated plan, supply `--plans "$plans"`. Use `--release` to
limit the supplement to a single set. Choose new output paths for rebuilds.
The builder checks each selected plan hash before packaging.
The tools disc contains only `cd-tools.tgz`.

## Test an integrated installer

Run this test once per release with a serial-console Indy PROM settings
file. Keep the output path short enough for the IRIS monitor socket.

```sh
python3 lab/irix-cds/check.py \
    --iso .work/images/xiribsd-11.99.11-08-2026-12-17.iso \
    --media "$HOME/Downloads/IRIX media" --release 6.5.22f \
    --emulator .work/emulators/iris-xiri-fcd23b91/accelerated \
    --serial-prom .work/indy-netbsd/nvram.bin --output .work/cds-22 --check-wheel
```

The test uses a new disposable 6 GiB disk. It checks the reboot instructions,
launches SGI Clock from DesktopTools and compares two window captures
three seconds apart. It saves the desktop and Clock screenshots with the
verification record. The `--check-wheel` option tests the revision 08
default without an explicit shutdown grant. With this flag, add
`--freeware-cd .work/irix-freeware/may2004-cd4.iso` to verify the creation
prompt, both group overrides and the default login. This login installs
xmahjongg through Toolchest and launches it from Icon Catalog. It then
cancels a shutdown from Toolchest and confirms the same action from
4Dwm's desktop menu. To test `--software-cds` as the existing `wheel`
user after a donor import, use another output
directory and add
`--donor .work/donors/irix-6.5.22f-original-media/irix-donor.chd` or
the corresponding 6.5.30f donor with its release.
Use the matching source revision when testing earlier installer images.
Add `--check-early-login` on revision 07 or later to exercise
the xdm warning before reboot. Use `--release 6.5.30f --output .work/cds-30`
for the separate R5000 run. For a revision 05 regression, use the earlier
ISO with a freshly rebuilt `--tools "$tools"` supplement. The supplement
keeps the existing xdm session script, so skip `--check-early-login` there.
