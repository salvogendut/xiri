# Prepare 4Dwm from original IRIX installation CDs

This experiment builds a working IRIX desktop directly on an installed
XiriBSD Indy. You need your original SGI media and a small Xiri tools CD.
You can skip installing IRIX and creating a donor disk. The native XiriBSD
installer and tools CD contain no IRIX software.

[Indy test results and checksums](../../docs/results/2026-12-17-irix-original-cds.md)

Use a fresh disk or snapshot. The tools CD replaces the guest's `xiriprep`
and shared installer and adds a native reader, scripts and two sets of
checksums. Keep one release and one source per system. For an existing
donor installation or SuperIRIX 6.5.22m, use the
[installed-image instructions](../../docs/XIRIPREP.md).

## Try it on an Indy

The local test installer and tools disc are in `.work/images/`. Prepare
them before starting. Keep the original IRIX CD images on the host.

1. [Install XiriBSD](../../docs/INSTALL-INDY-PRISMATIC.md) to a blank
   disk at SCSI ID 1. Use [revision 05](https://github.com/salvogendut/xiri/pull/28)
   (`xiribsd-11.99.11-05-2026-12-16.iso`), 256 MiB of RAM and one
   CD-ROM drive at ID 6. Use an R4400 for 6.5.22f or an R5000 for 6.5.30f.
2. Before booting the installed system, keep the CD drive configured.
   In Prismatic, select **F9 → Media → SCSI ID 6 → CD-ROM** and attach
   `xiriprep-indy-cd-tools-2026-12-17.iso`. Enable **General → Tinker**
   to show **Extensions**. Optionally queue the IRIX CDs in the order
   below with **Extensions → Storage → Add CD to changer…** on the
   same drive. Save these settings and boot from disk.
   Run the following commands as root on XiriBSD. From the native ctwm
   desktop, a member of `wheel` can use `su -` in the terminal.

   ```sh
   mkdir -p /cdrom
   mount -r -t cd9660 /dev/cd0a /cdrom
   (cd / && tar -xzpf /cdrom/cd-tools.tgz)
   umount /cdrom
   ```

3. Select the release and login. Replace `6.5.22f`
   with `6.5.30f` for the other set. The first command checks the local
   profile, account and any existing receipt and lists the required CDs.
   The second checks the media as you insert each disc.

   ```sh
   /usr/local/sbin/xiriprep --check --cds 6.5.22f --user xiritest
   /usr/local/sbin/xiriprep --cds 6.5.22f --user xiritest
   ```

4. At each prompt, open **F9 → Extensions → Storage**. Set **Storage
   action target** to the CD drive at ID 6 and choose **Storage actions…
   → Insert CD**. Pick the requested disc, confirm **Apply now**, return
   to the guest and press Return. If you queued the discs, use **Next CD**
   at each prompt. **F9 → Media** changes the saved
   machine configuration and can restart the guest. Use the live tray
   action throughout the import.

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

5. After the desktop selection message, shut down XiriBSD with `poweroff`.
   Disconnect the tools CD in the saved configuration, boot from disk
   and log in through xdm. The selected user gets 4Dwm. Other users
   keep their normal sessions. Run the same command with another login
   to reuse the installed desktop without reading the discs again.

A missing user triggers the usual account creation prompt. New accounts
join `operator`, which grants shutdown and raw device access. Existing
accounts retain their groups unless you specify `--allow-shutdown`.

A wrong disc prompts again. Type `q` at a disc prompt to cancel. A record
or digest failure stops the import. The shared installer stages all media
before publishing any IRIX files or changing the user's session. Retry
with the same release after correcting the input. If icon compilation
fails after publication, a retry can reuse the matching published files.
Restore the pre-test snapshot to undo the experiment or switch sources.

## What the importer does

The [workstation planner](build_plan.py) starts from Xiri's desktop paths,
links, modes and known file hashes. It selects records from original
media by product, release, architecture and content. Both sets include
the audio selection. Only 6.5.22f includes the Indy video and recorder
selections. The 6.5.30f test uses the R5000 selection. The supported sets
are pinned to the [6.5.22 media audit](../../docs/results/2026-11-14-irix-donor-audit.json)
and [6.5.30 media audit](../../docs/results/2026-11-14-irix-6.5.30-audit.json).

The guest checks a disc identification file in `dist` and verifies the
record path, length and SHA-256 for each requested file in its expected archive.
It decodes the single `compress` layer used by SGI archives, preserving
any compression inside the file. It creates links last from trusted
metadata. No package scripts run. The native installer then calls SGI's
`fftr` to build the desktop and device icon tables and adds Xiri's local
rules. The desktop uses the same service, font and login setup as
`--source`.

This is a fixed selection for the desktop. It does not create an IRIX
system disk, maintain an SGI `inst` database, or install arbitrary
subsystems. Other CD editions, CPU selections and physical drives still
need testing.

## Reproduce the tools CD

Run from the Xiri checkout with a NetBSD mipseb cross compiler and
matching sysroot, `genisoimage` and an Instigator build with
`extract --path` and `dump`. Put the original EFS images under `common/`,
`6.5.22/` and `6.5.30/` using the names in the table with the `.iso`
extension. The plan builder checks the full image digests, uses temporary
extraction directories and retains only instructions and checksums.

```sh
media="$HOME/Downloads/IRIX media"
tools=.work/images/xiriprep-indy-cd-tools-2026-12-17.iso
plans=.work/irix-cd-plans
mkdir -p .work/images
for version in 6.5.22f 6.5.30f; do
    python3 lab/irix-cds/build_plan.py --release "$version" --media "$media" \
        --instigator ../prismatic/target/release/instigator --output-dir "$plans" || break
done
python3 lab/irix-cds/build_tools.py \
    --cc .work/netbsd-irix-build/tools/bin/mipseb--netbsd-gcc \
    --sysroot .work/fam/sysroot --plans "$plans" --output "$tools"
```

For a single set, generate only the matching plan and pass the same
`--release` to `build_tools.py`. Choose new output paths for rebuilds.
The builder checks each selected plan hash before packaging.
The tools disc contains only `cd-tools.tgz`. Use the
following test once per release with a serial-console Indy PROM settings
file. Keep the output path short enough for the IRIS monitor socket.

```sh
python3 lab/irix-cds/check.py \
    --iso .work/images/xiribsd-11.99.11-05-2026-12-16.iso \
    --tools "$tools" --media "$media" --release 6.5.22f \
    --emulator .work/emulators/iris-xiri-a114c46e/accelerated \
    --serial-prom .work/indy-netbsd/nvram.bin --output .work/cds-22
```

The test uses a new disposable 6 GiB disk. It keeps a desktop PNG and
the verification record. Use `--release 6.5.30f --output .work/cds-30`
for the separate R5000 run.
