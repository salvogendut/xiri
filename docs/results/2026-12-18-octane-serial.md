# Octane serial login on the two XiriBSD desktop images

This is the pre-fix baseline. The [subsequent I/O checks](2026-12-18-octane-io.md)
cover the serial input fix, clock and Ethernet on both release lines.

The emulated Octane reaches a native NetBSD shell on IOC3 serial A with
xdm running. Both disks preserved a test file across a cold restart.
This confirms the [serial login milestone](https://github.com/salvogendut/NetBSD-xiri/issues/1).
Serial input can still lose characters. The system starts with an old date
and has only a loopback interface.

## What ran

The December 18 check used [IRIS `9e81a165`](https://github.com/salvogendut/iris/commit/9e81a165dc4ab43578aaaf7bdc13c9c0ea1db4df)
on Linux with `jitv2,rex-jit`, one R10000 and 512 MiB of guest RAM.
Each [November 26 disk](2026-11-26-platform-v6.md) ran NetBSD 11.99.11
(`XIRI_IP30_DESKTOP`). The IRIX version identifies the desktop installed
on that disk. The checks used native NetBSD commands.

| Disk | Graphics | First boot UTC | Second boot UTC |
| --- | --- | --- | --- |
| 6.5.22 | Solid IMPACT | 2026-11-22 22:30:13 | 2026-11-22 22:33:42 |
| 6.5.30 | High IMPACT | 2026-11-22 22:30:18 | 2026-11-22 22:33:46 |

These are the initial dates printed by NetBSD. On all four boots the
kernel reported `no TOD clock present` and `using filesystem time`.
After each login, `date -u` still showed November 22. The clock advanced
during each session. [Real-time clock support](https://github.com/salvogendut/NetBSD-xiri/issues/17)
still needs a cold boot with a known time independent of the disk.
`ifconfig -l` showed only `lo0`. [IOC3 Ethernet](https://github.com/salvogendut/NetBSD-xiri/issues/18)
and [physical testing](https://github.com/salvogendut/NetBSD-xiri/issues/19)
remain open.

## Repeat the check

1. Copy the CHD, firmware and configuration into a separate directory for
   each release. Start with a fresh overlay and boot `/netbsd.ip30` from SCSI.
2. After xdm starts, log in on [serial A](2026-11-23-octane-xdm.md).
   Check `tty`, `id -u`, `sysctl -n hw.model` and `mount`. The test logins
   reported `/dev/ttyC0`, UID 0, `IP30` and an FFS root on `/dev/sd0a`.
3. Check `date -u`, `ifconfig -l` and two readings of `date +%s` several
   seconds apart. Write a unique test string to a new file under `/var/tmp`
   and read it back. Run `shutdown -h now` and wait for the PROM menu.
4. Close IRIS. Reopen the same private copy with its overlay, repeat the
   login and clock checks, verify the string, remove the test file and
   halt again.

The first attempt at sending `root` through `iris-ci serial-send` lost
characters on one disk and missed the final return on the other. The
successful logins waited for an echo before sending the next character
and retried a missing echo after about 900 ms. Use a graphical terminal
for long commands. The cause of the serial input loss remains unconfirmed.
