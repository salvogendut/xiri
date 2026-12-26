# Native services and desktop sessions

This is the maintained NetBSD userspace integration for the imported IRIX
6.5.22 and 6.5.30 desktops. Historical `lab/` launchers remain for reproducing their
original images. Installing this runtime does not import applications or
change the kernel or selected CHD. Native xdm configuration is opt-in.
The [native package](../docs/NATIVE-PACKAGE.md) cross-builds this runtime with
explicit X11 sysroot flags and assembles its pinned prerequisites. The two
6.5.22/6.5.30 release lines retain separate vendor qualification.
When the release’s optional SoundScheme assets are installed, the desktop
session starts `desktop-sound` under the logged-in account. It receives
named effects on the user's X display, applies the SGI scheme level and
mute settings, and writes PCM to NetBSD audio. The native mixer controls
the workstation volume. [Indy sound installation](../lab/indy-desktop-sound/README.md).

The [desktop removal guide](../docs/NATIVE-PACKAGE.md#remove-the-desktop-and-return-to-native-netbsd)
describes how service ownership, existing xdm policy and user session
selectors are handled when returning to native NetBSD.

## Ownership

| Entry point | Owner and lifetime |
| --- | --- |
| Native `rpcbind` rc.d service | System portmapper; survives desktop logout |
| `xiri_devices` rc.d service | Refreshes IRIX account tables and prepares PTYs, audio and optical aliases, and the IRIX semaphore device before LOGIN |
| `xiri_famd` rc.d service | Owns one native FAM v1 daemon and its PID file; survives logout |
| `xiri_cdrom` rc.d service | Mounts ISO 9660 data CDs read-only at `/CDROM` and publishes the tray state for each desktop |
| `xiri_videod` rc.d service | Runs SGI's local Video Library server for IndyCam (6.5.22f) or Octane Personal Video (6.5.30f IP30) |
| Native `xdm` rc.d service (opt-in) | Starts Xorg, authenticates the native account, supplies X authority and resets the display after logout |
| `xiri-session` | Runs clients as the current native user on an existing authenticated X display; leaves X and system services running |
| `xiri-desktop` | Root convenience wrapper: ensures services are available, starts an authenticated X server, uses `su -l` for the configured user, and stops its own X server after logout |
| `xiri-launch`, `xiri-logout` | Native menu helpers; launched applications belong to the session's descendant tree; logout requests cleanup through its private directory |
| `drop-bridge` | Native per-user X client; translates local SGI file drops for XDND receivers and exits with the supervised desktop |

`session-guard` uses NetBSD `EVFILT_PROC`/`NOTE_TRACK`, registered before the
first fork, to follow descendants across fork, setsid and double-fork. It
sends TERM, then KILL after a one-second grace period, and waits up to six
seconds for exit events. It waits for fork initialization before recording process start times,
drains intervening exit events, and checks identity again before signaling.
Dying processes are retired by exit events rather than invalid start-time
comparisons.
At the cleanup deadline it drains queued exits and checks the leader's wait
status once more before declaring failure. This catches an exit that arrived
while signaling or scheduling consumed the remaining grace period; it adds
no sleep, signal retry or extension of the deadline. If cleanup is still
incomplete, stderr records the remaining identities, native process states
and queue count for diagnosis. The guest-only
[deadline fixtures](../lab/irix-process-tracking/README.md#cleanup-deadline-experiment)
exercise delayed TERM/KILL, logout, signal and leader-exit cleanup, plus a
genuinely live child that must continue to fail.
It does not scan or kill an entire UID. Failed tracking or incomplete cleanup
returns an error; there is no UID-wide fallback. The guard's log records its
owned PIDs and final cleanup result. A client launcher that exits also ends
its remaining descendants, including on failed startup.

The original Utilities panel's `desktopenv` file is loaded as the authenticated
user at login. See the [document guide](../docs/IRIX-DOCUMENTS.md) for saved
editor/viewer choices and the additive native application file-type rule. A
live runtime install updates that rule when the imported `fftr` compiler is
available; staged installs require a later `xiri-update-filetypes` invocation.
The same updater adds the gedit Drop correction from `applications.ftr`.
`xiri_drop_bridge=yes` enables running-window translation by default. See the
document guide for tested gestures, application limits and disabling it.

The native account's HOME, working directory, supplementary groups and
XAUTHORITY are preserved. The manual wrapper creates an MIT-MAGIC-COOKIE-1
file for its X server. The direct user entry accepts the login's existing
authority file. Neither entry starts an X server with `-ac`.

The patched native FAM identifies each loopback TCP client through NetBSD's
`TCPCTL_IDENT`, then uses that native user's primary and supplementary groups.
It ignores the UID/GID fields supplied by the legacy IRIX protocol and rejects
connections whose owner cannot be resolved. `untrusted_user = nobody` remains
an unused legacy fallback; `insecure_compatibility` stays off. Install the
[multi-user FAM build](../lab/native-fam/README.md) before enabling more users.
`xiri_user` in `session.conf` selects only the root convenience launcher's
default account. An xdm session uses whichever native user logged in.
Original IRIX clogin remains a later integration step.

## Build and install

Build natively on the prepared NetBSD/sgimips system with its compiler and
X11 headers/libraries:

```sh
cd runtime
make
sh install.sh --enable-services
```

Run installation as root. `make install` or `sh install.sh` installs without
enabling services. `DESTDIR` supports staging; `BUILDDIR` selects compiled
helpers. Reinstallation replaces programs and `.example` files while
preserving existing configuration, including existing `rc.conf.d` policy.
Review any preexisting service configuration when enabling the runtime.

The opt-in service settings are:

```sh
# /etc/rc.conf.d/rpcbind
rpcbind=YES
rpcbind_flags="-h 127.0.0.1"
# /etc/rc.conf.d/xiri_cdrom
xiri_cdrom=YES
# /etc/rc.conf.d/xiri_devices
xiri_devices=YES
# /etc/rc.conf.d/xiri_videod
xiri_videod=YES
# /etc/rc.conf.d/xiri_famd
xiri_famd=YES
# Optional on v4 and later
#xiri_famd_logfile="/var/log/xiri-fam.log"
```

Reboot after initial deployment so PTY setup precedes login/PTY allocation.
`xiri_devices` uses `/var/run/xiri-pty-ready` to prevent repeated remounts in
the same boot. Re-running it refreshes account names without remounting PTYs.
When the loaded module registers `xiriusema`, the service creates
`/emul/irix/dev/usemaclone` using the driver's assigned character major.
Each open creates a separate pollable queue, including for an ordinary
desktop user. [Media Recorder and the semaphore check](../docs/results/2026-11-28-indy-mediarecorder.md#desktop-retest)

On the 6.5.22f Indy, `xiri_devices` creates the VINO control node at
`/emul/irix/dev/vino` and, with the frame-pool module loaded, the SGI
shared-buffer device at `/emul/irix/dev/dms`. Both inherit the owner, group
and access mode of `/dev/video0`. After boot
clears temporary files, `xiri_videod` starts the original SGI server. On
the qualified 6.5.22f donor with the matching module it runs as
`_xirivideo`, a dedicated account with a disabled login shell. Root opens
`/var/run/xiri-video-peer` (mode 0600) for that process. The
`videod-peer.so` adapter uses the credentials of each connecting Unix
socket to register buffers for that user. Desktop users need no extra
group membership for this service. Older modules and unrecognized builds
of the donor server retain the local control-panel path under `nobody`.

On an Octane, `xiri_devices` checks that `video0` belongs to `evo0` before
creating `/emul/irix/dev/evo`. This control descriptor stays idle until a
client starts capture. The Octane service requires the matching SGI
server, Video Library, EVO plug-in and private media buffers. An ordinary
desktop login can use the camera from the original SGI Video In or
`vidtomem`. The desktop link depends on a live `evo 0` service and the
generic SGI camera rule. The input is the fixed NTSC test source in our
[Octane configuration](../docs/XIRIPREP.md#octane-personal-video).

Desktop clients connect through `/tmp/.vs-unix/vs0`. The service loads
`videod-local.so` for this process to limit it to Unix sockets. Check
`/etc/rc.d/xiri_videod status` and run `/emul/irix/usr/sbin/vlinfo` from
a terminal to see the available inputs. The 6.5.30f O2 donor uses a different
video subsystem. [Indy camera tests](../docs/results/2026-12-02-indy-camera-desktop.md)

On Indy, double-click the desktop microphone and use Record and Stop to save
a take in the user's home directory. For the 6.5.30f recorder on Newport/Xorg,
the desktop selects SGI's Audio menu and loads `recorder-audio.so` for that
launch. Install the library executable (mode 555) so the NetBSD IRIX module
can map it. The filetype action uses NetBSD's `/rescue/sh` when invoked by
SGI File Manager. [Setup, screenshots and replay checks](../docs/results/2026-11-28-indy-recorder-overlays.md)

For a local 6.5.22f Indy display, `/usr/local/bin/mediarecorder` launches the
original SGI recorder with the Xlib raster used for Video In. The launcher
checks the executable fingerprint and the VINO device. The desktop Camera action uses this
launcher and selects **Movie / IndyCam / General**. From the microphone icon,
select **Movie from Connected Source → IndyCam** to use the same recorder.
With the matching audio module, Record and Stop save a QuickTime movie with
stereo sound at the default HAL2 hardware clock.
[IndyCam recordings and tested versions](../docs/results/2026-12-04-indy-recorder.md#indycam-with-stereo-sound)

Double-click a saved QuickTime movie in SGI File Manager to open SGI Media
Player. The local Indy launcher loads the donor’s renderer and RPZA decoder.
[Desktop playback and host webcam configuration](../docs/results/2026-12-04-indy-recorder.md#opening-a-saved-movie-from-file-manager)

FAM appends to `/var/log/xiri-fam.log` by default. Set `xiri_famd_logfile`
in `/etc/rc.conf.d/xiri_famd` to use another file at the next service start.
Its parent directory must exist and be writable by the service launcher.
The service PID is in `/var/run/xiri_famd.pid`. Stopping the owned FAM daemon also unregisters its RPC program/version, so
`/etc/rc.d/xiri_famd restart` can register a new listener. Startup refuses a
daemon outside its PID file. Native rpcbind retains its own standard PID
file and rc.d lifecycle.

With a CD-ROM drive attached at boot, the original SGI File Manager shows
a `CDROM` icon. Inserting an ISO 9660 data disc adds the disc artwork.
Double-click to browse `/CDROM`. To eject, select the icon, hold the right
mouse button and choose **Eject CDROM**. The shell equivalent is
`/usr/local/libexec/xiri/cdromd --eject`. Close files and leave directories
on the disc first. To manage the first optical drive manually, stop
`/etc/rc.d/xiri_cdrom` and set `xiri_cdrom=NO` in its rc.conf.d file.
[Indy comparison and screenshots](../docs/results/2026-11-27-indy-cdrom.md)

An audio CD shows a music badge. Double-click **CDROM**, then choose a track.
**Stop** and **Close** both end playback. The track selector uses NetBSD
`cdplay` and sends digital audio to `/dev/sound`. It runs with the desktop
user's permissions. On the prepared Indys the `operator` group can read
`/dev/rcd0c`. The shell equivalent for track two is
`cdplay -a /dev/sound -f /dev/rcd0c play 2 2`.
[Required kernel and emulator changes](../docs/results/2026-11-27-indy-cd-audio.md)

The music icon's **SGI CD Player** menu entry opens the donor's `cdman`.
You can also run `/emul/irix/usr/sbin/cdman` from winterm. The media service
publishes the drive address and track timings while an audio CD is present.
For sound through the SGI player, root assigns the open player's PID
`SCHED_RR` priority 0 before the user presses **Play**. Double-click
**CDROM** for ordinary playback through the NetBSD track selector.
[SGI playback procedure and screenshots](../docs/results/2026-11-28-indy-cdplayer.md)

The candidate PTY setup maps both IRIX `/dev/ptc` and `/dev/ptmx` to native
ptm minor 2, which grants a new slave to the caller. Its `/emul/irix/dev/pts`
symlink targets `/../dev/pts`: NetBSD's explicit native-root lookup reaches
the native vnode even from an IRIX process. This replaces the earlier nullfs
view, whose controlling-terminal vnode could panic during session teardown.
An already configured ptyfs mount is retained; changing its group/mode still
requires setup before PTYs are in use. An occupied old mount is never forcibly
unmounted. The existing native winterm shell handoff remains in place.

Run `xiri-desktop` as root for the existing manual workflow. On a display
already owned by a login session, run `/usr/local/bin/xiri-session` as
the ordinary native user. The user entry refuses an inaccessible display,
a root caller, an unusable HOME, missing services, or an existing window
manager. Session logs are under `$HOME/.xiri/sessions/session.*`; the manual
wrapper uses `/var/tmp/xiri-desktop/session.*` and labels the user explicitly.
An optional `XIRI_SESSION_MS` duration is in milliseconds (zero means no time
limit). Both original logout menus call the native request helper.

`/etc/xiri/Xresources` supplies terminal font defaults. It explicitly selects
NetBSD's existing 100dpi Adobe Courier Bold bitmap (11×20 winterm cells).
This closely matches IRIX's XWsh request and avoids the wildcard resolving to
scalable IBM Courier, whose intermittent 12×2 result was observed by both
native and IRIX Xlib. The
[native MIPS FPU correction](../docs/results/2026-11-05-type1-scaler.md)
repairs that collapse; the bitmap remains the default for its closer IRIX
appearance. The session merges these defaults below existing display resources,
preserving an explicit user font choice. `xiri_xresources` in `session.conf`
can select another resource file. Reinstallation preserves the administrator's
file and updates its `.example`, just like the other configuration files.

The native shell handoff preserves initialized PTY dimensions. The compatibility
module translates the measured window-size ioctls, so foreground native jobs
receive SIGWINCH and updated dimensions when original winterm is resized.

## Native xdm login

The prepared system includes NetBSD's native xdm and PAM configuration.
The optional configuration uses those standard files and selects the qualified
Newport server command via `xdm -server /etc/xiri/xdm/Xservers`. The greeter
resource overlay includes NetBSD's layout and normal Xft selection. This
requires the [corrected Newport driver](../lab/newport-text/README.md):
its software-fallback refresh restores Xft/Render glyphs and grey Toolchest
labels while keeping XAA enabled. Older images retain their `Xft.render:false`
workaround until explicitly upgraded with the matching driver. It retains
native X authorization, local-only display management and the standard
`/etc/X11/xdm/Xsession` dispatch to `$HOME/.xsession`.

Both xdm and the manual `xiri-desktop` launcher select `-dumbSched` for the
bundled Xorg 1.10.6. Its smart scheduler can repeatedly serve a pointer-query
client while another client's delayed button release is ready, stalling
input synchronization. The existing option selects round-robin dispatch;
it preserves XAA acceleration and the normal XTest event delays. Reassess
this workaround when upgrading the server. Existing installations retain
their administrator-owned Xservers file: adopt the new `.example` command
and restart xdm when no user session is active.

Build/install as above, then explicitly enable the services and display manager:

```sh
# As root, in runtime/:
sh install.sh --enable-xdm
passwd xiritest
```

This creates `/etc/rc.conf.d/xdm` with `xdm=YES` and
`xdm_flags="-server /etc/xiri/xdm/Xservers -resources /etc/xiri/xdm/Xresources"`
if absent. New installs display the XiriBSD logo beside the xdm login fields.
Upgrades preserve the active display configuration and refresh the
`.example` files. To adopt the logo on an existing installation, copy the
`xlogin*logoFileName` setting into the active greeter resources.
[Greeter artwork and instructions](../lab/irix-xdm/logo/README.md).
The installer does not change an account's password,
home, `.xsession`, native xdm/PAM files or console gettys.

As each desktop user, select the desktop (review any existing `.xsession` first):

```sh
cp /usr/local/share/xiri/xdm.xsession "$HOME/.xsession"
chmod 700 "$HOME/.xsession"
```

Other native users who leave `.xsession` unset retain NetBSD's standard
Xsession desktop (ctwm, terminal and clock). Xiri is a per-user selection;
the installer does not replace the system-wide Xsession.

Create additional users through normal NetBSD account administration. For an
IRIX-style home, the repository helper runs as root inside NetBSD:

```sh
sh scripts/setup-xiri-user.sh alice
passwd alice
/usr/local/sbin/xiri-sync-users
```

Then log in as that user and install the `.xsession` template above. Existing
ordinary accounts with owned homes under `/home` can select Xiri as well;
`/usr/people` is a convention, not a session restriction. Do not share HOME
between users. Desktop links, Dumpster, application settings and session logs
are created under the authenticated user's HOME.

To preview the IRIX lookup rows for either table with the v3 runtime, run
`getent passwd | /usr/local/bin/xiri-account-map passwd` or
`getent group | /usr/local/bin/xiri-account-map group`. The filter reads
native records on standard input and writes password-free IRIX records to
standard output. A malformed row or empty input produces a failing exit status.

`xiri-sync-users` refreshes `/emul/irix/etc/passwd` and `/emul/irix/etc/group`
from native NSS, with password fields replaced by `*`. It writes lookup data
only: native account databases, passwords and authentication remain unchanged.
The IRIX root entry keeps HOME `/`, while ordinary users retain their native
homes; the IRIX lookup shell is `/bin/sh`. Original lookup files are retained
once as `*.before-xiri-users`. Boot refreshes these tables automatically;
run the command after adding/removing users or changing groups during a boot.
Reconnect FAM clients after group changes so they acquire the updated groups.

On the Indy, set **ttyE0** to `off` in `/etc/ttys` before rebooting; a getty
must not read the same graphical keyboard as xdm. Keep **ttyZ0** enabled for
serial administration. Reboot to run PTY preparation before any desktop login.

For IP28 with IMPACT, use the native `wsfb` Xorg configuration and enable
`wscons=YES` with `screen 0 - vt100` in `/etc/wscons.conf`. Serial-console
boot does not create that graphical screen; `wscons` must provide it before
xdm starts. Keep ttyE0 disabled and ttyZ0 enabled as above. The
[IP28 fixture guide](../lab/ip28-kernel/README.md#native-xdm-startup) gives
the image preparation and normal-boot checks.

Log in at the graphical prompt with the native account's password.
The session starts in that user's HOME, with the account's supplementary
groups and xdm's authority file. The `.xsession` entry maps local `:0` to
`127.0.0.1:0` because the current IRIX personality supports IPv4 TCP sockets;
xdm's existing authority entries authenticate this connection. It does not
create a replacement cookie or allow unauthenticated clients.
Xdm can supply a temporary `/tmp/.Xauth*` file; clients and diagnostics must
honor `XAUTHORITY` rather than assume `$HOME/.Xauthority`.
Startup diagnostics are in
`$HOME/.xsession-errors`; client logs remain in `$HOME/.xiri/sessions/`.
Xdm diagnostics are `/var/log/xdm.log`.

Native and IRIX clients on this display exchange text through X11 PRIMARY
and CLIPBOARD selections. The [clipboard guide](../docs/IRIX-CLIPBOARD.md)
describes winterm/xterm mouse paste, gedit Copy/Paste and the native terminal's
optional CLIPBOARD mode. Clipboard data is not part of saved desktop sessions;
xdm resets selections and cut buffers at logout. No clipboard manager is
started by this runtime.

Both original logout menus end the client session and return to xdm. System
FAM/rpcbind remain running. A failed session also returns to authentication;
inspect `.xsession-errors` and the newest guard/client logs from serial login.
For the root manual fallback, stop xdm with `/etc/rc.d/xdm stop`, then run
`xiri-desktop`. To restore the previous graphical-console workflow permanently,
set `xdm=NO`, restore ttyE0 to `on`, and reboot. Do not run both display owners
at the same time.

## Per-user preferences

`xiri-session` restores the original panels' settings before starting clients.
It merges the maintained `/usr/local/share/xiri/desktop-Xresources`, the
configured default resources, the display's existing resources,
`$HOME/.Xresources`, then `$HOME/.Sgiresources`. It sets
`XUSERFILESEARCHPATH` to `$HOME/.desktop-$(hostname)/%N`, `$HOME/%N`, and
`$HOME/.desktop-$(hostname)/0.0/%N`, followed by any inherited search path.
The saved `4DWm` file and the global panel resources therefore survive xdm's
display reset. Startup no longer overrides the chosen backdrop or window and
Toolchest background colours. `sgi-colours.awk` converts the imported SGI RGB
entries to a private `$XIRI_SESSION_DIR/Xcms.txt`; `XCMSDB` makes them available
to native and IRIX Xlib clients. An existing `XCMSDB` is preserved. Standard
Xorg colour names are left to the server. Toolchest no longer needs its numeric
SGIDarkGray workaround.

The maintained desktop resources set `Background*useGl: False`, selecting the
original colour chooser's X11 controls. The GL picker crashes the bundled Mesa
software renderer. This does not disable GLX globally. Local and user resources
remain later in the merge order; the installer preserves `/etc/xiri/Xresources`.
The generated Xcms database is rebuilt for every login and is not a user
preference file.
Startup accepts a published solid-background description as well as a
backdrop pixmap; solid fills do not create a pixmap.

Inside the user's supervised process group, `desktop-clients.sh` also replays
`$HOME/.desktop-$(hostname)/panelsession` after the initial X server defaults.
The original Mouse, Screen Saver and Keyboard panels save commands there.
The session copy translates leading `/usr/bin/X11/xset` and `xmodmap` commands
to NetBSD's `/usr/X11R7/bin` paths and maps the SGI saver's
`/usr/bin/X11/xlock` to `/emul/irix/usr/bin/X11/xlock`. It omits the Keyboard panel's unsupported
SGI `xset -art ... -ari ...` timing line; Xorg retains its native repeat timing.
The original user file is unchanged. Output and errors are retained as
`panelsession.out` and `panelsession.err` in that session's log directory.
This restores pointer acceleration, standard screen blanking and the repeat
toggle across xdm resets. With the Indy saver files and Xorg extension
installed, Qix also starts on inactivity after the next login.
[Screen Saver repair](../docs/results/2026-11-27-indy-saver-repair.md).

The installer exposes `schemebr -> colorscheme` inside the imported
`/emul/irix/usr/sbin` directory when the canonical name is absent. Toolchest
uses `schemebr`; Icon Catalog uses `colorscheme`. Both run the same imported
executable, without modifying its bytes or replacing an existing path.

The first session starts 4Dwm, the desktop file manager, Toolchest, winterm,
xclock and Icon Catalog. Later logins use 4Dwm's saved application list;
Toolchest and the desktop file manager always start as desktop services.
Xmahjongg is launched on demand. See the
[user instructions](../docs/IRIX-SOFTWARE.md#saved-desktop-sessions).

### Saved application sessions

The original `4Dwm -launch` owns the application list, geometry and desk files.
On a local 6.5.22f Indy, login changes the saved bare Media Recorder command
to `/usr/local/bin/mediarecorder` before 4Dwm reads it. This lets a restored
camera window use the same X11 renderer as the desktop icon. SGI saves only
the executable name, so it chooses the input and recording task again on launch.

The runtime no longer forces `SG_manageSession` or `SG_autoSave` off. The
original Window Settings panel selects **Continuously** or **Explicitly**;
**Set Home Session** records the explicit choice. The current TCP display
`127.0.0.1:0` stores these files under
`$HOME/.desktop-127.0.0.1/0.0/`, while the panels' per-host application resources
continue to use `.desktop-<hostname>`. Startup checks the saved-session file
before 4Dwm starts and does not launch a second set of default applications.

`session-guard` runs the native `save-session` helper before signaling its
descendants on logout, timeout or a termination request. The helper publishes
`_SGI_SESSION_PROPERTY`, calls the original imported `tellwm end_session`, and
waits for 4Dwm to remove the property. This lets 4Dwm honor its current save
mode. The helper has a 12-second alarm; the supervisor allows at most 15 seconds
before starting its existing bounded cleanup. A failed save is logged and does
not prevent logout. A startup/leader failure still proceeds directly to cleanup.
The guard consumes `XIRI_SESSION_SAVE` before launching clients, so an
application's nested supervisor cannot inherit the desktop-wide save action.
`xiri-session` marks its desktop supervisor with `--desktop`. The
`xiri_sessions` rc.d shutdown hook runs before xdm and FAM stop. Its native
`stop-sessions` helper discovers these supervisors through libkvm, verifies
their UID and process start time, requests termination, and waits for their
exit. Each supervisor saves using its own user's credentials while X is still
available. Generic application supervisors are excluded. One 30-second
deadline covers all desktops; a failed save cannot hold up shutdown forever.
`install.sh --enable-services` (also `--enable-xdm`) enables the hook while
preserving an existing `/etc/rc.conf.d/xiri_sessions` configuration.

**Shut Down System** in the Toolchest System menu and 4Dwm desktop menu
asks for confirmation. The desktop supervisor runs `/sbin/shutdown -p now`
as the logged-in user after saving and reaping its clients. The normal
shutdown hooks handle other desktops. NetBSD installs `shutdown` as
`root:operator` with mode `4554`. Starting with Indy installer revision 08,
`xiriprep` adds new accounts and the selected `wheel` user to `operator`
by default. It also offers `wheel` on account creation for Software
Manager and `su -` with the root password. Group changes take effect at
the next login. Membership in `operator` also allows raw disk reads.
See the [account options](../docs/XIRIPREP.md#allow-desktop-shutdown-for-an-existing-account).
Users without shutdown permission
see a message and retain their session. [Indy tests and launchers](../docs/XIRI-IMAGE.md#power-off-from-toolchest-or-4dwm).

Use NetBSD `shutdown -r now` to reboot or `shutdown -h now` to halt with an
active desktop. `shutdown -p now` also runs the shutdown hooks. Direct
`reboot`, `halt` and `poweroff` commands bypass `/etc/rc.shutdown` and therefore
do not provide this save ordering. Power loss and emulator termination cannot
save the active desktop. Normal graphical logout remains supported.

Winterm's restart command invokes `/usr/libexec/xiri-shell` without a temporary
pathname. The helper uses the current `XIRI_SESSION_DIR`, creates a private
`terminal.XXXXXX` report per terminal, and links the first completed report as
`handoff` for readiness checks. Explicit report paths remain supported for
standalone probes. Restoring opens new shells; it does not resume shell jobs,
unsaved documents or arbitrary process memory.

## Existing prerequisites

The installer supplies integration files only. The prepared image must
already contain:

- The matching Xiri kernel/module and imported `/emul/irix` runtime, programs,
  fonts, backdrop, filetype rules, desktop resources and catalog links.
- At least one ordinary native account with its own writable home.
- Native Xorg/Newport, X11 utilities and fonts under
  `/usr/local/share/xiri/fonts`, plus the qualified `xorg.conf` under
  `/usr/local/share/xiri`. The runtime installs the Toolchest menu there.
- The patched native `/usr/local/sbin/famd` and native rpcbind. FAM needs
  `/usr/lib/desktop -> /emul/irix/usr/lib/desktop` to resolve imported rules.

See the [copy ledger](../docs/IRIX-IMPORT.md),
[service integration](../docs/results/2026-11-02-desktop-services.md) and
[module image](../docs/results/2026-11-03-irix-module-image.md). Application
compatibility, broader application restoration, additional preferences and physical-hardware
acceptance remain independent work.

## Qualification

`python3 scripts/probe-xiri-session.py` (from the repository root) clones the
qualified module raw seed, installs this runtime, reboots and tests service
ownership and repeated desktop sessions on accelerated Newport. It includes
same-user shell survival, inherited groups/X authority, catalog launching,
both menu logout paths, failed startup and a preexisting X server. Use
`--guard-only` for the native descendant lifecycle fixtures alone; `--services-only` checks
stop/start, restart, RPC unregistration and external-owner refusal. Host
installation-policy tests run with `python3 -m unittest discover -s tests -v`.

The [2026-11-03 qualification](../docs/results/2026-11-03-xiri-session.md) records the passed runs,
source coverage, cleanup results and screenshots.

`python3 scripts/probe-xiri-xdm.py` separately qualifies native graphical
password login, readable greeter text, full-screen geometry, both logout menus
and failed-startup recovery. It also logs in a separate native account with
no `.xsession`, checks the standard ctwm desktop and terminal, then returns
to xiritest. It builds and boots a disposable clone; the
selected CHD is unchanged. See the [xdm integration record](../docs/results/2026-11-03-xiri-xdm.md).


### Application launcher resources

The installer exposes imported `/usr/freeware` and `/usr/adobe` prefixes to
native utilities called by original IRIX scripts. It creates a symlink only
when the corresponding payload exists and the native path is unused; existing
administrator files, directories and links are preserved. The desktop session
exports `ACRO_CONFIG=mipsirix`, an option already supported by the original
Acrobat wrapper. It leaves native `uname` behavior intact. Importing application
resources is the image preparer's job; the runtime installer does not copy
vendor files or user preference profiles.
