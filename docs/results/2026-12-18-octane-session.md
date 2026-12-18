# Screen Saver and shutdown on the Octane

For the latest disks, use the [HQ4 DMA launchers](2026-12-18-octane-uploads.md).
The commands below retain the original programmed I/O baseline. These
are private Octane R10000 images with 512 MiB of RAM and 1280×1024 graphics.
The [CD-ROM and SGI Clock disks](2026-12-18-octane-desktop.md) and their
manual overlays are still available. Keep each overlay with its own disk.

| IRIX desktop | Launcher | Evidence |
| --- | --- | --- |
| 6.5.22, Solid IMPACT | `.work/native/xiri-ip30-session-6.5.22-20261218/run-iris.sh` | [Panel](2026-12-18-octane-session-6.5.22-panel.png) · [Qix](2026-12-18-octane-session-6.5.22-qix.png) · [Desktop shutdown](2026-12-18-octane-session-6.5.22-shutdown.png) |
| 6.5.30, High IMPACT | `.work/native/xiri-ip30-session-6.5.30-20261218/run-iris.sh` | [Panel](2026-12-18-octane-session-6.5.30-panel.png) · [Qix](2026-12-18-octane-session-6.5.30-qix.png) · [Toolchest shutdown](2026-12-18-octane-session-6.5.30-shutdown.png) |

