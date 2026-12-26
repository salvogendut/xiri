# Octane IMPACT and indirect GLX

This lab pairs a native IP30 kernel with private copies of wsfb, GLX and
Mesa. IRIX clients still use their original OpenGL libraries. Xorg runs
the server side of indirect GLX. The renderer submits eligible triangles
through the emulated Octane's HQ4 interface. This is specific to the
single-CPU IRIS Octane and its Solid and High IMPACT models.

[Octane regression disks and post-exit memory measurements](../../docs/results/2026-12-26-octane-memory.md)

[Local display selection and repeat launches](../../docs/results/2026-12-21-octane-submit.md)

[Shuttle and OctaneIntro timings and test disks](../../docs/results/2026-12-20-octane-raster.md)
 · [Strip grouping and clear costs](../../docs/results/2026-12-20-octane-motion.md)
 · [Scene submission and gamma](../../docs/results/2026-12-20-octane-pipeline.md)
 · [GLX dispatch timings](../../docs/results/2026-12-20-octane-dispatch.md)
 · [OctaneIntro and packed depth](../../docs/results/2026-12-19-octane-intro.md)
 · [SGI demos, textures and blending](../../docs/results/2026-12-19-octane-materials.md)
 · [Original Maze results](../../docs/results/2026-12-18-octane-glx.md)
 · [Triangle and depth diagnostic](../../docs/results/2026-12-18-octane-geometry.md)

## Build

