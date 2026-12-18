# Octane CD-ROM and SGI Clock

For manual testing, use the [newer Octane launchers](2026-12-18-octane-uploads.md).
They keep these fixes and add Screen Saver and **Shut Down System**.
The launchers below reproduce the earlier CD-ROM and Clock test.

The CD-ROM icon stays visible when the tray is empty. Insert an ISO 9660
data disc and the icon gains a disc and an ISO badge. Double-click to open
`/CDROM` in SGI File Manager. Select the icon, hold the right mouse button
and choose **Eject CDROM** to remove the disc. Close files on it first.

Open **Icon Catalog → DesktopTools → clock**. The small dark clock at
the upper left is SGI Clock. The larger pale clock at login is `xclock`.

## Try it in IRIS

Run one of these from the Xiri checkout on the test workstation. Both use
an emulated Octane R10000 with 512 MiB of RAM and a 1280×1024 display.

| Desktop | Launcher | Evidence |
| --- | --- | --- |
| 6.5.22, Solid IMPACT | `.work/native/xiri-ip30-cd-clock-6.5.22-20261218/run-iris.sh` | [Clock and empty drive](2026-12-18-octane-desktop-6.5.22-clock.png) · [Open data disc](2026-12-18-octane-desktop-6.5.22-open.png) |
| 6.5.30, High IMPACT | `.work/native/xiri-ip30-cd-clock-6.5.30-20261218/run-iris.sh` | [Clock and empty drive](2026-12-18-octane-desktop-6.5.30-clock.png) · [Open data disc](2026-12-18-octane-desktop-6.5.30-open.png) |

Press **Ctrl+P** if paused. Use `xiritest` for both xdm fields for 4Dwm
or `netbsdtest` for both fields for NetBSD ctwm. To boot with the small
test disc included in each local bundle, append the following argument
to either launcher.

```sh
--device optical:cdrom@scsi1/t6,path=test-disc.iso
```

For your own data disc use `--device "optical:cdrom@scsi1/t6,path=/absolute/path/to/disc.iso"`.
Relative paths refer to the launcher's directory. The named device keeps
the drive on the external bus at target 6. The boot disk remains at
internal target 1. The default configuration leaves the tray empty.

