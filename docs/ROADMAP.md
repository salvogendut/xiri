# Xiri execution roadmap

Updated 2026-12-18. The current image runs the original 4Dwm desktop,
Toolchest, Icon Catalog, File Manager, winterm and xclock on NetBSD/Xorg with
accelerated Newport. Catalog launching, running-icon feedback, backdrop,
desktop icons and logout pass bounded checks; the latest xmahjongg texture
repair passes native pixel comparisons and desktop interaction checks.
Compatibility and desktop behavior remain incomplete. See the
[current overview](../README.md), [rendering evidence](results/2026-11-03-newport-xmahjongg.md)
and [historical checkpoints](HISTORY.md).

## Next deliverables

Qualify each new Xiri installation by installing the native XiriBSD ISO on
a blank disk, booting from disk and running `xiriprep` as root for the
intended user. Compare the result with the working desktop for the same
IRIX release. [Standard installation](XIRI-INSTALLATION.md#standard-installation) ·
[Reference desktops](results/2026-11-27-indy-saver-install.md)

The [revision 08 native Indy installer](results/2026-12-17-indy-installer-08.md)
includes `xiriprep` with both `--cds` for original media and `--source`
for installed IRIX images. The CD path prepares
[SGI Software Manager](XIRIPREP.md#install-software-from-4dwm).
The matching donor installations can add it with `--software-cds`.
New accounts receive `wheel` and `operator` on confirmation.
The selected `wheel` account now gets
[desktop shutdown](XIRIPREP.md#allow-desktop-shutdown-for-an-existing-account)
by default. The first import calls for a reboot. Verify
[SGI Clock in DesktopTools](XIRIPREP.md#verify-sgi-clock) on both paths for
6.5.22f and 6.5.30f. Blank-disk installs imported
both reference donors, restored 4Dwm preferences across login and kept ctwm
for a second account. Both prepared Indys also passed a native kernel,
module and runtime update, interrupted recovery and rollback while keeping
their desktop preferences. [Fresh-install results](results/2026-11-27-xiriprep-desktop.md) ·
[Update and rollback qualification](results/2026-11-27-xiriprep-system-update.md)

1. Continue qualifying Indy media applications. Both releases play an audio
   CD from the desktop. The original SGI player also plays digital audio when
   root grants its open process the lowest NetBSD round-robin priority.
   Double-clicking the disc opens the NetBSD selector for ordinary playback.
   [SGI CD Player qualification](results/2026-11-28-indy-cdplayer.md)

   SGI Sound Editor records the Indy microphone, saves an AIFF, reopens it
   and plays it through HAL2 on both releases. SGI `sfrecord` and `sfplay`
   also pass, including selectable stereo input. Native capture passes during
   simultaneous playback. On both releases the desktop microphone opens
   SGI Media Recorder, saves an AIFF in the user's home and replays the
   measured tone through SGI `sfplay`. The 6.5.30f microphone action uses
   the recorder's audio-only menu. On the 6.5.22f Indy, native capture delivers
   moving frames. The desktop displays the SGI camera icon when an IndyCam is
   attached, and the original Video Panel controls its gain. Both SGI ABIs can
   now map a frame captured from native VINO in a digital-media pool. Each local
   account can attach to its own pool and queue through the boot-time SGI
   server. SGI `vidtomem` has written two 640×480 images. Video In displays moving IndyCam frames from both
   Icon Catalog and Video Panel. The SGI recorder saves video-only QuickTime movies and
   records stereo sound with the IndyCam from both desktop icons using the default
   HAL2 clock. On the synthetic IndyCam test, Camera recorded 28.7 frames/s
   and Microphone → IndyCam recorded 29.3 frames/s. A window restored by 4Dwm previewed live video
   and exported stereo at 29.6 frames/s. The recorder's Play button replays the saved picture and stereo
   sound in its own window. [Playback checks and screenshot](results/2026-12-04-indy-recorder.md#playback-inside-sgi-media-recorder)
   [Recording settings, measurements and reproduction](results/2026-12-04-indy-recorder.md#stereo-movie-frame-rate)
   [Live preview checks](results/2026-12-02-indy-live-preview.md)
   [Still-capture results](results/2026-12-02-indy-sgi-stills.md) The 6.5.30f O2 donor uses a different interface.
   [Camera icon and panel](results/2026-12-02-indy-camera-desktop.md) ·
   [Original IRIX frame-buffer trace](results/2026-12-02-indy-video-frame-pools.md)
   [Indy capture review](results/2026-11-29-xiribsd-vino-review.md) Media Recorder's adjustable
   screen selector also needs real overlay drawing on Newport/Xorg.
   For DAT, try `datman` and `datplayer` with a scratch tape.
   [Indy video capture handover](INDY-VIDEO-HANDOVER.md) ·
   [Desktop microphone, screenshots and update disc](results/2026-11-28-indy-recorder-overlays.md) ·
   [Sound Editor recording and replay](results/2026-11-27-indy-soundeditor.md) ·
   [Shared-file growth and SGI clients](results/2026-11-27-indy-autogrow.md) ·
   [Two-track playback and SGI comparison](results/2026-11-27-indy-cd-audio.md) ·
   [Optical media checks](results/2026-11-27-indy-cdrom.md) ·
   [Microphone measurements](results/2026-11-27-indy-microphone.md) · [Indy device checks](results/2026-11-27-indy-media-devices.md) · [MediaTools inventory](ICON-CATALOG.md#mediatools-22)
2. Keep a third-party donor in installer acceptance alongside the project's
   two original-media installations. The first external case is the SuperIRIX
   6.5.22m Indy. Seek a separately sourced 6.5.30f disk for the same check.
   [Donor inputs and results](results/2026-11-27-owner-donors.md)

## Desktop qualification

Both Indy installers can add the release-matched SGI Mozilla browser. The clean
CHDs open public HTTP pages by hostname from Icon Catalog on the first login.
Modern HTTPS and broader browser compatibility remain open.
[Installer and images](results/2026-11-25-mozilla-installer.md) · [Web access qualification](results/2026-11-25-mozilla-http.md).

The [desktop-preferences cycle](results/2026-11-06-desktop-preferences.md)
restores each user's backdrop, colour scheme, focus policy and window movement
settings. Two distinct profiles pass logout/login and reboot checks, including
native pointer tests and matching backdrop pixels. Xmahjongg now launches on
demand. The [colour follow-up](results/2026-11-06-desktop-colours.md) resolves
SGI names and qualifies the original Solid picker in its X11 mode, including
two users' saved colours across logout and reboot. The
[saved-session cycle](results/2026-11-06-desktop-sessions.md) enables original
continuous/explicit saves and restores supported windows and layouts. The
[shutdown follow-up](results/2026-11-13-shutdown-sessions.md) saves active
desktops before xdm stops for `shutdown -r now` or `shutdown -h now`. Direct
`reboot`, `halt` and `poweroff` bypass the shutdown hooks; log out first when
using those commands. The [File Manager cycle](results/2026-11-13-file-manager.md)
adds local create/rename/copy/move, discard/recover and emptying for both users,
with 720 paired filesystem records. The
[filesystem follow-up](results/2026-11-14-file-manager.md) adds symlink and
timestamp adapters, 328 ABI records and a fresh two-user GUI qualification
for cross-filesystem moves, collisions, permissions and native file changes.
Remote filesystems, full-disk failures, broader application restoration,
other control panels and backdrop formats remain separate.

The [clipboard cycle](results/2026-11-13-clipboard.md) qualifies text exchange
between native xterm, original winterm and original gedit on the current CHD.
All 19 exact payload checks pass, including multiline/Latin-1 text, INCR in
both directions and separate PRIMARY/CLIPBOARD ownership. Two IRIX accounts
and native ctwm pass fresh-selection and logout-reset checks. No kernel or
runtime change is needed. Full Unicode, clipboard history, image/rich-text
formats and host-machine clipboard integration remain separate work.

The [document integration cycle](results/2026-11-13-documents.md) restores
the original Utilities panel's saved environment at login and adds native
NetBSD application Open/Drop rules. The [guide](IRIX-DOCUMENTS.md) separates
document Open, application-icon Drop and running-window protocols. The
[drag-and-drop follow-up](results/2026-11-13-dragdrop.md) adds a per-user
SGI-to-XDND adapter and corrects gedit's stale `-f` action. GIMP's URI reader
still needs separate application work for escaped filenames. Broader handlers
and printing remain deferred. The new drag-and-drop CHD passes cold gedit
checks under both users, a running GIMP PNG drop, cancellation and source
preservation, plus full desktop qualification with 345 text comparisons and
three winterm checks. The preceding document cycle separately qualifies
per-user editor settings and native application-icon drops.

The [windows/desks cycle](results/2026-11-13-desks.md) adds the missing original
Desks Overview executable behind **Desktop → Extra Desks**. Fresh-CHD checks
pass title-bar and keyboard controls, desk creation and window transfer,
separate users, saved geometry, and active-desktop reboot. Click-to-focus
enables forward/reverse keyboard navigation; pointer focus retains its
original behavior. See the [window and desk guide](IRIX-WINDOWS.md).

The agreed target remains the full original IRIX desktop on NetBSD and X.org,
with modern software running natively. The [repository/workflow cleanup](results/2026-11-03-workflow-cleanup.md) is
complete: the maintained `./xiri` commands and both desktop checks are qualified.
The [first module milestone](results/2026-11-03-irix-module.md) now passes
on the Xiri fork, including a desktop without built-in IRIX support. The
[new manual CHD](results/2026-11-03-irix-module-image.md) packages that kernel
and module and passes graphical boot, repeated desktop/logout, accelerated
rendering and a fresh catalog launch from disk. The maintained
[service/session runtime](../runtime/README.md) now passes its
[qualification](results/2026-11-03-xiri-session.md), and native
[xdm integration](results/2026-11-03-xiri-xdm.md) now passes normal xiritest
login and a separate native user's standard ctwm session. The [xdm CHD](results/2026-11-03-xiri-xdm-image.md)
now packages both runtime cycles and passes direct-disk login, logout/relogin
and catalog checks. Earlier images remain regression baselines.

The [winterm reliability cycle](results/2026-11-03-winterm-reliability.md)
adds measured PTY window sizing and SIGCHLD NOCLDSTOP handling to the module,
plus a native shell handoff that preserves the terminal's dimensions. Paired
original-IRIX/NetBSD checks pass 248 ioctl observations and 24 child-exit
signal/frame controls. Foreground resize and normal terminal exit now work;
the intermittent font collapse now reproduces in both native and IRIX Xlib
against Xorg's scalable IBM Courier face. A session resource default selects
the existing SGI Screen bitmap font; later font cycles below select bitmap
Courier and fix the native Type1 cause. The later job-control cycle qualifies
continued-child notification policy, IRIX nanosleep and real shell jobs;
broader terminal workloads remain open. The extended font
diagnostic also captured repeated characters during XTest input; investigate
that separately without attributing it to concurrency before a controlled
comparison. Its failed input attempts are excluded from terminal acceptance.

The [GIMP cycle](results/2026-11-03-irix-gimp.md) adds full-mask signal
registration with paired o32/n32 checks and imports the original setup/data/
plug-in resources. GIMP now paints, saves/reopens matching XCF and PNG files,
quits normally and launches from Freeware as xiritest. Follow-ups are the
larger images/tile swapping and
individual plug-ins. Shared-memory transport currently uses its fallback.
The replacement manual CHD has separate boot/session acceptance.

The [catalog startup survey](results/2026-11-03-irix-catalog.md) now attempts
all 124 distinct program targets selected from the 166-entry inventory.
The [application checklist](ICON-CATALOG.md) preserves all 17 system pages
and the empty user Blank page. The bottom-right page menu exposes all 18.
Nine launch targets reproduce busy processes without a window; three invoke
GNOME Terminal. Acrobat initially lacked its Reader installation, while Freeware NEdit
launches through the catalog and accepts text but fails to save. These remain
separate from functional passes. Interrupted X queries and compview's failed
cleanup tracking are retained explicitly; all disposable guests are stopped.

The [GNOME follow-up](results/2026-11-04-irix-gnome.md) identifies gedit's
ORBit Unix-listener loop. The candidate module implements the measured
pathname-stream subset; original GNOME VFS modules and editor resources then
let gedit edit, save/reopen and overwrite a document and launch through the
catalog. Image decoding/help and broader plug-ins remain open. Preference
persistence is covered by the later cycle below.
All eight other formerly busy targets now reach windows/dialogs and become
idle in the repeated bounded check. Evolution needs its default-user tree;
the three terminal routes fail during child/login setup; Balsa setup is
partly blank; Glade opens with OAF/preferences warnings; Gnumeric needs its
GNOME print fonts; XChat reaches a first-run notice. None is a functional
pass merely because a window now appears.

The [terminal cycle](results/2026-11-04-irix-terminal.md) traces that generic
login error through missing socketpair, the absent original PTY helper,
PTY ownership and libc's master check. The candidate adds one-descriptor
legacy transfers and reaches the original IRIX shell. Basic typed commands,
home-directory file creation and `exit` work. The subsequent
[termios cycle](results/2026-11-04-irix-termios.md) qualifies 864 attribute
observations and 64 controlling-terminal/session observations against original
IRIX. Its original shell recognizes an interactive terminal and passes prompt,
command, Ctrl-C, foreground resize and normal-exit checks. The later
job-control cycle also qualifies stop/resume and background jobs. The glynx and
Midnight Commander wrappers still need their missing `lynx` and `mc` program
trees; their shared terminal startup is not application support.

The [preference cycle](results/2026-11-04-irix-preferences.md) now qualifies
256 paired rename observations and 16 namespace controls. GNOME Terminal,
gedit and GIMP settings survive normal exit/relaunch; GIMP preserves an exact
backup. The [Acrobat cycle](results/2026-11-04-irix-acrobat.md) imports the
complete original package and supports its measured legacy ELF layout, with
514 loader/mapping executions. Reader displays a PDF, changes page/zoom,
reopens it and exits normally; catalog launching works but its running-icon
feedback remains unresolved. The [cumulative CHD](results/2026-11-04-irix-acrobat-image.md)
now packages these changes and passes cold application, full-screen xdm,
both user desktops, recovery, catalog and clean-shutdown checks.

Per the user's 2026-11-04 priority change, defer individual application repairs
and first qualify system stability. The [native stability probe](../lab/system-stability/README.md)
repeats X input, child supervision, both user desktops, logout and clean halt
with diagnostics that distinguish transport, process and kernel failures.
Preserve the survey's native child-control stalls, failed batch halt and the
Acrobat image's transient native input timeout as evidence; require a
reproduced cause and tested correction before closing each observation.
The [system cycle](results/2026-11-04-system-stability.md) has also reproduced
and corrected native NetBSD32 CD9660 ownership/mask translation; that cause is
separate from the earlier stalls. The corrected core passes 158 CD checks.
Two cold boots pass 1,200 native input cycles, 160 child-launch cases, both
user desktops and active-desktop shutdown, including a candidate run with
96 MiB held by an independent process and measured paging. The intermittent
older failures were not reproduced in that first cycle. The
[replacement-image cycle](results/2026-11-04-system-stability-image.md) now
packages the corrected core and passes full-screen xdm, both desktops,
recovery, rendering, catalog and clean halt. Its application gate reproduces
the native XTest timeout at `button-sync`, including a shorter capture/click
test. A stopped-client diagnostic also reaches that alarm, but native GDB
crashes during inspection; later procfs reads do not establish the earlier
cause. The [follow-up](results/2026-11-04-xorg-scheduling.md) now captures that
state at the alarm: the release is ready, while a higher-priority client
continues QueryPointer requests. Round-robin Xorg dispatch avoids the stall.
The selected replacement passes 60 native query-loop controls, six complete
Acrobat sequences, GNOME Terminal, CD9660 and both-user session/shutdown gates;
a separate reduced replay passes 60 capture/focus cycles. Keep the original
failures, fixture exclusions and normal shell-zombie observation distinct.
Native child-control stalls and the earlier catalog halt remain open system
work. The Type1 cause is addressed by the later cycle below.

The [2026-11-05 font/menu cycle](results/2026-11-05-newport-text.md) reproduces
blank disabled Toolchest labels and native Xft/Render glyphs as a Newport
software-fallback refresh failure. The corrected xsrc driver passes all
69 native text cases and the existing texture regression with XAA enabled.
Explicit NetBSD bitmap Courier restores larger winterm text close to IRIX's
original appearance, without importing another font. That cycle retained the
separate scalable Type1 failure. Its image passes cold xdm,
both users, three winterm starts/resizes, 345 text comparisons, catalog launch
and clean halt. A separate menu replay shows all 93 labels in the six top
menus and four cascades, including 41 disabled labels. The preceding scheduler
image and manual state remain preserved.

The [Type1 follow-up](results/2026-11-05-type1-scaler.md) now fixes native
MIPS signal-return FPU state loss. All sixteen signal cases fail on the old
core and pass with the correction, alongside eight no-signal controls.
The corrected core also passes 200,000 arithmetic conversions, 560 font
operations, 24 original IRIX FPU records and an explicit Type1 winterm
input/resize/exit check. The IRIX module, font libraries and bitmap desktop
default remain unchanged. Other scalable faces, native n64 and physical
hardware remain separate qualification work. The
[replacement CHD](results/2026-11-05-type1-image.md) now passes cold xdm,
both desktops, 345 text comparisons, winterm, catalog and clean halt, and is
selected for manual testing. The preceding fonts image and state are retained.

Other shared-system candidates are common IRIX filesystem/timing/job-control
interfaces and general
deployment beyond the current test account and custom core hooks. Select the
following cycle from measured impact after the font/menu and FPU results. Keep NEdit file
creation and the missing Lynx/Midnight Commander payloads queued for the later
application pass. Keep Acrobat's
wrapper execution feedback, broader PDF use and print/browser integration
as separate follow-ups.
For each repaired entry qualify catalog double-click, running-icon feedback,
a useful operation, persistence and normal exit with child cleanup. Continue
through the document/web handlers and unresolved registrations. Keep missing
resources, unsupported interfaces, hardware requirements, slow startup and
crashes distinct; startup UI alone does not qualify application support.
Investigate the survey's native child-control stalls and batch shutdown
failure alongside compview's tracking failure; retain the failing runs rather
than attributing these symptoms to an individual application without evidence.

The completed process/job-control cycle follows the user's 2026-11-05 order:
first measure and implement IRIX stop/continue notifications, child waiting
and nanosleep; then qualify real shell foreground/background jobs and cleanup;
finally revisit the retained native child-control stalls and catalog-batch
shutdown failure on the corrected baseline. Successful bounded tests do not
close an earlier unexplained hang without evidence of its cause.
The [sleep/wait/group interfaces and real terminal jobs](results/2026-11-05-irix-job-control.md)
now pass their focused qualification, including the original IRIX shell,
logout with active jobs and a separate native-user login. The final-module
regressions also pass. Paired old/new 22-target catalog batches complete with
verified cleanup and clean halt; the historical stalls remain unreproduced.
A separate native multi-child test reproduced a shared NetBSD wait-accounting
defect; its fix and before/after tests are isolated in the
[native wait lab](../lab/native-wait/README.md). The new native tests fail on
the unfixed core and pass unchanged on the fixed core under both identities.
The [final CHD](results/2026-11-05-native-wait-image.md) passes cold desktop,
font, shell-job and cleanup checks plus the same 22-target catalog batch,
and is now selected for manual testing. The earlier Type1 and intermediate
job-control images remain preserved.

The [process-tracking follow-up](results/2026-11-05-process-tracking.md)
passes 3,072 independent native child lifecycles and 16 installed-supervisor
scenarios across the old GIMP and current native-wait images. Compview's
paired replays now verify cleanup and halt, while the first X query still
times out and later queries recover. This separates the current query symptom
from the historical tracking failure without explaining that earlier failure.
The maintained fixture requires orphan reparenting and compares events with
pipe-published identities. No kernel/runtime change or new image is warranted
by these passes. Keep the historical tracking/bootstrap/shutdown observations
open; a recurrence needs simultaneous notification, identity and teardown
evidence. Individual application fixes remain deferred.

The [cleanup-deadline cycle](results/2026-11-05-cleanup-deadline.md) now
reproduces a separate runtime defect: a delayed signal return can leave a
real child-exit notification queued when the guard declares failure. A final
nonblocking event/reap check corrects five measured false failures without
extending the grace period. Seven deadline scenarios, 1,536 native child
lifecycles and eight existing supervisor scenarios pass. A deliberately live
child still fails cleanup, and unrelated same-user processes survive.
Remaining-identity, queue and native-state diagnostics are now recorded on
deadline failure. The historical compview/bootstrap/halt observations remain
unexplained; this injection does not establish their cause.

The [cleanup candidate image](results/2026-11-05-cleanup-image.md) passes
cold desktop, font, job-control, both-user logout and clean-halt checks.
It remains unselected because the added 96 MiB pressure gate fails. Native
sleep timeouts occur on both candidate and preceding images; the latter
captures the correct 200 ms request at native libc's nanosleep return.
A separate candidate run reports valid 25-descendant cleanup, then fails
a shell postcheck. The [native paging investigation](results/2026-11-05-native-paging.md)
now traces that assertion, controls its exit/reap race, and locates long
software-encrypted pageout batches in the native page daemon. A separate
big-endian swap-encryption sysctl defect is corrected and tested before/after.
The final candidate passes the full pressure workload and forced encrypted
swap readback with the original watchdog and exact ownership requirements.
A separate startup kernel crash keeps its CHD unselected; evidence is retained
and further investigation is deferred at the user's request. A traced capture also reproduces
a stale greeter frame that an explicit frame wait refreshes to the actual
desktop; the separate cold-image visual gate remains required.
That cold gate now passes from the packaged candidate, including fonts,
native ctwm, IRIX sessions, shell jobs, catalog launch and clean shutdown.

The [multi-user cycle](results/2026-11-05-multiuser.md) now removes FAM's single
configured IRIX-user restriction. Two ordinary IRIX accounts pass xdm login
switching with private homes/session state, while a separate native account
retains ctwm. Concurrent FAM clients use their own native UID and groups,
including supplementary groups. Boot-generated IRIX lookup tables follow
native account administration without copying passwords. The selected CHD
retains the native-wait core/module and needs no new kernel hooks.
Individual application fixes and native IRIX clogin integration remain later
work.

## Indy ControlPanels

- [x] Compare Catalog and winterm launches for Display, Sounds, Audio Panel and Screen Saver on 6.5.22f and 6.5.30f. Verify native blanking and panel dismissal. [Results](results/2026-11-26-indy-controlpanels.md).
- [x] Enable the Indy's HAL2 board in the graphical bundle. Verify native mixer changes and writes to `/dev/audio` with both releases.
- [x] Restore the xlock presets from each release's donor and qualify standalone Qix animation and return to winterm on both Indys.
- [x] Trace the original Indy HDSP master and event devices. Qualify discovery, independent stereo gain and per-subscriber readiness on both release lines. [HDSP results](results/2026-11-26-indy-hdsp.md).
- [x] Exercise the SGI Audio Panel speaker slider against the HAL2 mixer and the Sounds panel's Key Click control against Xorg. Qualify the MIPS software conversion at digital silence. [Release checks](results/2026-11-26-indy-hdsp.md).
- [x] Play named desktop effects from the original default SoundScheme on the Indy. [Display and sound qualification](results/2026-11-26-indy-display-sound.md).
- [x] Play WAV and AIFF files through the original IRIX Audio Library on both Indys. Verify master gain to silence and restoration independently of SoundScheme. [Playback measurements](results/2026-11-26-indy-pcm.md).
- [x] Operate the original Audio Panel Mute box during a continuous stereo play and qualify first-login audio on clean 6.5.22f and 6.5.30f Indy installs. [Measurements and screenshots](results/2026-11-26-indy-audio-installer.md).
- [x] Upgrade existing v6 Indy desktops to audio-v7, roll back and reapply with saved user data, installed Mozilla and persistent speaker settings. [Both releases](results/2026-11-27-indy-audio-upgrade.md).
- [x] Refresh the open Audio Panel's Mute checkbox after a change made through native `mixerctl`. Both Indy releases pass graphical and stereo playback checks. [Measurements](results/2026-11-27-indy-mute-sync.md).
- [x] Package the matched Indy kernel and module with the XiriBSD xdm logo for both release lines and qualify the v7 update and rollback. [Installer and CHD checks](results/2026-11-27-indy-audio-v8.md).
- [x] Restore the SGI Screen Saver on both audio-v8 Indy desktops. Verify Qix from the Catalog, on inactivity and after a fresh xdm login with the saved user settings. [Repair and framebuffer checks](results/2026-11-27-indy-saver-repair.md).
- [x] Trace XSGIvc on a donor Indy and qualify the original Display panel against the active Newport timing on both releases. [Display and sound qualification](results/2026-11-26-indy-display-sound.md).
- [ ] Deferred by request. Revisit Newport display-mode changes and recovery from an unusable timing in a later cycle.
- [x] Support SGI xlock start/end events in Xorg. The original Qix Demo, idle activation, Space wake, disable and logout pass on both Indys. [Update and results](results/2026-11-26-sgi-screen-saver.md).

## Next packaging phase

The [reproducible installation](XIRI-INSTALLATION.md) supports a fresh
set of original CDs as well as an installed IRIX disk. Extend coverage to
other disc editions and physical drives. The first donor was an installed
IRIX 6.5.22 system built from original media.
The existing Prismatic/Instigator installation now supplies a
[verified 6.5.22f donor CHD](results/2026-11-14-irix-donor.md): combined disk/overlay
export, exact raw round trip, graphical cold boot, clean power-off and resource
comparison pass. The [versioned import profile](../profiles/README.md) now
produces byte-identical payloads and manifests in independent builds. Its
[NetBSD qualification](results/2026-11-14-irix-import.md) covers the imported
desktop, shell, File Manager, logout/relogin and a native ctwm account. The
current 6.5.22m manual-test CHD remains selected; its extra freeware applications
are not present in the original-media donor.
The [native package](NATIVE-PACKAGE.md) now builds independently of those images;
[6.5.22f guest qualification](results/2026-11-14-native-package.md) passes,
including repeat installation and preserved configuration. The separate
[6.5.30f donor and payload](results/2026-11-14-irix-6.5.30.md) now pass export,
native IRIX serial boot and reproducibility checks. The requested O2/R10000
NetBSD trial needed a corrected 64-bit cache alignment mask. The emulated O2
now boots from SCSI and passes the [disk and Ethernet checks](results/2026-11-23-o2-io.md). The [Indy/R5000 retry](results/2026-11-14-r5000-6.5.30.md)
now passes native login, xdm and the 6.5.30f core desktop with shadow cache
mode. The shared MIPS IV interpreter module also passes 6.5.22f regression
checks. Separate [manual preview CHDs](results/2026-11-15-irix-previews.md)
now package both tested disk states; their merged CHDs pass integrity checks,
as recorded in that earlier cycle. The [clean Indy installer and CHDs](results/2026-11-23-clean-indy-desktops.md)
now cover stock 11.0 userland, the 11.99.11 kernel/module, accelerated
Newport, native services and separate original-media 6.5.22f and 6.5.30f
payloads. Both targets pass interruption/resume and reinstall, then a cold
boot from the packaged CHD to full-screen 4Dwm and native ctwm through xdm.
Both Indy release lines also pass the [stock-kernel rollback test](results/2026-11-23-indy-kernel-rollback.md),
including a native-user write under 11.0 and a restored 4Dwm session that
loads the user's saved winterm colour. The [desktop removal and reinstall
procedure](NATIVE-PACKAGE.md#remove-the-desktop-and-return-to-native-netbsd) covers
stock native files, xdm, user homes and administrator edits.
[Dual-release removal results](results/2026-11-24-indy-desktop-removal.md)

The [in-place native helper update](NATIVE-PACKAGE.md#upgrade-native-helpers-on-an-installed-indy)
covers updates to existing commands. The [helper inventory migration](NATIVE-PACKAGE.md#add-or-retire-helpers-with-the-v3-account-update)
adds and retires commands while preserving site files. The
[v4 FAM update](NATIVE-PACKAGE.md#configure-the-fam-service-log-with-v4)
replaces the FAM startup script and packaged example while retaining
the site's active configuration. Other service migrations and physical
Indy qualification remain open.
[Indy helper migration results](results/2026-11-24-indy-helper-inventory.md)
and [FAM service results](results/2026-11-24-indy-fam-service.md).

The [v4 Indy images and recovery checks](results/2026-11-24-indy-v4-recovery.md)
cover a full filesystem during fresh font installation, service setup and
the v3-to-v4 update on both releases. Each clean v4 CHD has its own test
launcher. Additional payload selections, wider application coverage and
physical Indy testing remain open. The [v4 everyday-use checks](results/2026-11-24-indy-v4-use.md)
cover both clean Indy releases, a second IRIX desktop user and native ctwm.

- [x] Maintain a separate original-media **IRIX 6.5.30** installation/import
  process, with its own media pins, donor CHD, resource profile and Xiri acceptance
  results. Start from Prismatic's recorded O2/Octane 6.5.30f installations; retain
  6.5.22 independently. See the [separate workflow](XIRI-INSTALLATION.md#separate-irix-6530-workflow).
  Always produce both 6.5.22 and 6.5.30 versions, with separate profiles,
  qualification records and test CHDs. Donor/export/profile/reproducibility are
  complete; Indy/R5000 native boot and core desktop acceptance now pass with
  shadow cache mode. The shared Indy native package passes on both release
  lines, including fresh graphical boots of the clean CHDs. Broader 6.5.30
  application coverage remains open. See the [O2 boot record](results/2026-11-23-o2-r10000-boot.md) for IP32/N64.
  Share native artifacts only after checking both versions.

The user requested these deployment changes on 2026-11-03. The implementation
order was updated to prioritize the kernel module at the user’s request:

1. **Loadable IRIX personality: qualified on our fork.** The
   [module cycle](results/2026-11-03-irix-module.md) follows `compat_linux`
   for registration, dependencies and lifecycle. Boot loading, busy-unload
   refusal, unload/reload, the desktop and o32/n32 regressions pass on a
   kernel without the built-in personality. The export/relocation audit
   passes. The fork supplies `selcommon_kern`, `emul.e_sigmask` and
   `EMUL_NOCLDSTOP_CONT`. The [source audit](NETBSD-UPSTREAM.md) records
   these dependencies and the work a future upstream port would entail. Newport and
   other native platform drivers remain separate NetBSD components.
2. **Service/session ownership: qualified.** The maintained
   [`runtime/`](../runtime/README.md) packages boot services with rc.d and
   configuration, plus an unprivileged session on an existing X display.
   Its NetBSD descendant tracker replaces reserved-UID cleanup. Four desktops,
   both menu logouts, existing-X-server reuse, independent shell survival,
   groups/X authority, failed startup and service restart pass the
   [cycle checks](results/2026-11-03-xiri-session.md).
   The [multi-user extension](results/2026-11-05-multiuser.md) now replaces the
   original one-account FAM mapping with native client identities. The current
   image packages that extension; the earlier module image retains its old launcher.
3. **Ordinary-user login through native xdm: runtime and image qualified.** The
   [xdm checks](results/2026-11-03-xiri-xdm.md) preserve the authenticated UID,
   groups, HOME `/usr/people/xiritest`, working directory and native X authority.
   Three successful IRIX sessions, both logout menus, failed startup recovery,
   independent same-user shell survival and a separate native ctwm login pass.
   Xorg uses the explicit 1280×1024 accelerated Newport configuration.
   Native xdm owns the display; the client session leaves system services alive.
   The [Newport text correction](NEWPORT.md) now restores Xft glyphs with
   normal greeter resources, superseding the earlier rendering workaround.
4. **Original IRIX clogin later.** Once the xdm/session boundary is established,
   investigate clogin's authentication and service interfaces against original
   IRIX. Reuse the qualified session startup; do not assume the login binary is
   already compatible.

Acceptance requires repeatable installation/configuration and a fresh manual
CHD for the resulting deployment. The first module milestone is complete
on our fork and its [replacement manual image](results/2026-11-03-irix-module-image.md)
is qualified. The [xdm replacement CHD](results/2026-11-03-xiri-xdm-image.md)
now packages service/session integration and normal native login. It boot-loads
the module, starts system services and authenticates the desktop account through
xdm. A separate account retains the standard native ctwm desktop.
Continue application/desktop fixes alongside packaging without losing the
established regression coverage.

Active fork work is consolidated on [`xiri` in IRIS and NetBSD](FORKS.md).
Historical lab revisions remain pinned in detached worktrees.

The desired final delivery target, agreed on 2026-11-01, is a **loadable NetBSD
kernel module for the IRIX personality, modeled after `compat_linux`**. Use
NetBSD's Linux compatibility module as the reference for module structure,
registration, dependency handling, load/unload lifecycle and separation from
the foreign runtime. Xiri's runtime importer and desktop/session packages
remain separate user-space components. Both built-in and module builds now
have qualification on our fork. The November 24 deployment decision adopts the
`xiri` branch of NetBSD-xiri as the release kernel for both IRIX lines.
Running Xiri on an unmodified NetBSD kernel is deferred. See the
[module deployment boundary](ARCHITECTURE.md#components-and-deployment).

The user-reported display responsiveness gap is tracked in [Newport performance](NEWPORT.md). The IRIS RGB24 plane correction and Xorg texture correction now pass bounded accelerated rendering checks. The user reports a more responsive desktop; controlled performance measurements and broader graphics coverage remain open.

The [original-shell checkpoint](results/2026-11-02-irix-vendor-shell.md) and
[published shell image](results/2026-11-02-irix-shell-image.md) now run the
catalog command path and start winterm in HOME. The
[desktop behavior cycle](results/2026-11-02-irix-desktop-behavior.md) addresses
running-icon feedback, granite and filesystem/home/Dumpster icons before
xdm integration. Later cycles cover preferences, saved sessions and local
Dumpster operations; transient launch animation, broader GIMP behavior and the xosview RPC load average
remain application-specific work. The
[new manual CHD](results/2026-11-02-desktop-behavior-image.md) packages the
session/FAM changes and clearly labels xiritest as the desktop user, with
root retained as service launcher. Intermittent winterm startup/font-metric
behavior also needs investigation.

## Development setup checklist

The candidate host inventory, pinned IRIS CLI build, verified NetBSD inputs, guest installation, and host kernel build are complete. The R4400 guest reaches multiuser after a cold boot with the custom kernel, supports debugger breakpoints, and passes an automated probe. Repeated disk writes, cold-read integrity, and bidirectional network transfers pass in both execution modes; see the [I/O results](results/2026-10-30-netbsd-io.md). See the [installation record](results/2026-10-29-indy-netbsd-install.md), [kernel build record](results/2026-10-30-netbsd-kernel.md), and [debugger/probe results](results/2026-10-30-netbsd-debugger-probe.md).

Before starting implementation:

1. Sync this repository and inventory the selected build host's OS, CPU architecture, RAM, free storage and installed tools. Recheck capacity rather than relying on the earlier session measurements in the [emulation plan](EMULATION.md#inspected-session-environment).
2. Arrange storage for source, toolchains, object files, guest disks and snapshots. Retain the 30–50 GiB planning allowance and adjust it from actual usage.
3. Provision a debug-capable IRIS source build with a recorded Rust toolchain and native dependencies, plus NetBSD cross-build tools. Check the selected host's library compatibility before choosing any packaged emulator.
4. Use the [verified NetBSD 11.0 input baseline](../lab/netbsd-11.0/README.md) for the installer, sets, checksums and matching source. Use the supplied Indy PROM and [IRIX 6.5.22m reference image](results/2026-10-30-irix-vendor-baseline.md) for vendor and desktop experiments. The first native shell session works; investigate its XFS alerts and qualify MAME and graphics separately.
5. Preserve the [qualified o32/n32 application paths](results/2026-10-30-irix-lp64.md) while expanding toward the supplied n32 desktop. The LP64 kernel now runs unmodified asa and echo through their original runtimes, with 8 KiB page checks and the established 32-bit-kernel regressions. The [TCP path](results/2026-10-30-irix-tcp.md) and [socket-address queries](results/2026-10-31-irix-peername.md) now reach a controlled native X connection and both endpoint queries. The [startup-interface checkpoint](results/2026-10-31-irix-xconnect.md) now reaches completed X setup and processed requests. The [legacy recvmsg checkpoint](results/2026-10-31-irix-recvmsg.md) now receives an X reply and reaches a later SIGSEGV. The [session diagnosis](results/2026-10-31-irix-toolchest-session.md) now identifies a null `HOME` value passed to `strcpy`; an explicit environment avoids the fault. The [select checkpoint](results/2026-10-31-irix-select.md) implements the measured readiness and timeout subset, including unique descriptor counts and copyout faults, with an explicit 1024-descriptor cap and stricter invalid-descriptor policy. The [xstat checkpoint](results/2026-10-31-irix-xstat.md) adds measured pathname metadata for both ABIs and versions 2/3, including guards, permissions, namespace fallback and partial faults. The [fxstat checkpoint](results/2026-10-31-irix-fxstat.md) adds measured descriptor metadata and shares the serializer with xstat. With supplied resources, Toolchest now reads the correct app-defaults size and full menu without the earlier allocator SIGSEGV. The [SIOCNREAD subset](results/2026-10-31-irix-siocnread.md) is measured and implemented; Toolchest now renders its menu and remains alive in bounded tests. Sustained visibility and Expose redraw now pass under both identities. The [resource/input follow-up](results/2026-10-31-irix-toolchest-input.md) now separates color/keysym inputs and menu navigation. Next qualify supported application launches and broader timing/session behavior. The [winterm and font experiments](results/2026-10-31-irix-winterm-resources.md) establish native SGI font import and an original xwsh startup fault; the [fault capture](results/2026-10-31-irix-winterm-fault.md) now identifies a null font object and unsupported access to staged locale/defaults. The [access adapter](results/2026-10-31-irix-access.md) now permits those resource reads and removes the null-font failure. The [process checkpoint](results/2026-11-01-irix-process.md) follows native PTY allocation with bounded fork, masks and exit waits. The [shell checkpoint](results/2026-11-01-irix-shell.md) now verifies descriptor duplication, session creation and native exec with paired probes, then real keyboard input and command execution through original winterm/xwsh. Native handoff and a reserved-UID supervisor cover controlling-terminal setup and session descendants. The initial 4Dwm session now passes native-window interaction alongside Toolchest and winterm with session saving disabled; retain foreign signal handlers, resize, normal terminal exit and broader shell behavior as explicit follow-ups. Reassess seek when a later workload requires it. The subpage and relocation mappers now cover the observed library boundaries; the fixed/local mmap and measured PRDA checkpoints now clear GL initialization and the following libc fault. Qualify window management and the remaining session paths. Complete runtime resource/service qualification and a clean graphical reference session. Add the required behavior with paired original-IRIX probes. Keep the [X11 limits](results/2026-10-30-netbsd-x11.md) explicit and compare CI with ordinary execution for each new workload.
6. Inventory the physical Indy, Indigo2 and Octane, and arrange Indy serial capture for later hardware qualification.

Keep large images and original runtimes outside Git; save configurations, manifests, commands and small result logs in the repository. This checklist prepares Milestones 0–1.

## Requirements established

- Real hardware is the primary execution target.
- Indy emulation is the initial development and test environment; IRIS is preferred pending qualification, with MAME for comparison and fallback.
- NetBSD is the underlying OS; the IRIX personality supplies selected binary compatibility.
- Indy, Indigo2, and Octane are available for testing.
- Preserve the IRIX desktop as well as selected legacy applications.
- Use reverse engineering to establish missing graphics-driver behavior and other proprietary interfaces, corroborating binary analysis with observed behavior.
- Support maintained software alongside the preserved environment.
- Keep planning, decisions, and reproducible execution records in this repository.

## Milestone 0 Emulator and software baseline

- [x] Provision build tools and sufficient host storage as described in the [emulation plan](EMULATION.md). See the [host inventory](results/2026-10-29-host-inventory.md) and [cross-build record](results/2026-10-30-netbsd-kernel.md).
- [x] Pin an IRIS source revision, exact Rust toolchain, dependency resolution and debug-capable build options. See the [build record](results/2026-10-29-iris-build.md).
- [x] Record the emulated Indy CPU, RAM, Newport configuration, PROM, NVRAM and disk layout. See the [guest lab](../lab/indy-netbsd/README.md) and [run record](results/2026-10-29-indy-netbsd-install.md).
- [x] Obtain the NetBSD sgimips installer, sets, checksums and matching source baseline. See the [input record](results/2026-10-29-netbsd-inputs.md).
- [x] Obtain appropriate Indy firmware for MAME comparison; record IRIS's embedded fallback separately if used. The supplied PROM matches the recorded SHA-1 and boots the IRIX reference in IRIS. MAME verification remains part of the separate comparison gate.
- [x] Select a reference IRIX installation and record its desktop package versions. The [supplied image](results/2026-10-30-irix-vendor-baseline.md) reports IRIX 6.5.22m; desktop_base, eoe, and x_eoe report 6.5.22.
- [ ] Identify two or three additional legacy applications and representative tasks for each.
- [x] Inventory the static library closures and initial resource/session requirements of 4Dwm and Toolchest. The [desktop inventory](../lab/irix-desktop/manifest.json) resolves 25 and eight libraries respectively, verified by native ldd, and pins 101 resource/service candidates.
- [ ] Complete desktop runtime dependency qualification, including delayed/dlopen modules, fonts, user resources, helpers and session services. The static inventory does not establish a working desktop.
- [ ] Record exact upstream revisions for NetBSD, historical compatibility code, MAME, and relevant drivers. NetBSD release/fork and historical IRIX/SVR4 removal revisions are now pinned in the [source audit](results/2026-10-30-irix-compat-audit.md); MAME and later driver baselines remain pending.

Acceptance for starting NetBSD work: a pinned emulator build, guest configuration and NetBSD input manifest. IRIS's embedded PROM supplied the initial bootstrap; the user-provided PROM and IRIX 6.5.22m image now support reference work. Original-IRIX reference acceptance additionally requires a desktop dependency manifest and a reproducible reference session. These inputs need not block the NetBSD bootstrap.

Parallel hardware preparation: inventory each physical machine's CPU, memory, graphics, firmware, storage, Ethernet and installed IRIX release. Establish serial capture and an alternate boot/storage setup for the Indy before physical testing; preserve its existing installation.

## Milestone 1 Host boot and desktop feasibility

The NetBSD boot and desktop experiments can be performed independently as their inputs become available. Both determine the implementation work needed on the first platform. Use the [emulator qualification gate](EMULATION.md#qualification-gate) to record each result.

- [x] Boot the NetBSD installation kernel in IRIS, install to a disposable disk, and cold-boot to multiuser. Passed with R4400 and CI enabled. The [R5000 retry](results/2026-11-14-r5000-6.5.30.md) now reaches native login and graphical xdm after correcting the emulator's Config cache-line fields.
- [x] Capture serial logs and verify persistent storage, network transfer and reboot integrity. Repeated 96 MiB disk writes, 32 MiB cold-read verification, and 96 MiB of NFS/HTTP/TCP transfers passed in CI and ordinary execution. The [I/O record](results/2026-10-30-netbsd-io.md) documents those runs. Later snapshot stress found intermittent corruption with fragmented NFS; current work uses HTTP or 1024-byte NFS requests. The installer HTTP stall is also unresolved.
- [x] Cross-build a modified kernel on the modern host and verify its build identifier in a fresh guest boot. `XIRI_INDY_20261030` reached multiuser over TFTP with SCSI root; see the [build and boot record](results/2026-10-30-netbsd-kernel.md).
- [x] Demonstrate debugger attachment, a breakpoint, and continued execution. Cross-GDB stopped at `main` and `cpu_rootconf`; the guest resumed to multiuser. See the [debugger record](results/2026-10-30-netbsd-debugger-probe.md).
- [x] Automate a probe with output, exit status, timeout and clean-state repetition; compare ordinary and CI execution. The [harness](../scripts/probe-netbsd.py) passed the file/swap/kernel smoke test in both modes and verified deliberate exit and timeout failures. This is a workload-specific comparison.
- [x] Qualify snapshots separately, keeping changed-kernel tests on cold boots. Repeated restores, CI rollback, fresh-process restore, timers, and final cold-boot integrity pass in both execution modes with the RAM-map fix. The [snapshot record](results/2026-10-30-netbsd-snapshots.md) limits the NFS profile to 1024-byte requests and retains the fragmented-transfer failure.
- [ ] Repeat key boot and probe results in MAME when firmware is available; use it as primary if it passes a stage IRIS fails.
- [ ] When hardware access permits, run an early physical Indy boot and I/O smoke test to expose differences from emulation; retain full ABI and desktop hardware acceptance for Milestone 4.
- [x] Establish a usable NetBSD X display and input on emulated Newport, or record the precise driver gap. [Software-rendered Xorg at 1024×768, depth 24](results/2026-10-30-netbsd-x11.md) passes pixel, keyboard/mouse, twm/xterm, and clean-shutdown checks in both modes after an IRIS keyboard-controller fix. The [framed-console/XAA cycle](results/2026-11-02-newport-framed-acceleration.md) later qualifies RGB24 drawing and partial masks at 1280×1024 after an IRIS plane-encoding correction; both accelerated and software screenshots match.
- [ ] Run selected original desktop clients on IRIX against a dedicated modern X server.
- [ ] Record required visuals, X extensions, fonts, libraries, and helper processes; distinguish confirmed requirements from suspected ones.
- [x] Compare historical `COMPAT_IRIX` code with current kernel interfaces and document the smallest execution experiment. The [audit](results/2026-10-30-irix-compat-audit.md) records recognition bugs, removed dependencies, o32/n32 boundaries, and an implementation acceptance matrix. The synthetic native control and two `ENOEXEC` checks pass in both modes.
- [ ] Evaluate [REA](FEASIBILITY.md#rea-reverse-engineering-tools) as optional analysis tooling on representative big-endian MIPS/IRIX artifacts; record provider capabilities and gaps before relying on its output.

Acceptance: a repeatable installer-to-modified-kernel loop, an automated probe, and a desktop compatibility report. Record emulator failures separately from guest failures. Identify required kernel and display changes and the first desktop component to execute. A failed desktop probe should produce an actionable dependency finding.

Decision gate: if the display or desktop exposes a major feasibility obstacle, document it and revise the implementation plan before expanding the compatibility layer. Changing the NetBSD foundation or replacing original desktop components would require an explicit revision of the agreed target.

## Milestone 2 Native IRIX execution

- [x] Execute a minimal static IRIX-format program with verified output and exit status. The [explicitly marked synthetic o32 fixture](results/2026-10-30-irix-o32-execution.md) prints 15 exact bytes and exits 37 using IRIX calls 1004/1001. All 33 execution, error, rejection, and cleanup cases pass in both modes. This covers the constrained test image, not general unbranded IRIX ELF files or vendor applications.
- [x] Expand static o32 coverage for argv/envp, file operations, memory mappings, and meaningful partial/error returns before dynamic-runtime work. The [bounded subset](results/2026-10-30-irix-o32-basics.md) passes 44 cases in both modes, including static auxv, translated open flags, file effects, partial/nonblocking transfers, private mappings, and protection faults. Native paths/VM policy are used; original-IRIX behavioral comparison remains pending.
- [x] Extend the static ELF loader for writable data and zero-filled BSS, with segment bounds and permission checks, before interpreter support. The [marked two-load-segment subset](results/2026-10-30-irix-o32-segments.md) passes 89 cases in both modes, including partial-page and pure BSS, adjacent segments, fresh contents after repeated execs, immutable executable files, and text/unmapped-page faults. General ELF layouts and non-executable-data enforcement remain unqualified.
- [x] Establish bounded o32 interpreter loading, runtime lookup, and dynamic auxiliary data. The [runtime experiment](results/2026-10-30-irix-o32-runtime.md) passes 37 runtime and 89 static cases per mode. Unmodified asa enters libc and stops at an unsupported capability-configuration query; the synthetic interpreter verifies auxv, data/BSS, and the main-entry handoff.
- [x] Implement bounded runtime configuration, capability, and identity queries, with the same direct-trap probe on original IRIX. The [query extension](results/2026-10-30-irix-o32-queries.md) passes 42 runtime and 89 static cases per mode, including four real/effective identity profiles, guarded copyout, pointer faults, and name-length boundaries. Xiri explicitly advertises traditional superuser permissions; IRIX capability enforcement is not implemented.
- [x] Implement bounded `SGI_ELFMAP` and enter the original rld. The [mapping experiment](results/2026-10-30-irix-o32-elfmap.md) covers linked RX/RW mappings, private initialized data, partial/whole BSS, protections, file/mount checks, and rollback without replacing old mappings. It passes 86 runtime and 89 static scenarios per mode, with 43 original-IRIX mapping observations. Relocation and broader layouts remain outside the subset.
- [x] Implement checked indirect dispatch, `sysmp(MP_PGSIZE)`, and non-fixed mmap hints. [Unmodified asa completes its filter](results/2026-10-30-irix-o32-dispatch.md) using the original libc/rld, with seven input cases compared against original IRIX and root/user execution on NetBSD. Earlier mapping/query/static checks remain in the qualification; broader vendor relocation and runtime behavior remain unqualified.
- [ ] Validate files, allocation, fork and exec, signals, and synchronization against original IRIX.
- [x] Establish a separate LP64 GENERIC64_IP2x/COMPAT_NETBSD32 boot/native baseline. The [qualification](results/2026-10-30-netbsd64-native.md) covers installed o32 userland and native n32/n64 probes in both modes, with firmware-call and emulator TLB fixes. This kernel has no IRIX personality.
- [x] Port the bounded o32 personality to LP64 and qualify IRIX n32 dispatch/loading, with unmodified echo before 4Dwm and Toolchest. The [dual-ABI qualification](results/2026-10-30-irix-lp64.md) runs echo and asa with original libc/rld, tests 8 KiB page layouts and heap growth, and retains native controls and the same-source 32-bit regressions. Foreign 64-bit syscall arguments/returns remain outside this subset.
- [x] Capture reproducible desktop startup boundaries with native and asa/echo controls in both emulator modes. The [audit](results/2026-10-30-irix-desktop-startup.md) distinguishes Toolchest’s unsupported socket call from original IRIX’s successful TCP connection attempt, and identifies 4Dwm’s library mapping boundary.
- [x] Qualify the initial IRIX TCP transport for Toolchest, then test a controlled native X connection and record later startup requirements. The [TCP checkpoint](results/2026-10-30-irix-tcp.md) reaches successful connect followed by unsupported getsockname, with paired probes and native/vendor regressions.
- [x] Qualify getsockname output address/length translation and repeat Toolchest’s X connection. The [getsockname checkpoint](results/2026-10-31-irix-sockname.md) matches paired output/guard observations and reaches unsupported getpeername.
- [x] Qualify getpeername output translation and unconnected-socket errors, then repeat Toolchest’s X connection. The [getpeername checkpoint](results/2026-10-31-irix-peername.md) matches 152 returning paired records and records later gethostname/fcntl/sendmsg/shutdown failures.
- [x] Qualify those hostname, descriptor-control and message-transfer interfaces against original IRIX, then repeat Toolchest. The [startup-interface checkpoint](results/2026-10-31-irix-xconnect.md) reaches successful X setup and processed requests, followed by unsupported recvmsg.
- [x] Qualify legacy recvmsg output structures, vector lengths, received bytes and error behavior with paired IRIX probes, then repeat Toolchest. The [receive checkpoint](results/2026-10-31-irix-recvmsg.md) adds 268 exact returning pairs, checks queue consumption/peeking and read-only header output, and advances Toolchest through a successful 32-byte X receive.
- [x] Isolate Toolchest’s subsequent SIGSEGV with validated native ptrace controls and an environment-only comparison. The [session checkpoint](results/2026-10-31-irix-toolchest-session.md) proves a missing `HOME` value reaches `strcpy` unchecked; the explicit wrapper avoids that fault.
- [x] Qualify the bounded `select` subset against original IRIX, including guarded sets, unique counts, copyout faults and waits measured inside the syscall. The [select checkpoint](results/2026-10-31-irix-select.md) passes both LP64 modes and the o32 kernel, with two explicit descriptor-policy differences and unchanged transport regressions. All 24 HOME Toolchest launches reach the version-2 xstat boundary.
- [x] Qualify versions 2/3 of `xstat` against original IRIX: 648 reference executions and 1,620 guarded NetBSD records across LP64 CI/ordinary and o32. The [xstat checkpoint](results/2026-10-31-irix-xstat.md) also repeats the supplied resource stages and captures the later allocator fault.
- [x] Qualify descriptor-based [fxstat](results/2026-10-31-irix-fxstat.md): 520 original-IRIX records, 1,300 matching NetBSD records, shared xstat and transport/select regressions. Toolchest reads the correct app-defaults size and full menu without the observed allocator SIGSEGV.
- [x] Measure and implement [SIOCNREAD](results/2026-10-31-irix-siocnread.md), then rerun Toolchest with native X controls. The menu renders and the client survives the bounded launch tests.
- [x] Check sustained visibility and Expose redraw using an independent native control: root and uid 1234 both restore the rendered menu during 60-second runs.
- [x] Qualify the [bounded resource/menu sequence](results/2026-10-31-irix-toolchest-input.md): original XKeysymDB, numeric SGI colors, mouse posting, keyboard traversal, submenus, Escape and redraw.
- [ ] Qualify supported application launches, spring-loaded dragging, timers and broader event/session behavior.
- [x] Try [original winterm/xwsh](results/2026-10-31-irix-winterm.md), distinguish launcher success from child execution, and verify native terminal controls.
- [x] Evaluate [original SGI Screen font import](results/2026-10-31-irix-winterm-resources.md): 22 indexed fonts, four native render controls and paired font/locale/account staging.
- [x] Locate the [xwsh null-font fault and resource-lookup boundary](results/2026-10-31-irix-winterm-fault.md) with actual access/seek arguments and native controls.
- [x] Implement the [bounded access subset](results/2026-10-31-irix-access.md): 4,020 checks with explicit native-policy differences. Eight original xwsh starts now read locale/default resources and pass the earlier null-font crash.
- [x] Measure and implement the bounded [PTY allocator interfaces](results/2026-10-31-irix-pty.md), including native ownership/namespace setup and original libc slave opens. Original xwsh advances to unsupported fork.
- [x] Measure and implement the [bounded process subset](results/2026-11-01-irix-process.md): fork/getpid, traditional signal masks and positive-child exit waits, with independent native identity/mask/COW/file-offset and process-group cleanup checks. Original xwsh reaches child execve after opening its slave.
- [x] Run a native interactive shell through [original winterm/xwsh](results/2026-11-01-irix-shell.md), with paired descriptor/session/exec probes, real keyboard input, a PNG and bounded descendant cleanup.
- [x] Qualify [winterm resize and normal terminal exit](results/2026-11-03-winterm-reliability.md), including measured NOCLDSTOP child-exit handlers, preserved nondefault dimensions and foreground SIGWINCH delivery.
- [x] Correct the reproduced [native Type1 collapse](results/2026-11-05-type1-scaler.md) through MIPS FPU signal-return preservation, with independent register, font and original winterm controls.
- [x] Qualify IRIX sleep, stop/continue notifications, process groups and real foreground/background terminal jobs, including logout with active jobs.
- [ ] Extend beyond the qualified shell sequences to arbitrary nested pipelines and general layered-tty revoke. Terminal defaults retain the verified NetBSD bitmap Courier face.
- [x] Qualify the [4 KiB data mapping extension](results/2026-11-01-irix-elfmap-subpage.md): 750 mapping/limit checks; original 4Dwm passes its previous library boundary.
- [x] Resolve [4Dwm’s fixed/local GL mapping](results/2026-11-01-irix-mmap-local.md): 660 cases, 30 controls and 32 native page-zero checks.
- [x] Provide [measured PRDA process data](results/2026-11-01-irix-prda.md): 80 executions / 180 records, fork COW/PID updates, exec reset, damaged-state policy and native-exec controls.
- [x] Demonstrate [4Dwm window interaction and a combined shell session](results/2026-11-01-irix-4dwm.md): real reparenting, pointer focus, key delivery, dragging and typed winterm commands alongside Toolchest. Session saving was disabled at that checkpoint; the November 6 cycle enables it.
- [ ] Resolve remaining 4Dwm feature queries and qualify broader menus and additional window states. The [windows/desks cycle](results/2026-11-13-desks.md) covers minimize/maximize, keyboard controls, desk transfer and restoration across login/reboot. The [desktop controls follow-up](results/2026-11-14-desktop-controls.md) adds rename/copy/delete. Preserve the qualified terminal resize/exit and both desktop logout routes.
- [x] Capture the [actual libXmu mapping failure](results/2026-10-31-irix-xclock-elfmap.md): unchanged libXmu headers request two addresses already occupied by libXaw text, and the mapper returns ENOMEM. Native breakpoint controls and clean shutdown pass.
- [x] Add [bounded collision relocation](results/2026-10-31-irix-elfmap-relocation.md): 576 mapper/limit checks, both ABIs, unchanged headers, alignment/gap/sentinel checks, and eight original analog/digital xclock windows. The later subpage checkpoint separately qualifies 4Dwm's 4 KiB data boundaries.
- [x] Measure and implement [time/gettimeofday](results/2026-11-01-irix-time.md): 192 original records, 480 native records and 44 controls. Eight bounded original analog/digital xclock launches show current UTC time, advance and redraw; PNGs are retained. Longer sessions and timezone/DST remain follow-ups.
- [ ] Record unsupported calls and operations explicitly rather than masking them as successful.

Acceptance: repeatable static and dynamic execution, meaningful behavioral probes, and at least one useful IRIX command-line program on NetBSD in the emulated Indy. Retain the same probes for physical qualification.

## Milestone 3 Original desktop proof

The target is a complete original IRIX desktop session on NetBSD and X.org.
The first rendered, live Toolchest client now establishes the entry point for
component-level checks. The user-supplied [IRIX Interactive Desktop User Interface Guidelines,
007-2167-006](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/index.html)
was revisited on 2026-10-31 after that rendering. The comparisons below are our
acceptance plan derived from its desktop, window/session, service, data exchange
and menu chapters; they are not claims that the complete desktop already works.

| Manual coverage | Planned desktop comparison |
| --- | --- |
| [Chapters 1](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch01.html)–[2](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch02.html): components, icons and file-type rules | Toolchest, Icon Catalog, file manager and desktop icons; launch applications and open files through their assigned actions |
| [Chapter 3](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch03.html): windows, focus, desks and sessions | Move, resize, minimize, focus and switch desks; restore application state across logout/login |
| [Chapter 4](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch04.html): services and settings | Apply preferences, observe file changes from native and IRIX programs, and qualify each required helper or host-service adapter |
| [Chapter 5](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch05.html) and [7](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch07.html): exchange and interaction | Clipboard/selection exchange, keyboard navigation and drag-and-drop between selected native and IRIX applications |
| [Chapter 8](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/ch08.html): menus | Open, traverse and dismiss menus with mouse and keyboard; distinguish menu rendering from launching a supported application |

Use the manual as a behavior reference and measure version-specific details
on the selected installation. The existing resource/service inventory supplies
dependency candidates; a visible window alone does not complete these checks.

- [x] Revisit the supplied manual after the first rendered Toolchest client and map its relevant chapters to the comparisons above.
- [x] Maintain the [image-resource checklist](IRIX-RESOURCES.md) and [ledger](../lab/irix-desktop/resource-ledger.json), distinguishing extracted assets, observed use, remaining artwork/catalog/service gaps and native session state.
- [x] Qualify opened-icon feedback after catalog double-click, the granite backdrop, and filesystem/home/Dumpster icons before graphical-login integration. The [desktop behavior result](results/2026-11-02-irix-desktop-behavior.md) passes launch/exit artwork restoration and desktop directory opening; broader actions remain below.
- [x] Integrate native NetBSD xdm in the maintained runtime. The [qualification](results/2026-11-03-xiri-xdm.md) covers full-screen login → desktop → logout → login, identity/HOME/groups/X authority, failed startup, both IRIX logout menus and a separate user's standard ctwm session. The [replacement CHD](results/2026-11-03-xiri-xdm-image.md) passes direct-disk checks; native IRIX clogin follows later.
- [x] Replace reserved-UID cleanup in the maintained runtime with a native descendant supervisor. The [session qualification](results/2026-11-03-xiri-session.md) preserves independent same-user activity, groups, HOME and X authority. The current xdm CHD packages this supervisor; the previous module image keeps its older reserved-UID launcher as a control. The xiritest home remains `/usr/people/xiritest`; an actual IRIX root session should use `/`.
- [ ] Turn the remaining comparisons into reproducible desktop acceptance cases against the original installation.
- [x] Launch original 4Dwm against native Xvfb and demonstrate reparenting, focus, key delivery and dragging in the [combined shell session](results/2026-11-01-irix-4dwm.md); Newport/physical display qualification remains separate.
- [x] Add original Toolchest and a working winterm shell to the same 4Dwm session.
- [x] Qualify [1280×1024 Newport geometry and supported Toolchest launches](results/2026-11-02-desktop-launch.md): two menu-created native shells accept typed commands; Applications opens original xclock, Icon Catalog and xmahjongg. Imported vendor menus and shells remain unchanged, with explicit native launch overrides.
- [x] Sustain more than 20 completed swaps per second during a full-size SGI Inventor Maze drag on the emulated R4400 and R5000 Indy desktops. Both passed and kept the board gold across Newport flips, X11 reads, overlap and moves. [Mesa and Newport results](results/2026-12-15-indy-maze-rows.md) · [Baseline](results/2026-12-13-newport-continuous.md) · [CPU profile](results/2026-12-15-indy-maze-profile.md) · [NetBSD driver comparison](results/2026-12-15-netbsd-3d-acceleration.md)
- [ ] Keep visible motion above 20 FPS across launches. Investigate repeated boards on the R5000, where a 30-second run produced 702 swaps but only 351 distinct changes. Compare the application's GLX requests with the [independent display measurement](results/2026-12-15-indy-maze-rows.md#full-size-4dwm-measurements).
- [x] Resolve Newport RGB24 XAA fast-clear colors and write masks using the REX3/RB2 documentation catalogued in `../sgi`. [Renderer and native Xorg checks](results/2026-11-02-newport-framed-acceleration.md) pass with IRIS `xiri` 819c682; the requested framed-console kernel matches NetBSD feature commit a536d8c4da2.
- [x] Resolve the reproduced XAA xmahjongg artwork corruption: the [Xorg Newport texture correction](results/2026-11-03-newport-xmahjongg.md) passes the focused Render regression and matches all 617,684 software-rendered game-window pixels. Broader Render and 32-bit core drawing remain separate qualification work.
- [ ] Measure native Xorg fill/copy/text and window-movement performance with acceleration enabled/disabled; compare equivalent IRIX and Xiri setups. Correctness-run elapsed times do not establish a speedup.
- [ ] Diagnose xwsh retaining its window after native shell exit and producing PTY write EIO when further input reaches it. The menu test explicitly removes that closed-shell client; automatic terminal closure is not yet qualified.
- [x] Attempt the original file manager, background icons and Icon Catalog in the [expanded session](results/2026-11-01-irix-desktop-components.md); retain startup failures and inventory the next resources.
- [x] Clear the initial `getrlimit(RLIMIT_PTHREAD)` and bgicons executable-alignment blockers with [measured limit/loader support](results/2026-11-01-irix-rlimit.md): 4,760 NetBSD limit records and 280 loader executions pass.
- [x] Clear the observed `mmap(MAP_AUTORESRV)` boundary with [private demand mappings](results/2026-11-01-irix-mmap-autoresrv.md), preserving fixed/local and native controls.
- [x] Measure and implement initial `prctl(PR_INIT_THREADS)` state and native signal holds: [260 executions / 860 records and 32 asynchronous-signal checks](results/2026-11-01-irix-init-threads.md) pass. Thread creation remains separate.
- [x] Implement [measured mkdir support](results/2026-11-01-irix-mkdir.md): 3,200 records, 1,540 independently verified directory creations and 44 controls pass. Native group ownership remains explicit policy.
- [x] Record the [user-supplied original desktop reference](IRIX-DESKTOP-REFERENCE.md), with a pixel-preserving PNG and explicit appearance/content targets.
- [x] Implement [measured pipe support](results/2026-11-01-irix-pipe.md): 220 exact records and 44 native/vendor controls, including descriptor exhaustion/rollback and forked writers.
- [ ] Complete usable file/icon clients. The [desktop service repair](results/2026-11-02-desktop-services.md) supersedes the earlier empty catalog/select startup boundary: system pages and entry labels now appear, FileManager lists native files, and FAM delivers changes. The [icon repair](results/2026-11-02-desktop-icons.md) qualifies Freeware artwork and FileManager folder/document icons. The [xdm CHD](results/2026-11-03-xiri-xdm-image.md) also qualifies catalog double-click launching. Saved application sessions are covered by the November 6 cycle. The November 13 File Manager cycle covers local operations; the November 14 follow-up covers FFS-to-tmpfs moves, collisions, permissions and native notifications. Remote filesystems and full-disk failures remain open.
- [x] Exercise local File Manager folder creation, rename, copy, move, discard, recovery and emptying under two users. The [filesystem cycle](results/2026-11-13-file-manager.md) records ownership/isolation, post-reboot metadata and 720 paired ABI checks; its GUI-run interruption is explicit.
- [x] Qualify File Manager FFS-to-tmpfs moves, directory symlinks, saved timestamps, collision Cancel/Overwrite, permission failure/retry, a read-only destination and native file notifications under both users. See the [filesystem follow-up](results/2026-11-14-file-manager.md), including its timestamp-policy limits.
- [x] Diagnose the retained File Manager dialog image: Escape left a real popup mapped. Mouse Cancel/Overwrite and explicit mapping checks pass for both users, with clean post-move PNGs. See the [dialog investigation](results/2026-11-14-desktop-controls.md).
- [x] Enable [saved desktop sessions](results/2026-11-06-desktop-sessions.md) through original 4Dwm: continuous and explicit modes, multiple winterms, xclock, Catalog, layout restoration and per-user state.
- [x] Coordinate saving before xdm closes an active display during orderly system shutdown/reboot. The [shutdown service](results/2026-11-13-shutdown-sessions.md) passes continuous reboot, explicit cold-boot restoration, user isolation and stalled-save cleanup checks. Direct reboot/halt/poweroff bypass rc.shutdown.
- [x] Power off the Indy from Toolchest or the 4Dwm desktop as an authorized user. Both IRIX releases use NetBSD's `operator` group and offer a confirmation before closing the session. [Menu, test disks and update CD](XIRI-IMAGE.md#power-off-from-toolchest-or-4dwm).
- [x] Inventory the supplied [May 2004 freeware sets](results/2026-11-01-irix-freeware.md): four CDs, 489 distinct packages; record zero-filled ncurses/nedit metadata separately.
- [x] Establish [native /usr/people account creation and shared-file access](results/2026-11-01-irix-installer.md), including cold-boot persistence.
- [x] Measure and implement the installer's [shared zero-device mapping](results/2026-11-01-irix-mmap-shared.md): 472 original records, 1,180 native records/backing files and 44 controls. The later [shared regular-file implementation](results/2026-11-27-indy-autogrow.md) covers user page faults on both release lines.
- [x] Measure the specific `sproc(PR_SADDR|PR_BLOCK|PR_NOLIBC)` child lifecycle reached by [original inst](results/2026-11-01-irix-installer-shared.md): [112 executions / 200 original records](results/2026-11-01-irix-sproc-reference.md) establish entry, shared data/new mappings, private PRDA/LOCAL pages, descriptor ownership and parent release.
- [x] Implement and qualify the [bounded two-member sproc lifecycle](results/2026-11-01-irix-sproc.md): 340 executions / 600 records and 44 controls, including group-aware guards, repeated creation, LOCAL replacement and exec/exit cleanup. Parent-death races, general multi-member updates and exhaustion failure injection remain separate.
- [x] Retry [original inst with sproc](results/2026-11-01-irix-installer-sproc.md): child creation, armed parent release and native shell exec now succeed. F_DUPFD fails during stdout/stderr pipe setup; the dry run later reaches its watchdog.
- [x] Measure and implement [F_DUPFD](results/2026-11-01-irix-dupfd.md): 168 original records, 420 matching native records, 220 pipe regressions and two sets of 44 controls. The [installer retry](results/2026-11-01-irix-installer-dupfd.md) now connects stdout/stderr successfully but still times out amid gettimeofday ENOSYS.
- [x] Implement time/gettimeofday and capture ticking xclock PNGs. The [installer retry](results/2026-11-01-irix-installer-time.md) confirms successful time calls but still reaches its watchdog.
- [x] Capture [installer helper arguments, output and exit](results/2026-11-01-irix-installer-helpers.md). Four native utility aliases let the embedded bootstrap exit zero in CI and ordinary runs; the parent leaves it a zombie and still times out.
- [x] Measure [foreign signal registration, delivery and return](results/2026-11-01-irix-signal-reference.md): 480 original-IRIX executions, including 120 deliveries, 24 FPU restoration checks and 16 handler reaps using waitsys `P_ALL`/`0x43`. The previously predicted wait call now has an original-runtime reference.
- [x] Implement and qualify the measured traditional-signal subset and wait-any: [1,216 native records and 76 controls](results/2026-11-01-irix-signal.md), with explicit o32/n32 frames, FPU restoration, fork inheritance and invalid-context checks.
- [ ] Extend signal qualification for nested delivery, alternate stacks, restart, broader lifecycle/wait behavior and actual GUI callbacks. Installer retries are deferred for installed-image import; no installer callback has yet completed on NetBSD.
- [ ] Qualify the bootstrap's IRIX `stat -qd` device lookup using the original utility or a measured native adapter; the existing fallback zero is insufficient. System/hardware information, umask and creat remain other observed gaps.
- [x] Inventory already installed applications and their complete catalog registration trees in the supplied disk: [166 entries in 17 tabs](results/2026-11-01-irix-installed-desktop.md), including xmahjongg in Freeware, filetype icons/rules and game data.
- [x] Import the installed payload and observe xmahjongg rendering under 4Dwm, with native controls and cleanup. Record all copies and permission changes in the [import ledger](IRIX-IMPORT.md).
- [x] Build a reusable CHD and verify its full raw-disk round trip and direct disk boot. Provide [manual IRIS instructions](XIRI-IMAGE.md) and a reusable raw automation seed.
- [x] Measure and implement desktop link metadata, readlink, directory enumeration, polling and the MAC capability query: [6,500 guest records and 32 controls](results/2026-11-02-irix-desktop-fs.md). The Trusted Path panel is removed.
- [x] Connect original Icon Catalog and FileManager to native FAM v1, fix the daemon's optimized tree-iterator crash, and expose the imported desktop paths to its native namespace. Observe 18 catalog pages, 21 Freeware entries, native files/folders and live file notifications.
- [x] Prioritize original IRIX `/bin/sh`: [bounded static n32 admission, directory/process-group adapters and shell execution](results/2026-11-02-irix-vendor-shell.md), with 772 checks and two xmahjongg launches through the catalog's original action.
- [x] Package the shell kernel, native null device and winterm HOME fix in a [new manual CHD](results/2026-11-02-irix-shell-image.md); verify graphical boot/logout and a fresh catalog launch from the CHD.
- [ ] Qualify a complete xmahjongg game, later-login persistence and transient launch animation. Local Dumpster operations are covered by the November 13 filesystem cycle. Bounded accelerated hint/take, undo and resize/restore now pass. The **Freeware** double-click launch and opened/closed artwork cycle now pass. Evaluate the located original `launcheffect`/`waitmap` helpers separately; keep unresolved links and additional application runtime data explicit.
- [x] Qualify **xmahjongg 3.6.1** from May 2004 CD 4 on both disposable Indy package roots. SGI `inst` records the game, its original hook creates the Freeware entry, and xiritest can launch it by double-click after login and relogin. Original removal clears the game, artwork sources, catalog link and product record. [Dual-release evidence and screenshots](results/2026-11-24-indy-inst.md).
- [x] Test SGI's `-X /dev` on both alternate-root Indy installations and compile the CD 4 game rule with the release's original `fftr`. [Device and filetype checks](results/2026-11-24-indy-inst-followup.md).
- [x] Install and remove CD 4's xmahjongg directly in each live Indy desktop with SGI `inst`, automatic package artwork, original catalog registration and a normal-user launch. [Dual-release results](results/2026-11-24-live-inst.md).
- [x] Run the same transaction from the complete CD 4 on both clean Mozilla Indys. Reboot, launch from Freeware, remove the game, verify the restored artwork and reopen the user's saved homepage. [Screenshots, history and checksums](results/2026-11-25-clean-freeware.md).
- [x] Install and remove the game through SGI Software Manager on both clean Mozilla Indys. Verify cancellation, the Freeware launch after reboot and restoration of each desktop’s original artwork. [Graphical transactions](results/2026-11-25-swmgr.md).
- [x] Open Software Manager directly from DesktopTools as an ordinary user, authenticate with NetBSD, install and remove a game, and reopen Mozilla from Applications on both Indy releases. [Desktop installer qualification](results/2026-11-26-desktop-installer.md).
- [x] Install Freeware xosview with SGI Software Manager on both Indy releases and open its CPU and memory meters as an ordinary user. Upgrade UnZip 5.40 to 5.50 in place and extract a ZIP again after reboot. [Upgrade results](results/2026-11-26-freeware-upgrade.md).
- [x] Share the desktop artwork table between xmahjongg and UnZip. Migrate the older installation receipt, remove the first-installed product on each Indy release and exercise the surviving package in the desktop. [Coexistence checks](results/2026-11-26-shared-artwork.md).
- [x] Install GIMP 1.2.5 and its prerequisites through Software Manager on both clean Indy releases. Edit and save as `xiritest`, log in again, launch from Icon Catalog and verify the reopened pixels. [Freeware CD results](results/2026-11-26-freeware-gimp.md) · [Earlier imported GIMP checks](results/2026-11-03-irix-gimp.md).
- [x] Resolve the gettext removal conflict by keeping GIMP, GTK+ and wget. Remove GIMP alone, verify the remaining catalog and wget, then reinstall and reopen the user's saved image on both Indys. [Dependency and removal checks](results/2026-11-26-gimp-removal.md).
- [x] Preserve HTTP modification times with SGI Freeware wget on both Indys. The module implements legacy IRIX utime, verifies normal-user permissions and records the -1-second VFS limit. [Two-release checks](results/2026-11-26-irix-utime.md).
- [x] Package legacy utime in the native Indy desktop, qualify an in-place update and rollback on the two v5 Mozilla desktops, and cold-boot fresh release-matched CHDs. [v6 qualification](results/2026-11-26-indy-v6.md).
- [x] Carry the matched timestamp kernel and boot-loaded module to emulated Indigo2, Octane and O2. Qualify independent 6.5.22 and 6.5.30 disks, repeated in-place upgrade and rollback, and both xdm sessions. [Platform results and images](results/2026-11-26-platform-v6.md).
- [x] Qualify xosview CPU and memory meters under load on both Indys. [Measurements](results/2026-11-24-indy-xosview.md).
- [x] Double-click every Applications icon on both v5 Indy images and locate the missing browser runtime and WebJumper files on the release-matched donors. [Launcher results](results/2026-11-24-indy-applications.md).
- [x] Import both release-matched Mozilla runtimes, preserve the launcher link and qualify n32 MIPS IV executable admission on the R5000. Both catalog icons now reach the vendor process. [Browser results](results/2026-11-24-indy-mozilla.md).
- [x] Compare one n32 pthread create/join on both original IRIX donors and both Xiri release lines. The default-scope fixture reproduces Mozilla's retry. Root with system scope isolates one failing call. [Thread results](results/2026-11-25-irix-pthread.md).
- [x] Start a real n32 worker with a private PRDA, verify vendor pthread create/join and retry both Mozilla icons on each Indy. See the [worker and browser qualification](results/2026-11-25-nsproc.md).
- [x] Load libraries with an active n32 worker and verify rollback on both release lines. Both 6.5.30f Mozilla icons now load `libnsappshell.so`. [Threaded ELF mapping](results/2026-11-25-threaded-elfmap.md).
- [x] Grow and shrink the IRIX heap with a live worker. Both Indy releases pass the resource-limit and mapping-preservation controls. Both Mozilla direct-launch traces now show successful threaded heap requests. [Heap and browser qualification](results/2026-11-25-threaded-break.md).
- [x] Compare Mozilla's event-worker creation, contended lock and stack-guard calls on both original IRIX releases and both Xiri Indys. Each operation has an independent reproducer. Both Applications launchers start Mozilla on each Indy. [Four-guest comparison](results/2026-11-25-irix-event-workers.md).
- [x] Implement private `usync_cntl` block/wake by lock address. Both Indys pass counted early wakes, address isolation and two waiters competing for one wake. [Lock and browser qualification](results/2026-11-25-irix-usync.md).
- [x] Support private stack-guard protection with a live worker. Both Indys enforce the inaccessible page, preserve neighbouring pages and restore write access. [Stack-guard qualification](results/2026-11-25-irix-stack-guard.md).
- [x] Render a local document in both Mozilla versions on disposable Indys. Compare event-worker creation, signal waits and local X socket byte counts with original IRIX. [Traces and screenshots](results/2026-11-25-mozilla-event-diagnosis.md).
- [x] Qualify local-stream `SIOCNREAD`, n32 `__sigpoll` for traditional signals, `PR_EVENT` worker creation and ID reuse, and SIGUSR1 delivery to a named worker. Both Applications icons rendered a local document on each release. [Two-release tests and browser CPU measurements](results/2026-11-25-mozilla-sigpoll.md).
- [ ] Establish asynchronous private signal 47 and thread-control operation 8 semantics on original IRIX. The 6.5.22f converter layouts remain a separate loader case.
- [x] Implement IRIX process interval timers for Netscape Communicator. Both Xiri releases match the original o32 and n32 timer probes, including SIGALRM delivery. [Timer qualification](../lab/irix-time/README.md#interval-timers).
- [x] Qualify an offline homepage for fresh Mozilla profiles on both Indy releases and preserve existing user preferences. On 6.5.22f, open the original About Netscape Messenger document and Mozilla Mail account wizard with a per-user browser choice. [Installation and screenshots](results/2026-11-25-webjumper-homepage.md).
- [x] Restore 6.5.22f Navigator's event-worker wakeup. Original IRIX and both updated Xiri Indys agree on signal 47 delivery with and without an installed handler. The R4400 browser accepts menu clicks and successive typed local URLs. [Diagnosis, module and screenshot](results/2026-11-25-mozilla-input.md).
- [ ] Trace the first SIGBUS during original 6.5.22f Communicator startup and qualify its document and mailbox windows. Both catalog entries pass their original URLs.
- [ ] Support legacy IRIS GL board discovery for Showcase, then qualify board attachment and rendering-context setup against the [original Indy device trace](results/2026-11-25-showcase-graphics.md).
- [x] Implement IRIX hard links and verify the original timezone compiler creates working aliases on both Indy release lines. [Hard-link and desktop application checks](results/2026-11-24-indy-link-clock-xosview.md).
- [x] Correct the sgimips Xorg GL context and extension dispatch, and verify native indirect rendering and the original SGI Clock on both Indy release lines. [Results and screenshots](results/2026-11-24-indy-glx.md).
- [x] Deliver Xorg and GLX through the v5 installer and upgrade media, import Clock fonts from each release’s Overlay 1 and cold-boot both replacement Indy CHDs. [Images, screenshots and rollback checks](results/2026-11-24-indy-v5-clock.md).
- [x] Qualify persistent native accounts under `/usr/people/<username>` with shared native/IRIX access, generated desktop state and logout/login persistence. The [multi-user result](results/2026-11-05-multiuser.md) covers two accounts. Original root sessions use `HOME=/`; avoid a second emulation-root copy of user homes.
- [ ] Implement required service adapters, including the measured file-notification and launch behavior.
- [x] Exercise native X test windows under original 4Dwm in the same native Xvfb session used by Toolchest and winterm.
- [ ] Show a maintained host-native graphical application and an IRIX application in the same local session; qualify physical display output separately.
- [x] Restore per-user editor/viewer choices at login and qualify document Open and native application-icon Drop. See the [document cycle](results/2026-11-13-documents.md).
- [x] Qualify the running-window adapter and gedit icon correction on the replacement CHD: both users' gedit drops, a GIMP PNG with an unescaped URI, cancellation and unchanged source files. See the [drag-and-drop cycle](results/2026-11-13-dragdrop.md).
- [ ] Extend remaining document/print handlers and application-specific drop support, including GIMP 1.2's URI escape decoding.
- [x] Qualify text clipboard interoperability between native NetBSD and original IRIX clients. The [clipboard checks](results/2026-11-13-clipboard.md) cover both selection paths, incremental transfer, source exit and reset between users; the [guide](IRIX-CLIPBOARD.md) records tested gestures and encoding/lifetime limits.
- [x] Restore separate users' backdrop, colour scheme, focus and window-movement preferences across logout/login and reboot. [Preference result](results/2026-11-06-desktop-preferences.md).
- [x] Resolve SGI-prefixed colour names through Xlib's per-session database and qualify the original Solid backdrop picker in X11 mode. [Colour result](results/2026-11-06-desktop-colours.md): 142 aliases and two users' saved colours across logout/login and reboot.
- [ ] Compare the reopened Background chooser's initial swatch with original IRIX; the capture starts from template blue while the desktop correctly restores its custom colour. Measure softpipe’s per-context memory on the 256 MB Indy before enabling the GL picker. Exact RGB allocation and display fidelity also remain open. The shipped panel uses its X11 controls. [GLX and memory results](results/2026-11-24-indy-glx.md).
- [x] Qualify minimize/maximize/restore, keyboard move/resize/cancel and focus navigation, desk creation/switching/window transfer, and two users' layouts across login and orderly reboot. See the [windows/desks cycle](results/2026-11-13-desks.md).
- [x] Exercise original Overview rename/copy/delete, including the protected starting desk and an occupied extra desk. See the [desktop controls follow-up](results/2026-11-14-desktop-controls.md).
- [x] Restore original panel choices for grid resources, mouse presets, standard X blanking and Key Repeat for separate users. The [desktop controls cycle](results/2026-11-14-desktop-controls.md) records original GUI inputs, fresh-image consumption of those profiles, user isolation and active-desktop reboot; its host-driver interruptions remain explicit.
- [x] Qualify original Icon Views' saved hidden-file default with fresh folders and reopened panels for separate users. See the [visual evidence](results/2026-11-14-desktop-controls-iconviews.json).
- [ ] Complete remaining file-operation edge cases, desktop updates, wider preference controls and additional window-state combinations. Keyboard repeat timing requires `XSGI-Misc`. Screen Saver still needs coverage for effects beyond Qix, password locking and DPMS.
- [x] Repeat logout and login, checking process cleanup and restoration of tested clients and layout. The [saved-session cycle](results/2026-11-06-desktop-sessions.md) covers continuous/explicit modes and separate users; the [windows/desks cycle](results/2026-11-13-desks.md) adds two-desk layouts and reboot. Arbitrary application restoration remains open.
- [x] Qualify the development session's graphical console login, repeated desktop start, both logout menus and client/service cleanup. [Usability result](results/2026-11-02-desktop-usability.md); saved-session support follows in the November 6 cycle.
- [ ] Compare behavior with the reference installation and list component-level differences.
- [ ] Qualify later IRIX releases separately from the current **6.5.22 / 6.5.22m** reference. Retain release-specific image/resource pins and behavior results; record differences as they are encountered.

Acceptance: an original desktop session executing inside the emulated Indy on NetBSD, with working native and compatible application launch and a reproducible demonstration. A screenshot or themed substitute alone does not satisfy this milestone. The physical desktop remains required for the first hardware release.

## Milestone 4 Usable first release

- [x] Package the IRIX personality as a loadable kernel module modeled after `compat_linux`, with a reproducible build/install path and explicit kernel-version/architecture dependencies. [Module qualification on NetBSD-xiri](results/2026-11-03-irix-module.md)
- [x] Qualify module load, dependency resolution, refusal to unload while in use, unload/reload after exit, and the application regressions on a kernel without the built-in IRIX personality. Normal boot and the desktop also pass in the [module cycle](results/2026-11-03-irix-module.md).
- [x] Deliver a reusable [module-based manual CHD](results/2026-11-03-irix-module-image.md), with matching kernel/module hashes, boot configuration, graphical login/logout and direct-CHD desktop qualification.
- [ ] Boot the qualified build on the physical Indy and repeat ABI and desktop acceptance there.
- [ ] Validate real storage, networking, cache/DMA behavior, input and local display; record differences from emulation.
- [x] Build the native-only Indy install ISO from recorded NetBSD and Xiri source revisions and install it on an empty disk. [Blank-disk qualification](results/2026-11-27-native-indy-iso.md).
- [x] Ship `xiriprep` on the native Indy ISO and qualify on-target donor import and per-user desktop selection for both IRIX releases. [Two-release qualification](results/2026-11-27-xiriprep-desktop.md).
- [ ] Deliver the original IRIX installers with qualified dependency/conflict reporting, installation history, catalog hooks and repeatable upgrade/removal. Keep the runtime-bootstrap import distinct from ongoing installation through inst/Software Manager.
- [ ] Build a small maintained native software set, starting with networking and development tools.
- [ ] Qualify the selected legacy applications using representative work, not just startup.
- [ ] Measure desktop responsiveness, application startup, memory use, and any software rendering.
- [ ] Evaluate native browser feasibility separately; document any remote browser option as remote execution.
- [ ] Demonstrate a host update followed by the compatibility and desktop checks.

Acceptance: another tester can install the system on the named physical Indy configuration, reproduce the local desktop demonstration, run the named applications, and repeat the checks after an update. An emulator-only result does not satisfy hardware-release acceptance.

## Milestone 5 Indigo2 and Octane expansion

The [SGI driver references](SGI-DRIVER-REFERENCES.md) cover IMPACT on the
Indigo2 and Octane, the O2 graphics stack, VPro and Octane base I/O.

The R10000 O2 and Octane both boot their own NetBSD kernels and run the
two desktop releases in IRIS. The [O2 storage and Ethernet checks](results/2026-11-23-o2-io.md)
cover a cold read and bidirectional transfers through `mec0`. The
[Octane tests](results/2026-12-18-octane-io.md) exercise its own `iec0`
interface through XBridge.

The [November 14 Octane check](results/2026-11-14-octane-platform.md) used an
O2 kernel. The merged IP30 port now reaches
[multi-user login on `ttyC0`](https://github.com/salvogendut/NetBSD-xiri/issues/1#issuecomment-7833950453)
through HEART, Bridge, IOC3 and QLogic SCSI. The
[November 23 graphics probe](results/2026-11-23-octane-impact.md) detects
Solid and High IMPACT on XIO. The [HQ4 drawing test](results/2026-11-23-octane-rectangle.md)
checks a native PIO rectangle against every pixel of guest scanout. The
[Octane wsdisplay console](results/2026-11-23-octane-wsdisplay.md) shows kernel
messages and native shell output on both boards. [Full-screen Xorg and IOC3
input](results/2026-11-23-octane-xorg.md) pass with a native Xlib client on
both release disks. The merged NetBSD `xiri` branch now builds the
[modular Octane 4Dwm desktop](results/2026-11-23-octane-desktop.md).
Both vendor releases pass the module lifecycle, user shell and logout checks.
The [standalone Octane CHDs](results/2026-11-23-octane-xdm.md) boot from
SCSI into native xdm and pass authenticated 4Dwm and ctwm sessions.

- [ ] Classify the available physical Indigo2 by CPU and graphics; identify reusable support and additional port work.
- [x] Boot native NetBSD on emulated IP28/R10000 with 1 GiB RAM, serial console, SCSI/FFS, Ethernet and clean halt. Both release-line disks pass; see the [November 22 result](results/2026-11-22-ip28-kernel.md).
- [x] Build a matching modular IP28 Xiri kernel/module pair and validate load, foreign execution, busy unload, unload and reload against both release lines.
- [x] Add native High IMPACT framebuffer, PS/2 input and full-screen Xorg on IP28. Both release lines pass drawing/input and 8,944 displayed-pixel checks; see the [module/IMPACT checkpoint](results/2026-11-22-ip28-impact.md).
- [x] Qualify both IRIX desktop releases on IP28, including winterm shell/home/UID and supervised logout, and retain separate bootable test CHDs.
- [x] Qualify normal xdm startup on IP28 for both release lines, with IRIX/native logins, logout/relogin and standalone automatic-boot CHDs; see the [xdm checkpoint](results/2026-11-22-ip28-xdm.md).
- [x] Qualify an early graphical/debug console on IP28, including PS/2 console input, DDB evaluation/continue, xdm handover and graphical PROM shutdown on both release lines; see the [console checkpoint](results/2026-11-22-ip28-console.md).
- [x] Measure visible IMPACT solid fills and patterned pixmap copies on both release lines. Coalesce uniform pixels into hardware rectangles and batch mixed-pixel FIFO uploads. See the [2D display measurements](results/2026-11-22-ip28-2d.md).
- [x] Measure 4Dwm window dragging and winterm scrolling on Indy and Indigo2 for both release lines. See the [visible timings and IMPACT transfer counts](results/2026-11-22-desktop-latency.md).
- [x] Trace native Xsgi window copies and qualify overlap, clipping, RAM readback and scanout on both IP28 release lines. The [High IMPACT copy investigation](results/2026-11-22-impact-window-copy.md) records the host-staged DMA sequence and the NetBSD destination-upload prototype.
- [x] Adapt the Indy's decorated console to High IMPACT. Both release lines pass the [boot, scroll, debugger and full-screen xdm checks](results/2026-11-22-ip28-frame.md).
- [ ] Extend IP28 qualification to physical cache/DMA behavior and sustained I/O; other IMPACT variants, display timings and 3D remain separate work.
- [x] Cold-boot the emulated O2/R10000 from SCSI and log into 4Dwm and ctwm through full-screen xdm on both release lines. [O2 boot and graphics results](results/2026-11-23-o2-r10000-boot.md)
- [x] Restore readable xdm prompts and typed usernames on the accelerated O2 display. [O2 greeter and release images](results/2026-11-23-o2-greeter.md)
- [x] Show NetBSD boot messages in the Indy frame on the emulated O2 and restore its scrolling console after Xorg exits on both release lines. [O2 console and launchers](results/2026-11-23-o2-frame.md)
- [x] Verify 192 MiB of writes per emulated O2 release, cold file persistence, DHCP and 32 MiB transfers each way on MEC Ethernet. [Results and manual network setup](results/2026-11-23-o2-io.md)
- [ ] Exercise O2 cache/DMA coherency separately and repeat storage and Ethernet checks on physical hardware.
- [x] Map Octane board support for the emulated configuration, including HEART, Bridge, IOC3 and both QLogic controllers.
- [x] Verify two multi-user serial logins, clean shutdown and a file surviving a cold boot on the emulated Octane. [Test record](https://github.com/salvogendut/NetBSD-xiri/blob/060462d9d8ff211afb1facf8ff6e25fbb09ce850/xiri/platforms/ip30/2026-11-16-m4c-multi-user-login.json)
- [x] Drive full-screen native Xorg on emulated Solid and High IMPACT with IOC3 input and run both IRIX desktop release lines.
- [ ] Qualify each added configuration through boot, I/O, X display, desktop, and applications.
- [x] Measure Octane redraws on both releases with the same HQ4 driver and the IRIS CPU interpreter and JIT. [Window timings](results/2026-11-23-octane-redraw.md)
- [x] Verify a [32-bit HQ4 DMA transfer](results/2026-12-18-octane-hq4-dma.md) pixel by pixel on both IMPACT boards using a diagnostic kernel.
- [x] Compare [HQ4 DMA uploads](results/2026-12-18-octane-uploads.md) with programmed I/O on Solid and High IMPACT. Check partial updates, fallback, full-frame colours and 4Dwm redraws. [NetBSD issue 22](https://github.com/salvogendut/NetBSD-xiri/issues/22)
- [x] Verify [GE11 triangle coverage and depth testing](results/2026-12-18-octane-geometry.md) before Xorg. Compare every pixel on both emulated Octanes and boot with the board absent.
- [x] [Compile eligible OpenGL lists for HQ4](results/2026-12-22-octane-compiled.md) and replay them with live transforms, face culling and two-sided lighting on GE11. Check both desktop releases, older kernels, replacement textures and deleted lists.
- [x] [Measure desktop pauses and geometry work](results/2026-12-22-octane-strips.md). Update the hardware cursor during GLX, divide FAM polling into shorter batches, reuse fixed-function shader matches and send two-light strips to GE11.
- [ ] Track [Xorg memory after repeated client exits](results/2026-12-22-octane-strips.md#closing-and-reopening-each-demo). Repeat the same drag on both drivers and distinguish allocator retention from live GLX resources.
- [ ] Target 20 visible changes per second in Shuttle. Keep the 13-view image and stock Mesa readback comparisons. Measure pauses when 2D applications share framebuffer pages with a 3D window. Check OctaneIntro against the refresh rate with the full desktop running.
- [x] Accelerate the [OctaneIntro logo on High IMPACT](results/2026-12-19-octane-intro.md). Verify packed depth and stencil readback, the line overlay, two-light transforms and continued software rendering on Solid IMPACT.
- [x] [Profile OctaneIntro within the same frames](results/2026-12-20-octane-dispatch.md#where-the-time-goes). Reduce indirect GLX dispatch, batch two-light vertices and defer software triangle setup. Repeat the test on both XiriBSD releases and original IRIX.
- [x] Measure command handling, vertex packing, drawing and readback. [Batch GLX input, reuse IMPACT strip vertices and limit black-clear readback](results/2026-12-20-octane-pipeline.md#where-the-time-goes).
- [x] Compare the [darker OctaneIntro logo](results/2026-12-20-octane-pipeline.md#colour) at a matched pose under Xsgi, stock Xorg and accelerated Xorg. Support Xorg gamma ramps on both IMPACT boards.
- [x] [Compare repeated geometry and synchronous readbacks](results/2026-12-20-octane-motion.md#what-changed). Cull before lighting, group complete strips, overlap CPU background work with GE drawing and check the same Shuttle poses across builds.
- [x] [Verify GE11 model-view, normal transformation and directional lighting](results/2026-12-20-octane-motion.md#ge11-transform-and-lighting-test) in the separate IP30 graphics test kernel on both IMPACT boards.
- [x] [Compare Shuttle's lighting with Mesa](results/2026-12-20-octane-transform.md#how-the-work-is-divided). Count submissions across depth strips, check coverage and colour, and use GE11 for eligible desktop meshes. Keep both release lines and the stock readback checks.
- [x] [Compare Shuttle gestures against Xsgi](results/2026-12-21-octane-motion.md) and check frame intervals against repeated lighting and view records. Exercise the OctaneIntro two-light strips separately from the persistent mesh experiment.
- [x] [Profile display-list playback](results/2026-12-21-octane-motion.md#display-list-playback) including lighting updates and Mesa state changes. Retain the ordinary flush path after the full Shuttle comparisons.
- [ ] Trace the remaining [Shuttle readbacks](results/2026-12-21-octane-motion.md#what-reached-the-graphics-board) alongside the OpenGL calls that need them. Compare guest time and visible updates before changing the transfer path.
- [x] [Skip lit triangles that miss all pixel centres](results/2026-12-20-octane-raster.md#what-changed) and share setup for complete textured strips and quads. Verify the same drag on both sides of the change and compare the readbacks with stock Mesa.
- [x] [Measure Shuttle's vertex program and constant updates and OctaneIntro's X transport](results/2026-12-21-octane-submit.md). Verify both local display selection and repeated GLX disconnects through Icon Catalog.
- [ ] Narrow the [remaining gap to Xsgi](results/2026-12-21-octane-submit.md#visible-motion) on Octane. Measure how much time the driver spends submitting repeated geometry and waiting for the board. Compare visible rates, frame intervals and the same fixed Shuttle poses.
- [ ] Trace the [variation in Maze rates](results/2026-12-20-octane-dispatch.md#regression-checks) with synchronized input, GE submission and scanout timestamps. Compare isolated boots on the [default boards](results/2026-12-20-octane-raster.md#desktop-checks).
- [x] Connect indirect GLX to IMPACT on the emulated Octane. Check colour and depth reads, covered windows, moves, real application launches and over 20 visible FPS in [Inventor Maze on both releases](results/2026-12-18-octane-glx.md).
- [x] Check [source-alpha blending, High IMPACT texture mapping and software fallback](results/2026-12-19-octane-materials.md) on both releases. Run the SGI Inventor, Performer and Octane demos from Icon Catalog.
- [x] [Profile OctaneIntro and Shuttle](results/2026-12-19-octane-scenes.md) against original IRIX and identify where each demo falls back to software.
- [x] [Keep complete 3D windows on IMPACT](results/2026-12-21-octane-resident.md) until the CPU needs their pixels. Check mapped reads, partial writes, coverage, window moves, the VC3 pointer and fallback on both Octane release lines.
- [x] [Measure Octane geometry submission](results/2026-12-21-octane-submission.md). Compare FIFO writes with display-list DMA, reduce the work per lit triangle in Mesa and NetBSD and verify the same Shuttle poses on both rasterizers.
- [x] [Trace the remaining Shuttle readbacks](results/2026-12-21-octane-readback.md) with xclock in two positions. Skip clean 2D screen bands in the [IP30 driver](https://github.com/salvogendut/NetBSD-xiri/pull/34) while IMPACT holds a 3D window.
- [x] Submit [Shuttle on High IMPACT](results/2026-12-20-octane-pipeline.md#shuttle) with a single ordered scene and retain matching textures between frames. Verify depth, blending, edited textures and Solid IMPACT fallback.
- [ ] Measure Rendo's volume rendering against original IRIX and investigate SGI texture colour tables, mipmapped and alpha-tested scenes. Physical Octane geometry startup and firmware remain separate work.
- [ ] Investigate [VPro on Octane and Octane2](SGI-DRIVER-REFERENCES.md#octane-and-octane2-with-vpro) as a separate Odyssey target. Start with XIO detection, a visible rectangle, 2D uploads and the cursor.
- [ ] Apply the [reverse-engineering workflow](ARCHITECTURE.md#reverse-engineering-workflow) to missing graphics initialization, command submission and synchronization behavior; retain probes and physical observations for each implemented interface.

Acceptance: per-configuration support records and repeatable desktop results. Fuel remains outside the execution queue until hardware access and a port assessment exist.

### Future IRIS graphics experiments

Keep the native XiriBSD driver compatible with physical SGI boards.
Two optional IRIS experiments can proceed independently.

- Move GE11 transforms, lighting and triangle setup into host GPU shaders.
  Preserve the guest-visible IMPACT commands. Compare precision, clipping
  and draw order with the current emulator.
- Evaluate an opt-in paravirtualized graphics interface between Mesa and
  IRIS. Detect it explicitly and retain the standard hardware path for
  physical machines and other emulators.

### Octane follow-ups

The [serial login issue](https://github.com/salvogendut/NetBSD-xiri/issues/1)
is complete in IRIS. The [December 18 baseline](results/2026-12-18-octane-serial.md)
exposed lost serial input during graphical login. The [follow-up checks](results/2026-12-18-octane-io.md)
cover the fixes on both desktop images.

- [x] [Octane CD-ROM and SGI Clock](results/2026-12-18-octane-desktop.md). Check the empty drive, insert and open a data disc, eject it and launch the original animated Clock from DesktopTools on both releases.
- [x] [Octane screen savers and shutdown](results/2026-12-18-octane-session.md). Verify Demo, idle activation and saved settings across logins. Cancel and confirm shutdown from 4Dwm as `xiritest` on both releases.
- [x] Keep `ttyC0` input with the serial driver while getty owns the port. Verify paced input with xdm running and retain single-user console access.
- [x] [Real-time clock, #17](https://github.com/salvogendut/NetBSD-xiri/issues/17). Read and set `iocrtc0` with network time off. Verify the changed time after a cold start.
- [x] [IOC3 Ethernet, #18](https://github.com/salvogendut/NetBSD-xiri/issues/18). Verify DHCP, DMA transfers and interrupt counts across a cold boot. Check local xdm, 4Dwm and ctwm with the port disabled.
- [ ] [Physical Octane, #19](https://github.com/salvogendut/NetBSD-xiri/issues/19). Follow the [hardware handoff](https://github.com/salvogendut/NetBSD-xiri/blob/060462d9d8ff211afb1facf8ff6e25fbb09ce850/xiri/platforms/ip30/PHYSICAL-HANDOFF) through a read-only root mount and clean halt.

## Evidence to retain

Each completed experiment should record the following in this repository, with large disk images and imported runtimes kept separately:

| Field | Required information |
| --- | --- |
| Environment | Emulator/version/build features or physical machine; CPU, graphics, memory, firmware, OS and runtime versions |
| Build | Source revisions, toolchain, configuration, patch set, artifact checksums |
| Procedure | Commands, inputs, expected outcome, cold boot or snapshot origin, recovery steps where applicable |
| Result | Logs, observed behavior, failures, and relevant timing or resource measurements |
| Interpretation | Which capability passed, which remains unresolved, and the next decision |

Use small reproducible programs for ABI differences. Use original IRIX as the behavioral reference and hardware runs for device claims. Record a desktop component as original, adapted, replaced, or unsupported so the preservation result remains clear.

## Outstanding decisions

| Question | When to resolve |
| --- | --- |
| Exact physical CPU and graphics configurations | Inventory alongside Milestone 0; required before hardware qualification |
| Reference IRIX version and desktop package set | Selected: IRIX 6.5.22m, desktop packages 6.5.22; complete dependency and clean-reference qualification next |
| Priority applications beyond the desktop | Milestone 0 |
| Required 3D performance and graphics APIs | Before committing to an acceleration effort |
| Qualified emulator and NetBSD build baseline | Milestones 0–1; proposed versions in the emulation plan |
| Required original components versus acceptable replacements | For any component that fails preservation feasibility |
| Native browser target and acceptable performance | Milestone 4 feasibility investigation |

Begin with the development setup checklist, the pinned emulator build and the NetBSD boot loop. Inventory hardware and qualify the supplied reference media alongside implementation. These results will support credible effort estimates and a concrete implementation backlog.