Start in the Xiri checkout. Use a new private work directory. Set
`NETBSD` to the matching NetBSD fork, `XSRC` to the NetBSD 11.0
`xsrc` root with `external/mit`, `SDK` to the extracted sgimips
`base`, `comp`, `xbase`, `xcomp` and `xserver` sets, and
`MIPSEB` and `MIPS64EB` to the corresponding NetBSD tools directories.
The kernel and Xorg modules use different ABIs.
Set `XORG_FIX` to the [sgimips software loader update CD](../../docs/results/2026-12-13-inventor-maze.md#updating-xorg-on-a-rev04-indy)
used for the Indy installer. The same NetBSD X server and GLX pair run
on Octane. The old server crashes on Maze readback if IMPACT is turned
off. The CD contains only the native server, GLX library and checksums.

```sh
umask 077
work=$(mktemp -d "$PWD/.work/impact.XXXXXXXX")
lab="$PWD/lab/ip30-impact"
sh lab/ip28-kernel/build.sh "$NETBSD" "$MIPS64EB" "$work/kernel" \
    "$NETBSD/sys/arch/sgimips/conf/XIRI_IP30_DESKTOP"
sh lab/ip28-kernel/build-module.sh "$NETBSD" "$MIPS64EB" "$work/kernel"
mkdir "$work/tftp"
cp "$work/kernel/kernel/netbsd" "$work/tftp/netbsd"
sh lab/impact-glx/build.sh "$NETBSD" "$XSRC" "$SDK" "$MIPSEB" "$work/glx"
sh lab/impact-glx/add-xorg.sh "$XORG_FIX" "$work/glx"
cc -O2 lab/newport-glx/observe-window.c -o "$work/observe" -lX11
```

The builder checks the wsfb and GLX source inputs, reuses the existing
softpipe setup and span patches, and adds the IMPACT patches to a temporary
source tree. Keep the three modules together. The probe clients under
`checks/` are native NetBSD executables. The helper adds the
matching base Xorg and GLX loader. Both host and guest check this pair
against known hashes before installing the privileged executable. The
default Mesa driver and wsfb module remain on disk for software mode.

Use the IRIS revision linked in the results. Build both binaries from that
checkout with `cargo +nightly build --locked --release --features
jitv2,rex-jit,gr4-jit --bin iris --bin iris-ci`. Set `IRIS_BIN` to the
directory containing both. The GR4 raster JIT speeds up the emulated
board. The launcher selects two host raster threads, one for even and
one for odd scanlines. The guest still has one R10000. Use
`IRIS_MGRAS_ENGINES=1 ./run-iris.sh` to compare with the default
single-thread renderer on these boards. IRIS emulates the board without
exposing the host GL API to guest programs.

## Check a disposable overlay

Set `SERIAL_FW` to a private directory containing the Octane `flash.bin`
and `nvram.bin` saved with PROM `console=d` and `AutoLoad=No`. The test
needs the firmware menu to select the kernel. Set `BOARD` to `solidimpact`
for the 6.5.22 reference or `highimpact` for 6.5.30. Set `PARENT` to the
corresponding [HQ4 DMA desktop directory](../../docs/results/2026-12-18-octane-uploads.md).
Use a new work directory or unique output names for each run. The harness
copies the disk and firmware and uses an ephemeral write overlay.

```sh
export IRIS_NO_IDLE=1 IRIS_IDLE=0 IRIS_MGRAS_ENGINES=2
python3 "$lab/check.py" --xorg --present --check-frame --impact-glx "$work/glx" \
    --netbsd "$NETBSD" --board "$BOARD" --kernel "$work/tftp/netbsd" \
    --firmware "$SERIAL_FW" --emulator "$IRIS_BIN" \
    --disk "$PARENT/netbsd-xiri.chd" --output "$work/native-check"
```

This tests the MIPS delay slot, subnormal addition, negative ioctl cases,
the genfb mapping, whole-screen flips, a stock Mesa comparison, all
256 entries of the display gamma ramp, eight window states and
moving gears. During an unread swap, `--present` writes the last
screen pixel three times through two mappings. Each write must appear
on the display beside an intact triangle before the guest hashes the
framebuffer. Reading that mapping first would fetch the unread pixels.
The test then runs the ordinary Xorg input check and returns to
the framed console. For a separate 2D regression, substitute
`--uploads dma` for `--present --impact-glx "$work/glx"`.

The [material test](glx-materials.c) checks blending without depth writes,
four textures in one frame, and a textured overlay followed by opaque
geometry. It pairs 256×256 and 2×2 textures with repeating projective
coordinates and verifies fallback when the sampler switches to clamping.
Each test uses a new drawable because CPU readback can end
private buffer ownership. Compare both XGetImage samples and the full
back-buffer colour and depth readback. The eleven output files must
match stock Mesa. Expect the driver counters to increase by six blended
and 18 textured triangles on High IMPACT, two blended and zero textured
on Solid IMPACT. The check requires the private GLX decoder, packed
vertex stream, all six positional-light programs, grouped polygons and
a split triangle list to run. The list includes clipping after the first
4,095 vertices and uses blending to reveal accidental double drawing.
The motion case checks winding and culling, two-sided lighting, clipped
tails and separate strips with shared positions and different texture
coordinates. It repeats the display lists as live GLX commands. The
quad test uses adjacent faces with different normals and texture seams.
Out-of-range coordinates in the middle of a strip and on the second
triangle of a quad force a return to the ordinary path. The log must
show that strip restart and shared strip and quad setup ran.

The object counts below apply with display-list compilation
disabled. The [compiled list tests](#compiled-display-lists) also
require actual board replays.

The object test changes the lighting between draws, deletes a display
list, switches drawables and changes texture data and filtering. It
compares displayed samples with the CPU reference and checks a full
software readback in `objects.bin`. It also switches repeatedly between
two specialised vertex programs and the interpreter with new matrices.
A separate mesh has 160 triangles. Exactly 64 cover a sample centre,
some just 1/32 pixel wide. The last 32 miss diagonally even though the
bounds in both directions contain a sample centre. Read the
displayed image first, since reading the back buffer gives up private
storage. Expect 496 lit triangles on Solid and 1,792 on High including
these 64. High must retain one complete texture set across swaps.
A displaced set must reload.

The disconnect test starts ten clients. Each reads a green pixel back,
swaps and exits while its GLX context is current. Every other client
destroys its context before drawing, so the current tag must remain
usable until the connection closes. Look for `IMPACT_DISCONNECT_PASS`.
The private Xorg module releases the binding when the server removes
the context resource, including when that happens before the drawable.

The [native presentation test](../ip30-impact/present.c) checks every
displayed pixel against the mapped framebuffer. On High IMPACT it packs
32 images, tries a bad user pointer, changes a single texel at the same
address, and moves 30 images twice by changing an earlier image's format.
Expect 99 loads and 65 reuses for the complete test. On Solid IMPACT both
counters must stay at zero. Both boards also move a triangle off a
reused black page and write to the window through the 2D driver.
The host compares 19 High or 13 Solid captures with the XRGB mapping,
including the same triangle drawn with and without board lighting.
Two writable mappings test the first partial write after a flip and
a move away from an unread frame. Thirty full replacements of the
same 896 by 696 window must skip at least 1,320 band downloads.

[glx-packed](glx-packed.c) also compares the displayed pixels and the
entire colour, depth and stencil buffers of a 24-bit depth visual.
It draws through two different stencil values, tests occluded lines and
disables depth writes for one line. Expect three accelerated swaps and
three software swaps. The latter cover stencil writes after the lines,
a depth-only clear that must retain the colours and a line that crosses
the triangle limit.

For a visible rate as well as a motion test, add
`--gears-observer "$work/observe"` to the GLX check. Run it on a private
X display as in the login check below. The host samples the 300×300 gears
window, checks for all three colours and counts changes that persist for
two polls over eight seconds. Keep the emulator at 1:1 scale.

## Match the Xsgi display ramp

The private Octane X server starts with linear colours. In winterm,
run `/usr/X11R7/bin/xgamma -gamma 1.7` to try the display setting from
the IRIX 6.5.30f reference. This changes brightness across the screen.
Run `/usr/X11R7/bin/xgamma -gamma 1.0` to restore the initial appearance.
The [wsfb callback](impact-present.c) reads Xorg's three gamma ramps
directly. The legacy visual palette loses the upper half of the ramp
on this build. The matching HQ4 driver programs the DAC through genfb
and restores the linear console ramp when Xorg leaves graphics mode.

The [native test](gamma-ramp.c) displays each byte value once per
channel, in three different orders. The host checks the displayed
colours at startup, with separate red, green and blue gamma values of
1.7, 1.2 and 2.0, and after reset. A framebuffer read alone cannot
verify the DAC output. Keep this check separate from the GLX pixel
comparisons, which test texture sampling and lighting before the DAC.

## Stage owner-supplied demos

The optional [demo profile](demos.json) expands the existing [Maze
profile](maze.json). Use the host [Instigator](https://github.com/salvogendut/prismatic)
executable and a new directory per release. Supply the original IRIX 6.5
Foundation 1 disc, matching overlay discs and optionally **Octane Demos
1.3 / Octane2 Demos 1.0**. Its distribution directory is `install`.
**General and Platform Demos 6.5.12, disc 2** also works for
`OCTANE_DEMOS`. We verified the same 73 files on both discs.

```sh
python3 lab/impact-glx/stage-demos.py --release 6.5.22 --instigator "$INSTIGATOR" \
    --foundation1 "$FOUNDATION1" --overlay1 "$OV22_1" --overlay2 "$OV22_2" \
    --overlay3 "$OV22_3" --octane "$OCTANE_DEMOS" --output "$work/vendor22"
python3 lab/impact-glx/stage-demos.py --release 6.5.30 --instigator "$INSTIGATOR" \
    --foundation1 "$FOUNDATION1" --overlay1 "$OV30_1" --overlay3 "$OV30_3" \
    --octane "$OCTANE_DEMOS" --output "$work/vendor30"
```

Inventor moves from Overlay 2 to Overlay 3 in 6.5.30. The staging tool
selects the runtime products and checks every file against the profile.
Omit `--octane` to stage just Maze, Noodle, SceneViewer with two example
scenes and Performer. Both releases use 28 files in this case. With the
Octane disc they use 101 files each. The lab installs catalog links
and a native [launcher](launch-demo.c) that sets the working directory
and runs each SGI executable as the desktop user. The SGI executables,
data, fonts and license file stay on private media.

For a local Xiri xdm session on `127.0.0.1:0` or `127.0.0.1:0.0`, the
launcher opens `unix/:0` using NetBSD Xlib and the current user's X
authority. If that succeeds it closes the connection and sets
`DISPLAY=unix:0` for the SGI executable. These two X libraries use
different names for the same socket. A failed open, a different display, a session without
`XIRI_SESSION_DIR` or a set `XIRI_GLX_KEEP_DISPLAY` preserves `DISPLAY`.
The rest of the desktop keeps its existing connection. For a loopback
comparison from a fresh winterm run the following command.

```sh
XIRI_GLX_KEEP_DISPLAY=1 /emul/irix/usr/demos/xiri/OctaneIntro
```

The matching `compat_irix_o32` module requests 128 KiB per direction on
new local IRIX streams. The [socket probes](../irix-browser-network/)
check the values against the original systems. No system-wide tuning
is needed.

## Make a private test disk

Start with the [HQ4 DMA reference](../../docs/results/2026-12-18-octane-uploads.md)
for the matching release. Keep its `qualification.json` beside the base
CHD. The lab expects the original Xorg pair and refuses to overwrite an
earlier IMPACT GLX installation. It upgrades a separate copy.
The [XiriBSD installer](../../docs/XIRI-INSTALLATION.md) still targets
Indy. The private overlay and its owner-supplied software stay local.

Set `RELEASE` to `6.5.22` or `6.5.30` and `LOADER` to the matching
`ip30boot`. These paths assume the private reference disks on the lab
workstation. Use a new work directory for each release. The packaging
step checks each digest and keeps the existing desktop copies of Motif
and the SGI widget library.

```sh
case "$RELEASE" in
    6.5.22) BOARD=solidimpact; VENDOR="$work/vendor22" ;;
    6.5.30) BOARD=highimpact; VENDOR="$work/vendor30" ;;
    *) exit 1 ;;
esac
PARENT="$PWD/.work/native/xiri-ip30-hq4-$RELEASE-20261218"
python3 "$lab/disk.py" install --board "$BOARD" --emulator "$IRIS_BIN" \
    --firmware "$SERIAL_FW" --kernel "$work/tftp/netbsd" \
    --module "$work/kernel/module/compat_irix_o32.kmod" --loader "$LOADER" \
    --disk "$PARENT/netbsd-xiri.chd" --impact-glx "$work/glx" --demos "$VENDOR" \
    --output "$work/install"
python3 "$lab/package-disk.py" "$work/install" "$work/desktop" --release "$RELEASE"
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' \
    python3 "$lab/disk.py" qualify --board "$BOARD" --emulator "$IRIS_BIN" \
    --firmware "$work/desktop" --kernel "$work/tftp/netbsd" \
    --module "$work/kernel/module/compat_irix_o32.kmod" --loader "$LOADER" \
    --disk "$work/desktop/netbsd-xiri.chd" --frame-netbsd "$NETBSD" \
    --maze-observer "$work/observe" --measure-redraw --output "$work/login"
python3 lab/newport-glx/check-scanout.py --observer "$work/login/observed"
```

For the earlier [Maze-only profile](maze.json), use `--inventor "$VENDOR"`
in place of `--demos "$VENDOR"` with that release's
[Inventor files](../../docs/results/2026-12-13-inventor-maze.md). Omit
both options for a driver-only install and omit `--maze-observer` and
the observer check for that login test.

The xdm check uses a private, unscaled X display without a host window
manager. For the published timings we used `LIBGL_ALWAYS_SOFTWARE=1`
and `LP_NUM_THREADS=2` on the host. Unset `WAYLAND_DISPLAY` and
`WAYLAND_SOCKET` for X11 when running under Wayland.
The observer checks the colour and continuity of a strip away from the
pointer. It counts only changes seen on consecutive polls during 30 seconds
of movement. Report the visible rate independently of the GE counters.
Run timing comparisons one at a time.

Repeat `disk.py qualify` with `--maze-software` and a fresh output directory
to compare the same disk with the stock Xorg modules. This switches the
private overlay to software at the greeter and requires both GE counters
to stay at zero. The normal check requires hardware submissions.

## Exercise Icon Catalog and the rest of the desktop

```sh
python3 "$lab/check_io.py" --bundle "$work/desktop" --emulator "$IRIS_BIN" \
    --size-mib 32 --require-dma --output "$work/io"
```

This uses three cold boots with a separate write overlay. On a disk
with the Inventor files it double-clicks **Demos → maze**, waits for the
gold board and drags it with the emulated PS/2 mouse. The test requires
visible motion away from the mouse and an increase in `hq4fb0 GE triangles`.
With the Octane disc installed, the test also checks that the OctaneIntro
logo keeps rotating after launch. High IMPACT must submit textured and
blended frames. Solid IMPACT must draw the same scene in software.
It also exercises Clock, CD-ROM, Qix, menu shutdown, the serial port, disk
persistence, RTC, Ethernet, 4Dwm and ctwm. Keep the resulting `result.json`
as the disk's `qualification.json` only after all three boots pass.

On a disk made with `--demos`, [the catalog check](../ip30-impact/demo_check.py)
also launches each additional demo, locates its model in the window and
records the change in the kernel's geometry counters. It clicks **Circle**
in Noodle and rotates the texture model. The same test requires textured
triangles on High IMPACT and software rendering on Solid IMPACT. Run it
on a fresh overlay so the catalog order and window layout match the profile.
See the [results and screenshots](../../docs/results/2026-12-19-octane-materials.md).

## Measure textured motion

Use the same isolated X display settings as the Maze check. The observer
samples a 300×300 interior rectangle of the original SGI viewer. It counts
only colour images that persist for two polls. The pointer travels outside
the rectangle. The test records the visible rate separately from the
driver's triangle counts.

```sh
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' \
    python3 "$lab/measure-texture.py" --bundle "$work/desktop" \
    --emulator "$IRIS_BIN" --observer "$work/observe" --output "$work/texture"
```

Add `--stock` and choose a new output directory to compare the same disk
with the stock X server modules. The stock run and either run on Solid
IMPACT require the GE counters to stay still during rotation. On High
IMPACT with the private modules, the textured triangle counter must advance.
To hold the disk and IRIX release constant while changing the board,
run the same test with `--board highimpact` or `--board solidimpact`
and a fresh output directory. IRIS uses the selected model in slot A
for this boot. The result records the original and selected boards.

For a disk that also includes the Octane demos, add `--octane-scenes` to
measure [Shuttle and OctaneIntro](../../docs/results/2026-12-19-octane-scenes.md).
To start one demo on a fresh desktop, replace that switch with
`--scene OctaneIntro` or `--scene Shuttle`. Use a new output directory
for each run and keep other guests stopped while measuring performance.

```sh
xvfb-run -a -s '-screen 0 1600x1200x24 -nolisten tcp' \
    python3 "$lab/measure-texture.py" --bundle "$work/desktop" \
    --emulator "$IRIS_BIN" --observer "$work/observe" --output "$work/scenes" \
    --octane-scenes
```

The test drags Shuttle at 24 mouse events per second and leaves OctaneIntro
to animate on its own. Each run starts once the model appears. The observer
allows four seconds for Xorg to move the pointer, then counts visible
changes for 20 seconds. Partial redraws can count. The mouse event count,
before and after screenshots and GE counter deltas cover the whole run,
including warmup. Both screenshots must contain the model. At least
1,000 pixels must change inside the sampled area. If the demo returns
to its starting pose, a change of 1,000 or more in one dominant colour
count between confirmed images also qualifies. On High IMPACT, add
`--require-ge` to require completed frames, blended triangles and
textured triangles from each selected demo. Omit it to compare with
older builds that rendered Shuttle in software. Add `--stock` to check
that the same scenes still move with zero GE submissions. On Solid
IMPACT the textured triangle counter must always stay at zero.

For these disks, add `--require-local` to check the display selected
by each client that Icon Catalog launched. The check runs after timing
and records only the display type. Leave that flag off to compare older
disks or the TCP fallback.

On High IMPACT, replace `--octane-scenes` with
`--reopen-intro 24 --require-ge --require-local` to test how Xorg
handles disconnected GLX clients. In a single login the test opens
OctaneIntro from Icon Catalog, checks for rotation, disconnects the
client and waits for it to exit before repeating. The report includes
Xorg's process ID, virtual size and resident memory in KiB before the
first launch and with each window open and closed. A server restart
fails the run.

Use `--reopen-shuttle 20 --require-lists --require-local` for the
larger model. Each launch gets 32 mouse movements with the button
held. The test checks the image and compiled geometry reuse on every
launch. For either demo, add `--max-closed-growth-mib 16` to fail
if any post-exit RSS exceeds the pre-launch sample by more than
16 MiB. Omit the limit to collect results on an older disk. For a stock
Mesa control use `--stock --reopen-shuttle 6 --require-local` with
a fresh output directory. Omit the IMPACT-specific assertions.
The control sends the same drag and allows up to 45 seconds for
an outstanding software frame to change the model before closing.
A static picture still fails the test.

The private GLX driver links the NetBSD base system's `libjemalloc`.
After it destroys an IMPACT context it queues one request for the
dispatch thread to return unused pages from its arena to NetBSD.
The work runs after client teardown. Multiple destroys in the same
pass share a request. Queue or allocator failures leave ordinary
allocator reclamation in effect.

For a pixel comparison, replace `--octane-scenes` with
`--shuttle-poses --require-ge` on each High IMPACT disk. Keep the
board, gamma, emulator and mouse settings the same. Compare
`scenes.Shuttle.pose_rgb_sha256` in the two `result.json` files.
The first entry covers the stationary model. The next 12 cover a
button press and relative movements with the button held. Each move
must produce a changed image and two successive captures must agree.
At least ten views must be distinct. When comparing board and Mesa
lighting, measure the per-channel differences across the full window
as well. Use separate continuous runs for timing.

Run the [comparison](../ip30-impact/compare-shuttle.py) with the two
output directories. It checks the stored model hashes against the PNGs
and compares a 515×426 rectangle from the client origin in each view.
It requires exact agreement by default. Add `--allow-rounding` only
when comparing lighting implementations that differ by at most one
RGB level. Both modes report the number of differing pixels per view.

```sh
python3 "$lab/compare-shuttle.py" "$work/control-poses" "$work/candidate-poses"
```

### Comparing Shuttle gestures

When comparing Shuttle builds, keep the same gesture on each disk.
The default `--shuttle-path sweep` moves 48 pixels each way, reversing
twice per second. `--shuttle-path slow` covers the same distance at half
speed. `--shuttle-path orbit` traces a 15-pixel-radius circle each
second. The circle keeps the model moving through a change in direction.
Use it as a control for the [repeated views during horizontal drags](../../docs/results/2026-12-21-octane-motion.md#why-shuttle-sometimes-appears-to-pause).
All three keep the pointer outside the observer. The menu and mouse
actions in the desktop are unchanged.

Each timed scene reports `gaps` when two or more changes were confirmed.
Intervals run from the confirming sample of one change to the confirming
sample of the next. The median, nearest-rank 95th percentile and maximum
are in milliseconds. `over_250ms_end_us` gives the end of each interval
longer than 250 ms, in microseconds from the start of the timed sample.
The incomplete intervals at both ends are excluded.

## Rendering and fallback

* [The private GLX decoder](impact-dispatch.h) handles native-order
  Begin, End, Normal3fv, TexCoord2fv and Vertex3fv with exact lengths after
  Xorg has checked the request, context and remaining bytes. Swapped
  clients, other commands and length mismatches use Xorg's regular
  decoder. [Packed runs](impact-run.h) can submit either order of the
  normal and texture coordinate preceding each position. The
  [Mesa entry point](impact-vbo.h) checks the active attributes and
  leaves buffer wraps and changes of state to the ordinary VBO code.
  Version 2 of the private vertex stream also accepts an adjacent
  `End` and `Begin(GL_TRIANGLE_STRIP)` after a packed run. Each strip
  gets its own primitive record. A change of dispatch, a three-vertex
  strip or a full primitive buffer returns control to Mesa.
  The private module binds its own GLX tables with
  `-Bsymbolic` because the server executable exports copies of them.
  The [guest check](check.sh) requires a first-use message under
  `XIRI_IMPACT_TIMING=1` and compares readbacks with stock Xorg.
* [impact-mesa.h](impact-mesa.h) records depth-tested triangles after
  softpipe vertex setup. The private 32-bit colour and Z32 or Z24S8
  attachments must start with a full colour and depth clear. A Z24S8
  depth clear preserves all eight stencil bits. Enabling stencil testing
  takes the software path. Simple opaque frames retain the version 1
  interface. Version 2 supports source-alpha blending with inverse source
  alpha and optional depth writes. Both accept up to 8,192 triangles.
  Larger frames use version 3 with up to 32,768 triangles. Version 4
  keeps those limits and adds up to 128 lighting states per frame.
* [Object coordinates and lighting](impact-object.h) go to GE11 through
  `HQ4IO_LIT` for eligible opaque, smooth, untextured meshes. Each light
  state includes one directional and one positional source. Mesa checks
  the projection, handles culling and supplies projected heights for
  selecting depth strips. The board transforms vertices and normals
  and computes the colours. The kernel clears the full window for
  these frames. It never uses the height hints to exclude pixels
  from the X server's copy. Mesa keeps the original shader parameters
  and triangle order for software replay, including obscured windows.
  The [coverage check](impact-words.h) bounds the possible sample
  centres in both directions. It skips a lit triangle if that box is
  empty or lies strictly outside one of its edges. Edge tests apply
  only to small boxes. Matching matrix products, a 9/256 pixel margin
  and keeping ties account for board rounding.
* Unclipped, smoothly shaded textured strips and quads can share
  setup and a storage reservation. Each new strip resets winding and
  vertex reuse. If a triangle fails, softpipe resumes at that triangle.
  Within one positional-light draw, identical positions and normals
  can share projection and colour. Each vertex keeps its own texture
  coordinates, including at a seam.
* A Z24S8 batch can include simple untextured, unblended one-pixel lines. Mesa
  clips them and selects the pixels. Each covered pixel uses one triangle
  from the same budget. This keeps the geometry and the line overlay in
  draw order. A line alone cannot start a batch.
* [The vertex transform](../newport-glx/transform.h) recognises two more
  fixed-function programs when IMPACT is enabled. Both use a normal
  matrix and two lights. One also passes through texture coordinates.
  [Positional lighting](impact-light.h) handles six exact shader programs
  including generated texture coordinates and two-sided materials.
  [Polygon lists](impact-polygons.h) group adjacent complete, smooth
  two-sided polygons in Mesa's triangle order. Flat shading, outlines,
  split polygons and unsupported state keep the normal path.
  The [geometry helpers](impact-geometry.h) compare packed positions
  and normals bit for bit within one draw. They cull eligible faces
  before lighting, and choose front or back colours independently for
  each triangle of a two-sided quad. Complete textured strips can
  share a transform pass. A restart separates each pair of strips
  and resets winding. Texture coordinates are always read afresh.
  The [batch path](../newport-glx/vertex-batch.h) accepts tightly packed,
  aligned float positions, normals and optional ST in one buffer. It
  checks the layout, sizes and clipping before sending complete strips
  or blocks of independent triangles to softpipe. On a refusal, Mesa
  processes the remaining vertices in order. Only the private Octane
  build targets the R10000. The Indy build retains MIPS II. The Octane
  build disables four-operand multiply-adds and checks the linked driver
  for them. The compiler emitted these instructions even with
  `-ffp-contract=off`. They caused Xorg to exit on both boards while
  drawing the red Esprit in SGI Performer. Set
  `SOFTPIPE_TRANSFORM_AUDIT=true` in the Xorg environment to compare
  the specialised results with the interpreter. The audit disables
  early face rejection, the direct two-sided path and strip grouping.
  Use the material and pose tests to check those paths with auditing
  off. Leave it off for timing too.
* Specialised programs use the current vertex inputs and constants
  without rebinding the interpreter on every switch. Fallback, short
  constant buffers and audit mode still bind the requested program.
  Softpipe borrows caller-supplied constants directly for the lifetime
  of the binding and retains references to actual resources. Updating
  data at the same address still marks the binding dirty.
* [impact-texture.h](impact-texture.h) matches specific fixed-function
  shader instructions for REPLACE and MODULATE. Version 2 accepts two
  level-zero images up to 256×256. Version 3 accepts up to 32, with
  power-of-two dimensions from 2 through 1,024, at most 131,072 texels
  per image and 2,097,152 per scene. All images must fit together in
  4 MiB of High IMPACT texture memory. The kernel uses RGBA4 only if all
  bytes of an image survive the conversion exactly. Otherwise it uses
  RGBA8. S and T repeat with identical nearest or linear
  filters. Solid IMPACT declines any frame that needs texture memory.
  Alpha testing, mipmapping and volume textures stay in software.
* Mesa saves the sorted vertices, reciprocal area and original floats
  instead of computing software rasterisation planes for every hardware
  triangle. It retains the provoking colour for flat shading and the exact
  coverage of thin lines. Software replay uses Mesa's edge rounding and
  interpolation functions. It snapshots texels so replacing or deleting a texture
  cannot change an earlier draw. A read, partial update, unsupported draw
  or declined swap can resolve the deferred pixels using software.
  Mesa can reuse an unchanged frame for a repeated swap.
* [The GLX loader](impact-xorg.patch) supplies a private extension to
  [the matching driver](impact-mesa.patch). The [wsfb callback](impact-present.c)
  requires the active screen, a complete window clip and a direct genfb
  mapping. It uses X damage handling for the software cursor. Covered or
  redirected windows use ordinary Xorg clipping.
* NetBSD checks the texture page layout before drawing. Versions 4
  and 5 return a generation for the complete resident set. Mesa
  checks the private texture write generation or compares the source
  bytes before reuse. NetBSD validates the generation and
  image descriptors. A miss goes through normal copy and layout checks.
  Reusing individual images requires matching pages, dimensions,
  format and every byte. Sampling state is still set at each bind.
  Adjacent textured triangles share vertices only when their positions,
  colours, alpha, projective coordinates and strip winding agree.
* NetBSD validates the window and vertex data, manages depth strips,
  restores the desktop outside the window and switches the visible
  page. No GLX client can program DMA or map registers through this
  interface.

### Preparing textured strips

For the matched two-directional-light program with a fixed viewer, vertex
colour depends on the normal alone within one draw. The private Octane
driver keeps 1,024 indices on the stack for the current batch. A hash hit
requires matching all three original normal words. Reuse the projected
position only when the XYZ words also match. Each corner keeps its own
texture coordinates, even at a seam. A collision, a new normal or a
different position recomputes the affected values. A clipped vertex
returns the batch to the normal path. No new state survives the draw.

`check.sh` requires the driver to report that it actually took this path.
It compares the same material tests, including a mid-strip rejection,
against stock Mesa. The [desktop measurements](../../docs/results/2026-12-21-octane-motion.md)
separate this change from the earlier cross-frame mesh experiment.

Inside a validated group, the first accepted textured triangle acquires
the image. The other triangles use that reference until the end of the
group. In a quad, (0,1,3) and (1,2,3) share two packed corners. If the
first half is culled, the second has to pack all three. Any triangle
that fails a check still takes the existing fallback. The motion test
collapses each half in turn, including the first face in the list, then
replays the list after changing the texture filter.

Mesa still flushes the draw pipeline normally between display-list
state changes. A [shortcut for an empty pipeline](../../docs/results/2026-12-21-octane-motion.md#display-list-playback)
saved time in an instrumented driver, but slowed Shuttle on both
desktop comparisons. It was removed before qualification.

### Submitting lit triangles

The [Octane geometry comparison](../../docs/results/2026-12-21-octane-submission.md)
uses the existing version 4 lighting interface. The input consists of
two word-aligned triples, XYZ and normal in either order. Mesa writes
the six binary32 words directly to the existing records. Two-sided
lighting toggles the sign bit on each normal component when needed.
Mesa retains the sorted vertices for software replay.

The [IP30 driver](https://github.com/salvogendut/NetBSD-xiri/blob/51eaa1a6044b1717f337bd71c69a804bdea22432/sys/arch/sgimips/dev/hq4_render.c)
sends the validated normal and vertex commands in pairs of words.
It reserves room for the worst case of 24 words per triangle within
each 64-word burst. A repeated normal costs nothing within a group.
Projected and textured triangles still use the buffered writer.
Use `--shuttle-poses` followed by `compare-shuttle.py` to check the
lit path. On this earlier driver, OctaneIntro used the textured path
without GE lighting.

### Compiled display lists

The [geometry measurements and disk launchers](../../docs/results/2026-12-22-octane-compiled.md)
cover both desktop releases. That build introduced the
[version 5 header](https://github.com/salvogendut/NetBSD-xiri/blob/6bd76acba42ae990470d53ec4a9896bdcf46fb05/sys/arch/sgimips/dev/hq4io.h).
The private DRI driver queries wsfb for list support on each new back
buffer. An older driver or kernel, or a smaller DMA allocation, keeps
the existing scene path. For a control using the same binaries set
`XIRI_IMPACT_LISTS=0` in the **Xorg server** environment before starting
the server. The GLX client cannot select this setting.

The [Mesa patch](impact-lists.patch) describes immutable vertex streams
when Mesa saves the list. A stream must have packed positions, normals
and optionally two texture coordinates. Independent triangles, quads and
complete convex polygons can share a stream. At playback, check the
live vertex and fragment programs, rasterizer, buffers, projection,
light products and sampler state. Mesa still interprets the other list
commands. The ordinary draw path remains available on every call.

* [Cache geometry](impact-list.h) by the lifetime of the saved node and
  the constants that generated its texture coordinates. A new list with
  the same GL name gets a fresh identity. The cache belongs to one
  back buffer and holds at most 256 keys. It expands faces into the
  original triangle order once. Each frame carries the current matrices,
  lighting and an ordered sequence of references to the geometry.
* [Bound each group](impact-bounds.h) of up to 48 triangles in object
  space. The projected bounds select depth strips conservatively. If
  the box straddles a clip plane, test the actual vertices. Keep all
  strips for an accepted group in that case. A clipped vertex sends
  the draw through the usual Mesa clipping path.
* The [kernel](https://github.com/salvogendut/NetBSD-xiri/blob/6bd76acba42ae990470d53ec4a9896bdcf46fb05/sys/arch/sgimips/dev/hq4_render.c)
  validates geometry and builds the HQ4 command words in its own DMA
  pool. The privileged server supplies typed data. GE11 transforms the
  vertices and handles winding, culling and eligible two-sided lighting.
  Calls can share a frame with ordinary triangles. A generation mismatch
  after another drawable displaced the list triggers one fresh upload.
  The driver completes the outstanding flip before reusing storage or
  resolving a CPU access.
* [Mesa replay](impact-replay.h) retains the original inputs, including
  the matrices and texture image for the draw. A software draw, a read
  or a refused swap can therefore reproduce the frame in order after
  the client has changed state or deleted the original GL objects.
  Private textures carry a write generation. Untracked sources still
  require a byte comparison before reuse.

The object counts above refer to the control server with list compilation
disabled. The compiled run submits every triangle in the subpixel mesh
twice. GE11 determines coverage. The mixed-primitive test replaces
texture data, deletes and rebuilds a list under the same name, then
deletes the objects before reading the back buffer. High IMPACT must
show two builds and two replays. Solid IMPACT must use software for the
textured case. The presentation probe also checks stale generations,
invalid runs, face selection, submission order and the first CPU access
after an asynchronous swap.

Add `--require-lists` to a High IMPACT `--shuttle-poses` or
`--octane-scenes` run. The [motion tests](https://github.com/salvogendut/xiri/pull/49)
also provide `--shuttle-path orbit` for the latter. The checker requires
counted list triangles and more replays than builds. Inspect
`vmstat -ev | grep '^hq4fb0 GE '` in winterm. The counter `listed` counts
submitted triangles before culling and depth-strip expansion. Each
successful list frame increments either `builds` or `plays`. The
`waits` counter counts pending flips retired synchronously. A list-only
frame can have zero ordinary triangles in the Xorg swap timing log.
OctaneIntro uses immediate-mode strips and served as a control for v5.

### Two-light strips and input during GLX

See the [tests, disk launchers and limits](../../docs/results/2026-12-22-octane-strips.md).
Build with the [version 6 header](https://github.com/salvogendut/NetBSD-xiri/blob/5410cd1a45cd9d8518d1dfda7f7e2c1efe39117c/sys/arch/sgimips/dev/hq4io.h).
The new driver still negotiates features with the running kernel. Use
`XIRI_IMPACT_STRIPS=0` in the Xorg server environment to keep display
lists and use the earlier lighting path for strips. Turning off lists
also disables the new strip path.

* During a sequence of immutable list draws, the
  [state tracker](impact-plan.h) can reuse a validated fixed-function
  shader match. Each context holds up to 64 matches with program
  references. Check the current rasterizer, vertex stride, texture
  binding, sampler state and image generation. Load the live parameters
  and check the buffer bounds on every draw. On a miss, validate normally.
  The next ordinary draw still sees pending state changes.
* [Eligible strips](impact-pairs.h) have positions, normals and texture
  coordinates, a matching two-light program and a supported transform.
  Mesa submits the vertices in order, starts fresh winding at each
  strip and uploads changed geometry each frame. This increases both
  `listed` and `builds` during OctaneIntro. The `plays` counter is useful
  for Shuttle's static objects. GE11 transforms and lights both.
* The [kernel](https://github.com/salvogendut/NetBSD-xiri/blob/5410cd1a45cd9d8518d1dfda7f7e2c1efe39117c/xiri/platforms/ip30/HQ4-GL)
  uses the existing mapped vertex bank. A v6 run counts triangles and
  consumes two more vertices than triangles. It checks every range
  before emitting calls. Each run can select front winding, culling,
  blending and depth writes. Solid IMPACT or an older wsfb module keeps
  the earlier rendering path. Software reads can replay the original
  data after the application has changed its lighting or texture.
* Keep `__GLX_ALIGN64` enabled in the private GLX extension. A Render
  command may place a double matrix at a four-byte boundary. The
  R10000 can fault on a double load there. The native test checks the
  matrix result, changes state between list calls and compares the
  colour and depth output of both paths with stock Mesa.

The [wsfb patch](impact-wsfb.patch) enables Xorg's SilkenMouse
when the server and hardware cursor support it. To compare with the
synchronous path use `Option "SilkenMouse" "false"` in the Xorg Device
section and restart X. The [file monitor](../native-fam/README.md)
also yields between batches of desktop watches.

For a longer test, add `--seconds 60` to `--octane-scenes` on High IMPACT.
This times each demo for one minute after warmup. Add `--require-lists`
to check that Shuttle replays more geometry than it builds. Add
`--require-strips` to check for lit, listed and textured triangles
in OctaneIntro. Omit the latter on a v5 build.

Add `--cursor-motion` to include a separate mouse test.
The [checker](../ip30-impact/vc3_motion.py) injects 80 relative PS/2
moves per second and reads the VC3 hardware cursor registers separately
from the scene measurements. The `drag` entry covers a pressed button
in Shuttle. The entries named after the demos cover the pointer on the
desktop outside each window. Shuttle stops spinning when the button is
released. The logo keeps animating. These figures measure cursor
movement in the emulated board, before the host presents it.

To check a drag that continues outside the window, add `--drag-outside`
as well. The test presses inside Shuttle and moves beyond its lower
right corner. It checks every sampled cursor position and also requires
visible motion inside the viewer. See `outside.scene` and `outside.cursor`
in `result.json`. The cursor measurements do not count as demo frames.

### Keeping complete frames on IMPACT

See the [desktop comparison and launch commands](../../docs/results/2026-12-21-octane-resident.md)
for the two release lines.

Build wsfb with the matching NetBSD `hq4io.h`. On an eligible swap
the driver sets `HQ4_FRAME_DEFER`. An older kernel returns `EINVAL`
before drawing. The driver retries the original version once and
remembers a successful retry. To force the synchronous path for a
comparison, set `XIRI_IMPACT_EAGER=1` in the environment of **Xorg**
before it starts. Setting it in a client terminal has no effect.

The IP30 driver keeps the displayed result in graphics memory. The
next complete swap at the same bounds replaces any unread pixels.
When Xorg reads or writes a framebuffer page, NetBSD first fetches
the part of the window in that 16-row band. This includes cursor
saves, partial writes and XGetImage. Moving or resizing the window,
drawing in a different window and returning to the console require
the remaining pixels. Mesa still handles GL back-buffer and depth
reads. Ordinary 2D and covered swaps retain the existing Xorg paths.

Compare `vmstat -ev | grep '^hq4fb0 GE '` before and after the
animation. `deferred` counts frames, `superseded` counts unread bands
replaced by the next frame and `downloads` counts actual framebuffer
DMA reads. `faults` counts bands fetched via the device mapping,
including validation of new mappings. On kernels with page tracking,
`skipped` counts clean 16-row bands the 2D worker could leave alone.
An X11 program to the right of a 3D window can trigger a readback
when both share a band. The [clock experiment](../../docs/results/2026-12-21-octane-readback.md)
shows how to check this on the desktop. These counters describe guest
traffic. On a GPU-backed IRIS run, compare `mgras stats` before and
after the same interval for host readbacks.

For a regression run use `measure-texture.py --octane-scenes --board
highimpact --require-resident` with the bundle, emulator, observer
and output arguments above. This requires every measured GE frame
to use deferred readback and each demo to supersede more unread
bands than it downloads. The normal GE scene checks still apply.

On an isolated display with hardware rendering, add `--raster wgpu`
or `--raster cpu` to compare IRIS rasterizers with the same wgpu
presenter. Use a build with both rasterizers. Check the adapter name
in `emulator.log`. The two `*-stats` files per timed demo contain
`mgras stats` immediately before and after the observer, with both
screenshots outside the interval. The test checks the GPU unit is
present only in GPU mode. Fixed Shuttle poses have no timing interval.

The emulator pair must match the SHA-256 values recorded at disk
creation. A disk that predates the GPU build can record the second
pair under `raster_emulator` in `installation.json`, with the same
`iris` and `iris-ci` keys as `components`. Only explicit `--raster`
runs select that pair. The disk digest is always checked.

### Keeping the pointer off the framebuffer

The private wsfb module uses the standard wsdisplay cursor interface.
On the paired IP30 kernel, the VC3 adds two-colour pointers up to
32 by 32 pixels at scanout. Dragging over a 3D window then needs no
software save of the pixels beneath the pointer. Xorg can still use
its software cursor for larger or unsupported shapes and on older
kernels. To force a comparison, add `Option "HWCursor" "false"` to
the wsfb device section of `/usr/local/share/xiri/xorg.conf` and
restart Xorg.

The [overlay check](check.sh) loads a two-colour pointer and moves
its hotspot to the top left and into the screen. Verify both full
captures and a rising `hq4fb0 VC3 moves` counter. An older kernel
without VC3 support reports `IMPACT_CURSOR_UNAVAILABLE`.

The [xdm wrapper](xorg-impact) selects the private modules. To return to
stock rendering, create `/etc/xiri/disable-impact-glx` as root and restart
xdm after logging out. Remove the flag and restart xdm to enable IMPACT
again. The pre-install `Xservers` and `xorg.conf` are preserved with
`.before-impact` suffixes.