To insert a disc while 4Dwm is running, press **Right Ctrl+F12** in
the [IRIS window](https://github.com/salvogendut/iris/blob/4d7666d9fe89ac0dcd955368b814309cfc8e563c/src/ui.rs#L1412-L1447)
and select the bundle’s `test-disc.iso`. Wait for the icon to change,
then double-click it to see `README.txt`. Use **Eject CDROM** in 4Dwm
before selecting another disc.

These are separate private test images. The [earlier disks](2026-12-18-octane-io.md)
and their manual overlays are unchanged. Each new image starts with a fresh
overlay. Leave existing overlays with their original parents. Use the same
monitor and serial ports as before and stop the previous instance of that
release before launching. From `netbsdtest` use `su -` and `shutdown -h now`,
then wait for the PROM menu. The public installer still targets the Indy.

## What changed

* **Drive.** The previous launcher declared only the hard disk. Adding a
  drive exposed `cd0` to NetBSD, but these November desktops also lacked
  the optical service. Both now run `xiri_cdrom` before xdm. The session
  links the per-host `Icons/CDROM` entry to the service's state file.
  The original SGI filetype compiler adds the optical actions and artwork.
  The existing session manager and unrelated desktop actions remain in place.
* **Clock.** The catalog link already resolved to `/usr/sbin/clock` in
  the IRIX tree. It exited without mapping a window on both releases.
  Supplying only the missing SGI Font Manager map and Iris fonts exposed a
  second failure. Both old X servers caught signal 11 at address `0x484`,
  returning to xdm. Each disk now uses the [matched sgimips Xorg and GLX
  module](2026-11-24-indy-glx.md) and its own verified Overlay 1 resources.
  The SGI program, kernel, compatibility module, IMPACT driver and emulator
  are unchanged from the [I/O tests](2026-12-18-octane-io.md).

## Checks and scope

On a private copy of [original Octane IRIX 6.5.30f](2026-11-27-owner-donors.md),
`hinv` reported CD-ROM unit 6 on controller 1. With `mediad` running, an
empty drive appeared on the desktop. Inserting the test disc mounted
`/dev/rdsk/dks1d6vol` read-only at `/CDROM`. Eject restored the same empty
artwork. The catalog's Clock executable created a 100×100 `Clock` window.
Compare the original Octane with an [empty drive](2026-12-18-octane-desktop-irix-empty.png)
and with [the disc and Clock](2026-12-18-octane-desktop-irix.png).
[Original 6.5.22f Indy comparison](2026-11-27-indy-cdrom.md)

For both XiriBSD releases we checked the following on disposable overlays.

1. Use the emulated keyboard to log in. Double-click the third icon in
   DesktopTools with the PS/2 pointer. Verify `WM_CLASS` is `"clock", "Clock"`
   and two 100×100 window dumps three seconds apart differ. Check the
   X server still responds after closing the client.
2. Check the icon changes on insertion, compare the SHA-256 of `README.txt`
   as `xiritest`, refuse a busy eject, then eject as that user. Compare the
   restored empty icon with the initial pixels. Reinsert and double-click
   the icon to open `/CDROM`. Log out to the greeter.
3. On a separate cold boot, supply the data disc through `--device`.
   Check its read-only mount, eject, reinsert, choose **Eject CDROM** in
   the desktop menu and double-click the empty drive to see its message.
4. Repeat the [clock, serial, network and login checks](2026-12-18-octane-io.md#three-cold-boots-per-release)
   with the same writable disk across cold boots. Exercise both 4Dwm and
   ctwm with and without Ethernet.

During an earlier offline 6.5.22 run, the keyboard stopped responding
while the test typed an `xterm` command in winterm. The CPU was in
`cpu_idle` with input queued. Both desktop actions had already passed.
A cold boot from the saved disk state passed both logins, both logouts
and shutdown. The cause remains open. The measurements below use fresh
three-boot sequences and exclude the timeout and host-interrupted runs.

This covers ISO 9660 data discs on emulated IP30. Audio playback is disabled
on this profile. Native SGI EFS installation CDs and physical hardware need
separate checks. The two existing [missing gedit artwork warnings](2026-11-24-indy-fam-service.md)
still appear while compiling filetypes. The optical artwork is present.
[Measurements and hashes](2026-12-18-octane-desktop.json)

## Reproduce the private update

Start with each qualified [Octane I/O disk](2026-12-18-octane-io.md)
and its `qualification.json`. Use the matching kernel, module and loader.
The host needs Python 3, Pillow, `mkfontdir`, `genisoimage`, `isoinfo`,
`chdman` and an Instigator build with `extract --path`. The following
example uses the local archived sgimips display pair and the native
optical daemon in the [revision 08 installer](2026-12-17-indy-installer-08.md).
The Overlay 1 images are owner-supplied. Keep the temporary install media
and generated disks private.

```sh
set -eu
work=$(mktemp -d "$PWD/.work/ip30-desktop.XXXXXX")
emu="$PWD/.work/emulators/iris-xiri-4d7666d9/accelerated"
firmware="$PWD/.work/octane-m4a-phys-readonly-20261116"
base="$PWD/.work/octane-io-20261218"
glx="$PWD/.work/native/netbsd-sgimips-glx-20261124"
iso="$PWD/.work/images/xiribsd-11.99.11-08-2026-12-17.iso"
media="$HOME/Downloads/IRIX media"
mkdir "$work/tools" "$work/tftp"
cp "$base/netbsd" "$work/tftp/netbsd"
cp "$glx/Xorg" "$glx/libglx.so.0" .work/prismatic-indy-saver-v9/instigator "$work/tools/"
isoinfo -R -i "$iso" -x /sgimips/binary/sets/kern-GENERIC32_IP2x.tgz |
    tar -xOzf - ./usr/local/share/xiri/desktop-runtime.tgz |
    tar -xOzf - build/cdromd >"$work/tools/cdromd"
export IRIS_NO_IDLE=1 IRIS_REX_JIT_PROFILE="$work/rex-profile.bin"
for v in 6.5.22 6.5.30; do
    case "$v" in
        6.5.22) board=solidimpact
                overlay="IRIX 6.5.22 Overlay 1 of 3.iso" ;;
        6.5.30) board=highimpact
                overlay="IRIX 6.5.30 Installation Tools and Overlays (1 of 3).iso" ;;
    esac
    python3 lab/ip30-impact/disk.py install --board "$board" \
        --emulator "$emu" --firmware "$firmware" --kernel "$work/tftp/netbsd" \
        --module "$base/compat_irix_o32.kmod" --loader "$base/ip30boot" \
        --disk "$PWD/.work/native/xiri-ip30-io-$v-20261218/netbsd-xiri.chd" \
        --desktop-tools "$work/tools" --overlay1 "$media/$v/$overlay" \
        --output "$work/install-$v"
    python3 lab/ip30-impact/package-disk.py "$work/install-$v" "$work/disk-$v" --release "$v"
    python3 lab/ip30-impact/check_io.py --bundle "$work/disk-$v" \
        --emulator "$emu" --output "$work/check-$v" --size-mib 32
    cp "$work/check-$v/result.json" "$work/disk-$v/qualification.json"
    cp "$work/check-$v/seed/data.iso" "$work/disk-$v/test-disc.iso"
done
```

The preparation script checks the stock files before changing the private
overlay and runs the vendor compiler in single-user mode. Supplying the
wrong release disc or mixing display builds stops the update. Only package a
cleanly halted overlay and use the new launchers after qualification.
