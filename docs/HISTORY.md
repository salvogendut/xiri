# Xiri development history

For the current installation and launch commands, see the [image guide](XIRI-IMAGE.md).
The [roadmap](ROADMAP.md) tracks outstanding work and the [results directory](results/)
holds measurements and screenshots for individual builds.

## December 22, 2026

The [follow-up Octane tests](results/2026-12-22-octane-strips.md) track
hardware cursor movement separately from scene updates. Xorg can now
move the cursor during a long GLX request. The file monitor gives
other clients a turn between short batches of watches. Mesa reuses
validated shader matches in Shuttle and sends eligible OctaneIntro
strips to the IMPACT geometry engines for transformation and lighting.

The [Octane display-list driver](results/2026-12-22-octane-compiled.md)
saves geometry in IMPACT command format and replays it with the current
view and lighting. In IRIS, Shuttle improved from 7.22 to 15.14 visible
changes per second with the 6.5.30 desktop. Original IRIX 6.5.30f
reached 16.325. OctaneIntro held near 37.6. Both XiriBSD desktop
releases passed the motion checks on High IMPACT. Physical Octane
testing remains open.

## December 20, 2026

The [next Octane build](results/2026-12-20-octane-raster.md) skips
triangles that miss all pixel centres and shares setup for textured
strips and quads. On High IMPACT, Shuttle reached 5.90–6.00 visible
changes per second on 6.5.30 and 5.55–5.75 on 6.5.22. A fixed drag
needed 58% fewer lit triangles. All 13 views matched the lighting build
exactly. OctaneIntro stayed near 19.
The [December 21 follow-up](results/2026-12-21-octane-submit.md)
measures local GLX transport and vertex program changes and fixes the
Xorg context buildup that prevented repeated launches.

The [Octane desktop](results/2026-12-20-octane-transform.md) now sends
eligible opaque meshes to GE11 for transformation and lighting. Mesa
still checks clipping and culling. Unchanged texture sets can stay
on the board across swaps. On the emulated 6.5.30 High IMPACT Octane,
Shuttle rose from 3.00 to 4.35 visible changes per second. OctaneIntro
remained near 19. Original IRIX reached 10.60 and 37.60 respectively.

