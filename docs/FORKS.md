# Fork development

Use these pull request targets for Xiri development.

| Project | Remote | Local development checkout | Pull request base |
| --- | --- | --- | --- |
| Xiri | [salvogendut/xiri](https://github.com/salvogendut/xiri) | `.` | `main` |
| IRIS | [salvogendut/iris](https://github.com/salvogendut/iris/tree/xiri) | `../iris` | `xiri` |
| NetBSD | [salvogendut/NetBSD-xiri](https://github.com/salvogendut/NetBSD-xiri/tree/xiri) | `../NetBSD-xiri` | `xiri` |

The NetBSD checkout is now `../NetBSD-xiri`; `../NetBSD-nixbench` is a
compatibility symlink to it, preserving older reproduction commands.
The [consolidation record](results/2026-11-01-xiri-branches.md) records the
merged histories, removed branch names and verification. Work includes both
the IRIX compatibility chain and XFS in NetBSD, and all NetBSD/frontend/TLB
changes in IRIS. The default branches remain available for upstream tracking.

## Continue development

Start each change on a topic branch from the latest remote PR base. If the
checkout is busy, use a separate worktree for the topic. For example, to
submit an IRIS change, run the following from the Xiri checkout.

```sh
git -C ../iris fetch origin xiri
git -C ../iris switch --no-track -c topic/indy-camera origin/xiri
# Make the change, commit it, and run the affected tests.
git -C ../iris push -u origin topic/indy-camera
gh pr create --repo salvogendut/iris --base xiri --head topic/indy-camera --fill
```

Include the validation results in the PR. If a repository also requires PRs
for updates to an existing topic branch, publish the follow-up on a fresh
topic from the fetched integration base, include the prerequisite commits and
link the earlier PR. NetBSD applied this rule to the Indy capture-counter
follow-up. Once a PR merges, fast-forward the local base and remove its
completed topic branch. [NetBSD follow-up](https://github.com/salvogendut/NetBSD-xiri/pull/12)

When upstream supplies an equivalent feature, use its implementation and remove
the redundant fork code, tooling and documentation. Compare behavior and tests
before removal: a frontend adapter or an additional regression may still be
needed even after the underlying feature is upstream. Keep integration journals
in this repository, and keep the remaining IRIS patches small enough to propose
individually upstream. Use forward cleanup commits without rewriting shared
history. The [first delta audit](results/2026-11-14-iris-delta-cleanup.md) records
the replacements and the remaining patch groups.

Use separate build output paths for a new source tree or architecture, and
keep kernel builds sequential with at most two jobs. Branch consolidation does
not repin qualified kernels, emulator binaries, runtime resources or guest disks.

## NetBSD-current integration

On November 23 the NetBSD `xiri` branch merged the fork's `origin/trunk`
at `030cc2c5e48`, followed by official NetBSD `upstream/trunk` at
`ceb0f3e0bad`. The integrated kernel is **11.99.11**. Build the kernel and
`compat_irix_o32.kmod` together. When updating a guest from 11.99.9, stage
the new module in `/stand/sgimips/11.99.11/modules/compat_irix_o32/`
before booting the new kernel. [Builds and guest checks](results/2026-11-23-netbsd-current.md)

The [December 22 Octane display-list cycle](results/2026-12-22-octane-compiled.md)
checked [IRIS upstream at `6fdbccc3`](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249).
[IRIS PR 22](https://github.com/salvogendut/iris/pull/22) already
includes it at `54a7fb22`. That revision ran the High IMPACT motion and
fixed-view checks. The native and three-boot checks used `6377124f`.
No additional emulator patch was needed. Use the
[HQ4 v5 kernel sources](https://github.com/salvogendut/NetBSD-xiri/commit/6bd76acba42ae990470d53ec4a9896bdcf46fb05)
when building the matching Xorg modules.

The December 22 follow-up started from [Xiri main at
`5d72ef2a`](https://github.com/salvogendut/xiri/commit/5d72ef2a7fd428680fe86387d6e33fbe594d20fd)
and [NetBSD xiri at
`f92ee65f`](https://github.com/salvogendut/NetBSD-xiri/commit/f92ee65facbdc3028f306d53d1b7621f76a85de3)
after the display-list merges. A fresh fetch of `techomancer/iris` still
returned [`6fdbccc3`](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249),
already included in `54a7fb22` on [IRIS PR 22](https://github.com/salvogendut/iris/pull/22).
We used that build for the [Octane geometry, motion and cursor tests](results/2026-12-22-octane-strips.md)
on High IMPACT. No further IRIS change was needed.
Build the private Xorg modules against the [v6 NetBSD sources](https://github.com/salvogendut/NetBSD-xiri/commit/5410cd1a45cd9d8518d1dfda7f7e2c1efe39117c).

The clean Indy installer cycle rechecked IRIS upstream at `a05289ef`. The
`xiri` branch at `08e53ba7` already contains it. The stock bootstrap and
desktop tests use the pinned accelerated Newport build at `0bc52567`.

## Octane integration

On December 26 we consolidated the previously qualified graphics stack.
The trees after merging [NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31)
and [34](https://github.com/salvogendut/NetBSD-xiri/pull/34) and Xiri
[PR 44](https://github.com/salvogendut/xiri/pull/44),
[49](https://github.com/salvogendut/xiri/pull/49) and
[50](https://github.com/salvogendut/xiri/pull/50) matched the local merge
previews. The final revisions were NetBSD `6891eaeb` and Xiri `f5da74f`.
All 223 host tests passed on the preview. The slower persistent mesh
experiment in [PR 48](https://github.com/salvogendut/xiri/pull/48) was
closed. The [GLX memory follow-up](results/2026-12-26-octane-memory.md)
uses this base. We fetched [IRIS upstream at `97c9fff7`](https://github.com/techomancer/iris/commit/97c9fff77400ac2f199633223c5d87e0385bf9d8)
and kept IRIS `54a7fb22` for direct comparisons with December 22. The
upstream integration and its graphics checks are a separate step.

The [December 21 Octane disks](results/2026-12-21-octane-submit.md#try-it)
use Xiri `b898a6c2` and the IRIX module from
[NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31)
at `4fb6643ced2`, based on `a56d503e9ec`. They keep the previous IP30
kernel, Xorg executable and wsfb driver. The local stream settings apply
to the IRIX module. The private Mesa, GLX and catalog launcher changes
are confined to the Octane lab. The [measurement record](results/2026-12-21-octane-submit.json)
identifies the executable inputs and both disks. The December 21 fetch
of `techomancer/iris` confirmed `6fdbccc3`, already included in
[IRIS PR 22](https://github.com/salvogendut/iris/pull/22) at `54a7fb22`.
The original IRIX and XiriBSD timing runs use the same earlier IRIS
build at `6377124f`.

The [next pair of Octane disks](results/2026-12-20-octane-raster.md#try-it)
keeps the kernel, module, Xorg server and wsfb driver from the lighting
tests below. Xiri `545aaf3e` updates the private GLX and Mesa modules
together. Both use version 2 of the private vertex stream. Xiri
`0a02ea73` adds a host comparison for the recorded Shuttle views.
The [test record](results/2026-12-20-octane-raster.json) identifies
the builds by hash.

For the [Octane framebuffer checks](results/2026-12-21-octane-readback.md)
we fetched [IRIS upstream](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249)
on December 21 and 22. Both checks found `6fdbccc3` at the tip, already
an ancestor of `54a7fb22` in [IRIS PR 22](https://github.com/salvogendut/iris/pull/22).
There was nothing further to integrate. We used `54a7fb22` for the
Vulkan comparison with original IRIX and the CPU raster tests on both
XiriBSD releases. The native scanout and desktop checks used `6377124f`.
The [IP30 display driver](https://github.com/salvogendut/NetBSD-xiri/pull/34)
at `780ebd6c` builds on NetBSD `4279edb6`. The Xiri checks start at
`3bc440c2`.

The [desktop lighting tests](results/2026-12-20-octane-transform.md)
use Xiri `9c6405d6` and [NetBSD PR 30](https://github.com/salvogendut/NetBSD-xiri/pull/30)
at `09211a59d8a`. The latter starts at
`dee2023bc9c`, which includes both NetBSD PRs below. Xiri
[PR 41](https://github.com/salvogendut/xiri/pull/41) merged at
`04086678`. Use the IP30 desktop configuration, its matching module
and the three private Xorg modules together. Both boards matched
stock Mesa on ten readbacks. All 28 full-screen comparisons matched
the XRGB mapping.

The [Octane motion tests](results/2026-12-20-octane-motion.md) pair the
private Mesa build with [NetBSD PR 28](https://github.com/salvogendut/NetBSD-xiri/pull/28)
at `31abe2210c2`, based on `origin/xiri` at `e5a0da132dc`. HQ4 sends
shorter commands for opaque geometry, reuses verified texture layouts
and clears black backgrounds while the geometry engine draws. The
kernel and matching module passed the Solid and High IMPACT checks.
All 26 full-screen comparisons matched the mapped framebuffer.

The standalone [GE11 lighting check](results/2026-12-20-octane-motion.md#ge11-transform-and-lighting-test)
uses [NetBSD PR 29](https://github.com/salvogendut/NetBSD-xiri/pull/29)
at `35116f740cc` on the same `e5a0da132dc` base. The
`XIRI_IP30_HQ4_GL` diagnostic drew the expected image on both boards
and also booted with graphics disabled. The two desktop images use
`XIRI_IP30_DESKTOP` from PR 28.

NetBSD `xiri` merges the Octane topic at `58fa1421606` and carries the
native display, input and modular desktop configuration at `fbb11636cc4`.
Use `sys/arch/sgimips/conf/XIRI_IP30_DESKTOP` for a current build. The
November 23 cycle checked IRIS upstream at `a05289ef`, already integrated
in `08e53ba7`. [Octane build and qualification](results/2026-11-23-octane-desktop.md)

The [December 18 Octane checks](results/2026-12-18-octane-io.md) use the
kernel at `057fccf23ac` from [NetBSD PR 21](https://github.com/salvogendut/NetBSD-xiri/pull/21).
It adds `iocrtc0` and `iec0` and keeps the wsdisplay console poller
from taking characters from an open serial terminal. The
[physical handoff](ROADMAP.md#octane-follow-ups) still uses the pinned
read-only M4a kernel.

[NetBSD PR 20](https://github.com/salvogendut/NetBSD-xiri/pull/20)
(`c7ade7a0880`) adds a separate [HQ4 DMA diagnostic](results/2026-12-18-octane-hq4-dma.md).
Only the opt-in `XIRI_IP30_HQ4_DMA` configuration uses the test code.

For [on-demand readback and the VC3 pointer](results/2026-12-21-octane-resident.md)
pair [NetBSD PR 32](https://github.com/salvogendut/NetBSD-xiri/pull/32)
at `069f2fd9e34` with the wsfb driver at Xiri `8254101f`. Both desktop
releases retain the local GLX transport from Xiri PR 44 and NetBSD
PR 31. The December 21 upstream check found `6fdbccc3` already in
[IRIS PR 22](https://github.com/salvogendut/iris/pull/22) at `54a7fb22`.
The comparison uses that build for both CPU and Vulkan rasterization.

The [Octane geometry submission checks](results/2026-12-21-octane-submission.md)
start from the merges of Xiri PR 46 (`9901980a`) and NetBSD PR 32
(`e4f52259`). Pair Xiri Mesa `10d2bd22` with the IP30 kernel in
[NetBSD PR 33](https://github.com/salvogendut/NetBSD-xiri/pull/33)
at `51eaa1a6044`. The December 21 recheck of `techomancer/iris` found
`6fdbccc3` already in IRIS PR 22. We kept `54a7fb22` for the CPU and
Vulkan comparisons and `6377124f` for the native and three-boot checks.
The geometry changes require no additional emulator patch.

The [December 21 Octane motion checks](results/2026-12-21-octane-motion.md)
started at Xiri `3bc440c2` and NetBSD `4279edb6`. A fresh check of
[IRIS upstream](https://github.com/techomancer/iris/commit/6fdbccc3275e6532fbc7ee1d7e70e79a2e77b249)
found the same `6fdbccc3` already included in
[IRIS PR 22](https://github.com/salvogendut/iris/pull/22) at `54a7fb22`.
That emulator ran both XiriBSD and the original IRIX 6.5.30f control.
The standalone and combined Mesa checks on `6377124f` matched all ten
stock Mesa readbacks on both boards. The paired desktops keep the local
transport from [Xiri PR 44](https://github.com/salvogendut/xiri/pull/44)
and [NetBSD PR 31](https://github.com/salvogendut/NetBSD-xiri/pull/31).
No further emulator integration was needed.

## IRIS upstream updates

The December 20 desktop lighting cycle rechecked
[`techomancer/iris` at `26b9be8f`](https://github.com/techomancer/iris/commit/26b9be8fc3797bcfb4a5f68aa37de4f48677cbb9).
[IRIS PR 21](https://github.com/salvogendut/iris/pull/21) merged into
`xiri` at `3d8d6158`. Its tree matches the tested build at `1b000e94`,
and the fetch found no further upstream commits. Both releases passed
4Dwm and ctwm login, Maze, window stacking and clean shutdown on this
tree. Those checks ran on separate overlays with concurrent guests.
The [motion comparison](results/2026-12-20-octane-raster.md#visible-motion)
keeps the original IRIX and XiriBSD runs on `6377124f`.

On December 20 the Octane motion cycle fetched `techomancer/iris` through
[`26b9be8f`](https://github.com/techomancer/iris/commit/26b9be8fc3797bcfb4a5f68aa37de4f48677cbb9).
[IRIS PR 21](https://github.com/salvogendut/iris/pull/21) integrates four
snapshot commits at `1b000e94`, based on `origin/xiri` at `2ef581b9`.
These cover a two-CPU Octane, Origin 200, single-node Origin 2000 and
Onyx2, and IP35. Conflict resolution preserved the frontend's disk
paths, storage activity and paused-save directory.

The locked Linux build produced `iris` and `iris-ci` in
`.work/emulators/iris-xiri-1b000e94/accelerated/`. Library tests passed
6,435 cases with 109 ignored and `IRIS_TEST_GPU=skip`. This run excluded
`iris-gui`. All six snapshot schema tests passed. Single-CPU Octane
cold boots of the [two previous test disks](results/2026-12-20-octane-pipeline.md#try-it)
passed xdm, 4Dwm, Maze redraw, restacking, logout, native ctwm and
power-off on separate overlays. The [new disks](results/2026-12-20-octane-motion.md#desktop-checks)
passed the same checks. The performance comparison keeps
`6377124f` for both XiriBSD and the original IRIX reference.

On December 20 a second fetch found [`e3de19af`](https://github.com/techomancer/iris/commit/e3de19af38eba8d87129938fcd1bc7d179d89539).
[IRIS PR 20](https://github.com/salvogendut/iris/pull/20) carries the
clean merge `32368d77` on top of `faea6335`, the merge of PR 19. Upstream
links DXC statically on Windows and moves GPU execution out of the
ordinary CI jobs. Windows execution was not tested locally.

On Linux x86-64 the locked accelerated build passed 6,512 workspace
tests with `IRIS_TEST_GPU=skip`. The nightly toolchain needed the
dependency search path passed to rustdoc separately. Its doctest run
completed with one ignored. With `IRIS_TEST_GPU=require` and Vulkan
lavapipe, 43 unit tests and ten board tests passed serially. The first
two-worker run timed out on the first MGRAS stipple submission.

The binaries in `.work/emulators/iris-xiri-32368d77/accelerated/`
passed 1280×1024 xdm, 4Dwm, a 30-second Maze drag, logout, native ctwm
and clean shutdown on both December 20 dispatch disks. Each check used
a new overlay and verified the input hashes after IRIS stopped. The
6.5.22f test used Solid IMPACT and 6.5.30f used High IMPACT. These
concurrent checks establish functionality only. The controlled Octane
motion comparisons still use the same `6377124f` binary as original IRIX.

The same integration build also passed both [new Octane graphics
disks](results/2026-12-20-octane-pipeline.md#desktop-checks), including
the 4Dwm window stacking test. On the first 6.5.22 run, winterm failed
to come forward after one click. The repeat passed from a fresh overlay.
These disks use the clean kernel built from the tree in
[NetBSD PR 26](https://github.com/salvogendut/NetBSD-xiri/pull/26)
at `b138965ad00`, including the DAC change from PR 27.

On December 20 we fetched [upstream `b39d6f2f`](https://github.com/techomancer/iris/commit/b39d6f2f132eebcc513568124a5b9d4fe49be8d9).
[IRIS PR 19](https://github.com/salvogendut/iris/pull/19) integrates 12 commits
on top of `10429892`. The candidate `7bf557eb` carries the fork's CPU options,
diagnostics and MGRAS memory handling through the workspace split. New builds
use `IRIS_IDLE=0` to disable idle parking. The Octane launcher also sets
`IRIS_NO_IDLE=1` for the earlier binaries.

The locked workspace suite passed serially with 6,512 tests and 125 ignored.
The JIT equivalence suite passed 295 tests with each setting of
`IRIS_TEST_SGIEMU`. The first parallel run crashed in `iris-display` on
the default adapter. All 58 enabled display tests passed with two workers
on Mesa lavapipe and serially on the default adapter. The cause of the
parallel failure is still open.

The accelerated Linux binaries in
`.work/emulators/iris-xiri-7bf557eb/accelerated/` passed the 6.5.22f Solid
and 6.5.30f High IMPACT Octane desktop checks on disposable copies of the
December 19 disks. Both reached 1280×1024 xdm, 4Dwm, Maze, ctwm and clean
halt with the input disks unchanged. The High IMPACT test needed a repeat
after a pointer overshoot. The harness now checks winterm's active title
before typing. Keep `6377124f` for the paired renderer measurements.

For the December 19 [Octane demos and materials](results/2026-12-19-octane-materials.md)
we fetched [upstream `cd6fbc9b`](https://github.com/techomancer/iris/commit/cd6fbc9be254e2b73fee14346568de28564deec2).
The fork's [`xiri` tip `10429892`](https://github.com/salvogendut/iris/commit/104298928da91c0ea3deffe81834d0dbde4042a3)
already contained it. Both that merge and the pinned GR4 JIT build at
`6377124f` have tree `b6b8fea5`. We used that build on Solid and High
IMPACT and on a disposable original IRIX 6.5.30 Octane. No emulator
change or upstream merge was needed.

We checked upstream again for the [OctaneIntro tests](results/2026-12-19-octane-intro.md).
The same `cd6fbc9b` was still current and present in `10429892`. Both
IMPACT boards passed the packed depth and stencil checks on `6377124f`.

For the December 18 [Octane 3D work](results/2026-12-18-octane-glx.md)
we fetched [upstream `cd6fbc9b`](https://github.com/techomancer/iris/commit/cd6fbc9be254e2b73fee14346568de28564deec2)
again. The fork at `4f4f3697` already included that revision. There were
no upstream changes to integrate. [IRIS PR 18](https://github.com/salvogendut/iris/pull/18)
at `6377124f` speeds up IMPACT readback. The release build with the GR4
JIT and the library suite passed (6,096 tests, 69 ignored). Both
emulated Octanes passed the display checks with the desktop kernel and
module from [NetBSD PR 24](https://github.com/salvogendut/NetBSD-xiri/pull/24)
at `9323f44b215`. The private images pin the tested emulator by SHA-256.

For the December 18 [Octane HQ4 desktop tests](results/2026-12-18-octane-uploads.md),
we fetched [upstream `cd6fbc9b`](https://github.com/techomancer/iris/commit/cd6fbc9be254e2b73fee14346568de28564deec2)
and verified that IRIS `xiri` at `4f4f3697` already contains it.
Both that tip and the tested `4d7666d9` build have tree `3f1a69f0`.
No IRIS integration was needed. The same JIT build ran the PIO, DMA,
diagnostic, fault and desktop checks on Solid and High IMPACT.
The NetBSD driver at [`79c72e67511`](https://github.com/salvogendut/NetBSD-xiri/commit/79c72e675119a92e197e3c31a2fcdc72d0dd6585)
builds on `xiri` at `a0fe08de`. The two earlier session disks below
retain the original PIO driver for comparison.

For the December 18 [Octane session tests](results/2026-12-18-octane-session.md),
we fetched [upstream `cd6fbc9b`](https://github.com/techomancer/iris/commit/cd6fbc9be254e2b73fee14346568de28564deec2)
again. IRIS `xiri` at `4f4f3697` includes it after merging
[PR 17](https://github.com/salvogendut/iris/pull/17). Its tree matches
the qualified `4d7666d9` build used for the desktop, power-off and cold
boot checks. No new upstream changes were pending. NetBSD `xiri` includes
PRs 20 and 21 at `a0fe08de`. Those session tests used the PR 21
kernel without the optional DMA diagnostic. The Xiri changes build on
[PR 31](https://github.com/salvogendut/xiri/pull/31) and
[PR 32](https://github.com/salvogendut/xiri/pull/32) at `aea5065`.

The December 18 checks for Octane I/O and the
[CD-ROM and SGI Clock follow-up](results/2026-12-18-octane-desktop.md)
both found [upstream `cd6fbc9b`](https://github.com/techomancer/iris/commit/cd6fbc9be254e2b73fee14346568de28564deec2)
already in `origin/xiri` at `09c9bf32`. No further merge was needed.

[IRIS PR 17](https://github.com/salvogendut/iris/pull/17) (`4d7666d9`)
makes the IOC3 PHY report link down when Ethernet is disabled on IP30.
The release build with `jitv2,rex-jit` passed 6,032 library tests with
64 ignored, including the new carrier test before and after reset.
Original IRIX 6.5.30f and both XiriBSD Octane disks were checked with
and without the port. The same build exposed an external SCSI drive on
both desktops and original IRIX, with an empty tray and a data disc.
The accelerated binaries are in
`.work/emulators/iris-xiri-4d7666d9/accelerated`.

The December 18 check covered four commits through
[upstream `cd6fbc9b`](https://github.com/techomancer/iris/commit/cd6fbc9be254e2b73fee14346568de28564deec2).
[IRIS PR 16](https://github.com/salvogendut/iris/pull/16) contains the
tested merge `9e81a165` with upstream's US text input,
Newport capture and 32-pixel line continuation changes. The only conflicts
were in the changelog and developer guide. A separate test commit `3fc9dd59`
sets the timing on both Newport boards in the checkpoint test. The previous
fork tip also failed this test because the second board waited for a guest
to set its mode.

Linux passed 6,081 core tests, 285 selected tests with `rex-dirty-upload`
and 398 graphics, board and input tests with Mesa software Vulkan.
The accelerated `jitv2,rex-jit` build is in
`.work/emulators/iris-xiri-9e81a165/accelerated`. On separate copies of the
[Indy Maze disks](results/2026-12-15-indy-maze-rows.md), winterm received a
literal backslash and pipe from the monitor on both the R4400 with an ISO
keyboard (6.5.22f) and the R5000 with JIS (6.5.30f). Each drag produced 72
gold frames. The board moved between every pair of captures.
The [Octane serial checks](results/2026-12-18-octane-serial.md)
used the same build. All four machines were emulated.

The December 17 revision 08 cycle fetched
[upstream `952a9273`](https://github.com/techomancer/iris/commit/952a9273c89b4b68b89b3f744bffa013f81ed5be).
[IRIS PR 15](https://github.com/salvogendut/iris/pull/15) includes PR 14
and the next 12 upstream commits. The tested merge `fcd23b91` preserves
embedded headless startup, analog input and reset after clean power-off.
The updated reset checks also cover fatal device faults. Linux passed
6,049 core, six serialized snapshot, 29 GUI, 195 GUI core, 69 GPU and
13 board tests. The GPU tests used Mesa software Vulkan. Diskless Octane
V12 reached the PROM on R10000 and R12000. The accelerated Linux binary
is in `.work/emulators/iris-xiri-fcd23b91/accelerated`.
[Indy installation checks](results/2026-12-17-indy-installer-08.md)
cover the R4400 and R5000. Apple SDK builds, Windows WARP, physical
Spaceball input and hardware graphics still need separate testing.

Earlier on December 17, the Indy installer check found IRIS upstream at
`dc8ec0d9`, covered by [IRIS PR 14](https://github.com/salvogendut/iris/pull/14)
and now included in PR 15.
The [revision 06](results/2026-12-17-indy-installer.md) and
[revision 07](results/2026-12-17-indy-installer-07.md) tests use the
accelerated Linux build at `a114c46e`, whose tree matches the fork's
`xiri` revision `9ea5dc19`. No emulator change was needed.

On December 16 [Xiri PR 26](https://github.com/salvogendut/xiri/pull/26)
merged the opt-in Mesa and Xorg renderer at `b6d40d4a`, and
[IRIS PR 13](https://github.com/salvogendut/iris/pull/13) merged the
Newport capture fix at `9ea5dc19`. Both merges match the tested source
trees. All 124 Xiri tests passed. The two Indy test images use the
[qualified builds](results/2026-12-15-indy-maze-rows.md) with the existing
NetBSD kernel.

The December 16 check after those merges found seven more commits on IRIS
`upstream/main` through `dc8ec0d9`. [IRIS PR 14](https://github.com/salvogendut/iris/pull/14)
integrates the machine setup and iPad changes separately. Candidate
`8c70c17a` passed 6,019 accelerated library tests and 224 GUI tests on Linux.
The run skipped 68 library tests and one GUI test. All six snapshot tests passed with
`--test-threads=1` after parallel runs collided on shared socket paths.
The diskless Octane V12 PROM check passed with the R10000 and R12000.
The iPad build and on-device checks remain open.

On December 15 and earlier on December 16 the Newport work checked IRIS `upstream/main` at
`3ec0f7dd`. The fork's `origin/xiri` at `46b21ae0` already contained that
revision. The ancestry check found zero upstream-only commits. The
[Indy row renderer](results/2026-12-15-indy-maze-rows.md) runs inside the
guest. With the earlier accelerated binary at `9481766e` the guest drew the
correct board but IRIS sometimes displayed an incomplete buffer.
[IRIS PR 13](https://github.com/salvogendut/iris/pull/13) at `a114c46e`
keeps CPU raster capture consistent with XMAP page flips. The parent
failed the interleaved plane-copy test. Both capture regressions passed
with the fix, including a build with the `wgpu` feature. The
`jitv2,rex-jit` library run passed 5,999 tests with 63 ignored. Adding
`rex-dirty-upload` passed 211 Newport tests with five ignored. The manual
images use the release binaries with `jitv2,rex-jit`.

On December 13 the fork integration topic merged upstream `23f715cd`. It includes the Newport RWPACKED RGB24 correction (`84762b86`) and the fortnightly release schedule. At merge candidate `3bd5f12a`, the accelerated library suite passed 5,996 tests with 63 ignored. The separate Vulkan pixel-format and Y-flip comparison passed on a Radeon 780M. [IRIS integration PR 10](https://github.com/salvogendut/iris/pull/10)

Later that day upstream merged the iPad frontend at `06f7a656`. The updated integration at `113b4ed8` passed the accelerated Linux library suite (5,996 passed, 63 ignored). Apple builds and on-device testing are pending. PR 11 merged this update into the preceding integration topic. [IRIS PR 11 into PR 10](https://github.com/salvogendut/iris/pull/11)

The next upstream check reached `3ec0f7dd`, including fixes for saved-state disk size and the CHD conversion prompt. At `a597fa97`, the accelerated Linux library suite passed 6,017 tests (68 ignored) and iris-gui-core passed 191 (one ignored). The fork merged all three updates. The final `xiri` merge, `46b21ae0`, has the same source tree as the tested `a597fa97`. [IRIS PR 12](https://github.com/salvogendut/iris/pull/12)

On December 12 upstream merged Newport RGB24 drawing at `0bcb206c` and
IndyCam/VINO at `64a60e2b`. Both are in the fork’s `xiri` at `c4b7a8e3`.
The fork uses the upstream drawing paths, camera backend and VINO worker.
It retains the camera status and teardown interfaces and the paused snapshot
loader that Prismatic calls. [IRIS integration PR 9](https://github.com/salvogendut/iris/pull/9)

The merge candidate `9481766e` passed 6,045 accelerated core tests (66
ignored) and four Vulkan drawing comparisons on a Radeon 780M. Disposable
XiriBSD Indy guests with 6.5.22f (R4400) and 6.5.30f (R5000) both logged
in through xdm, displayed Toolchest, Icon Catalog, winterm and xclock at
1280×1024, and powered off. The 6.5.22f guest read back three IndyCam gain
settings, restored the original controls, and captured two distinct 614,400-byte
frames from the NTSC test pattern. The O2-derived 6.5.30f donor ran with its
video service disabled. The tested standalone binaries are in
`.work/emulators/iris-xiri-9481766e/accelerated/`.

Prismatic 0.1.6 was rebuilt locally against `c4b7a8e3`. Its suite passed
224 tests (8 ignored), including releasing VINO on machine teardown and
restoring a paused checkpoint with its disk overlay.

The two original submissions were tested separately against upstream
`ee3a6cc2` on December 11.

- [IndyCam and VINO, PR 958](https://github.com/techomancer/iris/pull/958)
  passed 148 device and machine tests. A disposable original-media IRIX
  6.5.22f Indy reported the camera connected. SGI’s `vidtomem` saved two
  640×480 images from the NTSC test-pattern source. All eight bars matched
  the reference colors and the moving portion differed between frames. On a
  second cold boot, `vidtomem -z 1/2` saved a 320×240 SGI image with the
  same eight correct bars.
- [Newport RGB24 accelerated drawing, PR 957](https://github.com/techomancer/iris/pull/957)
  passed 132 default Newport tests and four Vulkan hardware comparisons
  on a Radeon 780M. The interpreter and forced JIT each passed 1,044
  expected-pixel checks. In the combined JIT and wgpu suite, 263 tests
  passed and the second-head VC2 checkpoint failed with a 0×0 size on
  both the candidate and untouched upstream.

The December 11 Windows storage check found upstream `ee3a6cc2` already in
the fork. IRIS candidate `6668979f` adopts upstream’s raw overlay sidecar
replacement and background sync so another open append handle can survive a
flush or reopen. The read-only raw disk flush fix remains in place.
[IRIS PR 8](https://github.com/salvogendut/iris/pull/8)

On the candidate, all 132 Linux storage tests passed with both default and CI
features. Both runs included the 16 formerly failing recovery, flush and
snapshot cases. Those same cases passed in both native Windows runs at the
matching upstream revision. GitHub declined a fresh Windows run on the fork
because its Actions workflows were disabled.
[Upstream Windows test log](https://github.com/techomancer/iris/actions/runs/48013415687/job/147296562760)

On December 11 we integrated 14 upstream commits through `ee3a6cc2` and
tested the merge at `328c5ce1`. IRIS now uses upstream’s bounded HAL2 AES
loopback and network settings persistence. The fork retains its Codec B
microphone input and checks that closing a network session releases its listener.
The accelerated core suite passed 6,058 tests (68 ignored), the GUI controller
suite passed 190 (one ignored), and all 10 guest-clock tests passed.

The accelerated Linux build booted the XiriBSD R4400 Indy with both 6.5.22f
and 6.5.30f desktops. Each logged in through xdm, displayed Toolchest, Icon
Catalog, winterm and xclock at 1280×1024, and powered off. On the R10000 O2,
`xiritest` opened 4Dwm and `netbsdtest` opened ctwm at 1280×1024. Both
logged out to xdm and the O2 returned to its graphical PROM on shutdown.
For a framed O2, wait for the serial login prompt and use the monitor’s
`key` command to type into xdm. [IRIS PR 7](https://github.com/salvogendut/iris/pull/7)

On December 5, IRIS `xiri` merged upstream through `472603db`. The merge
commit `cc2e212b` has the same source tree as `d4617493`, the emulator used
for the Indy microphone and File Manager checks. The release library suite
on that revision passed 5,967 tests with 63 ignored. [IRIS PR 5](https://github.com/salvogendut/iris/pull/5)

NetBSD `xiri` merged PRs #9 through #15 in order. The final merge
`84f1d803401` has the same source tree as `13f76c7d75d`, the Indy movie
playback revision. On the 6.5.22f desktop, SGI Media Player reproduced
the recorded tone on both host audio channels. [NetBSD playback PR](https://github.com/salvogendut/NetBSD-xiri/pull/15) · [Desktop results](results/2026-12-05-indy-mic-dumpster.md)

On December 5 the playback cycle fetched upstream `472603db`, already included in the tested fork at `d4617493`. Both original IRIX and XiriBSD used this emulator for the Indy movie comparison. The standalone Media Player and C922 retest rechecked the same upstream revision. [Desktop playback and camera](results/2026-12-04-indy-recorder.md#opening-a-saved-movie-from-file-manager) [Playback results](results/2026-12-04-indy-recorder.md#playback-inside-sgi-media-recorder)

On December 4 the Indy VINO fix merged in IRIS PR 4. We then merged the eight upstream commits through `472603db` on a fresh topic from `origin/xiri`. The upstream settings form needed an entry for the fork's optional SGIEmu cache setting. The accelerated release build passed 5,967 library tests with 63 ignored. Both reference Indy profiles booted the resulting emulator. The video-only, stereo recording and frame-rate qualification cycles fetched upstream at `472603db` and used the integrated emulator at `d4617493`. The 4Dwm recorder-restore cycle rechecked upstream at `472603db`. It used the same emulator for the original IRIX control and both XiriBSD release lines. [IRIS integration PR](https://github.com/salvogendut/iris/pull/5) · [Indy recording results](results/2026-12-04-indy-recorder.md)

The live-preview cycle rechecked upstream `00124b267a99`. IRIS `b5fff198` already contains it and ran the original and XiriBSD guests, including the C922 check. [Live preview results](results/2026-12-02-indy-live-preview.md)

The Indy still-capture cycle rechecked upstream `00124b267a99`. The tested
IRIS build `b5fff198` already contains it. The original SGI still client
ran on the R4400 with NetBSD topic `4dd1feef31c`. [IRIS integration PR](https://github.com/salvogendut/iris/pull/3) · [Capture results](results/2026-12-02-indy-sgi-stills.md)

The December 2 frame-pool tests rechecked IRIS upstream at `00124b267a99`,
already included in the tested fork build `b5fff198`. That emulator ran
the original IRIX preview and the XiriBSD camera probes. [Frame-pool tests](results/2026-12-02-indy-video-frame-pools.md)

The follow-up NetBSD topic `topic/indy-private-video` at `4abb63d89a6`
adds private SGI media pools and queues. Two local users exercised the
service on the R4400 Indy. [NetBSD pull request](https://github.com/salvogendut/NetBSD-xiri/pull/4) · [Service results](results/2026-12-02-indy-video-frame-pools.md#boot-time-service-and-two-local-users)

The installer’s earlier NetBSD camera changes are on `topic/indycam-inventory` at
`ddc216c453e`, proposed for the fork's `xiri` branch. That revision builds
the kernel and module for the December 2 Indy installer. [NetBSD pull request](https://github.com/salvogendut/NetBSD-xiri/pull/2) · [Installer qualification](results/2026-12-02-indy-installer.md)

On December 2 the IndyCam cycle checked IRIS upstream at
`00124b267a99ff8c43e087df79f4d1999349ad42` and integrated 97 commits
with the fork baseline `355b1de2`. The combined candidate `b5fff198`
includes camera attachment detection and IndyCam register writes from
`9bcbfef2`. It retains the embedded serial and audio transports, HAL2
input, and VINO interrupt and DMA behavior with upstream's device
configuration. [Integration PR](https://github.com/salvogendut/iris/pull/3) ·
[Camera PR included in the integration](https://github.com/salvogendut/iris/pull/2)

The optimized standalone `iris` and `iris-ci` binaries are in
`.work/emulators/iris-xiri-b5fff198/accelerated/`. Their parent directory
holds the build lockfile, toolchain, features, SHA-256 digests and guest
measurements. The build used nightly-2026-10-28 with `jitv2,rex-jit`.
The core suite passed 5,950 tests with 63 ignored. The GUI core passed
190 with one ignored, the GUI frontend passed 29, and the CI and monitor
readiness suites passed 30 and one respectively. Two cold boots of the
6.5.22f XiriBSD R4400 Indy verified that the guest's VINO property and
SGI inventory bit followed D1 attachment. The connected guest captured
four moving frames, and changing then restoring the gain moved measured
white luma from 235 to 180 and back to 235.
[Desktop qualification](results/2026-12-02-indy-camera-desktop.md)

Prismatic `f94ae45` still needs a source migration to build against this
revision. Use `BoardConfig` and the machine's graphics devices for board,
resolution and raster manager selection, and `Workstation::display(n)` to
select a head. Use `machine.console` and the serial devices for external
ports, `network()` and `set_net_end()` for the network configuration,
and `vino()` and `set_vino()` for camera settings. The existing Prismatic
executable continues to use its built-in, previously qualified backend.

On November 27, IRIS `xiri` merged upstream `afaf7a55` at `63472cf3`.
The merge keeps the frontend's serial backend override alongside upstream
host TTY and MIDI support. The serial regression suite passed 81 tests
with three ignored. IRIS `befb3a66` and NetBSD `59ed2e1d479` then
passed concurrent Indy playback and microphone capture on both desktop
releases. NetBSD `8e78bdf18a2` adds verified SGI Audio Library capture on
both. IRIS `1a4844c6` also preserves capture precision with the original
IRIX driver's word-strided DMA. All 18 HAL2 regressions passed, including
the three PROM chimes. [Recording checks](results/2026-11-27-indy-microphone.md)

The desktop microphone check fetched upstream again at `afaf7a55`, already
included in IRIS `xiri` at `1a4844c6`. That build supplied the original
Indy reference and both Xiri desktop runs.
[Desktop icon checks](results/2026-11-27-indy-microphone.md#microphone-on-the-4dwm-desktop)

The desktop CD-ROM check fetched upstream `afaf7a55` again. It is an
ancestor of `xiri` at `1a4844c6`. That emulator ran the original IRIX
Indy and both Xiri releases with a removable CD-ROM at SCSI ID 6. The
Prismatic image build rechecked the same upstream revision. Prismatic
`910997e` booted both standalone disks and opened the bundled data CD.
[Optical media checks](results/2026-11-27-indy-cdrom.md)

The audio-CD cycle fetched IRIS upstream `afaf7a55` on November 27.
The fork already contained it. IRIS `xiri` at `65039d90` passed the 47
SCSI regressions and played track two in the original SGI CD Player.
NetBSD `xiri` at `375916d7bba` carries the 32-bit optical and SCSI ioctl
translations used by native `cdplay`. [Audio-CD qualification](results/2026-11-27-indy-cd-audio.md)

The shared-file mapping cycle rechecked upstream `afaf7a55` on November 27.
It was already in IRIS `xiri` at `65039d90`. That emulator booted the two
original IRIX references and the two NetBSD Indy guests.
[Shared mapping checks](results/2026-11-27-indy-autogrow.md)

The November 27 Sound Editor cycle fetched `upstream/main` again at
`afaf7a5504377848c413dc6ac33a65b60dfe574b`, already integrated in IRIS
`xiri` at `65039d90`. The same emulator traced the recording process on the
original 6.5.22f Indy and supplied microphone input to both Xiri guests.
[Sound Editor qualification](results/2026-11-27-indy-soundeditor.md)

On November 28 the Media Recorder cycle merged upstream `8f07a533` into
IRIS `xiri` at `32fe08d5`. Upstream split the GUI into a shared core and
platform frontends and changed CHD reads and shutdown persistence. The Linux
build passed 175 GUI-core tests (one ignored), 29 GUI frontend tests, and
199 selected emulator tests covering timers, storage and audio. The GUI
boundary check also passed. The paired recorder comparisons used the prior
qualified Indy binary at `65039d90`. [Recorder measurements](results/2026-11-28-indy-mediarecorder.md)

The November 28 recorder fix rechecked IRIS upstream at `8f07a533`.
IRIS `xiri` at `32fe08d5` already contains it. The original-IRIX comparisons
and paired Xiri desktop tests used the same `65039d90` emulator. The changes
are in the NetBSD personality and the Xiri device startup service.
[Arena, pollable semaphore and desktop results](results/2026-11-28-indy-mediarecorder.md#desktop-retest)

The microphone overlay comparison used the same emulator pin. During that
cycle the IRIS fork merged upstream `3171ee07` at `01c50a40`. The frontend
uses the shared snapshot implementation and retains its configured storage
roots and paused operations. The snapshot, checkpoint and rollback library
test filters passed (90, 5 and 5 respectively, with four snapshot tests
ignored). All six snapshot schema tests passed.
[IRIS merge](https://github.com/salvogendut/iris/commit/01c50a40)

The November 29 IndyCam cycle integrated IRIS upstream `9c0d4bf8` in
`b3b9e2d5`, including upstream's NAT listener fix, serial host I/O and HAL2
DMA changes. IRIS `355b1de2` includes the VINO pause/resume and interrupt
fixes. NetBSD-xiri `7cec0e84f3d` supplies the Indy kernel for installer
revision 02. [Camera tests and source revisions](results/2026-11-29-xiribsd-vino-review.md)

The November 28 dated installer cycle merged upstream `82fc2616` into
IRIS `xiri` at `0c0e77bb`. All 23 HPC3 tests passed, including the new
SCSI controller reset test. Installer qualification uses the pinned
`65039d90` Indy binary. [Upstream integration](https://github.com/salvogendut/iris/commit/0c0e77bb) ·
[Installer contents and verification](results/2026-11-28-indy-installer.md)

The CD Player cycle fetched IRIS upstream on November 27 and again on
November 28. Both checks found `afaf7a5504377848c413dc6ac33a65b60dfe574b`
in `xiri` at `65039d90`. That build supplied the original SGI drive trace,
the removable two-track disc and the HAL2 speaker capture for both Xiri releases.
[SGI CD Player results](results/2026-11-28-indy-cdplayer.md)

The SuperIRIX test CHD cycle integrated four further upstream commits through
`dca458bc` into IRIS `xiri` at `854d12c4`. These cover virtio snapshots,
Timekeeper year handling, shared machine constants and boot CI. The merge
keeps the fork's paused-snapshot API and frontend storage checks. The affected
core suite passed 464 tests with five ignored. All six Indy, O2 and Octane
snapshot fixtures passed sequentially using a short temporary socket path.
The manual Indy CHD uses the same pinned emulator as the other Indy images.
The subsequent desktop shutdown, installer naming and offline Indy update checks each fetched
`upstream/main` and confirmed `dca458bc` was already integrated.

The November 27 owner-donor cycle merged upstream `0f064cfc` (11 new commits)
into the fork at `727f8770` and pushed `xiri`. The snapshot merge keeps the
fork’s selectable snapshot root and upstream’s current save/load format.
The affected core tests passed (274 passed, four ignored), as did all 30
iris-ci tests, 124 iris-gui tests and six machine snapshot integration tests.
The Indy donor comparisons used the existing accelerated binary at `0bc52567`.

The November 27 native installer and subsequent `xiriprep` cycles fetched `upstream/main` at
`d8cf7e91` and verified it is an ancestor of IRIS `xiri` at `46c116ee`.
The fetch for the on-target shared desktop import returned the same revision.
Both donor lines ran on the pinned IRIS test binary built from `0bc52567`.
[Fresh-install checks](results/2026-11-27-xiriprep-desktop.md).

The next November 27 cycle merged seven upstream commits through `d8cf7e91`
into IRIS `xiri` at `46c116ee`. They update device timers and NVRAM writes.
The IRIS device tests passed 3,575 checks. Prismatic `910997e` supports
the slot and renderer APIs. Both Indy release lines passed xdm, 4Dwm, stereo
playback, animated Qix, wake and Toolchest power-off with the rebuilt frontend.
[Frontend and installer qualification](results/2026-11-27-indy-saver-install.md).

The November 27 Screen Saver cycle integrated three upstream commits through
`cfeeb304` into IRIS `xiri` at `ff352e49`. The merge reconciles slot-addressed
devices and snapshot paths with the fork's frontend and storage support.
413 selected core tests, 30 iris-ci tests, 120 GUI tests and six
Indy/O2/Octane snapshot tests passed. Five selected core tests were ignored.
Prismatic source at `63b6cc8` still needs changes for the current renderer and
slot-addressed storage APIs. The [Screen Saver images](results/2026-11-27-indy-saver-repair.md)
use the previously qualified Prismatic executable.

The November 27 Indy audio-v8 packaging cycle fetched IRIS `upstream/main`
at `f02e6f45`, already integrated in fork `xiri` at `f986f374`. The
installer and image checks used the same IRIS and Prismatic executables
as audio-v7. [Both Indy releases](results/2026-11-27-indy-audio-v8.md).

On November 27 the native mute cycle merged nine upstream commits through
`f02e6f45` into IRIS `xiri` at `e7e5f70f`. The upstream device list now
uses slot paths. Fork commit `f986f374` updates the O2/Octane PROM test to
clear that list. Both CLI binaries built with `jitv2,gpujit,idle-pause`.
The selected core tests passed 193 checks, `iris-ci` passed 30 and
`iris-gui` passed 119. The desktop checks use the qualified audio-v7
Prismatic binary so a backend change cannot affect the mixer comparison.

The Indy v6 audio-upgrade cycle fetched IRIS `upstream/main` on November 26
and again on November 27. Both checks found `8ca2b96a` already in fork
`xiri` at `7c713c13`. The update uses the existing audio-v7 Prismatic
binary and the released NetBSD kernel/module pair. [Two-release playback and rollback checks](results/2026-11-27-indy-audio-upgrade.md).

The November 26 xdm logo and audio installer checks fetched `upstream/main` at `8ca2b96a`,
already included in IRIS `xiri` at `7c713c13`. The existing Indy emulator
rendered the new login artwork for both vendor release images.

The Indy Audio Panel and installer cycle fetched IRIS upstream on November
26. Fork `xiri` at `7c713c13` already contained `upstream/main` at
`8ca2b96a`. The HAL2 codec mute bit is implemented in this IRIS core.
The NetBSD HAL2 driver and IRIX module expose it to the SGI client.

The general audio playback cycle rechecked upstream on November 26. IRIS
`xiri` at `7c713c13` already includes upstream `8ca2b96a`. The playback
checks used the same Prismatic and IRIS build as the desktop sound tests.
Both Indys passed 44.1 and 48 kHz file playback and a two-player mixing
check. [Playback qualification](results/2026-11-26-indy-pcm.md).

The November 26 Indy Display and SoundScheme cycle fetched IRIS upstream
`8ca2b96a`, already merged at `89c27ffe`. IRIS `xiri` commit `1b4b140e`
adds packed HAL2 playback and `7c713c13` connects its descriptor interrupt. Seven HPC3 and three HAL2 tests passed in the
release build with JIT v2 and REX JIT enabled. Prismatic `63b6cc8` still
uses the older renderer interface, so the private frontend for these two
profiles builds its matching IRIS `707912dd` with both HPC3 changes.
[Display and sound results](results/2026-11-26-indy-display-sound.md).

For the 4Dwm shutdown menu, a fresh fetch found no commits beyond upstream
`8ca2b96a`, already integrated at `89c27ffe`. The two desktop checks used
their pinned v6 emulator. [Shutdown menu checks](XIRI-IMAGE.md#power-off-from-toolchest-or-4dwm).

The November 26 Prismatic display and power-off check fetched upstream
`8ca2b96a` again. IRIS `xiri` at `89c27ffe` already included it. The
installed Prismatic executable embeds `707912dd` and was used to check
the frontend the tester actually launched. [Indy v6 manual checks](XIRI-IMAGE.md#indy-v6-with-screen-saver-and-audio-panel).

The November 26 Screen Saver and HDSP cycle integrated 19 upstream commits
through `8ca2b96a` into IRIS `xiri` at `89c27ffe`. The HAL2 merge keeps the
fork's bounded AES loopback queue with upstream's per-timer state. The
`jitv2,rex-jit` release builds of `iris` and `iris-ci` passed 132 selected
HAL2, timer, IP32, cache and TLB tests. The new binaries are under
`.work/emulators/iris-xiri-89c27ffe/`. The v6 guest checks used their
qualified emulator. [Screen Saver results](results/2026-11-26-sgi-screen-saver.md) · [HDSP results](results/2026-11-26-indy-hdsp.md).

The November 26 ControlPanels cycle fetched upstream `10ab247b`, already
on IRIS `xiri` at `76125096`. Both clean Indy v6 disks used their pinned
IRIS build `0bc52567` for the HAL2 comparison.
[Guest results](results/2026-11-26-indy-controlpanels.md).

On November 26 the Software Manager and platform update cycle integrated
upstream `10ab247b` into `xiri` at `76125096`. Upstream supplies fastclear
colour packing for 4-, 8- and 12-bit Newport modes and removes the hardware
watchpoint helper. The fork retains the physical plane ordering for 24-bit
RGB. Both release binaries built with `jitv2,rex-jit` and the integrated
Newport suite passed 207 tests with five skipped. The local build is in
`.work/emulators/iris-xiri-76125096/`. The desktop qualification used the
existing emulator pins recorded with each manual bundle.

The Indy v6 cycle integrated upstream `d7e3abd4` on IRIS `xiri` at
`ae7626c1`. Upstream removed the experimental `rex-gpu` Newport backend.
Both release binaries (`iris` and `iris-ci`) built with JIT v2 and REX JIT.
The Newport tests passed 205 cases and skipped five. The Indy images use
their previously qualified emulator. [Release records](results/2026-11-26-indy-v6.md).

The November 26 legacy timestamp check fetched upstream `8d21ca26`, already
in IRIS `xiri` at `44856ab0`. The pinned Indy emulators ran both the old
and updated modules. [IRIX and Xiri results](results/2026-11-26-irix-utime.md).

The November 26 GIMP removal cycle merged upstream `8d21ca26` into IRIS
`xiri` at `44856ab0`. The five commits cover PCI host commands, XBow
link reset callbacks, monitor command dispatch and framebuffer hashes.
The release builds of `iris` and `iris-ci` with JIT v2 passed, as did
370 affected tests. The two Indy package tests use their pinned emulators.

The November 26 GIMP installer cycle fetched upstream `5782a35d` and
confirmed that it is already in IRIS `xiri` at `074f62f5`. Both clean
Indys used the emulator pinned in their desktop bundles.
[Software Manager and GIMP qualification](results/2026-11-26-freeware-gimp.md).

On November 26 the shared Freeware artwork cycle merged upstream
`5782a35d` into IRIS `xiri` at `074f62f5`. The merge retained the IndyCam
and Xiri changelog entries. The emulator built with JIT v2, 29 camera
tests and three hot-lane tests passed, and the live-camera test was
skipped. The Xiri desktop checks use each release's pinned Indy executable.

The xosview and UnZip cycle fetched `upstream/main` on November 25 and
again on November 26. Both checks found `c8e8f17b` already integrated
in IRIS `xiri` at `6a6b1aca`. The two Indy tests used their packaged
Newport emulator. [Package test procedure](../lab/irix-installer/README.md#install-xosview-and-upgrade-unzip-in-software-manager).

The live Software Manager cycle rechecked `upstream/main` at `c8e8f17b`.
IRIS `xiri` at `6a6b1aca` already contained it. Both Indy guests used the
emulator bundled with their respective clean Mozilla images for the
[graphical installation and removal checks](results/2026-11-25-swmgr.md).

The November 25 Freeware check fetched `upstream/main` at `c8e8f17b`.
IRIS `xiri` at `6a6b1aca` already included it. Both clean Mozilla Indys
used their packaged IRIS executable for the [CD 4 qualification](results/2026-11-25-clean-freeware.md).

The November 25 Mozilla installer cycle fetched upstream `main` at
`c8e8f17b6297d0d7793bc2ad638a415faa61be1a`. IRIS `xiri` at `6a6b1aca`
already contained it. The installer uses the pinned Indy emulator and the
NetBSD networking module from `5f6d833d936`.
[Installer checks](results/2026-11-25-mozilla-installer.md).

The November 25 Mozilla HTTP cycle fetched upstream `main` at `c8e8f17b`,
already integrated in IRIS `xiri` at `6a6b1aca`. The pinned emulator ran
the original IRIX comparison and both Xiri Indys. NetBSD `xiri` commit
`5f6d833d936` adds the connected socket calls used by the browsers.
[Network qualification](results/2026-11-25-mozilla-http.md).

The November 25 Mozilla CHD build rechecked upstream `main` at `c8e8f17b`.
IRIS `xiri` at `6a6b1aca` already included that revision. Both images use
the pinned Indy emulator from their catalog bundle. [Image qualification](results/2026-11-25-mozilla-input.md#ready-to-boot-indy-images).

The November 25 Mozilla input cycle fetched upstream `main` at `c8e8f17b`.
IRIS `xiri` at `6a6b1aca` already contained it. We ran the original IRIX
6.5.22f Indy and both Xiri Indy releases. NetBSD `xiri` commit `18746c8d997`
implements the event-worker wakeup. [Diagnosis and validation](results/2026-11-25-mozilla-input.md).

The November 25 saved-session check fetched upstream `main` at `c8e8f17b`.
IRIS `xiri` at `6a6b1aca` contained all upstream commits. The pinned Indys
ran the [browser, clock and system-meter checks](results/2026-11-25-indy-interaction.md).

The November 25 WebJumper and Showcase cycle fetched upstream `main` at
`c8e8f17b6297d0d7793bc2ad638a415faa61be1a`. IRIS `xiri` at `6a6b1aca`
already contained it. Validation used the pinned emulator for both Xiri
Indy releases and original 6.5.22f Indy graphics for the Showcase comparison.
[Browser runs](results/2026-11-25-webjumper-homepage.md) · [Showcase trace](results/2026-11-25-showcase-graphics.md).

The November 25 pthread cycle fetched upstream `main` at `057ba095`.
IRIS `xiri` at `39ef6dff` contained all upstream commits. The
[four-guest comparison](results/2026-11-25-irix-pthread.md) used the
qualified emulator and NetBSD `xiri` at `1d7a8b42efb`.

The November 24 xosview and Applications checks fetched IRIS upstream
`057ba095`. IRIS `xiri` at `39ef6dff` already contained it. The
[guest runs](results/2026-11-24-indy-xosview.md) used the pinned v5 Indy
emulator and the original-media donors for the two IRIX releases.
The browser follow-up fetched the same upstream revision on November 24
and 25. NetBSD `xiri`
commit `524cb15e140` admits the 6.5.30f Mozilla executable on the R5000.
The R4400 rejection and both catalog launch paths were checked in private
v5 copies. Commit `1d7a8b42efb` adds IRIX interval timers, checked against
both original releases with o32 and n32 programs. [Loader and browser results](results/2026-11-24-indy-mozilla.md).

The November 24 clean-desktop, software-installation, installer follow-up, Xorg rendering, Indy v5 packaging and live Freeware installation cycles fetched
`upstream/main` at `057ba095` and verified that IRIS `xiri` at `39ef6dff`
already contains it. The two release checks use the emulator pinned in each
v4 Indy bundle. The v5 package uses the same emulator for direct comparison.
The [live Freeware checks](results/2026-11-24-live-inst.md) used the v5
emulator and NetBSD `xiri` at `df8a46a636f` on both Indys.

The November 25 n32 worker cycle fetched IRIS upstream at `057ba095`
and confirmed IRIS `xiri` at `39ef6dff` already contained it. Both original
IRIX controls and both NetBSD Indy checks used the pinned accelerated IRIS
build. [Worker and browser qualification](results/2026-11-25-nsproc.md).

The November 25 threaded ELF mapping cycle fetched IRIS upstream at
`057ba095` and verified that IRIS `xiri` at `39ef6dff` contains it.
The module and both browser launches were exercised using the pinned v5
emulator on each Indy. [Two-release qualification](results/2026-11-25-threaded-elfmap.md).

The threaded heap cycle fetched the same upstream revision, confirmed
zero upstream-only commits and reused the two pinned Indy emulators.
[Heap and Mozilla qualification](results/2026-11-25-threaded-break.md).

The November 25 event-worker comparison fetched upstream `057ba095` and
confirmed zero upstream-only commits against IRIS `xiri` at `39ef6dff`.
The pinned IRIS binaries ran all three probes on both original IRIX
donors and both Xiri Indys. [Comparison results](results/2026-11-25-irix-event-workers.md).

The private lock implementation cycle fetched upstream `057ba095` and
found zero upstream-only commits against IRIS `xiri` at `39ef6dff`. The
pinned emulator ran the two-waiter control on both original donors and the
candidate module on both Xiri Indys. [Lock qualification](results/2026-11-25-irix-usync.md).

The stack-guard cycle fetched IRIS upstream at `057ba095`. The fork's
`xiri` branch at `39ef6dff` already contained that revision. Both Indy
tests used the emulator pinned with their respective v5 image.
[Stack-guard qualification](results/2026-11-25-irix-stack-guard.md).

The Mozilla diagnosis fetched IRIS upstream `057ba095`. IRIS `xiri` at
`39ef6dff` contained all upstream commits. The pinned emulator ran both
original IRIX browsers and both Xiri Indy desktop comparisons.
[Mozilla diagnosis](results/2026-11-25-mozilla-event-diagnosis.md).

The November 25 Applications retest fetched 11 upstream commits through
`c8e8f17b`. IRIS `xiri` merged them at `2195831b`, then set the fork's
page generation in four new JIT test requests at `6a6b1aca`. Both
`iris` and `iris-ci` built with `jitv2,idle-pause,wgpu`. A combined
four-thread library run exited on SIGSEGV during Odyssey GPU tests.
Rerunning the library tests serially in separate component processes and
a final exact-name selection accounted for all 5,881 cases (5,786 passed,
95 ignored). The [Applications retest](results/2026-11-25-applications-recheck.md)
used the emulator shipped in the two test bundles.

The November 25 signal-wait cycle fetched IRIS upstream
`057ba0952a6b6c992cd23e3233ac202891a5fc81`. IRIS `xiri` at
`39ef6dff` contained every upstream commit. NetBSD `xiri` commit
`547482bf0e2` passed the worker, signal-wait and socket checks on both
Indys with the pinned v5 emulator. [Signal and browser results](results/2026-11-25-mozilla-sigpoll.md).

The November 24 disk-space recovery cycle merged upstream `057ba095` into
IRIS `xiri` at `39ef6dff`. Upstream adds JIT code arena rotation and page
slot recycling. The merge preserves the fork's optimization switch and its
test for isolation between two machines' compile queues, with the page
generation supplied on each test request. The JIT, MIPS executor, SMP and
IP35 selections passed 803 tests with `jitv2,idle-pause,wgpu` (two ignored).
The default `iris` and `iris-ci` CLI build checks also passed. The v4 Indy
CHDs use the same pinned accelerated emulator as the November 23 clean images.

The November 24 helper inventory and FAM service cycles each fetched IRIS `upstream/main` at
`b316bb03` and verified it is an ancestor of the fork's `xiri` at `a58b41a6`.
There were no incoming commits. The Indy guest checks use their pinned emulator.

The November 24 native-upgrade cycle integrated upstream `b316bb03` at
`a58b41a6` on IRIS `xiri`. The update adapts tests and atomic operations
to current Rust nightly and reduces memory used by Tezro fixtures. The merge
retains the fork's IP35 interleaving test. The affected IP35, Hub, Tezro,
display, MGRAS, OHCI, CPU cache and physical-memory test selections passed
252 tests under nightly 2026-10-28 with `jitv2,idle-pause,wgpu`. The clean
Indy images continue to use their qualified accelerated emulator, `0bc52567`.

On November 24 the desktop removal cycle merged 23 upstream commits through
`c00f6524` into `xiri` at `ca4fb4d9`. The changes include Newport GPU
raster work, serial consoles, machine clocks and memory-bank restore.
The merge adopts upstream's bank placement and releases the MC state lock
before invoking the board callback. The IP35 presence and Hub timer tests
now exercise their original interleavings using the current clock API.

All 5,887 enabled library tests passed serially with the software Vulkan
driver (104 ignored). A prior parallel GPU run exited with SIGSEGV. The CI
binary, monitor readiness and GUI suites passed 30, 1 and 119 tests
respectively. The [Indy installer qualification](results/2026-11-24-indy-desktop-removal.md)
uses the clean CHDs' pinned emulator at `0bc52567`.

The Indy rollback cycle on November 23 merged upstream `750ae737` into
`xiri` at `0393c0e4`. The two incoming changes cover the monitor's watch
timeout and the JIT fallback for a page without compiled code. The JIT,
monitor and Telnet library selection passed 541 tests with two ignored.
The separate monitor-ready integration test also passed. Both desktop CHDs
retain their qualified emulator at `0bc52567`.

On November 23 the IRIS fork merged 13 upstream commits through `0303cde8` into
`xiri` at `305cea41`. Newport adopts the shared display refresh thread. The
merge also preserves embedded listener shutdown and headless Onyx 3000 support.
The accelerated build passed 425 targeted core tests (44 ignored), 119 GUI
tests, 30 `iris-ci` tests and one monitor integration test. A separate run
confirmed that the IMPACT transfer readback test exercised its graphics path.

The [6.5.22 and 6.5.30 Indigo2 images](results/2026-11-22-impact-window-copy.md)
remain pinned to their qualified emulator. Before building Prismatic against
this merge, its renderer needs to accept the new status-bar pixel slice in
`Renderer::present` and obtain CPU activity separately.

The November 15 preview-packaging cycle integrates upstream `83c8dddc` as
`444e35eb` on `xiri`, with a clean merge. The one incoming commit improves
real-clock audio tests; it changes no production code. The affected test
build and host-audio, MACE, RAD1 and HAL2 checks report 102 passes. Four
real-device tests return early because `IRIS_AUDIO_LOOPBACK` is unset, so
98 checks are exercised and physical loopback audio is not qualified.
The [integration ledger](results/2026-11-15-iris-upstream.json) records that
scope. The [manual previews](results/2026-11-15-irix-previews.md) retain their
independently qualified emulator binaries.

The November 14–15 Indy/R5000 retry fetched `5fb831ce` on both active days; it is already
included in `xiri` at `7d46498b`. The retained emulator now boots the existing
NetBSD Indy kernel through native login and full-screen xdm on R5000, with
32-byte primary cache lines. The [R5000 result](results/2026-11-14-r5000-6.5.30.md)
records the separate 6.5.30 payload experiment. No new fork source change or
repin of the qualified 6.5.22 image is needed for this native boot.

NetBSD `xiri` now adds `93a25807724`, admitting the 6.5.30 n32 interpreter only
on MIPS IV CPUs. The actual-validator regression passes 20 cases, the module
build/export audit passes, and separate 6.5.22f/R4400 and 6.5.30f/R5000 desktop
checks pass. The latter uses shadow cache mode after a full-cache extraction
data discrepancy. The [build/equivalence records](../lab/irix-mips4/README.md)
preserve exact inputs; the native kernel and selected manual image retain
their existing pins. Both forks are still on their `xiri` integration branches.

The November 14 Octane trial fetched `5fb831ce` again; it is already
contained in IRIS `xiri` at `7d46498b`, with no incoming commits or merge.
The [diskless boot checks](results/2026-11-14-octane-platform.md) use that
retained emulator and leave both fork source trees unchanged. The NetBSD
audit confirms that the existing IP3x configuration is O2-specific; adding
Octane requires separate native platform support.

The same November 14 cycle adds IRIS `7d46498b` on `xiri`, preserving R5000's
read-only Config cache-line fields. The failing-before executor regression,
all 190 CPU executor tests and the optimized CLI build pass; the commit is
pushed. NetBSD `xiri` adds `2a7184ec4c6`, widening R10000 secondary-cache
alignment masks before complementing them. Source-macro checks cover 32/64-bit
addresses and 64/128-byte lines; the O2/N64 kernel builds and advances past the
original framebuffer fault, then stops at native SCSI initialization. The
[6.5.30 trial](results/2026-11-14-irix-6.5.30.md) records that remaining blocker.
No qualified 6.5.22 kernel, emulator or manual image is repinned.

The November 14 native-package cycle integrates six upstream commits through
`5fb831ce` as `a986a0a1` on `xiri`, with a clean merge. The affected rendering
changes add test-only presenter observation; both CLI builds, 226 Newport
tests, five display tests and the new real-window Vulkan presenter comparison
pass. The [integration record](results/2026-11-14-native-package-upstream.json)
retains commands and log hashes. The NetBSD package check keeps the manual
image's independently qualified `819c6825` emulator.

The November 14 vendor-import cycle fetched upstream `49210388` again; it is
already included in IRIS `xiri` at `7c4552a6`, with no incoming commits. No
emulator merge or rebuild was needed. The import check uses the selected
NetBSD image's pinned `819c6825` emulator to keep the native base fixed while
changing the vendor payload. Fork branches and detached lab worktrees remain
unchanged. The [import result](results/2026-11-14-irix-import.md) records passing
host/reproducibility checks and the imported desktop/native-session validation.

The November 14 donor-export cycle again fetched upstream `49210388`, already
included in IRIS `xiri` at `7c4552a6`. No merge or rebuild was required. The
[donor boot check](results/2026-11-14-irix-donor.md) used the retained, pinned
JIT-enabled `xiri` build `36858ff4`; existing fork checkouts and qualified NetBSD
artifacts were unchanged.

The November 14 installation-profile/donor audit fetched upstream and checked
`49210388ed5559667d7859dd46103b42b07d3fed` against IRIS `xiri` at
`7c4552a6aacf5915b7e951c6c60228216b342215`. There are no incoming commits;
no integration or emulator rebuild was required. The
[donor audit](results/2026-11-14-irix-donor-audit.json) records the check alongside
the original-media installation evidence. Existing qualified artifacts remain
pinned.

The November 14 delta-cleanup cycle checks upstream `49210388`, already included
in `xiri`, and removes redundant NFS changes, a duplicate JIT queue regression,
obsolete PROM-array tooling and historical integration notes. The remaining
NetBSD fixes and Prismatic interfaces are retained. Cleanup `7c4552a6` is pushed
on IRIS `xiri`: 134 focused tests pass, the diff falls from 104 paths to 96,
and 0.93 GiB of temporary worktree/build output is removed. See the
[cleanup result](results/2026-11-14-iris-delta-cleanup.md) and
[validation ledger](results/2026-11-14-iris-delta-cleanup.json) for final pins,
size comparisons and cleanup. The manual image retains qualified IRIS `819c682`.

The November 14 desktop-controls cycle integrates five more upstream commits
through `49210388ed5559667d7859dd46103b42b07d3fed` as
`55848d5383a5176f7292d77d06150bd174f8a426`, pushed on IRIS `xiri`.
The shared GPU flat-fill path now applies the fork's physical RGB24 write-mask
conversion, matching the CPU and JIT renderers. The existing comparison caught
this mismatch before the correction. Validation passes 126 default Newport,
226 feature-enabled Newport, both five-test display suites, ten resident GPU
and six direct scanout tests on hardware Vulkan, and both CLI builds. The
[integration ledger](results/2026-11-14-desktop-controls-upstream.json) records
the initial failure and passing checks. The resident GPU path remains an
upstream test-only development path; the manual image keeps its qualified
`819c682` emulator. Compact binaries and logs are retained; the completed
1.60 GiB build cache was removed.

The November 14 File Manager follow-up integrates 11 upstream commits through
`1c9d16adcf9748430e214bda5d7f7fe6aef40e85` as
`823249bc3eaf88da7a70e2c00d8e83ed69208a49`, pushed on IRIS `xiri`.
The upstream audio renderer now uses `iris-audio`; the fork preserves the
per-machine frontend factory with a bounded stereo backend and no fallback
after a frontend refusal. The default/feature engine suites pass 4,845/5,532
tests, the audio crate passes 38, and all three affected frontend backend
tests pass after the final channel-constructor adjustment. CLI builds pass.

Prismatic's PCM fixtures and Cargo lockfile are updated on
`topic/xiri-audio-renderer` at `e6398928442a87f2dd4af9a262e6e50b18f96e17`;
[draft PR 1](https://github.com/salvogendut/prismatic/pull/1) leaves its default
branch unchanged. Formatting, clippy, 179 default and 180 feature tests,
dummy SDL, isolated upstream-main clippy, and rebuilt Instigator BOOTP/TFTP
over Unix/TCP streams pass. Earlier audible captures predate the new renderer.
The [integration ledger](results/2026-11-14-file-manager-upstream.json) records
exact commits, logs, limits and compact retained binaries. The manual image
continues to use its independently qualified `819c682` emulator.

The windows/desks cycle checked upstream at 2026-11-13 22:30 UTC.
Revision `9605704cf2a0b204fddc920e6236a3b8050f9e38` is already contained in
IRIS `xiri` at `84125cacb985f974c8f9d81150560150267fb194`. Fetch and ancestor
checks pass; there are no incoming commits or affected emulator rebuilds.
NetBSD `xiri` remains `8bf86afce2afede752c0eae37852e2f2472d91cb`.
The [check ledger](results/2026-11-13-desks-upstream.json) records the pins.
The active-day recheck at 23:00 UTC finds the same revisions and no new commits.
The next UTC day, 2026-11-14 at 00:03, again has no incoming commits; fetch
and ancestor validation pass without an affected rebuild.
This cycle adds the original Overview resource and desktop acceptance cases;
both fork sources and the image's qualified emulator remain unchanged.

The drag-and-drop cycle checked upstream at 2026-11-13 20:11 UTC.
Revision `9605704cf2a0b204fddc920e6236a3b8050f9e38` is already contained in
IRIS `xiri` at `84125cacb985f974c8f9d81150560150267fb194`; fetch and ancestor
checks passed, with no incoming commits or affected emulator rebuild.
NetBSD stays at `8bf86afce2afede752c0eae37852e2f2472d91cb`. This cycle changes
the native desktop runtime, retaining both fork sources and the qualified
emulator pin used by the manual image.

The document-launching cycle fetched upstream on 2026-11-13 through
`9605704cf2a0b204fddc920e6236a3b8050f9e38` and integrated seven commits as
`84125cacb985f974c8f9d81150560150267fb194` on IRIS `xiri`.
The sole conflict was the documentation index; all fork and upstream entries
are retained. The feature workspace passes 5,539 library tests (60 ignored),
the default library passes 4,852 (51 ignored), both normal CLI binaries build,
and all 32 optional idle-parking tests pass with `jitv2` enabled.
The [integration ledger](results/2026-11-13-documents-upstream.json) retains
exact inputs and log hashes. NetBSD and the qualified manual-image emulator
remain unchanged; pinned detached worktrees are preserved.

The clipboard cycle fetched upstream on 2026-11-13 through
`74e265540ae1baf247608e0044defacca6b475c9` and integrated 15 commits.
IRIS `xiri` is pushed at `2dc6fa9132233d3aa9fd96bdaa1c5c556675cf6b`.
The documentation index retains both sides' entries; the frontend serial
extension uses upstream's new constructor and refused-byte tracking.
The feature-enabled workspace passes 5,530 library tests (59 ignored), the
default library passes 4,843 (50 ignored), and both normal CLI binaries build.
The [integration ledger](results/2026-11-13-clipboard-upstream.json) records
commands, hashes and scope. The selected CHD and frontend bundle retain their
qualified emulator pins. NetBSD remains unchanged at `8bf86af`.

The same November 13 File Manager cycle adds filesystem statistics and
removal to NetBSD `xiri` at `8bf86afce2afede752c0eae37852e2f2472d91cb`, pushed
to origin. The module passes 384 statvfs-family and 336 unlink/rmdir records
against original IRIX 6.5.22m. Its
[build manifest](../lab/irix-pathops/filemanager-build.json) and
[committed equivalence](../lab/irix-pathops/source-equivalence.json) explicitly
separate the new module from the unchanged native-wait core at
`e9ff76a58affee773b767d334f98075bf86daf7e`. The manual image retains its
qualified emulator `819c6825504d40ad9f9aa00554249affd2da9446`.

The File Manager/Dumpster cycle fetched upstream on 2026-11-13 through
`a6503d006c6dee03878919d58b52470f0a855125`. The two incoming commits merge
cleanly as `993d8400f50c81edd8b853323458c0484908c866`, pushed on IRIS `xiri`.
The updated CI feature set passes all 14 REX replay corpus tests (two ignored).
The refused-GPU-submission regression also passes with real Mesa Lavapipe
Vulkan execution. The changes concern CI features and optional GPU error
reporting; the desktop image and retained frontend binaries keep their
previously qualified pins. The isolated 1.21 GiB build directory was removed
once the merge and logs were saved; the [check ledger](results/2026-11-13-file-manager-upstream.json)
retains exact revisions, feature sets, log hashes and cleanup size.

The shutdown/session cycle fetched `https://github.com/techomancer/iris.git`
on 2026-11-13 through `f0914a0b73d086f4b7a58cb8e362e2ce8973617a` and
integrated all 645 incoming commits. Merge
`36858ff4e8694756502fa1e84b1190e6997d6e0d` is pushed on IRIS `xiri`.
CPU part models, packed firmware and network ownership use the new
upstream APIs; the fork retains NetBSD TLB matching, Newport RGB24 planes,
frontend embedding hooks and opt-in GPR/RTC caching. Prismatic adaptation
`3a5e48d7269f2145b5c571da1c3c78b82d88e827` is pushed on its `main` branch.

Validation passes the full IRIS workspace suite (5,482 library tests), the
R4400 bare-metal named-failure baseline, 180 Prismatic tests, formatter/clippy,
isolated upstream-main compilation/clippy, dummy SDL and graphical PROM
smokes, and the rebuilt Instigator's BOOTP/TFTP over Unix and TCP streams.
The merged core also boots NetBSD/Xorg and restores two winterms and xclock
at their saved positions after an active-desktop reboot; clean halt and the
base-image hash pass. The [integration ledger](results/2026-11-13-iris-upstream.json)
records exact sources, binaries and local evidence.

NetBSD source is unchanged on `xiri`. The new shutdown-saving image retains
its independently qualified `819c682` emulator, kernel/module and Newport
driver pins. The merged emulator is separately qualified; pinned lab worktrees
and existing manual images/state are preserved.

The saved-desktop-session cycle checked upstream on 2026-11-06 at 12:31 UTC.
`280f3eb22e74057d506fed082f527b92320fabd7` is still an ancestor of IRIS `xiri`
at `b23f674c235b37c3ac83808085d28ac128bb79c4`, with no incoming commits.
No merge or rebuild was required. Both fork worktrees were clean; NetBSD
remains on `xiri` at `0febc6eb24ad889d12a3b2afaa12558c9781859d`.
This cycle changes the native session runtime and imports the original
`tellwm` helper, retaining the qualified kernel/module and emulator pins.

The desktop-colour cycle fetched `https://github.com/techomancer/iris.git`
on 2026-11-06 at 10:42 UTC. Upstream remains
`280f3eb22e74057d506fed082f527b92320fabd7`, already contained in IRIS `xiri`
at `b23f674c235b37c3ac83808085d28ac128bb79c4`; the incoming log is empty and
`merge-base --is-ancestor` passes. No merge or rebuild is needed. Both fork
worktrees are clean; NetBSD remains on `xiri` at
`0febc6eb24ad889d12a3b2afaa12558c9781859d`. Colour fixes use session resources;
the previously qualified emulator, kernel, module and Newport driver remain
pinned. See the [colour result](results/2026-11-06-desktop-colours.md).

The desktop-preferences cycle fetched upstream on 2026-11-06 through
`280f3eb22e74057d506fed082f527b92320fabd7`. Merge
`b23f674c235b37c3ac83808085d28ac128bb79c4` is pushed on IRIS `xiri`.
The five commits add opt-in Newport partial framebuffer uploads and their
documentation, correct Perfetto event references, and document MIPSpro
installation. The merge needs no conflict resolution. The default Linux
release build passes; regression results are 123 default Newport tests,
132 with `rex-dirty-upload,gputrace`, ten upload-planner tests, five display
tests and five UI tests. Four Newport tests remain ignored in each build.
The compositor filter selects no tests and is not counted as validation.
Logs and build provenance are under `.work/desktop-preferences/iris-*` and
`.work/workflows/build-x39ei456`. The optional upload feature stays disabled
by default. Desktop tests retain the qualified `819c682` emulator and the
existing kernel/module; no NetBSD source changes are needed for preferences.

The multi-user desktop cycle fetched upstream at its start on 2026-11-05
and again after midnight on 2026-11-06 (23:00 UTC on November 5).
`c382cdcc25389769b5ae3a436ae1ff73ae42e964` is already an ancestor of IRIS
`xiri` at `fb24628e1bf97a4f379309c79e808d82929672b7`; the incoming commit
list is empty. No integration or emulator rebuild is needed. NetBSD remains
on `xiri` at `0febc6eb24ad889d12a3b2afaa12558c9781859d` without source
changes for this feature. Multi-user FAM uses the existing native TCP owner
lookup. Tests retain the selected wait image's kernel/module and pinned
`819c6825504d40ad9f9aa00554249affd2da9446` emulator. The
[multi-user qualification](results/2026-11-05-multiuser.md) passes with these
unchanged pins; only the lab/runtime repository needs a feature commit.

The 2026-11-05 native-sleep investigation fetched upstream at 19:40 UTC.
`c382cdcc25389769b5ae3a436ae1ff73ae42e964` was already included in IRIS
`xiri` at `fb24628e1bf97a4f379309c79e808d82929672b7`; no additional
integration or emulator rebuild was needed. Diagnostic guests retain
the qualified `819c682` emulator and their original kernel/module hashes.
The local check ledger is `.work/native-sleep/setup.json`.

The 2026-11-05 cleanup-deadline cycle fetched upstream at 17:00:05 UTC through
`c382cdcc25389769b5ae3a436ae1ff73ae42e964`. Merge
`fb24628e1bf97a4f379309c79e808d82929672b7` is pushed on IRIS `xiri`.
The seven commits cover pixel transfer scale/bias, sphere-map coordinates,
separate specular lighting, graphics tests/constants/documentation, and
Windows directory-fsync handling. The sole source conflict in `cow_disk.rs`
preserves our Windows `MoveFileExW` replacement with write-through while
adding upstream's contextual I/O errors; Unix rename and directory fsync
remain in place.
The isolated Linux release build passes, as do 358 Odyssey, 16 GL, six COW,
four CHD and 47 block-node tests (431 total; four Odyssey tests ignored).
Windows execution was not tested. Local logs are under
`.work/cleanup-deadline/iris-{build,test-*}.log`; build provenance is
`.work/workflows/build-xyih1ztn/build.json`.
The [runtime correction](results/2026-11-05-cleanup-deadline.md) changes no
NetBSD source. NetBSD remains at `e9ff76a58affee773b767d334f98075bf86daf7e`;
the replacement image and diagnostic guests retain qualified emulator
`819c682`, and all pinned reproduction worktrees remain unchanged.

The 2026-11-05 process-tracking cycle fetched upstream through
`54ea8c05afa2996c192768cc72bbe6fcb3c01f5f`. Merge
`e67e3cc3731c17de1a0c226dbd2d4448d07ec80f` is pushed on IRIS `xiri`.
The three commits cover Odyssey reads/lighting, IRIX 6.5.30 NFS negotiation,
and irix-sh timeout/line-length handling. The sole source conflict combines
our existing NetBSD AUTH_SYS mount fix with upstream's equivalent AUTH_UNIX
name, retaining AUTH_NULL as the second accepted flavour.
The isolated release build, 356 Odyssey tests (four ignored), and 158 network
tests pass. Host controls also check irix-sh's timeout reset and 255/256-byte
command/text-line boundaries without opening a guest connection. These checks
do not qualify a live IRIX 6.5.30 mount or telnet session. Logs and hashes are
indexed in the [process-tracking record](results/2026-11-05-process-tracking.json).
NetBSD remains at `e9ff76a58affee773b767d334f98075bf86daf7e`; no kernel change
is inferred from an unreproduced tracking failure. The manual image and
diagnostic guests retain pinned emulator `819c682`, and detached reproduction
worktrees remain unchanged.

The 2026-11-05 process/job-control cycle fetched upstream at 09:55 UTC and
found `436847c55cd0` and `61fcc816ef62`, covering the Odyssey/VPro memory and
fragment pipeline plus graphics configuration defaults. Merge `4c53dfc303c4`
on IRIS `xiri` preserves both sets of changelog notes after the sole manual
conflict; source files merge automatically. The isolated release build passes,
as do 354 Odyssey tests (four ignored) and 54 configuration tests. The merge
is pushed to `origin/xiri`. The
current manual image and ABI comparisons retain their pinned `819c682`
emulator; no qualified artifact or detached lab worktree is replaced.

NetBSD `xiri` commits `ded40d74024a79922c33f56c4b7c342cc39aa9f9` and
`e9ff76a58affee773b767d334f98075bf86daf7e` are pushed. They add the measured
IRIX sleep/child-state/group interfaces and fix a separate native multi-child
wait-accounting defect. The [cycle report](results/2026-11-05-irix-job-control.md)
records the native before/after tests, full ABI and regression checks, and
real shell jobs. Build/source-equivalence ledgers preserve both the v3
module checkpoint and the later native-core fix.

The 2026-11-05 Type1 scaler investigation fetched upstream again at 07:08 UTC.
Revision `3bcde9f702f0b52fdb296eeda4fe10b26555f3da` remains contained in
IRIS `xiri` at `bd67e65ff159748635dd484adf7fac94a591f84b`.
There are no new commits to integrate or affected emulator changes to build.
Diagnostics use private copies of the qualified fonts image and the preserved
2026-11-03 failure snapshot, retaining each artifact's pinned emulator.
NetBSD `xiri` commit `3b25e6cf2251f180c89027d00b33ee1c29933517` corrects
native MIPS FPU validity across signal/context restoration. The
[Type1 qualification](results/2026-11-05-type1-scaler.md) passes native
register/arithmetic/font controls, original IRIX FPU records and Type1
winterm input/resize/exit. The independent system run passes CD, native
input, both desktops, cleanup and active-desktop halt. The IRIX module is
unchanged; [source equivalence](../lab/type1-scaler/source-equivalence.json)
ties the exact pre-commit build and patch to the clean fork commit. The
[new CHD](results/2026-11-05-type1-image.md) passes cold xdm/4Dwm/ctwm,
winterm, fonts, catalog and clean shutdown before selection; older images
and pinned worktrees remain intact.

The 2026-11-05 fonts/Toolchest cycle fetched upstream again at 23:33 UTC
on 2026-11-04. Revision `3bcde9f702f0b52fdb296eeda4fe10b26555f3da`
remains contained in IRIS `xiri` at
`bd67e65ff159748635dd484adf7fac94a591f84b`; no integration or affected
emulator rebuild is required. Diagnostics start from a disposable clone of
the qualified scheduler image, retaining its `819c682` emulator and NetBSD
`xiri` source `0cd56e7a286c4cd3d67ab7cc971b233a83ac1655`.
The [qualified replacement image](results/2026-11-05-newport-text.md) retains
those kernel/module and emulator pins. Its change is in the xsrc userspace
Newport driver, tracked under `lab/newport-text`; no fork source was changed.
Native controls, cold xdm/4Dwm/ctwm, menu review and clean shutdown pass.

The 2026-11-04 XTest investigation fetched
`https://github.com/techomancer/iris.git` at 21:45 UTC. Upstream remains
`3bcde9f702f0b52fdb296eeda4fe10b26555f3da`, already contained in IRIS `xiri`
`bd67e65ff159748635dd484adf7fac94a591f84b`. There is no new merge or affected
emulator build to validate. Diagnostic guests retain the image's pinned
`819c682` emulator and use disposable overlays; the preceding Acrobat image
and its manual state remain intact. The [scheduler image](results/2026-11-04-xorg-scheduling.md)
is selected after fresh native/application, both-user session and clean-halt
acceptance. Neither fork changes in this cycle.
The active-day recheck after local midnight on 2026-11-05 (2026-11-04
23:00 UTC) fetched the same upstream revision. Both fork `xiri` branches
remain clean and match their origin tracking refs; no integration or emulator
rebuild is needed. The scheduling candidate changes only Xiri runtime launch
configuration and retains the tested kernel/module/emulator artifacts.

The 2026-11-04 replacement-image cycle fetched
`https://github.com/techomancer/iris.git` at 19:50 UTC. Upstream remains
`3bcde9f702f0b52fdb296eeda4fe10b26555f3da`, already integrated in IRIS `xiri`
`bd67e65ff159748635dd484adf7fac94a591f84b`; no merge or affected emulator
rebuild is needed. Image work uses NetBSD `xiri` commit
`0cd56e7a286c4cd3d67ab7cc971b233a83ac1655`, its qualified native core and
unchanged IRIX module. The [new image pin](../lab/system-stability/baseline.json)
retains the tested `819c682` emulator and records the replacement core's
source/build provenance explicitly. The [replacement-image record](results/2026-11-04-system-stability-image.md)
qualifies CHD round-trip, disk boot and both-user xdm behavior, but holds
promotion after reproducing a native XTest timeout. Neither fork changes in
this image cycle; the previous manual bundle/state and pinned lab worktrees
remain unchanged.

The 2026-11-04 system-stability cycle fetched
`https://github.com/techomancer/iris.git` again at 18:15 UTC. Upstream remains
`3bcde9f702f0b52fdb296eeda4fe10b26555f3da`, already integrated in IRIS `xiri`
`bd67e65ff159748635dd484adf7fac94a591f84b`. There are no new commits to merge
or affected emulator changes to rebuild. The
[system-stability cycle](results/2026-11-04-system-stability.md) retains the
qualified image's pinned emulator and uses disposable CHD overlays. NetBSD
`xiri` commit `0cd56e7a286c4cd3d67ab7cc971b233a83ac1655` is pushed; it fixes
native NetBSD32 CD9660 ownership/mask translation. The separate
`.work/netbsd-stability-build` core passes 158 CD checks and a complete loaded
desktop/login/logout/active-shutdown run. The original GIMP image passes the
separate baseline stability run while retaining its known CD failures. The
[build ledger](../lab/system-stability/build.json) records matching committed
source bytes and the unchanged IRIX module. The manual CHD and pinned lab
worktrees remain unchanged pending separate image qualification.

The 2026-11-04 preferences/Acrobat cycle again fetched
`https://github.com/techomancer/iris.git`. Upstream remains
`3bcde9f702f0b52fdb296eeda4fe10b26555f3da`, already integrated in IRIS `xiri`
`bd67e65ff159748635dd484adf7fac94a591f84b`; no production changes or affected
emulator checks were required. The qualified emulator artifacts remain pinned.
NetBSD `xiri` commits `d35accbc0f8919a7b37debc17de117e0086e52bd` (rename)
and `2ca3d76a4384cd73dbef1bd09b9cace12afadf41` (legacy Acrobat ELF) are pushed.
The separate `.work/netbsd-preferences-build` and `.work/netbsd-acrobat-build`
outputs preserve the prior termios build and unchanged core kernel. The
[pathname](../lab/irix-pathops/build.json) and [Acrobat](../lab/irix-acrobat/build.json)
ledgers tie the tested modules to exact equivalent committed source bytes.


The 2026-11-04 interactive-shell cycle fetched
`https://github.com/techomancer/iris.git` again and confirmed upstream
`3bcde9f702f0b52fdb296eeda4fe10b26555f3da` is already contained in IRIS
`xiri` `bd67e65ff159748635dd484adf7fac94a591f84b`. There were no new commits
to integrate or affected emulator changes to rebuild; the preceding cycle's
eight stream tests remain the validation for that integration. The outstanding
NetBSD push through `4cf85855f1ee` also completed. New terminal-attribute work
uses NetBSD `xiri` and `.work/netbsd-termios-build`, preserving the qualified
core, pinned lab worktrees and manual CHD. The
[termios report](results/2026-11-04-irix-termios.md) records its application
checks and [module provenance](../lab/irix-terminal/termios-build.json).
NetBSD `xiri` commit `89b8a71e1e4bf8a6e7d3ef3962b40adca08c1e2a` is pushed
and matches every recorded source hash. Its 928 new paired observations,
896 existing regressions, original-shell/catalog checks and both-user xdm
sequence pass; all test guests halt cleanly.

The 2026-11-04 GNOME Terminal cycle fetched upstream
`3bcde9f702f0b52fdb296eeda4fe10b26555f3da` and merged it into IRIS `xiri`
as `bd67e65ff159748635dd484adf7fac94a591f84b`, then pushed the merge.
The sole new commit changes the network redial timing test; production code
is unchanged. All eight `net::stream::tests` passed using the pinned nightly
compiler and a separate `.work/iris-terminal-target` output directory.
The first invocation could not find Cargo inside the toolbox; the explicit
Cargo-path retry is the successful validation. The qualified guest emulator
and manual CHD remain pinned. NetBSD module work uses `xiri` and the separate
`.work/netbsd-terminal-build` output.

NetBSD `xiri` commit `4cf85855f1ee` adds the terminal interfaces. All source
inputs match the [recorded module build](../lab/irix-terminal/build.json)
byte for byte. The [cycle report](results/2026-11-04-irix-terminal.md) records
392 new terminal/descriptor checks, 136 Unix-stream and 368 IPv4 regressions,
original-shell commands/catalog launching, a native foreground resize check
and native/IRIX login regression coverage. The core, pinned lab worktrees
and published manual CHD remain unchanged.


The 2026-11-04 GNOME startup cycle fetched upstream
`28fa516684c54e00e35b258c65e5dcac3a36165c` and verified that it remains an
ancestor of IRIS `xiri` `ae62114344a1d435152b8ae7e48c599974b4aec7`.
There were no new commits to merge or emulator changes to rebuild. Both fork
checkouts started clean. Socket compatibility work uses NetBSD's `xiri`
checkout and the separate `.work/netbsd-gnome-build` module output; the
qualified GIMP module, core kernel, emulator and manual CHD are preserved.

NetBSD `xiri` commit `0b2e08f1c0b` adds pathname Unix stream sockets and is
pushed. All recorded module/core inputs match the tested build byte for byte.
The [GNOME cycle](results/2026-11-04-irix-gnome.md) records 136 Unix socket
observations, 368 existing IPv4 regressions, gedit's document/catalog checks
and the follow-up application survey. The source/artifact pins are retained
in [the build record](../lab/irix-gnome/build.json); pinned worktrees and the
published GIMP CHD remain unchanged.

The 2026-11-03 catalog survey fetched upstream at
`28fa516684c54e00e35b258c65e5dcac3a36165c`, already contained in IRIS
`xiri` `ae62114344a1d435152b8ae7e48c599974b4aec7`. No merge or emulator
rebuild was needed. The survey retains the qualified GIMP CHD and its
`819c682` emulator; both fork integration checkouts started clean.
The active-day check after midnight in Europe/Rome on 2026-11-04 fetched
the same upstream revision and reconfirmed ancestry; no integration or
additional emulator build was required.

The 2026-11-03 GIMP cycle fetched upstream again at
`28fa516684c54e00e35b258c65e5dcac3a36165c`. It is already an ancestor of
IRIS `xiri` `ae62114344a1d435152b8ae7e48c599974b4aec7`; no merge or rebuild
is required. The application diagnostic retains the current winterm CHD's
qualified `819c682` emulator. Both fork checkouts started clean on `xiri`.

NetBSD `xiri` now contains and has pushed the full-action-mask/NODEFER fix
`7b7794b0c07` and its documentation follow-up `675a3ac19e5`. The isolated
`.work/netbsd-gimp-build` module retains the unchanged `9390bc04900` N64
core. The [build record](../lab/irix-gimp/build.json) verifies source
equivalence; [paired signal records](results/2026-11-03-irix-gimp-signals.json)
and [application observations](results/2026-11-03-irix-gimp.json) record the
passed checks and clean shutdown. Pinned worktrees and the winterm manual
image remain intact.

The 2026-11-03 winterm reliability cycle fetched upstream at
`28fa516684c54e00e35b258c65e5dcac3a36165c`, already contained in the current
IRIS `xiri` tip `ae62114344a1d435152b8ae7e48c599974b4aec7`. There were no new
upstream commits to integrate. Diagnostics retain the current CHD's qualified
`819c682` emulator; the independent COW persistence changes in the integration
checkout do not repin that artifact.

The corresponding NetBSD module changes are committed on `xiri` as
`4f3d8a183ea`: PTY window-size translation and SIGCHLD SA_NOCLDSTOP support.
The [source-equivalence record](../lab/irix-winterm-reliability/source-equivalence.json)
checks every module-build source against that commit. The N64 core kernel
remains byte-identical to `9390bc04900`; only the compatibility module is
rebuilt in the separate `.work/netbsd-winterm-build` directory. The
[cycle report](results/2026-11-03-winterm-reliability.md) records validation.

The 2026-11-03 wheel-account image update fetched upstream again at
`28fa516684c54e00e35b258c65e5dcac3a36165c`, already contained in IRIS `xiri`
`1aed0dfc842a427e32a53ad083e1be0a9d46a613`. No merge or fork build was needed;
the update changes native account membership and image metadata only.

The 2026-11-03 xdm-image cycle fetched upstream at
`28fa516684c54e00e35b258c65e5dcac3a36165c`, already contained in IRIS `xiri`
`1aed0dfc842a427e32a53ad083e1be0a9d46a613`; no upstream merge was needed.
The first CHD login exposed a native UVM allocator lower-bound fault. NetBSD
`xiri` commit `9390bc04900a0d04796d494aca5b00651f12954d` fixes it; the
[allocator record](results/2026-11-03-uvm-pglist.md) preserves the failed run
and exact regression. A fresh kernel/module build uses the integration
checkout and `.work/netbsd-xdm-build`. The image retains the qualified
`819c682` emulator; the [image record](results/2026-11-03-xiri-xdm-image.md)
tracks replacement validation. Older detached builds and manual images
remain unchanged.

The 2026-11-03 xdm cycle fetched upstream again at
`28fa516684c54e00e35b258c65e5dcac3a36165c`, already contained in IRIS `xiri`
`1aed0dfc842a427e32a53ad083e1be0a9d46a613`. No merge or affected emulator
rebuild was needed. Both fork checkouts were clean; NetBSD `xiri` remains
`1c248bf932f369c3271239b8c20bc3efd55bca44`. This cycle changes native Xiri
userspace only and retains the module image's qualified kernel/module and
`819c682` emulator. Pinned reproductions and the previous manual image remain
untouched. The [xdm qualification](results/2026-11-03-xiri-xdm.md) covers
three IRIX sessions, a separate native ctwm account, full-screen acceleration,
logout/recovery and clean guest shutdown.

The 2026-11-03 service/session cycle fetched upstream again at
`28fa516684c54e00e35b258c65e5dcac3a36165c`, already contained in IRIS `xiri`
`1aed0dfc842a427e32a53ad083e1be0a9d46a613`. There were no new commits to
integrate and no emulator build changes. This cycle changes native userspace
integration in Xiri. Independent console-artwork work advanced NetBSD `xiri`
to `1c248bf932f369c3271239b8c20bc3efd55bca44` during the cycle; those changes
were left untouched. Guest qualification retains the module image's tested
`819c682` emulator and the kernel/module from `d1ce7a96615`.
The [qualification](results/2026-11-03-xiri-session.md) passes native descendant
checks, four desktop sessions and service lifecycle checks. Detached
reproduction worktrees and the selected manual image are preserved.

The 2026-11-03 module-image cycle checked upstream again at
`28fa516684c54e00e35b258c65e5dcac3a36165c`. It is already contained in
`xiri` `1aed0df`; no integration or fork source changes were needed.
The image uses the previously qualified `819c682` emulator and the matching
kernel/module artifacts from NetBSD `d1ce7a96615`. Image boot and desktop
checks are recorded separately from source-build qualification.

The module cycle merged and pushed NetBSD commits `c46d4e9a931` and
`d1ce7a96615` to `xiri`. The completed `topic/compat-irix-module` branch was
removed after the push; its source worktree is detached at `d1ce7a96615`.
They build the o32/n32 personality as an N64 module and repair a diagnostic
receive assertion exposed by the desktop test. The [cycle record](results/2026-11-03-irix-module.md)
contains lifecycle, boot, desktop and regression evidence. Its isolated
`.work/netbsd-module-src` source and `.work/netbsd-module-build` artifacts
preserve the tested input; the older detached lab worktrees stay pinned.

The 2026-11-03 kernel-module cycle fetched upstream
`28fa516684c54e00e35b258c65e5dcac3a36165c` and integrated it as
`1aed0dfc842a427e32a53ad083e1be0a9d46a613` on IRIS `xiri`, then pushed it.
The sole new upstream commit corrects the Octane CPU in a virtio-serial
validation test. Our previous integration already contains that correction
and an O2 rejection assertion. Resolving the overlapping test hunk preserved
our version; `git diff --cached --exit-code HEAD` verified an identical tree
before the merge commit, and `git diff --check` passed. No executable or test
code changed in this integration. Guest module qualification retains the
qualified `819c682` emulator bundled with the current desktop image.

The 2026-11-03 workflow-cleanup cycle fetched upstream
`68f4e4a6d56d85e109ef3d4363854df1cd39cfda` and merged/pushed it as
`c84757d2f812412581253352c9947c1058e9cf3a`, integrating its storage,
configuration-validation, serial, virtio-serial, idle-parking and NFS updates.
The fork's embedded O2/Octane firmware selection is preserved, including
strict explicit-path errors. See the [cycle record](results/2026-11-03-workflow-cleanup.md)
for the integration commit and validation. The manual desktop bundle retains
its tested `819c682` emulator; integration does not repin that artifact.

This merge was made in `.work/iris-upstream-sproc`. Subsequent independent
performance integration advanced `xiri` to `3b854a8` and returned its ownership
to `../iris`; the temporary worktree is now detached at `26771f9`. The new tip
contains `c84757d`. Its additional changes belong to that separate cycle.
`./xiri status` finds the actual branch owner; `./xiri build iris` builds there
without switching a shared checkout. NetBSD development uses `../NetBSD-xiri` on `xiri`.
See the [maintained commands](DEVELOPMENT.md).

The November 3 xmahjongg cycle checked upstream again: `2eb811f` is still
already contained in IRIS `xiri` `819c682`; no integration was needed.
NetBSD `xiri` is now `5f094bc6ab9` after the separate runtime-theme merge.
The rendering investigation keeps its existing framed-kernel pin for a
controlled comparison. All three project checkouts were clean and pushed
before starting the investigation.

The xmahjongg repair changes the Xorg driver in **NetBSD xsrc**, which is a
separate repository from the NetBSD kernel fork. The reproducible
[source pin and patch](../lab/newport-xaa/README.md) currently live in Xiri;
neither fork needs another code change for this correction. Native builds
of the original and patched module isolate the change against the same
Xorg headers. The existing kernel and IRIS integration pins remain intact.

The framed-console/acceleration trial rechecked upstream on 2026-11-02
and again on 2026-11-03 (Europe/Rome, 23:00 UTC on November 2):
`upstream/main` remains `2eb811f43a69a9dec7f0ceb50cb439b7e088845c`, already
contained in `xiri` at `e0493739955391c1a344655fd0361d4997e51372`
and still contained after the color correction at `819c682`.
No merge was needed. A separate release build in `.work/target-newport-accel`
is used for this trial; the older qualified emulator binaries remain intact.
At the user's explicit request, its NetBSD source comes from a snapshot of
`feature/newport-framed-console`. Those frame changes were subsequently
committed by their owning task as `a536d8c4da2`; all twelve changed files
match the build snapshot byte-for-byte. See
[the trial inputs](../lab/newport-accel/README.md).

IRIS `xiri` commit `819c6825504d40ad9f9aa00554249affd2da9446` corrects
RGB24 fast-clear colors and physical write masks using the REX3/RB2 layout
catalogued in `../sgi`. The new expected-value regressions fail on the
previous renderer; 183 Newport tests pass after the correction, including
generic and Cranelift paths. Guest qualification uses a separate build of
this commit, preserving the earlier binaries and disk images. The shared
IRIS/Prismatic performance checkouts remain untouched.

The [desktop behavior cycle](results/2026-11-02-irix-desktop-behavior.md)
reviewed upstream `2eb811f43a69a9dec7f0ceb50cb439b7e088845c` and merged/pushed it
as IRIS `xiri` commit `e0493739955391c1a344655fd0361d4997e51372`. Only the Octane
halt-request document and its index link changed. Whitespace and link checks
passed; executable code and the qualified 9df1df1 emulator pin are unchanged.

The [original-shell cycle](results/2026-11-02-iris-upstream-vendor-shell.md)
integrates upstream `4c1c87f5161c13b323d9b5d57a93779d355729b5` through
`xiri` merge `f38cfa1c5e62def9fbefa5244e07adf285f02d3b`. Workspace tests
pass 2,618 checks and JIT/idle library tests pass 2,956. Existing guest
emulator pins remain unchanged.

The [shell-image packaging cycle](results/2026-11-02-irix-shell-image.md)
rechecked upstream on 2026-11-02: it remains at `4c1c87f5161c13b323d9b5d57a93779d355729b5`.
No merge or emulator rebuild was needed. Image checks retain the qualified
`9df1df14334838a989253efefe26f0547e6da592` emulator pin.

The same cycle adds NetBSD shell support at
`849755450135c6734bb61c4973d687d0c8060739`. Concurrent work switched the
shared checkout to `feature/wscons-decor` before the compatibility-only
commit; that commit was then fast-forwarded into `xiri` from the isolated
`.work/netbsd-vendor-shell-src` checkout and pushed. The active feature
branch and its uncommitted Newport edits were preserved. Final qualification
uses the clean committed tree, not the shared checkout's work in progress.

The [2026-11-02 desktop cycle](results/2026-11-02-iris-upstream-desktop.md)
integrates upstream `43e525a847ceeb9453af5d685dd8d353bea133e1` into `xiri`,
with 2,578 workspace and 2,921 JIT/idle library tests passing. The existing
integration worktree owns `xiri`; the shared performance checkout and pinned
guest binaries remain unchanged.

The [desktop usability cycle](results/2026-11-02-desktop-usability.md)
rechecked the same upstream revision later on 2026-11-02; there were no new
commits to integrate. Native rpcbind's duplicate-loopback fix is NetBSD
`xiri` commit `d3a316bd7e1`; it does not repin or rebuild the guest kernel.

Check [techomancer/iris](https://github.com/techomancer/iris) at the start of each
development cycle and once per active day during longer cycles. This is part
of active repository work; no unattended scheduler is installed.

```sh
git -C ../iris fetch --no-tags upstream main
git -C ../iris fetch origin xiri
git -C ../iris log --oneline origin/xiri..upstream/main
git -C ../iris diff --stat origin/xiri...upstream/main
```

When there are new upstream commits, create `topic/upstream-<date>` from
`origin/xiri` and merge `upstream/main` into the topic. Resolve conflicts
while preserving the fork's NetBSD and frontend changes. Run the affected
build and regression checks. Record the upstream revision and results in the
IRIS PR targeting `xiri` and in the Xiri integration journal.
Existing guest pins remain unchanged until a separate runtime qualification
accepts a replacement.

The [2026-11-01 upstream integration record](results/2026-11-01-iris-upstream.md)
tracks the first check under this workflow.

The updated offscreen GL path needs an EGL runtime, which was absent from the
original Fedora build Toolbox. Install it there before the workspace tests:

```sh
toolbox run -c xiri-iris sudo dnf install -y mesa-libEGL libglvnd-egl
```

An isolated `xvfb-run -a` display with `LIBGL_ALWAYS_SOFTWARE=1` can exercise
the GL context test without depending on the host desktop's graphics setup.
Keep the test enabled so a missing runtime is not mistaken for a successful
GL check.

## Reproduce an earlier checkpoint

Historical topic branch names in result JSON and old prose describe where the
work was developed. Those branch names have been retired; their commits remain
reachable through the consolidated history. Fetch `xiri`, then create or use a
detached worktree at the exact `source_revision`/`emulator_revision` from the
chosen lab's pin. Existing pinned worktrees keep their original commits and
files. Their detached state is intentional.

```sh
git -C ../NetBSD-nixbench fetch origin xiri
git -C ../iris fetch origin xiri
```

The established worktrees are `.work/netbsd-irix-src`,
`.work/netbsd-irix64-src`, `.work/netbsd64-src` and `.work/iris-netbsd64`.
Inspect `git worktree list` before creating another. Keep the matching build
and TFTP directories with their lab. Do not replace a pinned checkout with the
latest branch and reuse its old qualification record.

`scripts/build-iris.sh` now clones `xiri`, then fetches and checks out its
unchanged qualified revision. Existing historical build commands likewise
fetch the consolidated branch and retain their explicit detached commit.
A new combined runtime qualification is required before adopting the integrated
fork tips as new lab baselines; host regression tests alone do not replace it.

The 2026-11-01 pipe/installer cycle rechecked upstream at
`f17b4d3bc1663efd02f93a5e0e4811eebba510c8`, already in IRIS `xiri`
`087d250ab25884baaf03cc998377f75711fe5aa4`. No integration or new emulator
build was needed. The pinned guest emulator remains `9df1df14334838a989253efefe26f0547e6da592`;
[pipe qualification](results/2026-11-01-irix-pipe.md) records the affected
kernel builds and guest checks. Unrelated shared-checkout performance work
was left untouched.

The subsequent 2026-11-01 shared-mapping/installer cycle fetched the same
upstream revision and found no new commits to integrate. NetBSD code is on
`xiri` at `7af1404388b9f2db84f97a114c9f003b7c50b094`; the isolated LP64/o32
builds and [paired mapping matrices](results/2026-11-01-irix-mmap-shared.md)
qualify it. No emulator change was needed, and the unrelated shared-checkout
performance work and detached reproductions were preserved. The
[installer retry](results/2026-11-01-irix-installer-shared.md) records the
next `sproc` boundary independently of kernel mapping qualification.

The 2026-11-01 sproc cycle found 19 new upstream commits through
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed` and published merge
`045d69245609d186907a20e0b002e2b60be9a1ac` to IRIS `xiri`. The isolated
`.work/iris-upstream-sproc` worktree owns that branch; the shared checkout's
`perf/sgiemu-port` work remains untouched. The [integration record](results/2026-11-01-iris-upstream-sproc.md)
reports 2,161 workspace and 2,504 JIT/idle library tests passing. Existing
qualified guest binaries and detached worktrees remain pinned.

At the start of the subsequent native sproc implementation cycle, a fresh
fetch still reported upstream `4ad1b1d435dc115697433f091b10dfa8c48aa7ed`, already
contained in IRIS `xiri` at `045d69245609d186907a20e0b002e2b60be9a1ac`.
No further merge or emulator build was needed. The new kernel work is on
NetBSD `xiri`; separate `.work/netbsd-irix-sproc-build` and
`.work/netbsd-irix-sproc-o32-build` directories preserve the earlier mapping
checkpoint. The pinned guest emulator and detached reproductions are unchanged.

Native sproc kernel code is pinned at NetBSD `xiri`
`f32cbf59a52b951f9792b2af74125ad2bbedae44`. The
[qualification record](results/2026-11-01-irix-sproc.md) covers both kernel
builds, LP64 CI/ordinary and o32 CI, plus mapping regressions; the
[installer follow-up](results/2026-11-01-irix-installer-sproc.md) records the
new descriptor boundary. Later documentation-only commits do not change
these qualified binaries or their recorded source revision.


The 2026-11-01 F_DUPFD cycle fetched IRIS upstream again at
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed`, already integrated in IRIS `xiri`
`045d69245609d186907a20e0b002e2b60be9a1ac`. No merge or emulator rebuild was
needed. NetBSD kernel code is on `xiri` at
`572dcb832cb3a42f7c728115db241cae88fc5d8c`, with separate
`.work/netbsd-irix-dupfd-build` and `.work/netbsd-irix-dupfd-o32-build` outputs.
The [F_DUPFD qualification](results/2026-11-01-irix-dupfd.md) records both builds,
the original/native matrices and regressions. Later documentation commits do
not change those artifacts; detached reproductions and unrelated IRIS
performance work remain untouched.


The time/gettimeofday continuation retains the same checked upstream revision
and IRIS integration state. NetBSD `xiri` source
`76de548ab644cb471f4c5b97ec89671c1d385c5b` builds in separate
`.work/netbsd-irix-time-build` and `.work/netbsd-irix-time-o32-build` directories.
The [time qualification](results/2026-11-01-irix-time.md) records both clean
builds, original/native ABI matrices and xclock updates. The
[installer retry](results/2026-11-01-irix-installer-time.md) retains its remaining
helper boundary. Later documentation commits do not change the pinned source
or binaries; no IRIS source change or upstream merge was needed.

At the start of the installer-helper cycle, all three repositories were
verified clean and pushed (Xiri `640a039`, NetBSD `xiri` `1532f82a003`, IRIS
`xiri` `045d692`). A fresh fetch again found upstream
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed` already contained in IRIS `xiri`.
No integration or affected emulator rebuild was needed. The
[helper qualification](results/2026-11-01-irix-installer-helpers.md) uses the
existing time kernel and qualified emulator in fresh disposable guests;
detached reproductions and the unrelated IRIS performance branch remain
untouched. Only Xiri lab tooling and documentation change in this cycle.

The 2026-11-01 signal-reference cycle starts from Xiri `dd4c1f4`, NetBSD
`xiri` `1532f82a003` and IRIS `xiri` `045d692`. A fresh fetch from
`https://github.com/techomancer/iris.git` again finds upstream
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed` already contained in the IRIS
integration branch. There are no new commits to merge or emulator changes
to rebuild. The [480-execution reference](results/2026-11-01-irix-signal-reference.md)
uses the pinned original-IRIX emulator; NetBSD runtime source remains
`76de548ab644cb471f4c5b97ec89671c1d385c5b`. Both fork integration worktrees
remain clean and detached reproductions remain pinned.


The signal implementation/import cycle again fetched IRIS upstream at
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed`, already an ancestor of IRIS `xiri`
`045d69245609d186907a20e0b002e2b60be9a1ac`. No new commits, merge or emulator
rebuild was needed. The integration worktree remains `.work/iris-upstream-sproc`;
the unrelated main-checkout performance branch and detached labs are untouched.
NetBSD `xiri` signal code is pinned at
`4680cd61b625a5eaa393a0deaea73f4b9f7ed7bc` in the separate signal build
folders. The [qualification](results/2026-11-01-irix-signal.md) records
1,216 final native records, 76 controls and exact earlier regression pins.
Documentation-only commits do not change the qualified binaries. Installed
application import is Xiri lab work and does not modify the source image.

At the 2026-11-02 Europe/Rome day boundary, the image cycle fetched IRIS
`upstream/main` again from `https://github.com/techomancer/iris.git`. It remains
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed`, already an ancestor of integration
`xiri` at `045d69245609d186907a20e0b002e2b60be9a1ac`. No merge or affected
emulator rebuild was required. NetBSD `xiri` is pushed through documentation
commit `d267235cc0d`; the image retains qualified signal kernel source
`4680cd61b625a5eaa393a0deaea73f4b9f7ed7bc`. Both integration worktrees remain
clean, and detached reproductions retain their original pins.

The 2026-11-02 Prismatic boot cycle fetched IRIS upstream again: revision
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed` remains contained in `xiri`
`045d69245609d186907a20e0b002e2b60be9a1ac`; no merge or rebuild was needed.
The [Prismatic test](results/2026-11-02-prismatic-xiri.md) exercised its
existing release binary and preserved its separate performance checkout.
This was frontend validation, with no development changes on that branch.

The 2026-11-02 desktop display/menu cycle fetched upstream again and found
`4ad1b1d435dc115697433f091b10dfa8c48aa7ed` already contained in IRIS `xiri`
`045d69245609d186907a20e0b002e2b60be9a1ac`. No merge or affected emulator
rebuild was needed. The work changes Xiri's native Xorg configuration and
desktop launch integration; the NetBSD signal kernel and both fork source
branches remain unchanged. The performance checkout and pinned lab worktrees
are preserved.

The desktop filesystem/RPC cycle qualifies NetBSD `xiri` source
`9c8bd4e328f` with 6,500 records and 32 controls across LP64 CI/ordinary and
o32 CI guests. Separate desktop build directories preserve the signal kernel
and qualified CHD. See the [result](results/2026-11-02-irix-desktop-fs.md).

The 2026-11-02 icon/file-locking cycle fetched IRIS upstream again at
`43e525a847ceeb9453af5d685dd8d353bea133e1`, already contained in integration
`xiri` at `a4a1659d0b3180713f988d73b7b7da204048ae6a`. No merge or emulator
rebuild was needed. NetBSD `xiri` adds measured o32/n32 record-lock translation
at `3e154cdc37c`; separate filelocks build directories preserve the previous
kernels and images. See the [locking/artwork record](results/2026-11-02-irix-filelocks.md)
for reference measurements and validation.

The same icon cycle adds measured o32/n32 seek offsets at NetBSD `xiri`
`57430add71d693d33ba2048f4543e74d16ea315e`. Clean builds are pinned in
`lab/irix-filetypes/{baseline,o32-baseline}.json`; the lock-only builds remain
preserved. Both NetBSD commits are pushed. Native FAM pathname mapping is
maintained in this repository; no IRIS source changes were required.

The 2026-11-02 catalog/application cycle fetched eight new IRIS commits through
`3cba53ad50c500f73c4e0d97cb4cb13e7662c820` and merged them without conflicts
into `xiri` at `c0eb0b27f30dceddfad53fc1895bf2576be0c6da`, now pushed. The
changes cover JIT worker shutdown, weak lock ownership, Octane cleanup,
ISP1040 completion interrupts, sparse disk-copy fallback, CI shell markers and
Windows memory remapping. Offline locked workspace tests passed (2,589 tests,
33 ignored); the `jitv2,idle-pause` library suite passed (2,927 tests,
32 ignored). These Linux tests do not validate the Windows-specific backend.
The integration used `.work/iris-upstream-sproc` and nightly 2026-10-28 in the
existing Toolbox. Logs are `.work/catalog-actions/iris-{workspace,jit-idle}.log`.
The pinned guest emulator and detached reproduction worktrees remain unchanged.

The same application cycle qualifies NetBSD `xiri` commit
`ac4423d4657c4664898dfcab44b9f19c66f46f3b`, now pushed, for high preferred
library addresses. Separate elfmap-high builds preserve the icons kernel.
The [result](results/2026-11-02-irix-elfmap-high.md) records 700 mapping checks,
32 controls and the original IRIX comparison. The existing manual CHD is
unchanged.
