# Returning memory after an Octane GLX client exits

Shuttle used to leave Xorg at up to **228.4 MiB** after the window
closed on a 512 MiB Octane. The private IMPACT GLX module now asks
NetBSD's allocator to release unused pages after a context goes away.
The same Xorg process stayed below **33 MiB** after every one of 20
Shuttle exits on each desktop.

![Xorg resident memory after each Shuttle exit](2026-12-26-octane-memory.svg)

[Measurements and component hashes](2026-12-26-octane-memory.json) ·
[Previous test](2026-12-22-octane-strips.md#closing-and-reopening-each-demo) ·
[Build and measurement guide](../../lab/impact-glx/README.md)

## Local regression disks

| IRIX desktop | From the root of the lab checkout |
| --- | --- |
| 6.5.22 | `./.work/native/xiri-ip30-impact-memory-6.5.22-20261226/run-gpu.sh` |
| 6.5.30 | `./.work/native/xiri-ip30-impact-memory-6.5.30-20261226/run-gpu.sh` |

Both launchers select High IMPACT. Use **Ctrl-P** if paused. At xdm,
log in with the local lab account `xiritest` and the same password.
Open **Icon Catalog → Demos → Shuttle**, drag the model and close it.
Repeat with **OctaneIntro**. In winterm, run
`ps -ax -o pid,vsz,rss,ucomm | grep Xorg`. The third column is resident
memory in KiB. Choose **Toolchest → System → Shut Down System** to finish.
The separate `run-iris.sh` selects Solid IMPACT on 6.5.22 and High
IMPACT on 6.5.30.

## What occupied memory

We instrumented a disposable Xorg process on the 6.5.30 desktop. After
each client exited we refreshed jemalloc's statistics, recorded its
allocated and active bytes and sampled the guest's process table. Over
seven exits the application allocations varied by only 12,000 bytes
while resident memory ranged from 49.3 to 59.8 MiB. Between 1,428 and
2,586 unused dirty pages were waiting for reclamation.

Flushing the thread cache and purging the arenas manually after each
measurement brought resident memory back to 31.1–31.2 MiB. The unused
dirty page count fell to zero. A separate trial with a one-second
dirty-page decay still reached 164.7 MiB after ten closes. During that
run the allocated byte count after each exit stayed below 9 MiB.
These observations explain the large increases without requiring
a growing collection of live GLX objects.

The production change has a narrower scope than the diagnostic. When an
IMPACT DRI context is destroyed, GLX enqueues a work procedure. Xorg
finishes dispatching resource destructors before the procedure asks
`mallctl` to purge the dispatch thread's arena. Several destructions in
one pass share a single request. The callback holds no references to
client objects. There is no allocator setting at startup, flush on swap
or extra operation per triangle. The diagnostic module is absent from
both disks. Large temporary allocations while the model is open remain
a separate concern.

## Desktop checks

We used disposable overlays in IRIS on an emulated R10000 Octane.
Each trial opened the original SGI application through Icon Catalog.
For Shuttle we sent the same 32-step circular drag. For OctaneIntro
we sampled animation over two seconds. We checked the picture changed,
disconnected the X client with `xkill`, waited for the window and
process to disappear and checked that Xorg kept its PID. All values
below are Xorg resident memory in MiB. The peak covers every sample
**after** a close. It excludes drawing while the viewer is open.

| Desktop | Application | Driver | Launches | Initial | First close | Peak | Final |
| --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 6.5.22 | Shuttle | Dec 22 | 12 | 25.5 | 60.0 | 189.0 | 189.0 |
| 6.5.22 | Shuttle | GLX fix | 20 | 26.7 | 31.3 | 31.3 | 31.3 |
| 6.5.22 | Shuttle | Stock Mesa | 6 | 25.9 | 45.6 | 79.4 | 79.4 |
| 6.5.30 | Shuttle | Dec 22 | 20 | 28.7 | 59.0 | 228.4 | 197.3 |
| 6.5.30 | Shuttle | GLX fix | 20 | 28.1 | 29.5 | 29.6 | 29.6 |
| 6.5.30 | Shuttle | Stock Mesa | 6 | 31.5 | 39.9 | 74.4 | 74.4 |
| 6.5.22 | OctaneIntro | Dec 22 | 12 | 25.5 | 39.4 | 68.5 | 68.5 |
| 6.5.22 | OctaneIntro | GLX fix | 12 | 25.5 | 29.0 | 29.1 | 29.1 |
| 6.5.30 | OctaneIntro | Dec 22 | 12 | 31.7 | 34.1 | 61.0 | 52.9 |
| 6.5.30 | OctaneIntro | GLX fix | 12 | 26.8 | 29.0 | 29.1 | 29.1 |

The 6.5.22 Shuttle run used a temporary install of the new module before
packing. Its kernel, GLX and Mesa hashes match the packed disk. The
6.5.30 run used the packed disk. The earlier 12-launch rows come from
the December 22 tests. We also ran the previous 6.5.30 Shuttle setup
for 20 launches. Each accelerated Shuttle launch replayed more display
lists than it built. The stock Xorg comparison used software rendering
and checked that the geometry counters stayed still. The first 6.5.30
control showed a stationary model at the end of the drag. For stock
Mesa the harness now polls for up to 45 seconds for the picture to
change. The movement threshold and drag are identical on both paths.

## Graphics and disk checks

All 13 fixed views of Shuttle on each release matched the preceding
build pixel for pixel. We checked 2,852,070 pixels per desktop. The
launch and close tests measure memory and rendering correctness.
See the [earlier timing protocol](2026-12-22-octane-strips.md#reproduction)
for standalone speed measurements.

The IP30 builds passed the native Solid and High IMPACT suites, including
12 matching readbacks per board, 10 abrupt disconnects, cursor motion,
window movement and return to the console. Each packed disk completed
three cold boots, including connected and disconnected operation and
a 32 MiB transfer in each direction during each connected boot. All 154
components were verified. Only `impact/libglx.so` changed in each
manifest relative to the December 22 disk. The earlier disks and any
user overlays remain separate.

In an earlier 6.5.30 run, xdm started 4Dwm but the automated login
test timed out waiting for its green confirmation terminal. The
first 6.5.22 test process exited during the second boot. We stopped
its guest and repeated the full checks on fresh copies. Only completed
runs count above.

## Reproduce the launch test

Use the [IMPACT setup](../../lab/impact-glx/README.md) with an isolated
X display. Set `release` to either desktop and use a fresh output directory
for each command. The bound applies to each close, so a later fall in
memory cannot conceal an earlier spike.

```sh
release=6.5.30
work=$(mktemp -d)
cc -O2 lab/newport-glx/observe-window.c -o "$work/observe" -lX11
export WGPU_BACKEND=vulkan IRIS_MGRAS_ENGINES=2 IRIS_NO_IDLE=1 IRIS_IDLE=0
check_octane_memory() {
    python3 lab/ip30-impact/measure-texture.py \
        --emulator "$PWD/.work/emulators/iris-xiri-54a7fb22/accelerated" \
        --bundle "$PWD/.work/native/xiri-ip30-impact-memory-$release-20261226" \
        --observer "$work/observe" --board highimpact --raster wgpu \
        --require-local "$@"
}
check_octane_memory --output "$work/shuttle" --reopen-shuttle 20 \
    --require-lists --require-resident --max-closed-growth-mib 16
check_octane_memory --output "$work/intro" --reopen-intro 12 \
    --require-resident --max-closed-growth-mib 16
check_octane_memory --output "$work/stock" --stock --reopen-shuttle 6
```

These are lab regressions with the optional SGI demo disc installed.
The tests used IRIS `54a7fb22` for motion and `6377124f` for native and
disk checks. No physical Octane was involved.
