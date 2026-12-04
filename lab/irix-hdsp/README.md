# Measuring the IRIX HDSP master device

The [mapped playback add-on](playback/README.md) uses this HDSP baseline
and adds ordinary SGI Audio Library playback. The qualification probe's
`--silence-test-gain` selects negative infinity for both output channels.


The n32 probe uses the same calls and layouts as SGI libaudio. Its ordinary
invocation reads resource IDs, parameter descriptors, interface names and
current gains. With `--set-test-gain` it writes two distinct levels to the
default analog output. `--event-test` additionally subscribes to gain changes,
sets the same levels, verifies the resulting event and drains its queue. Use
either write option on a disposable test disk.

```sh
sh lab/irix-hdsp/build.sh .work/netbsd-octane-build/tools/bin/mips64--netbsd ./hdsp-build
```

To measure original IRIX, add `--hdsp-query ./hdsp-build/hdsp-query` to the
[donor verification command](../../scripts/probe-irix-donor.py). It enables
the emulated audio board, attaches a private scratch SCSI disk and collects
`hdsp-reference.txt` from the disposable donor copy. The report includes
the machine's audio identity, the original panel traces and the n32 probe
results. In serial-only mode the donor probe reads the resource graph and skips the graphical checks. The 6.5.22f original-media donor is an A2 Indy and the 6.5.30f
donor is an A3 O2. Both Xiri target desktops run on an A2 Indy.

Build the matching Indy kernel, PROM image and module from the repository root.
The kernel provides MIPS long conversions. The module supplies the IRIX HDSP ABI.
Use new output directories for the two sets of floating-point probes.

```sh
sh lab/ip28-kernel/build.sh ../NetBSD-xiri .work/netbsd-octane-build/tools ./kernel-build \
  "$PWD/lab/irix-module/XIRI_IRIX_MODULE"
python3 lab/irix-installer/build-cvt-probes.py .work/netbsd-octane-build/tools ./cvt-build
python3 lab/irix-installer/build-cvt-probes.py --trunc .work/netbsd-octane-build/tools ./trunc-build
sh lab/ip28-kernel/build-module.sh ../NetBSD-xiri .work/netbsd-octane-build/tools ./module-build
sh lab/irix-hdsp/package.sh ./module-build/module/compat_irix_o32.kmod \
  ./kernel-build/kernel ./hdsp-build/hdsp-query ./cvt-build ./trunc-build ./indy-hdsp.iso
```

SGI describes the resource hierarchy, parameter types and public calls in
its [Digital Media Programming Guide](https://techpubs.jurassic.nl/library/manuals/1000/007-1799-060/sgi_html/ch04.html).

Run the desktop regression with the uncompressed v6 kernel and the pinned
emulator from the ControlPanels baseline. Use a new output directory for
each release. The harness uses a disk copy and the SGI windows on Newport.

```sh
release=6.5.22f  # repeat with 6.5.30f
python3 lab/irix-hdsp/check.py --release "$release" \
  --bundle ".work/images/xiri-clean-indy-${release}-v6-20261126" \
  --emulator .work/emulators/iris-xiri-20261122/accelerated \
  --kernel ./netbsd --media ./indy-hdsp.iso --output "./hdsp-$release"
```

For recording, use [the Indy microphone check](../../docs/results/2026-11-27-indy-microphone.md).
Run `hdsp-query --mic-status` to read the channel count of `A2.Microphone`.
The flags `--mic-stereo` and `--mic-mono` set it and read it back.
The build also produces `arena-o32` and `arena-n32`. On a private original
IRIX guest, invoke each with a fresh scratch pathname, for example
`./arena-n32 /tmp/sound-check-n32`. A successful run exits zero and leaves
a one-byte file. Use the same binaries on XiriBSD to compare file sizing.

The same build produces `frame-time-o32` and `frame-time-n32`. On an Indy
with HAL2, run each as an ordinary user with `record` and then with `play`.
Use a fresh port for each invocation. Exit status zero means the acquired
port returned advancing stereo frame counts, a plausible frame rate and
the latched nanosecond timestamp on the subsequent position query. The test
also arms a zero-threshold waiter and checks direction-specific readiness
after increasing the threshold. On input it then leaves the ring full and
checks that the write cursor stays put while the converter counter advances.
These tests exercise the audio port independently of SGI's movie recorder.

For the native sample-rate converter, build `native-capture-backlog.c` with
the NetBSD C compiler and run it as a user with read access to `/dev/audio0`.
It waits for three hardware blocks, then reads them without blocking. The
reported byte count uses a nominal block size. At a fractional rate ratio
each block can differ by one stereo frame. The pre-fix 48 kHz to 44.1 kHz
case reported 22,584 readable bytes and returned only 7,528.

In a disposable guest, repeat with each supported HAL2 capture clock. Save
the starting format with `audiocfg list 0` and restore it after the check.

```sh
cc -O2 -Wall native-capture-backlog.c -o /tmp/backlog
audiocfg set 0 r slinear_be 16 2 48000
su -f xiritest -c /tmp/backlog
audiocfg set 0 r slinear_be 16 2 44100
su -f xiritest -c /tmp/backlog
```

The same build produces `legacy-clock-o32` and `legacy-clock-n32`. On an Indy
with HAL2 selected for microphone input, run each as an ordinary user. They
compare AL2's packed input and output clock codes with the modern AL resource
query, check a mixed batch and preserve a guard after the reply. The
`frame-time` probes also compare the legacy active-port count before
acquisition, during transfer and after unmapping and closing the port.
Run them on a quiet machine so another client opening a port cannot change
the count during the check.