The [Octane motion tests](results/2026-12-20-octane-motion.md) cover
earlier face culling, two-sided lighting, grouped triangle strips and
the cost of clearing and reading the back page. A new test replays
the same Shuttle drag against two disks. All 13 sampled views matched.
On both IMPACT boards a separate [GE11 test](results/2026-12-20-octane-motion.md#ge11-transform-and-lighting-test)
reproduced the reference image using the geometry engine for transforms
and lighting. The desktop used Mesa for those operations at that stage.

The [Octane graphics comparison](results/2026-12-20-octane-pipeline.md)
now covers accelerated Shuttle and OctaneIntro on both IRIX release
lines with High IMPACT. Mesa submits larger scenes in order, and the IP30
kernel keeps unchanged textures on the board. The comparison with Xsgi
also identified the original desktop's gamma setting. Both IMPACT boards
now accept `xgamma`. The tests exposed a MIPS single-precision arithmetic
bug and an Xorg crash in SGI Performer. The report covers both fixes.

The [OctaneIntro frame profile](results/2026-12-20-octane-dispatch.md)
separates indirect GLX, Mesa drawing and IMPACT presentation. The Octane
X server now dispatches three common OpenGL commands directly. Mesa
batches two-light vertices and computes software rasterization data
only when a draw needs it. Both IRIX releases retain software fallback.

## December 19, 2026

The [Octane demo tests](results/2026-12-19-octane-materials.md) exercise
nine entries in Icon Catalog on each private desktop. Both boards handle
source-alpha blending. High IMPACT also draws the textured Inventor
model. Supporting Performer 3.2 required space for the large zero-filled
data segment in its IRIX library.

## December 18, 2026

The [Octane baseline](results/2026-12-18-octane-serial.md) reproduced dropped
serial input, stale boot time and loopback-only networking. The new
[Octane disks](results/2026-12-18-octane-io.md) use the IOC3 clock and
onboard Ethernet and keep serial input available while xdm runs. The
[SGI driver references](SGI-DRIVER-REFERENCES.md) led to a separate
[HQ4 DMA test](results/2026-12-18-octane-hq4-dma.md) that passed on both
Solid IMPACT and High IMPACT.

The [Octane desktop follow-up](results/2026-12-18-octane-desktop.md)
restored the CD-ROM icon on both releases, including an empty tray.
The original SGI Clock now opens from DesktopTools with the matching
Overlay 1 fonts and a compatible Xorg and GLX pair.

The [Octane session update](results/2026-12-18-octane-session.md)
added the SGI Screen Saver presets and restored **Shut Down System** in
both Toolchest and the desktop menu. Both releases passed the Qix idle
and second-login tests and powered off from 4Dwm as `xiritest`.

The [Octane framebuffer driver](results/2026-12-18-octane-uploads.md) now uses HQ4
DMA for dense mixed-colour updates. Both boards cut the time to display a
640×384 colour image roughly in half at the same polling interval. The
window tests also include the work done by Xorg and 4Dwm.

The [GE11 diagnostic](results/2026-12-18-octane-geometry.md) checked
overlapping triangles with and without depth testing. Xorg and Mesa now
send complete opaque windows to IMPACT on the [private Octane desktops](results/2026-12-18-octane-glx.md).
Fixing a MIPS floating-point delay slot let Inventor finish its lighting
calculations. Dragging the gold Maze board produced 22.87 visible FPS on
Solid IMPACT and 22.53 on High IMPACT.

## November 27, 2026

The Indy installer gained plans for the project’s Indigo2 and Octane donors
and the community SuperIRIX Indy. The latter has its own 6.5.22m receipt.
[Donor qualification and tools update](results/2026-11-27-owner-donors.md)

The Indy audio-v8 images bring the XiriBSD xdm logo and live Audio Panel
mute updates to both IRIX releases. Existing audio-v7 desktops can upgrade
in place and roll back using the same release's update CD.
[Images and qualification](results/2026-11-27-indy-audio-v8.md).

The updated Indy CHDs include the SGI Screen Saver components and replay
the user's animation choice on login. The matching repair CDs can update
existing audio-v8 installations. [Screen Saver results](results/2026-11-27-indy-saver-repair.md).

## November 15–26, 2026

- **SGI machines.** Native boot, graphics and xdm on emulated Indigo2, Octane and O2 led to release-specific desktop images. The platform guide lists their launchers, kernel updates and rollback procedures. [Indigo2 graphics](results/2026-11-22-ip28-impact.md) · [Octane graphics](results/2026-11-23-octane-xdm.md) · [O2 graphics](results/2026-11-23-o2-greeter.md) · [Platform images](results/2026-11-26-platform-v6.md)
- **Indy desktop.** The November 26 builds added the original Screen Saver, Display and audio controls. NetBSD HAL2 playback supports IRIX sound files and desktop effects. [Control panels](results/2026-11-26-indy-controlpanels.md) · [Screen Saver](results/2026-11-26-sgi-screen-saver.md) · [Display and sound effects](results/2026-11-26-indy-display-sound.md) · [Audio installer and tests](results/2026-11-26-indy-audio-installer.md)
- **Applications.** The Applications tab survey records which launchers open a window. Separate checks cover SGI Clock rendering, xosview meters and Mozilla input and HTTP access. [Catalog checklist](ICON-CATALOG.md) · [Applications retest](results/2026-11-25-applications-recheck.md) · [Clock](results/2026-11-24-indy-glx.md) · [xosview](results/2026-11-24-indy-xosview.md) · [Mozilla](results/2026-11-25-mozilla-http.md)
- **Software installation.** SGI Software Manager installs Freeware packages from the original CDs. The Indy checks cover installing xmahjongg, upgrading UnZip and removing and reinstalling GIMP. [Software Manager guide](../lab/irix-installer/README.md) · [Desktop installation](results/2026-11-26-desktop-installer.md) · [Package upgrade](results/2026-11-26-freeware-upgrade.md)
- **Development environment.** The IRIS refresh records the emulator revision, its comparison with upstream and the desktop tests used to qualify the binaries. [November 22 refresh](results/2026-11-22-iris-upstream.md) · [Fork workflow and later updates](FORKS.md)

The [November 26 README snapshot](https://github.com/salvogendut/xiri/blob/a06710f/README.md)
retains the full checkpoint notes and links to earlier test images.

## Through November 14, 2026

The entries below preserve the earlier README's checkpoint notes. The
[winterm and shell handoff lab](../lab/irix-winterm-reliability/README.md)
records how the terminal starts the user's shell and passes on window resizes.

The [November 14 filesystem follow-up](results/2026-11-14-file-manager.md)
implements symlink and utimets in the module. A fresh CHD passes 328 ABI
records and both users' cross-filesystem moves, directory symlinks, saved
times, collision Cancel/Overwrite, access failure/retry and live native
notifications. The full desktop/font/winterm gate passes. The first GUI
run's serial input failure is excluded and documented. The core and
imported resources are unchanged. IRIS upstream is integrated separately;
the manual image retains its qualified emulator. The requested
[upstreaming guide](NETBSD-UPSTREAM.md) maps the remaining NetBSD core
dependencies, packaging and submission work.

The [November 13 windows/desks cycle](results/2026-11-13-desks.md) restores
original Desks Overview by importing its missing executable. Title-bar and
keyboard controls, desk creation/transfer, separate users and layout/focus
restoration after login and orderly reboot pass on the fresh CHD. The full
xdm/4Dwm/ctwm gate also passes, including 345 text comparisons and three
winterm checks. The image is selected for manual testing; all existing
installed-file hashes are unchanged. Both fork sources and the qualified
emulator remain unchanged. Failed probe/preparation attempts are recorded
separately, and disposable media are retired after the replacement passes.

The [November 13 drag-and-drop cycle](results/2026-11-13-dragdrop.md) adds a
native per-user adapter between SGI file icons and XDND URI lists, and fixes
gedit's obsolete `-f` icon action. Real gedit drops preserve exact text and
GIMP opens a PNG. GIMP's older Unix URI parser still needs separate work for
escaped filenames. Protocol, parser, cancellation and filetype-update checks
are retained with the implementation; no kernel or emulator change is needed.
The replacement CHD passes cold drops under both users and full xdm/4Dwm/ctwm
qualification, including 345 text comparisons, three winterm checks, catalog
launch and clean halt. It is selected for manual testing; disposable media
and the superseded raw seed are removed after qualification.

The [November 13 document cycle](results/2026-11-13-documents.md) loads the
original Utilities panel's saved environment at login and adds a native
NetBSD executable type through the original `fftr` compiler. It distinguishes
document opening, icon drops and running-window protocols, and retains the
stale gedit Drop action as a separate application follow-up. IRIS upstream
through `9605704c` is integrated on `xiri` with affected build/regression checks;
the manual image retains its existing qualified emulator pin. The new
document CHD passes both users' document actions and the complete xdm gate,
including 345 native text comparisons and three winterm checks.

The [November 13 clipboard cycle](results/2026-11-13-clipboard.md) qualifies
text selection and Copy/Paste between native xterm, original winterm and
gedit. Nineteen exact payload checks pass, including Latin-1 and incremental
transfers, followed by both IRIX users, native ctwm, empty selections after
logout and clean halt. The current manual image is reused without kernel or
runtime changes. A maintained probe and [user guide](IRIX-CLIPBOARD.md) retain
the workflows and their limits.

The [November 13 File Manager cycle](results/2026-11-13-file-manager.md)
adds measured filesystem statistics and removal in the module, fixes the
image hostname lookup and imports original `telldesktop`. Local file and
Dumpster actions are observed under both users; the fresh CHD passes 720 ABI
records and separate cold desktop checks. The earlier
[shutdown cycle](results/2026-11-13-shutdown-sessions.md) also saves active
sessions before xdm stops for orderly shutdown/reboot.

The [November 6 saved-session cycle](results/2026-11-06-desktop-sessions.md)
uses original 4Dwm application and layout files, fixes winterm's stale restart
path, and saves before normal logout cleanup. Continuous and explicit modes
retain their original semantics. The native supervisor bounds a failed save
and does not pass its desktop save hook into nested application supervisors.
A direct system reboot can close X too early; normal logout is required first.

The [November 6 desktop-preferences cycle](results/2026-11-06-desktop-preferences.md)
loads the original panels' per-user resource files at login and removes forced
backdrop/window colours. Two distinct profiles survive logout/login and reboot;
native pointer events verify focus and opaque/outline movement. Xmahjongg's
test autostart is removed. Toolchest's canonical colour-browser name is exposed
as an alias to the imported executable, without additional vendor bytes.
Application-session saving/restoration remains disabled.

The [November 5–6 multi-user cycle](results/2026-11-05-multiuser.md) replaces
FAM's fixed xiritest mapping with native TCP socket ownership and native groups.
Two concurrent clients pass private-directory and shared-group checks; native
xdm switches between two original IRIX desktops and the standard ctwm account.
Each IRIX account has its own HOME and session state. IRIX passwd/group lookup
tables now follow native accounts without copying passwords. The selected
manual CHD includes this runtime and the maintained guard, using the preceding
native-wait kernel/module and emulator. No new kernel hooks or vendor resources
are needed. Earlier images and manual state remain available.

The [2026-11-05 native paging investigation](results/2026-11-05-native-paging.md)
reproduces the pressure stall without Xlib, observes synchronous swap
encryption in the page daemon, and controls a separate big-endian
`vm.swap_encrypt` read/write defect. A traced cleanup assertion also exposes
the two-query exit/reap race; the replacement single-state query rejects live
children and accepts terminal/absent children. The final kernel passes the
full pressure workload, forced encrypted swap readback and cold desktop checks
with unchanged input deadlines and ownership counts. A separate startup kernel crash keeps
the packaged image unselected. Its evidence is preserved; further crash
investigation is deferred at the user's request.

The [2026-11-05 tracking follow-up](results/2026-11-05-process-tracking.md)
passes independent native child-event checks and paired compview cleanup
replays without explaining its historical failure. The subsequent
[deadline experiment](results/2026-11-05-cleanup-deadline.md) reproduces five
false supervisor failures with real exit notifications already queued.
A final nonblocking event/reap check corrects them without extending the
deadline. Seven scenarios pass, including a live child that must still fail;
1,536 native child lifecycles and eight existing supervisor cases also pass.
The historical compview/bootstrap/halt observations remain open.
The [cleanup CHD](results/2026-11-05-cleanup-image.md) passes the full cold
desktop/font/job/logout qualification but is not promoted. Its separate
96 MiB stress gate records native sleep timeouts, also reproduced on the
preceding native-wait image with a correct saved sleep request, and an
unidentified adversarial shell postcheck failure after valid cleanup.
All four failed stress runs halt cleanly and retain their evidence. Native
timing and the exact test postcheck now precede multi-user FAM work.

The [2026-11-05 process/job-control cycle](results/2026-11-05-irix-job-control.md)
implements measured IRIX sleep, child-state and process-group interfaces,
then qualifies native and original IRIX shell jobs with active-job logout.
Separate native tests reproduce and fix continued-child accounting and
multi-child wait selection on NetBSD. The same test binary fails before
the fix and passes afterward under both identities; the full IRIX matrices
and existing signal/process regressions also pass. The
[replacement image](results/2026-11-05-native-wait-image.md) passes cold
desktop, font, terminal-job, catalog and shutdown checks and becomes the
selected manual bundle. Three retained 22-target catalog replays complete
with verified cleanup, but do not establish the cause of the historical
stalls. The Type1 and intermediate job-control images remain available.

The [2026-11-05 Type1 cycle](results/2026-11-05-type1-scaler.md) isolates the
remaining collapsed Courier metrics to native MIPS FPU validity loss during
signal return. The core correction passes 24 register cases, 200,000
conversions under signals, 560 font operations, 24 IRIX FPU records and an
explicit Type1 winterm input/resize/exit check. The unchanged IRIX module,
font libraries and bitmap desktop default remain in place. This supersedes
the Type1 limitation in the preceding font/menu checkpoint below. The
[replacement image](results/2026-11-05-type1-image.md) passes cold desktop,
winterm, native text, catalog and shutdown checks and becomes the selected
manual bundle; earlier images and their manual state remain available.

The [2026-11-05 font/menu cycle](results/2026-11-05-newport-text.md) reproduces
blank disabled Toolchest labels and native Xft/Render text as missing Newport
shadow-buffer refresh in XAA software fallbacks. The corrected xsrc driver
passes 69 native text cases and the existing texture regression; the previous
accelerated driver fails the text controls, while software rendering passes.
An explicit existing NetBSD bitmap Courier face restores larger winterm text
close to the supplied IRIX reference without importing another vendor font.
The intermittent native Type1 metric collapse remains open. The new selected
CHD passes 345 text comparisons, both users, three winterm starts/resizes,
logout/recovery, catalog and clean-halt checks. Separate visual review confirms
93 readable labels across six top menus and four cascades. The scheduler
image and its manual state remain available.

The [Xorg scheduling cycle](results/2026-11-04-xorg-scheduling.md), completed
on 2026-11-05 local time, captures the native input timeout at its alarm.
A ready delayed release waits behind a higher-priority pointer-query client.
The runtime selects round-robin dispatch; the new manual CHD passes native
input/query controls, six complete Acrobat sequences, GNOME Terminal,
both-user xdm, rendering, catalog and clean-halt checks. It also includes the
previously qualified CD9660 core correction. The user then selected native
fonts and comparison of blank Toolchest entries with IRIX for the cycle above.

The [2026-11-04 stability cycle](results/2026-11-04-system-stability.md)
corrects native NetBSD32 CD9660 ownership/mask translation and qualifies the
core with input, child-supervision, session and paging checks. The subsequent
[candidate CHD](results/2026-11-04-system-stability-image.md) passes disk and
both-user xdm acceptance but reproduces a native XTest timeout in the
application gate. Its stage trace and reduced capture/click reproducer led
to the scheduling correction above; that failed candidate was not promoted.

The [2026-11-04 preference cycle](results/2026-11-04-irix-preferences.md)
adds measured rename semantics, with 256 paired records and sixteen namespace
controls. GNOME Terminal and gedit settings survive normal exit/relaunch;
GIMP also retains an exact prior-file backup. The new original Terminal Glade
resource brings the GNOME ledger to 53 paths. The subsequent
[Acrobat work](results/2026-11-04-irix-acrobat.md) adds the complete original package and bounded legacy ELF layouts, with 514
native executable/mapping checks and 44 new original-IRIX comparisons.
These results supersede the preference and missing-Reader blockers below.
The [cumulative CHD](results/2026-11-04-irix-acrobat-image.md) packages these
changes with fresh profiles, migrated compatibility account homes and
separate cold-application, xdm/4Dwm/ctwm and cleanup acceptance. Reader
catalog launches work; its running-icon feedback remains unresolved.

The [2026-11-04 termios cycle](results/2026-11-04-irix-termios.md) adds
measured terminal attributes and controlling-terminal/session interfaces to
the module. The original IRIX shell in GNOME Terminal now shows its prompt,
recognizes an interactive tty, handles foreground Ctrl-C and resize, and
exits normally in the xiritest home directory. Its 928 paired ABI observations
cover both supported ABIs and root/non-root operation. GNOME preference
saving and broader stop/resume job control remain open. Earlier missing-prompt
observations below describe the preceding module; the manual GIMP CHD remains
unchanged.

The [2026-11-04 terminal cycle](results/2026-11-04-irix-terminal.md) adds
socket pairs, one-descriptor legacy Unix transfers and the measured PTY
master check to the module. With the original helper and native PTY aliases,
GNOME Terminal starts the original IRIX shell: typed commands, the correct
home directory and normal `exit` work. Interactive terminal detection remains
incomplete. Candidate resources and runtime changes remain separate from
the published GIMP CHD.

The [2026-11-04 GNOME cycle](results/2026-11-04-irix-gnome.md) fixes gedit's
measured ORBit Unix-listener loop in the loadable module. It passes 136 Unix
socket observations and 368 existing IPv4 regressions on the unchanged core
kernel. With 50 original resource paths, gedit edits, saves/reopens and
overwrites a text document, launches through Freeware and exits through its
UI. All eight other previously busy targets now produce windows or dialogs,
with their remaining blockers recorded in the checklist. These checks use a
disposable guest; the GIMP manual image is unchanged.

The [2026-11-03–04 catalog survey](results/2026-11-03-irix-catalog.md)
records 124 distinct program-target attempts and updates the full
[166-entry checklist](ICON-CATALOG.md), including the empty eighteenth user
page. Nine targets reproduce CPU activity without a window. Acrobat's
catalog action reaches a missing Reader helper; a read-only source audit
locates the rest of its installation. Freeware NEdit launches, accepts text
and restores its icon on Quit/Discard, but saving fails. Window creation,
startup errors, interrupted observations and a failed compview cleanup
tracker remain distinct results. The original CHD is unchanged; no vendor
resources or compatibility fixes were added during the survey.

The [2026-11-03 GIMP cycle](results/2026-11-03-irix-gimp.md) adds full action
mask registration and preserves explicit self-masks with NODEFER. It passes
80 paired signal records, 80 existing regressions and four native controls.
Original GIMP setup, paintbrush editing, XCF/PNG save and reopen, normal exit
and catalog launch now work with the additional original resources. Missing
preference-backup rename and broader plug-in behavior remain explicit limits.
The replacement CHD carries these resources and the module update; separate
fresh GIMP and xdm/desktop checks precede promotion. The subsequent systematic
application pass is recorded in the [catalog checklist](ICON-CATALOG.md).

The [2026-11-03 winterm reliability cycle](results/2026-11-03-winterm-reliability.md)
adds PTY window sizing and SIGCHLD NOCLDSTOP support in the loadable module.
The native shell handoff preserves initial dimensions; foreground jobs receive
SIGWINCH and typing `exit` closes an extra terminal normally. Paired original
IRIX/NetBSD checks cover both ABIs and dispatch paths under root and UID 1234.
Earlier statements below about missing terminal resize/exit are historical.
The intermittent collapsed-font case reproduces in native and IRIX Xlib on
the same Xorg Type1 face. Terminal defaults now use the verified SGI Screen
bitmap font; the native Type1 failure, continued-child notifications and
IRIX nanosleep remain separate gaps. The replacement CHD passes three IRIX
login/resize cycles, normal terminal exit and the separate native ctwm login;
all owned test guests halt cleanly.


Xiri is a project to give real SGI workstations a maintained operating system while preserving the IRIX desktop and selected IRIX applications.

The agreed target is the full original IRIX desktop on NetBSD and X.org, supported by an IRIX binary compatibility layer. Modern applications would run natively on NetBSD. Preserving the desktop includes its behavior and integration, beyond window decorations. Running the original desktop on this foundation remains to be demonstrated.

Our working IRIX reference is **IRIX 6.5.22**, confirmed by the user on
2026-11-02. The installed reference image is recorded as **6.5.22m** in the
[baseline provenance](results/2026-10-30-irix-vendor-baseline.md).
Current application and desktop results apply to that reference release;
other IRIX releases need their own qualification.

The desired final delivery form for the compatibility layer is a **loadable
NetBSD kernel module modeled after `compat_linux`**, with separate runtime-import
and desktop/session packages. Current qualification uses a built-in personality
in our custom kernel; module packaging and resolution of remaining core dependencies are
tracked in the [roadmap](ROADMAP.md#milestone-4-usable-first-release).

## Project status

Planning and feasibility research started 2026-10-14. Milestone 0 setup began 2026-10-29 with a [pinned IRIS CLI build](../lab/iris/README.md). NetBSD 11.0 now installs and boots to multiuser on an emulated R4400 Indy, including a [host-built kernel with a distinct identifier](results/2026-10-30-netbsd-kernel.md). The fork now runs [unmodified vendor o32 asa and n32 echo](results/2026-10-30-irix-lp64.md) through their original runtimes on an LP64 kernel, with bounded ELF loading, syscall dispatch, mappings and heap growth. The [Toolchest session diagnosis](results/2026-10-31-irix-toolchest-session.md) identifies its subsequent SIGSEGV as a missing `HOME` environment variable. An explicit session wrapper avoids that crash. The [qualified select subset](results/2026-10-31-irix-select.md) supplies measured readiness and timeout behavior on both kernels. The [xstat checkpoint](results/2026-10-31-irix-xstat.md) adds measured o32/n32 metadata layouts and pathname behavior. The [fxstat checkpoint](results/2026-10-31-irix-fxstat.md) supplies descriptor metadata and removes the observed app-defaults allocator crash. The [SIOCNREAD checkpoint](results/2026-10-31-irix-siocnread.md) removes the following XIO failure: Toolchest now renders its menu and passes 60-second visibility/Expose-redraw checks as root and uid 1234. Original [xclock now draws analog and digital windows](results/2026-10-31-irix-elfmap-relocation.md) after bounded library relocation, with [timekeeping now qualified](results/2026-11-01-irix-time.md) in bounded UTC runs. The [access follow-up](results/2026-10-31-irix-winterm-access.md) clears the earlier xwsh locale/font crash: it now reads the staged resources and reaches PTY setup, and the [PTY allocator checkpoint](results/2026-10-31-irix-pty.md) advances it through native master allocation and slave permissions. The [process checkpoint](results/2026-11-01-irix-process.md) adds bounded fork, signal masks and child-exit waits; xwsh now draws its terminal window and opens the slave in its child. The [shell checkpoint](results/2026-11-01-irix-shell.md) adds descriptor/session queries and native exec: the original winterm launcher now opens xwsh with NetBSD’s interactive shell and accepts typed commands. A native helper supplies controlling-terminal setup and avoids the observed layered-tty teardown panic. Signal handlers, resize and normal application exit in xwsh remain to qualify. General IRIX application compatibility, the original desktop, and hardware validation remain pending.

The [signal implementation](results/2026-11-01-irix-signal.md) now passes
1,216 native records and 76 controls, covering measured traditional-signal
registration, o32/n32 delivery/return, FPU restoration and wait-any reaping.
The [installed-image import](results/2026-11-01-irix-installed-desktop.md)
now includes 166 catalog entries across 17 tabs, with xmahjongg rendering
under 4Dwm. That first import still showed Icon Catalog's Blank fallback.
The [reusable CHD guide](XIRI-IMAGE.md) covers manual IRIS testing and
automated reuse; the [copy ledger](IRIX-IMPORT.md) records every source
and destination, including persistent fonts and executable library modes.
Original-installer retries are deferred; copying files does not qualify
installation or every application's runtime behavior.

The [desktop launch qualification](results/2026-11-02-desktop-launch.md)
adds a 1280×1024 Newport screen and working Toolchest actions for the
supported applications. Open Unix Shell starts original xwsh with a native
NetBSD shell; two repeated menu launches accept typed commands. The initial
Applications menu opened xclock, Icon Catalog and xmahjongg. The
current configuration removes that custom menu at the user's request and
retains Desktop → Open Unix Shell and Find → Icon Catalog.

The [desktop repair checkpoint](results/2026-11-02-desktop-services.md)
adds measured directory/link/poll support and native FAM. Icon Catalog now
discovers 18 pages and lists the 21 Freeware entries; FileManager lists native
files and folders. Reporting MAC support as absent removes the Trusted Path
panel. The [icon repair](results/2026-11-02-desktop-icons.md) now restores
application-specific Freeware artwork and FileManager folder/document icons.
It adds measured record locks and seek offsets, and gives native FAM the
imported pathname view. Broader catalog application behavior remains to be qualified.
Intermittent xwsh startup failures and automatic closure after shell exit
also remain open. Xorg stays in use;
further Xsgi experiments are deferred.

The [application follow-up](results/2026-11-02-irix-elfmap-high.md) fixes
GIMP's high-address GTK library mapping failure (700 mapping checks and
32 controls). GIMP now reaches Xorg, then stops at signal-handler registration;
it is not yet usable. That investigation identified Catalog Open's static
IRIX shell boundary, and xosview needs kernel statistics interfaces. Desktop sessions now start
applications in the configured home, with `pwd` verified in initial and
Toolchest-launched winterm windows.

The [original-shell checkpoint](results/2026-11-02-irix-vendor-shell.md)
now runs unmodified IRIX `/bin/sh`, with 772 checks across LP64 CI/ordinary
and o32 regression guests. Icon Catalog successfully launches xmahjongg on
two double-click attempts. Full interactive job control remains to qualify;
winterm keeps its native shell default. A native
null-device binding also fixes shell redirection inside the emulation tree.
The [shell image](results/2026-11-02-irix-shell-image.md) packages these
changes, with fresh graphical boot/logout and actual CHD catalog-launch checks.

The [desktop behavior update](results/2026-11-02-irix-desktop-behavior.md)
adds FAM execution feedback for running/closed application icons, the original
granite backdrop and filesystem/home/Dumpster desktop icons. It uses existing
vendor artwork and one additional bitmap; the kernel is unchanged. The
[new manual CHD](results/2026-11-02-desktop-behavior-image.md) includes
these changes and labels the ordinary desktop user as `xiritest`; root
remains the service launcher. Dumpster
operations, transient launch animation, preferences and session restoration
remain separate work. Native xdm integration is deferred until the desktop
behavior is more complete.

The [desktop usability update](results/2026-11-02-desktop-usability.md)
adds graphical console boot/login, working Toolchest and desktop-menu logout,
window-manager readiness before starting clients, and native rpcbind's
duplicate-loopback fix. Two desktop sessions return to the console with
clients/services removed. Session restoration remains separate work.

The reported responsiveness gap and the supplied SGI driver guide are tracked
in [Newport performance](NEWPORT.md). The [framed-console/XAA cycle](results/2026-11-02-newport-framed-acceleration.md)
fixes RGB24 fast-clear colors and plane masks in IRIS. Accelerated and software
native drawing checks now produce identical screenshots. The
[xmahjongg follow-up](results/2026-11-03-newport-xmahjongg.md) corrects XAA
texture coordinates in the Xorg Newport driver: all 617,684 game-window pixels
now match software rendering with Composite enabled. Performance measurements
and broader Render support remain open. Separate [manual images](XIRI-IMAGE.md)
retain the framed kernel and corrected emulator for comparison.

The candidate build host has been [inventoried](results/2026-10-29-host-inventory.md), and [NetBSD 11.0 sgimips inputs](../lab/netbsd-11.0/README.md) have been downloaded and verified. The [guest lab](../lab/indy-netbsd/README.md), [installation record](results/2026-10-29-indy-netbsd-install.md), and [debugger/probe results](results/2026-10-30-netbsd-debugger-probe.md) retain the configuration, commands, evidence, and unresolved emulator issues. Use the [development setup checklist](ROADMAP.md#development-setup-checklist) for the remaining work.

Confirmed project requirements:

- Run on real SGI hardware.
- Use Indy emulation for initial implementation and testing, then qualify physical machines.
- Use NetBSD as the underlying operating system.
- Preserve the IRIX desktop.
- Support selected legacy IRIX applications alongside maintained software.
- Use the original IRIX installers and package hooks to add applications to Icon Catalog.
- Bootstrap the desktop by importing already installed applications and their existing Icon Catalog registration from the user's IRIX image; qualify installer support afterward.
- Give ordinary users native homes under `/usr/people/<username>`; IRIX root sessions use `/`.
- Keep planning and execution documents in this repository.

Hardware available for testing: Indy, Indigo2, and Octane. Exact CPU, graphics, RAM, and installed IRIX versions remain to be inventoried. Fuel is a possible later target; access to one has not been established.

## Planning documents

- [Feasibility and platform choice](FEASIBILITY.md): comparison of approaches, existing work, hardware support, and sources.
- [Proposed architecture](ARCHITECTURE.md): compatibility boundaries, original desktop preservation, graphics, and application integration.
- [Execution roadmap](ROADMAP.md): experiments, dependencies, acceptance criteria, and unresolved choices.
- [Fork development](FORKS.md): the consolidated IRIS and NetBSD `xiri` branches, pinned worktrees and reproduction rules.
- [IRIX software and user homes](IRIX-SOFTWARE.md): original installers, xmahjongg/Freeware acceptance and the native account layout.
- [IRIX resource checklist](IRIX-RESOURCES.md): extracted image assets, runtime evidence, remaining resources and native session state.
- [Indy emulation environment](EMULATION.md): IRIS versus MAME, build and image prerequisites, development loop, and qualification gates.

## First milestone

The NetBSD development loop now reaches an automated probe: installer, installed guest, host-built kernel, debugger breakpoints, and a bounded smoke test. The [kernel build script](../scripts/build-netbsd-kernel.sh) retains debug symbols; the [probe harness](../scripts/probe-netbsd.py) uses fresh disk copies and passes in CI and ordinary IRIS execution with the R4400 profile. [Repeated disk and network integrity tests](results/2026-10-30-netbsd-io.md) also pass in both modes, using the IRIS fork. [Snapshot tests](results/2026-10-30-netbsd-snapshots.md) now pass in both modes after a RAM-map restore fix on `xiri/netbsd-snapshots`. The current transfer profile uses HTTP or 1024-byte NFS requests; fragmented NFS corruption and the earlier installer HTTP stall remain open. [NetBSD X/Newport display and input](results/2026-10-30-netbsd-x11.md) now pass in both modes with software rendering and an IRIS keyboard-controller fix. The later framed-console/XAA cycle qualifies RGB24 drawing at 1280×1024; performance measurements remain open. MAME provides an independent comparison and fallback and has not yet been tested by this project.

The [historical `COMPAT_IRIX` audit](results/2026-10-30-irix-compat-audit.md) led to an opt-in personality on the NetBSD fork. Bounded ELF loading, runtime queries, and mapping now support the first successful unmodified vendor application: [IRIX asa runs its filter](results/2026-10-30-irix-o32-dispatch.md), using the original libc and rld. The `xiri/irix-o32-dispatch` branch adds checked indirect calls, the actual page-size query, and non-fixed mapping hints. The [lab](../lab/irix-o32/README.md#vendor-asa-execution) checks the output against original IRIX, as root and as an ordinary user, alongside the earlier runtime and static regressions in both emulator modes. This is a bounded o32 application path. A separate [64-bit native baseline](results/2026-10-30-netbsd64-native.md) now boots the LP64 kernel and tests native o32/n32/n64 execution after firmware-call and emulator TLB fixes. The [LP64 personality extension](results/2026-10-30-irix-lp64.md) now runs unmodified n32 echo alongside o32 asa, using explicit ABI marshalling, ELF32 auxiliary data and bounded heap growth. Both programs retain their original libc/rld and pass as root and an ordinary user. The [dual-ABI lab](../lab/irix-lp64/README.md) retains loader, dispatch, heap, native and original-IRIX comparisons; the same source also preserves the established 32-bit-kernel regression route.

The [desktop startup audit](results/2026-10-30-irix-desktop-startup.md) resolved their library closures and recorded the first blockers: an unsupported TCP socket call for Toolchest, and a 4 KiB-aligned library mapping plus relocation requirements for 4Dwm. The [initial TCP implementation](results/2026-10-30-irix-tcp.md) now creates sockets, sets options, transfers data and reproduces connection refusal. The [getsockname](results/2026-10-31-irix-sockname.md) and [getpeername](results/2026-10-31-irix-peername.md) extensions now let Toolchest query both addresses after connecting to native Xvfb. The [X-client startup interfaces](results/2026-10-31-irix-xconnect.md) now let unmodified Toolchest complete X setup and send processed requests.

The [legacy recvmsg checkpoint](results/2026-10-31-irix-recvmsg.md) now receives a 32-byte X reply and preserves the measured IRIX buffer-fault behavior. The [follow-up diagnosis](results/2026-10-31-irix-toolchest-session.md) proves that the empty environment causes Toolchest to pass a null `HOME` value to `strcpy`. Supplying `HOME` avoids that fault. The [select checkpoint](results/2026-10-31-irix-select.md) adds distinct-descriptor counting, guarded fd sets and timeouts, including delayed TCP data/EOF. It has two explicit limits: nfds above 1024 is rejected, and invalid selected descriptors receive EBADF even where IRIX ignores the tested high bit. The [xstat adapter](results/2026-10-31-irix-xstat.md) supplies pathname metadata. The [fxstat adapter](results/2026-10-31-irix-fxstat.md) now supplies descriptor metadata: Toolchest requests the correct app-defaults size, reads the full menu, and avoids the earlier allocator SIGSEGV. The [SIOCNREAD adapter](results/2026-10-31-irix-siocnread.md) now supplies measured byte-count/EOF behavior, and resource-enabled Toolchest renders its menu and passes 60-second visibility/Expose-redraw checks under both identities. The [resource/input checkpoint](results/2026-10-31-irix-toolchest-input.md) adds original keysyms and explicit SGI colors, with mouse posting, keyboard traversal, submenus and Escape checks. Application launches and broader event/session behavior remain unqualified.

The [ELF-map relocation checkpoint](results/2026-10-31-irix-elfmap-relocation.md) clears the libXmu/libXaw collision: original analog and digital xclock windows now render under both identities in CI and ordinary IRIS. The mapper passes 576 focused checks. The [time checkpoint](results/2026-11-01-irix-time.md) now supplies both calls: analog/digital clocks show current time, advance and redraw in both modes. [The PNG](results/images/2026-11-01-irix-xclock-time.png) shows the digital clock.

The [winterm fault capture](results/2026-10-31-irix-winterm-fault.md) identifies a null font object in `tuFont::getWidth` and actual unsupported `access` calls for staged locale/app-defaults files. The [access adapter](results/2026-10-31-irix-access.md) now clears this failure. The subsequent [PTY checkpoint](results/2026-10-31-irix-pty.md) supplies native allocation, device identities and slave permissions. The [process checkpoint](results/2026-11-01-irix-process.md) adds fork and child waits. The [shell checkpoint](results/2026-11-01-irix-shell.md) now runs NetBSD `/bin/sh` inside original xwsh through the unchanged winterm launcher, with real X keyboard input, a command-created marker, native session checks and descendant cleanup. [The PNG](results/images/2026-11-01-irix-winterm-shell.png) shows the prompt and command output. The [4Dwm follow-up](results/2026-11-01-irix-4dwm.md) now manages windows alongside Toolchest and the working terminal, with session saving disabled. Broader desktop services remain open; the later time checkpoint also qualifies bounded xclock updates.

The [resource checklist](IRIX-RESOURCES.md) tracks required image assets and remaining gaps; its [information sources](IRIX-RESOURCES.md#irix-information-sources) include the IRIX7 technical-publications archive and SGI desktop manuals. The [user-supplied original desktop capture](IRIX-DESKTOP-REFERENCE.md) supplies our visual reference. With Toolchest rendering observed, the [desktop acceptance plan](ROADMAP.md#milestone-3-original-desktop-proof) uses the supplied SGI interface guidelines to qualify the complete environment.

The [expanded desktop attempt](results/2026-11-01-irix-desktop-components.md)
adds original fm, bgicons and Icon Catalog to the session. The
[limit-query and executable-alignment fixes](results/2026-11-01-irix-rlimit.md)
now clear their initial startup blockers, with 4,760 NetBSD limit records and
280 loader executions passing. The [AUTORESRV follow-up](results/2026-11-01-irix-mmap-autoresrv.md)
now clears pthread-table allocation through native demand mappings.
[Measured pthread initialization](results/2026-11-01-irix-init-threads.md)
also passes, including native signal-mask synchronization and fork/exec state.
[Measured directory creation](results/2026-11-01-irix-mkdir.md) now clears
the following session-directory blocker, with 3,200 records and 1,540 native
filesystem effects verified. The [desktop retry](results/2026-11-01-irix-desktop-mkdir.md)
opens Icon Catalog's empty fallback page; system pages were not staged in that test, so
emptiness alone is not a compatibility failure. `bgicons` exits zero. The subsequent [pipe adapter](results/2026-11-01-irix-pipe.md) passes
220 exact reference comparisons and 44 native/vendor controls. The
[earlier desktop retry](results/2026-11-01-irix-desktop-pipe.md) rendered a
FileManager window but looped on select EINVAL, while CI capture timed out.
The later [desktop service repair](results/2026-11-02-desktop-services.md)
now lists native files and catalog entries. Full file operations, actions and
desktop/session behavior remain pending.

The user-provided [IRIX 6.5.22m reference](../lab/irix-reference/README.md) now boots to a shell and runs native asa/echo probes. Its 4Dwm and Toolchest are n32; native ldd confirms the inventoried library paths, and both programs reach a controlled TCP connection refusal on IRIX. Reference XFS alerts, a clean graphical session, later runtime modules and session services still need investigation. See the [prerequisites](EMULATION.md#prerequisites-and-current-gaps).

NetBSD is the chosen foundation. The experiments will determine the required compatibility work and supported configurations. Octane requires a NetBSD porting effort, using existing open-source implementations as hardware references. See the [platform decision](FEASIBILITY.md#platform-choice).

The [4Dwm loader checkpoint](results/2026-11-01-irix-elfmap-subpage.md) now handles the two 4 KiB data boundaries and passes 750 mapping/limit checks. The [fixed/local mmap checkpoint](results/2026-11-01-irix-mmap-local.md) now also clears GL initialization, with 660 mapping cases and native page-zero controls. The [measured PRDA checkpoint](results/2026-11-01-irix-prda.md) now clears that libc fault, with 80 executions / 180 records plus fork and native-exec controls. The [4Dwm session](results/2026-11-01-irix-4dwm.md) now passes reparenting, pointer focus, key delivery and dragging alongside Toolchest and a working winterm shell. Session saving is explicitly disabled; desks, restoration and complete desktop services remain open.

The [4Dwm PNG](results/images/2026-11-01-irix-4dwm-shell.png) shows
original decorations, Toolchest and the working winterm shell. This is an
initial session: saving/restoration and startup repeatability remain open.

The supplied [May 2004 Freeware media](results/2026-11-01-irix-freeware.md)
contains four CD sets and 489 distinct package names. The selected first
application is xmahjongg 3.6.1. The [installed-image path](results/2026-11-01-irix-installed-desktop.md)
now takes priority: import its existing executable, game data and **Freeware**
registration. Original `inst` and its `iconcatalogedit` hooks remain later
installation work. The [software plan](IRIX-SOFTWARE.md)
also defines persistent `/usr/people` homes shared by native and IRIX programs.

The [installer/home probe](results/2026-11-01-irix-installer.md) now verifies
native and IRIX access to one `/usr/people` home, including cold-boot
persistence. The [shared-mapping checkpoint](results/2026-11-01-irix-mmap-shared.md)
clears the installer's failed-map crash. The [bounded sproc checkpoint](results/2026-11-01-irix-sproc.md)
now passes 340 executions, 600 records and 44 controls across both kernels.
The [F_DUPFD checkpoint](results/2026-11-01-irix-dupfd.md) adds the
installer's missing descriptor allocation, with 420 exact records and 220 pipe
regressions passing. The [installer retry](results/2026-11-01-irix-installer-dupfd.md)
connects its helper's stdout/stderr. The [time checkpoint](results/2026-11-01-irix-time.md)
now passes 480 ABI records and advances original xclock. The [installer time retry](results/2026-11-01-irix-installer-time.md)
receives successful time calls but still times out. The
[helper trace](results/2026-11-01-irix-installer-helpers.md) identifies its
embedded bootstrap and qualifies four native utility aliases in the lab.
The bootstrap then exits zero, while the parent leaves it unreaped at that
checkpoint. The [signal follow-up](results/2026-11-01-irix-signal.md)
now qualifies the measured handler and wait-any subset, but the installer
has not been retried. Native `stat -qd` remains incompatible.
Distribution reading,
installation, the Freeware catalog action and graphical login persistence remain open.
