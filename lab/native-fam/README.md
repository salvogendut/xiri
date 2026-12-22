# Native NetBSD File Alteration Monitor

Icon Catalog and FileManager use SGI's FAM protocol. The development image
previously had no FAM service, and its original RPC client also lacked a working
`poll` syscall. This experiment builds the public FAM 2.7.0 source for native
NetBSD o32, with pinned NetBSD pkgsrc patches and local iterator, time-format and
optional imported-path corrections.

`source.json` pins the archive, pkgsrc revision, every patch/support file and
local patch hashes. Vendor IRIX binaries are unchanged. The public archive
contains the relevant GPL/LGPL license texts. Generated binaries and sysroots
remain under the selected `.work/native-fam*` build directory.

```sh
XIRI_FAM_BUILD_DIR="$PWD/.work/native-fam-multiuser" python3 scripts/build-native-fam.py
```

The builder verifies the NetBSD 11.0 base/comp sets, uses their headers and
libraries with the existing cross compiler, and records artifact hashes.
It runs an optimized host regression for the tree iterator and produces the
same regression as a native guest executable, `btree-native`. It also runs
15 namespace assertions on the host and builds `emul-path-native` for the
guest. The desktop probe executes both native regressions.

The unpatched daemon crashed in `BTree<Interest*, bool>::Node::find`, reached
from `Node::next` during the first polling pass. The old code calls `next`
through a null child and checks `this` inside the method. Modern optimization
removes that check. The local patch checks the child before calling it. A
regression iterates more than one tree node and removes each current key during
iteration. The unpatched optimized host test exits with SIGSEGV; the corrected
one passes. The patch also prints 64-bit `time_t` with the correct format.

The original client recognizes legacy RPC version 1 and uses TCP directly.
The service uses `famd -p 391002.1` with `local_only = true`. The native
credential patch looks up the **connecting socket's** owner with NetBSD's
`net.inet.tcp.ident` / `TCPCTL_IDENT`, reversing the accepted connection's
endpoints. A valid native UID supplies the account's primary/supplementary
groups; claimed UID/GID/group fields in requests are ignored. Lookup failure
or an unknown native account closes the connection. FAM v2's optional Unix
socket negotiation retains the established identity too.

This replaces the earlier mapping of every client to `xiritest`. The unused
legacy fallback is now `untrusted_user = nobody`; `insecure_compatibility`
remains off. Native xdm/PAM handles login; FAM does not handle passwords.
Credentials are resolved on connection, so reconnect clients after changing
account groups. Only loopback IPv4 and one graphical seat are in this cycle's
desktop scope. The kernel interface already exists; no kernel change is needed.

The separate build directory preserves the qualified single-user artifacts
at `.work/native-fam`; the builder refuses to reuse a source tree with a
different source manifest.

`multiuser-test.c` exercises two concurrent v1 clients, each watching its own
private directory and a supplementary-group directory while deliberately
claiming another UID and root groups. It checks Exists/Created/Deleted events
and verifies the other user's private markers remain invisible. The xdm
probe's `--multiuser` option also checks separate homes, desktop resources and
login switching through two original IRIX desktops and native ctwm. The
[multi-user qualification](../../docs/results/2026-11-05-multiuser.md) records
those passes and the selected manual image.

NetBSD rpcbind adds loopback to its bind list automatically. The original
explicit `-h 127.0.0.1` restriction caused duplicate bind warnings. The
[qualified native rpcbind fix](../native-rpcbind/README.md) removes those
duplicates while retaining loopback-only registration and traffic.
FAM readiness checks its portmapper registration, not an RPC NULL call: the
socket advertised there speaks FAM's own protocol.

Live service, namespace and file-change observations are recorded in the
[desktop repair result](../../docs/results/2026-11-02-desktop-services.md).
The maintained runtime gives FAM and rpcbind separate rc.d lifetimes; they
survive desktop logout. The imported
desktop tree needs a native `/usr/lib/desktop` alias before clients subscribe.

The service sets `XIRI_FAM_ROOT=/emul/irix`. Without this mapping, FAM
reports `/usr/freeware/bin/xmahjongg` as deleted even though the foreign
client sees its imported executable; Icon Catalog changes its correctly
classified type to `DanglingReference`. The optional mapper selects imported
files, resolves intermediate absolute/relative links within the import root,
keeps final file links observable, and falls back to native home files.
Request credentials apply before lookup. Physical watch names and logical
event names are distinct, so original clients receive their requested names.
Relative directory-entry events remain unchanged. Native internal interests
are unaffected.

Selection happens when a watch is created; adding a new shadowing import
while a native watch is already active does not rebind that watch. Tests cover
disabled mapping, already-prefixed paths, missing entries, links, native
fallback and import/native collisions. Live checks observe original client
`Exists`/`EndExist` events, native-home Created/Deleted events and rendered
Freeware artwork without a `/usr/freeware` alias or injected observer library.
See the [icon result](../../docs/results/2026-11-02-desktop-icons.md). The prior
qualified FAM build is retained at `.work/native-fam-pre-icons-20261102`.

## Keeping the pointer responsive during a scan

The IP30 desktop registered 126 watches with native FAM. With the polling
backend, the directory checks could occupy the emulated R10000 for tens
of milliseconds at once. The pointer paused even on an idle desktop.

The [polling patch](patches/poll-slices.patch) keeps the one-second timer
and the existing execution snapshot. After every four interests, the
daemon checks a 3.5 ms budget. If work remains past that budget it returns
to the event loop and resumes after 10 ms. Cancelling a pending watch
advances the iterator before removing the watch. An unusually slow
directory can still exceed the budget. A new tick resumes an unfinished
pass, so later watches can still run.

### Testing a running service

[The cancellation check](poll-check.c) uses a private directory in
`/var/tmp` and 48 independent subscriptions. It cancels alternate watches
and requires one create and delete event on each surviving request.
[The execution check](exec-events.c) uses two overlapping copies of the
same program. It checks which events a client receives as each process
starts and stops. Both tests run as an ordinary account with the service
already running and use the public libfam from the matching build.

On a host with a configured, built FAM tree in `$FAM`, set `$TOOLS` to
the o32 toolchain directory and `$SDK` to the matching sysroot.

```sh
for test in poll-check exec-events; do
    "$TOOLS/bin/mipseb--netbsd-gcc" --sysroot="$SDK" -I"$FAM/include" \
        -D_NETBSD_SOURCE -std=c99 -O2 -Wall -Wextra -Werror \
        -c "lab/native-fam/$test.c" -o "$test.o"
    "$TOOLS/bin/mipseb--netbsd-g++" --sysroot="$SDK" \
        "$test.o" "$FAM/lib/.libs/libfam.a" -o "$test"
done
```

Copy the two test programs to a disposable guest. Run them from a
writable directory as the desktop user.

```sh
./poll-check
d=$(mktemp -d /var/tmp/fam-exec.XXXXXX) || exit 1
cp /bin/sleep "$d/sleep" && ./exec-events "$d/sleep"
rm -f "$d/sleep"
rmdir "$d"
```

The two Octane runs with 6.5.22 and 6.5.30 passed the 48-watch test.
Both returned all ten events from the [IRIX reference](exec-events-reference.json)
when compared by phase and request. The late subscriber saw the initial
file listing before the execution event. IRIX sent the execution event
first. The exit and cancellation pairs also arrived in reverse request
order. Starting a second copy and stopping only one copy produced no
additional execution transitions on either system.

The installer uses the pinned [source manifest](source.json). Use a
fresh FAM build directory for this revision, keeping any previously
qualified build separate.
