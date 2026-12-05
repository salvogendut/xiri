# File Manager and Dumpster

Xiri uses the original IRIX 6.5.22 File Manager (`fm`), desktop icons and
Toolchest menus. Files live in the authenticated NetBSD user's home. The
Dumpster is `$HOME/dumpster`, with a `.dumpster` marker; the desktop icon is
`$HOME/Desktop/dumpster -> ../dumpster`.

## Host configuration

The machine's own hostname must resolve to an IPv4 address from IRIX libc.
File Manager builds a local-host cache using `gethostname()` and
`gethostbyname()`. A failed lookup can make Rename and Make Copy report
that an existing local file does not exist.

For a newly installed, unnamed standalone Indy, run the following as root
before the first 4Dwm login. NetBSD reads `/etc/myname` at boot when
`hostname` in rc.conf is empty.

```sh
printf '%s\n' xiriindy > /etc/myname
hostname xiriindy
getent hosts xiriindy >/dev/null || echo '127.0.0.1 xiriindy' >> /etc/hosts
getent hosts "$(hostname)"
```

With a blank hostname, the window title starts with `:/usr/people/` and
discarding a real file can report that it does not exist. On the corrected
image the title starts with `xiriindy:/usr/people/`. Discard and recovery
preserved the movie's checksum and mode after a cold boot.
[Indy desktop retest](results/2026-12-05-indy-mic-dumpster.md)

For another NetBSD host, use its actual hostname and an appropriate local
IPv4 address. Check `hostname` and `getent hosts "$(hostname)"`. An imported
`/emul/irix/etc/hosts` can shadow the native file, so keep it consistent if
one exists. Xiri's general runtime installer does not replace the
administrator's network configuration. Log out and back in after correcting
it, since the vendor client caches its local host during startup.

## Original actions

- **Actions → Add New Directory** (`Ctrl+N`) creates `empty.dir`.
- Select an icon, then click its label to edit its name. Type the new name
  and press Return.
- **Selected → Make Copy** (`Ctrl+C`) creates `copy_of_<name>` in the same
  directory.
- Drag an icon with the middle mouse button between File Manager windows
  to move it. FFS-to-tmpfs moves are also qualified for small files and
directories, including relative symlinks and saved modification times.
- Drag onto the desktop Dumpster icon to discard a file. Double-click
  Dumpster to see its contents, then drag the file out to recover it.
- **Toolchest → Desktop → Empty Dumpster** invokes the original
  `/usr/lib/desktop/telldesktop 'empty dumpster'` helper. Emptying is permanent.

The resource import adds only that original helper at
`/emul/irix/usr/lib/desktop/telldesktop`. The existing native
`/usr/lib/desktop` link also makes it reachable by native shell commands.
Toolchest checks helper availability when it starts; restart the session
following an import.

The [resource ledger](../lab/irix-filemanager/resources.json) records its
source, hash, dependencies, destination and mode. To prepare it from the
read-only reference disk, run `python3 scripts/stage-irix-filemanager.py`.
Pass `--filemanager-resources .work/irix-filemanager-resources` to
`prepare-xiri-xdm-image.py`. No original user's files or Dumpster contents
are imported.

## Manual check

Log in through xdm as a normal IRIX desktop user. In winterm, create a new
test directory and a small file, then open that directory with `fm`. Use the
original actions above to create a folder, rename the file, make a copy,
move the copy to another directory, discard it and recover it. Discard the
copy again and use Empty Dumpster. Repeat with a folder containing a test
file to exercise recursive deletion. Keep the original file outside Dumpster.

Log out, repeat under another user, then reboot normally with
`shutdown -r now`. Check both users' surviving files, contents and ownership.
Each user's Dumpster should retain its hidden `.dumpster` marker and no
discarded test content. Do not empty a Dumpster containing files you intend
to keep.

The [November 13 result](results/2026-11-13-file-manager.md) records the
measured ABI, two-user GUI observations, their limits, screenshots and the
qualified manual CHD.

The [November 14 follow-up](results/2026-11-14-file-manager.md) qualifies
cross-filesystem moves, collision handling, permission failures and native
file-change notifications in a fresh image under both users.

## Cross-filesystem moves and errors

Move a disposable file between views on different local filesystems. The
tested fallback copies the data and metadata before removing the source.
When the destination already contains the same name, **Cancel** leaves both
files intact; **Overwrite** replaces the destination. Click the dialog's
buttons: Escape did not dismiss the collision dialog in our measured run.
A dialog is closed only when it is no longer mapped; an unchanged source
file alone does not establish cancellation. If destination
permissions prevent the move, dismiss the error, correct the permissions
and retry without restarting File Manager. A read-only destination also
leaves the source intact in the tested sequence.

Files created, renamed or deleted with native shell commands should update
the open directory view automatically through FAM. Renaming can place an
icon in a different slot; **Sort → by Name** gives a stable layout.

## Compatibility boundary

Filesystem statistics, deletion, directory removal, rename, symlinks and
timestamp changes use native
NetBSD filesystem ownership and permissions. They do not make one user's
home or Dumpster accessible to another user. IRIX's trailing-slash handling
is retained without following a final symlink during removal.

The bounded checks cover small local files and directories, including FFS
to tmpfs. Remote filesystems, full-disk failures, immutable flags, richer
metadata and concurrent pathname changes need separate qualification.
The [dialog follow-up](results/2026-11-14-desktop-controls.md) identifies the
earlier retained image as a still-mapped collision dialog. Mouse-button
cancellation and overwrite pass with mapping checks under both users.
The earlier screenshot alone did not establish a redraw fault.
The timestamp adapter rejects noncanonical nanoseconds and seconds equal
to -1 with EINVAL; IRIX accepts those values, while native vnode attributes
reserve them. Ordinary tested timestamps are preserved.

Original behavior references:
[IRIX file management guide](https://irix7.com/techpubs/007-1342-180.pdf) and
[`telldesktop`](https://techpubs.jurassic.nl/manpages_0530/cat1/telldesktop.html).
