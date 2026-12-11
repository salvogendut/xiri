# Indy movie sound and File Manager’s Dumpster

## Record and replay a movie

On the project workstation, launch the 6.5.22f Indy with the command below.
Log in as `xiritest`, open **camera**, record a movie with audio enabled,
then double-click the saved movie in your home folder. This bundle uses
webcam 0 for video, the Logitech C922 microphone for sound and the host's
normal playback device.

```sh
~/Dev/xiri/.work/images/indycam-live-mic-6.5.22f/run-iris.sh
```

The previous webcam launcher used a finite PCM file as the microphone. A
recording made with that launcher can contain its 660 Hz tone even when
the video came from the webcam. Choose a new filename to record speech.

On another Linux workstation with PulseAudio or PipeWire's PulseAudio
service, use `pactl list short sources` to find the microphone. Run the
following from the Xiri checkout, supplying the emulator and configuration
for that machine. Match `--rate` to the guest HAL2 recording rate shown by
`audiocfg list`. This image uses 44100 Hz. The launcher connects `parec` to
a private FIFO when the guest opens its audio input and releases the source
when recording stops.

```sh
scripts/run-iris-microphone.py --rate 44100 --source @DEFAULT_SOURCE@ -- iris --config indy.toml
```

The affected guest booted with `outputs.master=0,0` and
`outputs.master.mute=off`. To restore playback on a running Indy, use the
following in winterm.

```sh
mixerctl -w outputs.master=128,128
```

The manual bundle enables NetBSD's `mixerctl` rc service and sets
`mixerctl_mixers=mixer0` in `/etc/rc.conf.d/mixerctl`. The service saves
the owner's current levels to `/var/db/mixer0.conf` at clean shutdown and
restores them at boot. We verified 128,128 and mute off after a cold boot
and again after xdm login.

## Manual camera and speech check

On December 11, the tester reported recording a clip of themselves speaking
on the emulated Indy with the IRIX 6.5.22f desktop. They replayed the saved
clip and confirmed they could see the video and hear their voice.

## Playback checks

On a disposable copy we supplied a changing test pattern and an 880 Hz
signal through a private PulseAudio source. SGI Media Recorder opened and
closed the microphone on two successive takes. Their QuickTime tracks were
16-bit stereo at 44.1 kHz, with 222,625 and 223,911 frames respectively.
SGI Media Player sent the recorded tone to both guest DAC channels on
both takes. Detection used quarter-second windows. No room audio or
webcam pictures were captured during these checks.

We replayed the same second movie twice through a private host output and
measured the PulseAudio monitor at 48 kHz. At guest master 0,0 both output
channels contained digital silence while the guest DAC continued reading
samples. At 128,128 both host channels peaked at 5,284 on a 16-bit scale,
and each carried 880 Hz for 20 quarter-second windows. A direct 440 Hz
calibration signal reached the same monitor at its generated peak of 5,000.

## Discard and recover a movie

With an empty NetBSD hostname the original File Manager displayed
`:/usr/people/xiritest/…`. Dragging a file to the desktop Dumpster opened
“File Manager Information” and left the file in place. A disposable boot
of original IRIX 6.5.22f had `IRIS` in `/etc/sys_id` and root's
`/Desktop/dumpster` pointed to `/dumpster`.

On XiriBSD we set `/etc/myname` to `xiriindy` and gave the name a local
IPv4 entry. After reboot, File Manager displayed
`xiriindy:/usr/people/xiritest`. A middle-button drag moved a synthetic
QuickTime file into the desktop Dumpster. Opening the Dumpster and dragging
the file onto the home icon restored it. Its SHA-256, owner `xiritest` and
permissions `0600` matched before, during and after the move. The separate
6.5.30f Indy also resolved `xiriindy` and displayed the qualified home
folder in SGI File Manager. The movie tests used the 6.5.22f VINO donor.
[Host setup for existing systems](../IRIX-FILEMANAGER.md#host-configuration)
