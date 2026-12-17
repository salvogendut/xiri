# IRIX resource checklist

The Indy playback add-on imports the release-matched SGI `sfplay` and
its dynamically loaded format and sample-rate converters. The donor and
guest paths for both release lines are in the [playback resource table](../lab/irix-hdsp/playback/README.md#build-the-private-update).


The [windows/desks package](../lab/irix-desks/README.md) adds original
`/usr/sbin/ov` at `/emul/irix/usr/sbin/ov` (212,216 bytes, root-owned,
mode 0555). Existing Overview defaults, schemes and libraries are reused.
Its [ledger](../lab/irix-desks/resources.json) separates resource provenance
from desktop acceptance. See the [controls guide](IRIX-WINDOWS.md).

The [document cycle](IRIX-DOCUMENTS.md) additionally imports the original
file-type compiler `fftr`; its [ledger](../lab/documents/resource-ledger.json)
records the source/destination, hash and dependencies. Existing artwork and
rules are reused. Xiri's native executable rule and the native `nawk` alias
are generated integration resources, not additional imported IRIX files.

The File Manager/Dumpster cycle adds original `telldesktop` at
`/emul/irix/usr/lib/desktop/telldesktop` (14,252 bytes, mode 0555).
Its [ledger](../lab/irix-filemanager/resources.json) records the exact source
and dependencies; the [File Manager guide](IRIX-FILEMANAGER.md) covers
installation, hostname configuration and per-user file operations.

The working reference release is **IRIX 6.5.22**, confirmed by the user on
2026-11-02; the [installed-image baseline](results/2026-10-30-irix-vendor-baseline.md)
identifies the maintenance release as **6.5.22m**. Resource and behavior
findings below refer to that installation unless explicitly stated otherwise.

### Provenance of the Downloads images

SuperIRIX published this installed MAME Indy in 2023. The post describes
installing GIMP 1.2.5, xosview and additional applications, and adding custom
Icon Catalog entries. It also mentions scripts in `/usr/people/oracle` for
adding and removing entries. The post calls the OS 6.5.2; the running guest
reported **6.5.22m** with `uname -R`.
[Author’s installation notes](https://forums.irixnet.org/thread-4081.html) ·
[Shared folder and checksum manifest](https://drive.google.com/drive/folders/13iCS-C4rvPxkRDFj0XIWbPCmwuowfYDG)

| Local archive | MD5 matched against the uploader’s `MD5SUM.txt` | Use in Xiri |
| --- | --- | --- |
| `irix65_chd.rar` | `2fdb6e7a0654ff5e875935285ebc8177` | Installed 6.5.22m desktop for comparing applications, resources and catalog layout. Independent donor for the on-target installer. |
| `irix-sgi-freeware-cdroms-chd.rar` | `0a69fbb5f4f3ed4502bb92627fa21c09` | Four SGI Freeware distributions on one hard disk. Disc 4 supplies xmahjongg. [Local inventory of 489 packages](results/2026-11-01-irix-freeware.md) |

The local disk has 21 links on the Freeware page. Its GIMP link resolves to
`/usr/freeware/bin/gimp-1.2`, and `/usr/freeware/bin/xosview` exists. The
two catalog scripts mentioned in the changelog were absent from the stated
home directory in the inspected copy. The shared folder lists one installed
system disk. The two original-media feature-stream donors remain the project’s
reproducible baselines. [On-target donor tests](results/2026-11-27-owner-donors.md)

The current reusable baseline and manual IRIS procedure are in
[XIRI-IMAGE.md](XIRI-IMAGE.md). [IRIX-IMPORT.md](IRIX-IMPORT.md) records exact
source/destination mappings, permission adjustments and the SGI catalog
reference check. Historical installer observations below retain their
original scope; the installed-image payload is now a separate working path.

The [catalog survey](ICON-CATALOG.md) found that Acrobat's imported launcher
was missing its helper and Reader tree. The complete package is now staged
in the [86-path ledger](../lab/irix-acrobat/resources.json): 62 files,
17 directories and seven links, including the wrapper/helper, actual Reader,
libraries, fonts, app-defaults, plug-ins and documentation, plus the missing
`/usr/lib/libMrm.so.1`. Paths are preserved below `/emul/irix`; ELF files use
0555 and original bytes are unchanged. The native `/usr/adobe` alias and
session `ACRO_CONFIG=mipsirix` let the original launcher use native utilities.
Reader renders the bundled sample, changes page and zoom, reopens it through
its file chooser and exits normally in the candidate guest. A separate
[cold-image check](results/2026-11-04-irix-acrobat-image.md) verifies the
packaged catalog launch, PDF and exit. Reader running-icon feedback remains
unresolved; wider PDF/plug-in behavior is separate.

The [terminal follow-up](results/2026-11-04-irix-terminal.md) imports the
original n32 `/usr/freeware/sbin/gnome-pty-helper` beneath `/emul/irix`;
its [ledger](../lab/irix-terminal/resources.json) records the unchanged bytes
and non-setuid destination mode. GNOME Terminal also needs the module's
socket-pair/descriptor interfaces and native PTY setup. The existing `glynx`
and `midnight-commander` files are small launch scripts for `lynx` and `mc`.
Both underlying executables are absent from the diagnostic guest, at their
emulation paths and native `/usr/freeware` aliases. Import their complete
original program/dependency/data trees before judging browser or file-manager
behavior; a successful terminal wrapper is not a test of those programs.

The [interactive-shell follow-up](results/2026-11-04-irix-termios.md) adds no
vendor files. It reuses that helper and runtime, with terminal attributes and
controlling-terminal acquisition supplied by the compatibility module.
The later [preference cycle](results/2026-11-04-irix-preferences.md) fixes
rename and imports the original GNOME Terminal Glade dialog. The expanded
[53-path GNOME ledger](../lab/irix-gnome/preferences-resources.json) preserves
the earlier data and adds that resource. GNOME Terminal, gedit and GIMP save
settings and read them back after relaunch; no source-image user profile is copied.

Other application payload gaps are recorded in the
[catalog survey](results/2026-11-03-irix-catalog.md) and
[software notes](IRIX-SOFTWARE.md). Galculator's Fontconfig configuration and
font discovery are a separate resource path from the core X fonts already
used by the desktop: it reports no default configuration and no fonts.
Emacs, Dia, LyX, xpat2, CaseVision and Eclipse also report missing data or
helpers. Locate and hash the relevant package trees before copying them.
Missing XSGIvc/ReadDisplay interfaces and audio/video prerequisites remain
interface or hardware work; additional files alone do not qualify those tools.

The [2026-11-05 font/menu cycle](results/2026-11-05-newport-text.md) imports
no additional vendor resources. Toolchest's original menu and app-defaults
match the supplied IRIX 6.5.22m image byte for byte; its missing disabled
labels are a native Newport drawing failure. Winterm now explicitly requests
the existing NetBSD 100dpi Adobe Courier Bold bitmap. Read-only comparison
with IRIX's `courB14.pcf.Z` finds 188 identical glyphs and three punctuation
differences; the reference file is retained only as local comparison evidence.

The [winterm reliability cycle](results/2026-11-03-winterm-reliability.md)
reuses the existing libraries, locale data and fonts; it imports no new desktop
resources. The supplied XWsh wildcard default can select NetBSD's scalable
IBM Courier face. Native and original Xlib both observe its intermittent
collapse from 12×21 to 12×2 logical extents. The imported SGI Screen bitmap
face stays at 8×15 on that same failing X server. The native session's
`/etc/xiri/Xresources` initially selected that exact face for terminal text;
the Courier update above supersedes it while preserving user choices. The
[Type1 follow-up](results/2026-11-05-type1-scaler.md) traces the collapse to
native MIPS FPU state loss on signal return and fixes it in the core kernel.
It requires no additional fonts or replacement X libraries; the bitmap
appearance profile remains unchanged.

The immediate application path now imports already installed software from
the supplied disk image. The [installed-desktop inventory](results/2026-11-01-irix-installed-desktop.md)
locates 166 catalog links in 17 tabs, all installed filetype rules/compiled
tables/icons, application defaults and schemes. The xmahjongg executable,
static dependencies, 33 game-data files and existing Freeware registration
are collected together. Importing these resources does not yet qualify
catalog actions or every listed application; original unresolved links and
remaining runtime-data dependencies are recorded separately.

The [desktop repair](results/2026-11-02-desktop-services.md) now gets page and
entry labels through native FAM v1: 18 visible pages, including 21 Freeware
entries. Native FAM needs `/usr/lib/desktop` to resolve to the imported tree;
it cannot use the kernel's foreign pathname lookup. This generated alias and
the service account/configuration are recorded in [IRIX-IMPORT.md](IRIX-IMPORT.md).
The original clients are unchanged. The [icon repair](results/2026-11-02-desktop-icons.md)
now renders Freeware application artwork and FileManager folder/document icons.
Measured record locking and seek offsets let the vendor library read the
existing filetype database and executable tags. Native FAM now resolves
imported paths with `XIRI_FAM_ROOT=/emul/irix`, preserving client event names
and native home fallback. No additional vendor assets were required.

The [original-shell checkpoint](results/2026-11-02-irix-vendor-shell.md)
uses the existing `/bin/sh` import and launches xmahjongg from Icon Catalog.
It adds a native `/emul/irix/dev/null` binding for shell redirection. The
original desktop helpers `launcheffect` and `waitmap` are now located on
IRIX 6.5.22m; their [hash/path inventory](../lab/irix-vendor-shell/launch-helpers.json)
marks them as extracted candidates, not installed or qualified resources.
Opened-icon feedback was still pending at that checkpoint.
The [shell CHD](results/2026-11-02-irix-shell-image.md) includes the native
null-device setup and kernel changes without adding vendor resources.

The subsequent [desktop behavior cycle](results/2026-11-02-irix-desktop-behavior.md)
addresses opened-state feedback through native FAM execution events; the
original filetype artwork was already complete. It also starts `fm -b` and
imports the original granite bitmap. The
[supplementary resource ledger](../lab/irix-desktop-behavior/resources.json)
records that single addition and the generated Desktop/home/Dumpster links.
The [behavior CHD](results/2026-11-02-desktop-behavior-image.md) includes these
changes and retains the older shell CHD. `launcheffect`, `waitmap` and
`telldesktop` remain candidates; they are not needed for this minimal setup.

This is the running record of what xiri needs from the supplied IRIX image.
It separates demonstrated runtime inputs, extracted candidates and assets
still to locate. A file's presence in the image does not prove it is required.
The [resource ledger](../lab/irix-desktop/resource-ledger.json) provides the same
categories in machine-readable form; the linked manifests own the checksums.

Original bytes stay in ignored `.work`. Extract read-only with `ro,norecovery`,
pin the selected files, and stage them in disposable guests with explicit file
modes. New discoveries should update this checklist, their manifest and the
experiment that establishes whether the resource is actually used.

The [user-supplied desktop capture](IRIX-DESKTOP-REFERENCE.md) records the
visual target: populated catalog tabs, icon/toolbar artwork, desktop icons,
SGI colors and a patterned background. Use a known installed application for
the first page/action test; the complete pictured application set is optional.

The [catalog action trace](results/2026-11-02-irix-elfmap-high.md) additionally
checks `/usr/lib/desktop/launcheffect` and `/usr/lib/desktop/waitmap`. Both
return ENOENT in the current staged image. Their source-image presence and
role in launch feedback need inspection before import. xmahjongg's OPEN
rule and opened-state artwork are already present. GIMP's GTK library was
also present; its mapping failure required a kernel address-range change,
not additional resources.

The later [GIMP startup work](results/2026-11-03-irix-gimp.md) identifies
separate application-data requirements. The [GIMP ledger](../lab/irix-gimp/resources.json)
records 1,133 files, 53 directories and 31 symbolic links, all copied beneath
`/emul/irix`: the `share/gimp/1.2`, `etc/gimp/1.2` and `lib32/gimp/1.2`
trees under `/usr/freeware`, three additional plug-in libraries, and the
canonical `/sbin/sh` used by libc's `popen`. The original shell is already
present through `/bin/sh`, but that alias alone does not satisfy `popen`.
Native helpers invoked by the setup script also need
`/usr/freeware -> /emul/irix/usr/freeware`; the runtime installer creates
that link only when the native prefix is unused. GIMP generates its own
per-user `.gimp-1.2` directory. No old user settings or installation database
are imported. The ledger is a resource inventory, not a claim that every
plug-in has been tested.

The [GNOME/gedit follow-up](results/2026-11-04-irix-gnome.md) adds a
[50-path ledger](../lab/irix-gnome/resources.json): original gedit dialogs and
plug-ins, GNOME VFS modules/configuration, `libgnomevfs-pthread.so`, its extra
`libbz2.so.1` dependency and `gedit-icon.png`. All retain their original
paths below `/emul/irix`; no user profile is imported. The threading backend
is loaded dynamically and is absent from the earlier static dependency
closure. Gedit's icon image is present and verified but still fails to load;
help topics and the wider plug-ins need separate checks. The expanded 53-path
import is included by the cumulative image preparation described in
[IRIX-IMPORT.md](IRIX-IMPORT.md#preferences-and-complete-acrobat-resources-2026-11-04).

The repeated startup checks identify further application inputs to inspect:
Evolution's missing `/usr/freeware/share/evolution/default_user` tree and
Gnumeric's GNOME print fonts/`fontmap2` (its dialog names the usual
`/usr/freeware/share/fonts/fontmap2` location). Neither package has been
imported by this cycle. Balsa's partly blank setup and Glade's OAF warning
need diagnosis before assigning them to missing resources.

## IRIX information sources

- [IRIX7 Silicon Graphics Technical Document Archive](https://irix7.com/techpubs.html)
  — user-supplied reference index, checked 2026-11-02. It catalogs SGI manuals
  by document number and revision, including desktop, programming,
  administration and hardware documentation. Use the linked original manuals
  as evidence and record the exact revision and pages used. Unlinked document
  numbers identify missing copies; another revision may be available.
- [IRIX Interactive Desktop User Interface Guidelines, 007-2167-006](https://techpubs.jurassic.nl/library/manuals/2000/007-2167-006/sgi_html/)
  — desktop behavior and interface reference for the acceptance plan.
- [Desktop Integration Guide, chapter 11, 007-2006-130](https://techpubs.jurassic.nl/library/manuals/2000/007-2006-130/sgi_html/ch11.html)
  — Icon Catalog registration; findings and the supplementary customization
  reference are recorded in [IRIX-IMPORT.md](IRIX-IMPORT.md#icon-catalog-reference-check-2026-11-02).
- [Supplied device-driver guide and Newport notes](NEWPORT.md#supplied-sgi-manual)
  — local copy of 007-0911-110, its checksum, relevant pages and hardware limits.

### Original SGI discs and demos

The [JRRA SGI/IRIX CD index](https://jrra.zone/sgi/) is a source of
disc images and archive copies for future testing. Its
[IRIX 6.5 section](https://jrra.zone/sgi/#pg-5) lists the following SGI
part numbers. Use them to locate candidate discs for the
[original-CD workflow](../lab/irix-cds/README.md#try-it-on-an-indy).

| Disc in reader order | 6.5.22f, November 2003 | 6.5.30f, August 2006 |
| --- | --- | --- |
| Foundation 1, June 1998 | `812-0759-002` | `812-0759-002` |
| Applications | `812-0877-022` | `812-0877-030` |
| Installation Tools and Overlays 1 | `812-0818-022` | `812-0818-030` |
| Overlays 2 | `812-0819-022` | `812-0819-030` |
| Overlays 3 | Unused by the 6.5.22f desktop profile | `812-0817-030` |

For graphics and Software Manager tests, browse [Demos](https://jrra.zone/sgi/#pg-8).
Candidates include the IMPACT 6.2 collection, IndiZone, the O2 and Octane
1.3 discs for IRIX 6.5 and the general and O2 collection for 6.5.11.
The index also separates [Freeware](https://jrra.zone/sgi/#pg-1),
[Development](https://jrra.zone/sgi/#pg-10),
[patches](https://jrra.zone/sgi/#pg-4) and
[other IRIX products](https://jrra.zone/sgi/#pg-3).

Only the index was checked on December 17, 2026. Revision 06 used the
project's existing original media. For a new test, record the disc's
source, part number and SHA-256 separately. Compare the full disc image
with the [6.5.22 audit](results/2026-11-14-irix-donor-audit.json)
or the [6.5.30 audit](results/2026-11-14-irix-6.5.30-audit.json).
The CD reader needs a mountable EFS image. A tar archive cannot serve
as the disc in the emulated drive.

To check a disc whose filename differs from ours, print the reference
hashes in drive order from the Xiri checkout. Use `6.5.30f` in place of
`6.5.22f` for the other set. Compare the full hash with the last command.

```sh
PYTHONPATH=lab/irix-cds python3 - 6.5.22f <<'PYTHON'
import sys
from build_plan import media
for name, digest in media(sys.argv[1]).values():
    print(digest, name, sep='  ')
PYTHON
sha256sum "/path/to/your/disc.iso"
```

A different hash means the copy differs from the one tested. On the
guest, `xiriprep --check` lists the discs. Verification of the disc
identifiers and selected files happens during import.

## Already extracted

| Resource | Image paths | Evidence and current use |
| --- | --- | --- |
| Granite backdrop | `/usr/include/X11/bitmaps/granite` | [Supplementary ledger](../lab/irix-desktop-behavior/resources.json); copy beneath `/emul/irix`, mode 0444. Original 4Dwm supplies the background pixmap; `fm -b` supplies desktop icons. No Xsgi or saved root session is imported. |
| SGI desktop toolbar bitmaps | `/usr/include/X11/bitmaps/sgidesktop` | Fresh `fm` requests seven names from this missing directory. The separate [copy ledger](../lab/irix-desktop-bitmaps/copy-ledger.json) pins 48 files and six aliases, imported beneath `/emul/irix`; these are distinct from filetype iconlib artwork. |
| Original applications and runtimes | Toolchest/4Dwm under `/usr/bin/X11`; `/usr/sbin/winterm`, `/usr/sbin/xwsh`; ABI-specific rld/libc and library closures | [Desktop](../lab/irix-desktop/manifest.json), [winterm](../lab/irix-winterm/manifest.json), [xclock](../lab/irix-xclock/manifest.json). Keep complete per-application closures; static DT_NEEDED discovery does not cover later loading. |
| Toolchest menu and defaults | `/usr/lib/X11/system.chestrc`, `/usr/lib/X11/app-defaults/Toolchest` | [Desktop manifest](../lab/irix-desktop/manifest.json); both remain unchanged. The development desktop adds [native launch overrides](../lab/irix-installed-desktop/toolchest.chestrc): the vendor `.sh` actions force the imported static n32 shell, currently rejected at exec. The local `toolchest(1X)` manual documents `f.exec`/`MWMSHELL` and menu overrides. |
| Motif key names | `/usr/lib/X11/XKeysymDB` | [Resource pin](../lab/irix-toolchest-input/resources.json). Missing names produce translation errors and prevent tested keyboard navigation; install readable by ordinary users under `/emul/irix`. |
| SGI color values | `/usr/lib/X11/rgb.txt` | [Resource pin](../lab/irix-toolchest-input/resources.json). Source of numeric SGIGray76/SGIDarkGray values. Current Toolchest uses explicit Xt numeric overrides. Original xclock additionally requests SGILightGray (170,170,170) and SGISlateBlue (113,113,198), both present in this file; its current launch still warns about those names. Copying the file does not constitute qualified server color-name support. |
| SGI Screen fonts | `/usr/lib/X11/fonts/misc/Scr*.pcf[.Z]` | [Selected font manifest](../lab/irix-x11-fonts/manifest.json): 22 fonts, 118,634 bytes. All 22 are indexed; xwsh's requested 15-pixel medium face renders in native xterm in both modes/identities. Use the native X server's font path, distinct from the foreign filesystem. |
| SGI Clock fonts | `/usr/lib/X11/fonts/ps2xlfd_map` and `/usr/lib/X11/fonts/misc/iris{10,12,13}.pcf.Z` | [Four pinned resources](../packaging/xiriprep/plans/iris.fonts) from the owner's Overlay 1 or matching Indy donor. Preserve the paths under `/emul/irix` and generate `misc/fonts.dir` with `mkfontdir`. [Clock check](XIRIPREP.md#verify-sgi-clock) |
| X locale data | `/usr/lib/X11/locale/locale.alias`, `locale.dir`, `C/{XI18N_OBJS,XLC_LOCALE}`, `iso8859-1/{Compose,XI18N_OBJS,XLC_LOCALE}` | [Font/locale manifest](../lab/irix-x11-fonts/manifest.json). Alias/directory files were already staged; the [resource experiment](../lab/irix-x11-fonts/README.md) adds C/ISO8859-1 data separately from fonts; the [access follow-up](results/2026-10-31-irix-winterm-access.md) verifies successful checks and reads of `C/XLC_LOCALE`, clearing the earlier locale/font failure. External modules mentioned by XI18N_OBJS and other locales remain unqualified. |
| Terminal defaults and launcher | `/usr/lib/X11/app-defaults/XWsh`, `IWsh`; `/usr/sbin/winterm`; `/usr/bin/gettxt` | [Winterm manifest](../lab/irix-winterm/manifest.json). XWsh defaults are now checked and read successfully. IWsh consumption remains unqualified. The launcher’s gettxt helper still fails exec; explicit WINTERM allows the unchanged script to launch xwsh with a native shell. |
| Window-manager and desktop defaults | `/usr/lib/X11/app-defaults/4DWm`, `system.4Dwmrc`, `system.4Dwmdesks`, `system.backgrounds` | [Desktop manifest](../lab/irix-desktop/manifest.json). Staged for the 4Dwm startup experiment. Its 4 KiB library boundary is resolved; GL initialization now passes its fixed/local mapping; the PRDA checkpoint clears the subsequent libc fault. Explicit mode 0444 is required after copying onto existing resource files: correct hashes alone did not ensure UID1234 could read them. The readable defaults work for window management with SG_manageSession/SG_autoSave disabled. Saved-session file operations, referenced artwork and full runtime behavior still need qualification. |
| Session scripts and default icon/device lists | `/usr/lib/X11/xdm/Xsession`, `Xsession.dt`, `Xresources`, `DefaultDeviceList`, `DefaultIconList`; corresponding `/var/X11/xdm` paths | [Session analysis](../lab/irix-desktop/session.json) and [desktop manifest](../lab/irix-desktop/manifest.json). Reference for launch order, resource lookup, per-screen setup and restoration. Adapt selected behavior to native X.org/NetBSD services. |
| Desktop helpers and programs | `/usr/lib/desktop/*`; `/usr/sbin/fm`, `bgicons`, `iconcatalog`, `genDeviceIcons`, `FLtoPopDB`; `/usr/bin/X11/wait4wm`, `tellwm`, `reaper` | The [next-component manifest](../lab/irix-desktop-components/manifest.json) adds the complete static n32 closure for fm, bgicons, iconcatalog and fmserv: 38 ELF paths and 16 selected resources, with no unresolved static dependencies. This includes seven libraries beyond the old 4Dwm/Toolchest closure: libimdModel, libimdApp, libimdIconPanel, libMediaViewer, libmediaclient, libpthread and librpcsvc. Delayed loading and service behavior remain to qualify. |

## Still to locate or qualify

The [mkdir follow-up](results/2026-11-01-irix-desktop-mkdir.md) clears
session-directory creation without adding image assets. `bgicons` exits zero
and creates generated state under `$HOME/.desktop-xiri-indy` and
`$HOME/.desktophost/xiri-indy/Icons`. Icon Catalog opens an empty main window;
its original defaults name the dummy page `Blank`, and that earlier test
did not stage system catalog pages. Emptiness alone is not a compatibility failure. Populated pages
and actions need a separate test with a known installed application.

The earlier [pipe retry](results/2026-11-01-irix-desktop-pipe.md) rendered a
FileManager window and the home-folder invocation exited zero. Repeated select
EINVAL blocked usable browsing; that CI capture timed out. The newer desktop
service result supersedes this startup boundary and lists native files, with
fmserv and FAM present. Earlier waitsys
limitations also remain open. Filetype classification and Freeware artwork
now pass the later icon repair; broader actions and delayed services still
need runtime checks. Missing `uxsgiimd`/`uxsgierr`
message catalogs remain diagnostic candidates; current evidence does not
establish them as startup prerequisites.

| Candidate | What to record next |
| --- | --- |
| Icon, bitmap, cursor and backdrop assets | `/usr/lib/images` and `/usr/lib/filetype/iconlib` are now imported by the installed-desktop ledger. Freeware application artwork and FileManager folder/document icons render; other backdrops, devices and cursors still need individual qualification. Preserve original formats, case and layout. |
| File-type rules and actions (FTR) | The imported `/usr/lib/filetype` includes source definitions, compiled `.otr` tables and iconlib. The vendor classifier now identifies xmahjongg, xclock, directories and text files. Launch/open actions remain separate from this classification and artwork qualification. |
| Color schemes, palettes and saved preferences | xwsh actually probes `/usr/lib/X11/{,C/}schemes/{Base,Myers}/BaseColorPalette` and `$HOME/.desktop-xiri-indy/schemes/{Base,Myers}/BaseColorPalette`. The implemented checks return `ENOENT` for these candidates in the guest, and xwsh continues to terminal setup. Inventory the image files and qualify appearance separately. Two numeric Toolchest colors do not establish full SGI appearance. |
| Additional fonts, aliases and encodings | Record actual requests from each original client. The private inventory has broader Fixed-font metadata; only the selected Screen family is in the import experiment. Preserve XLFD names and alias relationships. |
| Locale/input-method modules and catalogs | Resolve any actual module loads named by XI18N_OBJS; inventory message catalogs used by gettxt and desktop helpers. The xwsh error path now probes `/usr/lib/locale/C/LC_MESSAGES/uxsyserr`, `C/Xopen/LC_MESSAGES/uxsyserr` and `C/LC_MESSAGES/uxsyserr.cat`; the later fork failure also probes the corresponding `uxsgierr` paths. Their absence does not prevent the fallback English diagnostic. Multilingual locales and input methods are separate from the current C-locale checks. |
| File monitoring and desktop services | Trace fm/fam-related behavior, cache helpers, device icon discovery and interprocess messages. Pin required binaries, data and protocol behavior before selecting an original or native service. |
| Help and application catalogs | Icon Catalog data is located at `/usr/lib/desktop/iconcatalog/pages`; the binary closure and original IconCatalog defaults are extracted. The original defaults name the empty fallback page Blank, now visibly rendered. The installed-image import now stages all 166 original page links and their available launch targets; catalog rendering and actions still need runtime qualification. SGIHelp/InSight and application registration remain unqualified. Installed manuals are also useful private behavior references. |
| Conditional session helpers | Qualify soundscheme/audio settings, powersaver, sysmon integration, first-login tasks and user `.sgisession` hooks separately; they are not all prerequisites for the first desktop display. |

## State supplied by xiri

`HOME`, a writable per-user home, user/group records, shell selection and X
connection credentials are session configuration. They should be supplied for
the NetBSD user rather than copied as old machine/account state. Current probes
use an explicit environment; an absent HOME caused an earlier Toolchest crash,
and xwsh rejects a numerical uid without an account record. The font experiment
uses synthetic foreign passwd/group fixtures to investigate that lookup.

Per-user `.desktop`/`.desktophost` state, `.chestrc`, `.Sgiresources`, `.Xdefaults` and saved
sessions must be tracked as generated or deliberately migrated state, distinct
from system defaults. XUSERFILESEARCHPATH, locale and helper PATH choices also
belong in the launch record. NetBSD's shell and native X.org server remain the
foundation. The [PTY checkpoint](results/2026-10-31-irix-pty.md) uses native
ptm/ptyfs allocation and ownership, a group-0/mode-0600 disposable ptyfs mount,
and a nullfs view under `/emul/irix/dev/pts` with the first 400 IRIX q/r aliases.
These are generated native session resources, not files to import from IRIX.
The [shell checkpoint](results/2026-11-01-irix-shell.md) now runs native
`/bin/sh` through original winterm/xwsh and accepts typed commands. No further
image resources were needed: the existing Screen fonts, C locale, XWsh defaults
and original runtime closure suffice for this path. The native helper verifies
and reopens `/dev/pts/N` before acquiring the controlling terminal, sets 80x24,
and execs `/bin/sh -i`; this avoids the observed layered-tty revoke panic.
The test uses explicit HOME, PATH, WINTERM and a reserved numeric UID; production
account/session setup, gettxt, foreign signal handlers, resize and normal app
exit still need work. The image's Xsgi, kernel, device nodes and boot
scripts remain reference inputs for the native NetBSD integration.

The [desktop acceptance plan](ROADMAP.md#milestone-3-original-desktop-proof)
links the supplied SGI interface guidelines. A component is complete only when
its resources and behavior have both been checked in the supported session.

The [4Dwm loader checkpoint](results/2026-11-01-irix-elfmap-subpage.md) now handles the two 4 KiB data boundaries and passes 750 mapping/limit checks. The [fixed/local mmap checkpoint](results/2026-11-01-irix-mmap-local.md) now also clears GL initialization, with 660 mapping cases and native page-zero controls. The [measured PRDA checkpoint](results/2026-11-01-irix-prda.md) now clears that libc fault, with 80 executions / 180 records plus fork and native-exec controls. The [4Dwm session](results/2026-11-01-irix-4dwm.md) now passes reparenting, pointer focus, key delivery and dragging alongside Toolchest and a working winterm shell. Session saving is explicitly disabled; desks, restoration and complete desktop services remain open.

The combined [4Dwm session](results/2026-11-01-irix-4dwm.md) also explicitly
installs the pinned XKeysymDB and rgb.txt in mode 0444. Its shell-only seed did
not include the prior Toolchest keysym installation. These are existing image
assets, not additional dependencies to extract. The later measured `_SC_MAC`
query now reports MAC support absent, matching the original image and removing
the Trusted Path panel. No new font import was required for this fix.

With session saving enabled, 4Dwm probes HOME/.xroomsrc, its .tmp peer and
HOME/.desktop-127.0.0.1 for the controlled display. That earlier capture hits
unimplemented mkdir/unlink/fsync/rename and later `(null).tmp`. mkdir is now
qualified, but saved-session behavior has not been retried. These are
generated user-state dependencies to implement and qualify, not missing
original artwork or configuration files to extract.


The home-folder launch additionally probes `/var/config/desktop` and
`$HOME/.disableDesktop`. Track these as service/user enablement candidates;
the lookup does not prove either file must be imported. Native session policy
should supply enablement and per-user preferences. No new image assets were
required for pipe support or the initial FileManager rendering.

## Software installation and persistent users

The [freeware inventory](results/2026-11-01-irix-freeware.md) identifies four
May 2004 CD sets. The selected xmahjongg package supplies catalog install/
removal hooks, two icon `.fti` files and a `.ftr` rule; retain these together
with its software payload. The hooks require original `iconcatalogedit` and
the file-type Makefile/tool chain. Test their actual execution and native
filesystem effects before claiming installation support.

Original `inst`, `swmgr`, `SoftwareManager` and `iconcatalogedit` plus their
37-path static closure are pinned in the [installer manifest](../lab/irix-installer/manifest.json).
`/var/inst/machfile` is generic input; the old installation's package history
must not claim software absent from the Xiri runtime. Installed manuals and
`/etc/stdcshrc`, `/etc/stdlogin`, `/etc/stdprofile` are privately inspected
references. Native user accounts use `/usr/people/<username>` and generate
fresh desktop state there. Original root sessions use `/` as HOME. See the
[software/home design](IRIX-SOFTWARE.md).

The earlier [shared-mapping retry](results/2026-11-01-irix-installer-shared.md) reads
and maps the staged 5025-byte `/var/inst/machfile`, but CPU identification is
still incomplete. That cycle identified a process-compatibility requirement:
the target-directory helper needed `sproc`, subsequently implemented below.
Keep hardware-query support distinct from resource staging. Package payloads,
original hooks and icon/type assets remain required later; no catalog entry
has yet been installed.

The [original sproc reference](results/2026-11-01-irix-sproc-reference.md)
establishes the process/VM contract: private PRDA/LOCAL
state, shared mapping updates and the unblock/exec/exit lifecycle. Its probes
need no additional vendor resource imports. Keep package payloads, hooks and
catalog assets pending until the original installer actually consumes them.


The [sproc installer retry](results/2026-11-01-irix-installer-sproc.md) now
executes native `/bin/sh`. F_DUPFD failed at that checkpoint; the later
adapter now supplies both pipe redirections. The trace also
identifies searches for `ls` and `mkdir` through IRIX-style directories that
omit `/bin`. Inventory original `/usr/bin/ls` and `/usr/bin/mkdir` plus their
runtime closure if staging original helpers is chosen; otherwise qualify an
explicit native bootstrap search arrangement. No additional utility has been
imported by this cycle. Keep this new helper requirement distinct from the
still-pending xmahjongg payload, original hooks and catalog/type assets.


The [F_DUPFD retry](results/2026-11-01-irix-installer-dupfd.md) now supplies
both helper pipe descriptors. No additional resource was imported; the
later [time retry](results/2026-11-01-irix-installer-time.md) fixes the time
returns while the helper/output/completion boundary remains. The successful
[xclock time checks](results/2026-11-01-irix-time.md) reuse its pinned executable,
libraries and app-defaults, native fonts and standard X colors, with `TZ=UTC0`.
No additional clock resource was imported; timezone/DST data remains unqualified.

The [helper trace](results/2026-11-01-irix-installer-helpers.md) now identifies
the installer's embedded target-directory bootstrap. Its native execution
needs `ls`, `mkdir`, `mv` and `ln` reachable through a PATH that omits `/bin`.
Explicit `/usr/bin` aliases qualify this narrow path in disposable guests;
no original utility was imported. The script also requests IRIX `stat -qd`,
which NetBSD rejects. Inventory the original `/usr/bin/stat` and its runtime
closure, or measure and implement an explicit native argument adapter. The
script's fallback device value zero does not qualify filesystem identity or
cross-filesystem installation. Signal handling and child reaping are kernel
requirements, separate from these utility resources. Existing xmahjongg,
package-hook and Freeware catalog requirements remain open.

The [signal reference](results/2026-11-01-irix-signal-reference.md) adds no
runtime resource imports. Its independent fixtures measure kernel interfaces;
private inspection of the already staged n32 libc confirms the trampoline
convention. Signal support must accommodate that original runtime. It does
not supply missing utilities, package payloads or catalog assets.


The [traditional-signal checkpoint](results/2026-11-01-irix-signal.md) needs
no additional vendor runtime resources. It qualifies frame/mask/FPU handling
and the measured wait-any callback with independent fixtures. Original
installer retries are deferred while the installed-image payload is tested;
package hooks, package history and application behavior remain distinct from
copying existing Icon Catalog registration.


The 2026-11-02 [customization reference check](IRIX-IMPORT.md#icon-catalog-reference-check-2026-11-02)
records the user's local wiki copy and its hash. System Toolchest/background
files are already imported. Personal menu/background overrides, optional
image-renderer dependencies and visual-login face/logo assets are explicit
later candidates. Native NetBSD Xorg and session startup remain authoritative;
IRIX Xsgi and chkconfig configuration recipes are not applied to the host.