Press **Ctrl+P** if paused. At xdm, enter `xiritest` for both fields.
For NetBSD ctwm use `netbsdtest` for both. The CD-ROM starts empty at
external SCSI ID 6. Each bundle contains `test-disc.iso` for the
[drive and Clock checks](2026-12-18-octane-desktop.md#try-it-in-iris).

## Try the screen saver

1. Open **Icon Catalog → ControlPanels → screensaver**.
2. Select **Screen Saver On**. Leave **Lock Screen** unchecked.
3. Choose **Qix**, click **Demo** and press **Space** to wake the display.
4. Choose **Close** to save. With the default delay the saver starts after
   ten idle minutes. Clear **Screen Saver On** and click **Close** to disable it.

The panel lists eleven SGI presets. We selected every row through the
panel, including the three below the first eight. **Fractal Flames, Life,
Pop, Pyro, Qix, Random, Rotor, SGI Image, Space Plants** and **Swarm** all
drew changing frames on both releases. **Blank** left the desktop visible
in IRIS with locking off. The same thing happened on a private copy of
[original IRIX 6.5.30f](2026-12-18-octane-session-irix.png) in Demo and
after shortening the idle timeout. Qix animated in both cases on that
system. A screenshot cannot establish the state of a physical monitor.

**No Power Saver** concerns display power management. Password locking,
monitor power management and the other five GL presets are outside this
test. These results cover emulation only.

## Shut down as xiritest

Choose **Toolchest → System → Shut Down System** or right-click on the
desktop and choose **Shut Down System**. **Cancel** is the default.
**Shut Down** ends the session and powers off the whole workstation.

Only `xiritest` gained NetBSD `operator` membership. This also allows
reading raw disks. Its existing `xiritest-extra` membership is intact.
`netbsdtest` retains `wheel` and cannot execute `/sbin/shutdown` directly.
The menu uses the logged-in user's permissions and requires no root password.

## What changed

Both earlier images opened an [empty panel](2026-12-18-octane-session-before.png).
They lacked SGI `xlock` and its panel files. Xorg advertised only
`MIT-SCREEN-SAVER`. Their older desktop scripts supplied logout, and
`xiritest` could not execute NetBSD's shutdown program.

The new update uses the two separate `xlock` profiles. For each release
it verifies and installs the eleven definitions, `xlock`, the n32
`xlock.so` panel plug-in and three PAM libraries. The [Xorg extension](../../lab/sgi-saver/README.md)
adds `SCREEN-SAVER` alongside `MIT-SCREEN-SAVER` and retains a backup of
the original module. The desktop replays `xlock` from `/emul/irix` using
a session-local copy of the user's saved `panelsession` file.

The normal Xiri desktop client script and Toolchest rules supply the
two menu entries. [xiri-poweroff](../../runtime/bin/xiri-poweroff) checks
the account and asks for confirmation. [session-guard](../../runtime/libexec/session-guard.c)
saves the session and waits for clients to exit before it hands the
request to `/sbin/shutdown -p now`.

Some screenshots show `fmserv.core` in the home window. Its timestamp
is November 3 on both reference disks. The old file is still there.

## Checks on separate writable copies

- Used the PS/2 pointer to select Qix. Compared three frames each in
  Demo, on idle and on idle after logout and a second login. Only the
  running server's timeout was shortened to eight seconds. The saved
  ten-minute setting survived. Disabling it restored a zero timeout and
  no `xlock` remained at the greeter.
- Cancelled from Toolchest and confirmed from the desktop on 6.5.22.
  Reversed the order on 6.5.30. Cancellation left the desktop running.
  The kernel synced the disks and unmounted the file systems. IRIS
  reported a soft power-off. A cold boot read a clean root file system.
- On independent copies, saved Qix, left it enabled and confirmed shutdown
  from the other menu on each release. Booted from those same overlays,
  checked the previous session's guard log and logged back in. 4Dwm had
  acknowledged the save, the saver file was byte-for-byte unchanged and
  the supervisor had zero clients left. Both desktops restored the
  ten-minute setting. Qix started on idle after reducing the running
  timer to eight seconds. Space woke both displays.
- Repeated the [three-boot I/O checks](2026-12-18-octane-io.md#three-cold-boots-per-release),
  including serial input, the saved clock, network transfers, disconnected
  Ethernet, both logins, Clock and CD-ROM. [Measurements and hashes](2026-12-18-octane-session.json)

An early test expected the serial shutdown-hook message from a menu
request. The graphical session sends those early messages elsewhere.
The check now uses the kernel sync, unmount and power-off messages and
the IRIS power event. The host interrupted a later pair of offline
logins. Both tests were restarted on fresh disk copies, with a checkpoint
between cold boots.

## Rebuild on the test workstation

These IP30 lab disks predate `xiriprep` receipts. Use the qualified
[Octane I/O parents](2026-12-18-octane-io.md), the corresponding Overlay 1
and the matching [private saver CD](../../lab/sgi-saver/README.md) for
each release. The [original build prerequisites](2026-12-18-octane-desktop.md#reproduce-the-private-update)
apply. The revision 08 Indy installer supplies only the native binaries
below. No vendor files are added to the installer. This workstation keeps
`chdman` in the running `my-distrobox` container. A local `chdman` in
the search path takes precedence. Leave `IP30_BUILD` unset for this
original test, or set it to the directory containing the replacement
`netbsd`, `compat_irix_o32.kmod` and `ip30boot` for the HQ4 comparison.

```sh
set -eu
work=$(mktemp -d "$PWD/.work/ip30-session.XXXXXX")
emu="$PWD/.work/emulators/iris-xiri-4d7666d9/accelerated"
firmware="$PWD/.work/octane-m4a-phys-readonly-20261116"
base="${IP30_BUILD:-$PWD/.work/octane-io-20261218}"
glx="$PWD/.work/native/netbsd-sgimips-glx-20261124"
iso="$PWD/.work/images/xiribsd-11.99.11-08-2026-12-17.iso"
savers="$PWD/.work/installers/indy-11.99.11/savers-v2"
media="$HOME/Downloads/IRIX media"
mkdir "$work/tools" "$work/tftp"
cp "$base/netbsd" "$work/tftp/netbsd"
cp "$glx/Xorg" "$glx/libglx.so.0" .work/prismatic-indy-saver-v9/instigator "$work/tools/"
isoinfo -R -i "$iso" -x /sgimips/binary/sets/kern-GENERIC32_IP2x.tgz |
    tar -xOzf - ./usr/local/share/xiri/desktop-runtime.tgz >"$work/runtime.tgz"
for tool in cdromd session-guard; do
    tar -xOzf "$work/runtime.tgz" "build/$tool" >"$work/tools/$tool"
done
if command -v chdman >/dev/null; then
    chdman=$(command -v chdman)
else
    chdman="$work/chdman"
    cat >"$chdman" <<'EOF'
#!/bin/sh
exec podman exec --user "$(id -u)" --workdir "$PWD" my-distrobox /usr/bin/chdman "$@"
EOF
    chmod 700 "$chdman"
fi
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
        --xiritest-session "$savers/${v}f.iso" --output "$work/install-$v"
    python3 lab/ip30-impact/package-disk.py "$work/install-$v" "$work/disk-$v" --release "$v" \
        --chdman "$chdman"
    python3 lab/ip30-impact/check_io.py --bundle "$work/disk-$v" \
        --emulator "$emu" --output "$work/check-$v" --size-mib 32
    cp "$work/check-$v/result.json" "$work/disk-$v/qualification.json"
    cp "$work/check-$v/seed/data.iso" "$work/disk-$v/test-disc.iso"
done
```

`--xiritest-session` opts in to both the saver update and the `operator`
grant. The builder checks the release, file hashes and original disk
before booting a disposable overlay. It takes the inventory and install
modes from the project. It never runs the saver CD's installer on IP30.
Keep the output private and retain the earlier images until the checks
pass.
