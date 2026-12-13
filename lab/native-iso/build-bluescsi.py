#!/usr/bin/env python3
"""Build a bootable BlueSCSI v1 hard disk from the native ISO and an owner's IRIX donor."""
import argparse
from contextlib import contextmanager
import importlib.util
import json
import os
from pathlib import Path
import secrets
import signal
import struct
import subprocess
import tempfile

spec = importlib.util.spec_from_file_location('desktop_check', Path(__file__).with_name('check-desktop.py'))
desktop = importlib.util.module_from_spec(spec)
spec.loader.exec_module(desktop)
native = desktop.native
DISK_BYTES = 3584 * 1024**2
PROM_BOOT = ('boot -f scsi(0)disk(1)rdisk(0)partition(8)boot '
             'scsi(0)disk(1)rdisk(0)partition(0)netbsd.boot')


@contextmanager
def indy(probe, directory, cpu, disk, prom, cd=None, *, banks_mb=(128, 128)):
    # The disk may reside under a long workstation path. IRIS's control socket
    # must still fit in sockaddr_un.sun_path.
    with tempfile.TemporaryDirectory(prefix='ix-', dir='/tmp') as sockets:
        lab = native.open_lab(probe, directory, cpu, disk, prom, cd, cd_id=6, banks_mb=banks_mb)
        lab.socket_path = Path(sockets) / 'ci'
        try:
            yield lab
        finally:
            lab.close()


def set_password(lab, user, password):
    lab.offset = len(lab.serial_text())
    native.enter(lab, 'passwd -l ' + user)
    lab.wait('New password:', 30)
    native.enter(lab, password)
    lab.wait('Retype new password:', 30)
    native.enter(lab, password)
    lab.wait('xiri-indy# ', 30)


def prepare(probe, work, disk, prom, cpu, donor, release, logins):
    medium = desktop.donor_medium(donor, work, None)
    with indy(probe, work / 'prepare', cpu, disk, prom, medium) as lab:
        g = desktop.cold_root(lab)
        g.command("printf '%s\\n' xiriindy >/etc/myname && hostname xiriindy && "
                  "(getent hosts xiriindy >/dev/null || echo '127.0.0.1 xiriindy' >>/etc/hosts)")
        g.command('mkdir -p /cdrom && mount -rt cd9660 /dev/cd0a /cdrom && '
                  '/usr/local/libexec/xiri/setup-xiri-user.sh xiritest')
        set_password(lab, 'xiritest', logins['xiritest'])
        g.command("/usr/local/sbin/xiriprep --source '/cdrom/IRIX donor.chd' "
                  "--user xiritest --allow-shutdown && umount /cdrom", 1800)
        receipt = g.read_text('cat /var/db/xiri-install/installed').strip()
        if receipt.split()[:1] != [release]:
            raise ValueError(f'Expected {release} donor, found {receipt}')
        set_password(lab, 'root', logins['root'])
        # sysinst's lab helper enables ttyZ0 for a second control channel.
        # On an Indy using the serial PROM, constty already owns that port.
        g.command("sed -i '/^ttyZ0[[:space:]]/s/on secure/off secure/' /etc/ttys && "
                  "grep -Eq '^ttyZ0[[:space:]].*off secure' /etc/ttys")
        desktop.poweroff(lab)
        return receipt


def root_login(lab, password):
    lab.wait('login: ', 600)
    native.enter(lab, 'root')
    lab.wait('Password:', 60)
    native.enter(lab, password)
    lab.wait('# ', 60)
    native.enter(lab, "PS1='xiri-indy# '; export PS1")
    lab.wait('xiri-indy# ', 30)
    lab.logged_in = True
    return desktop.Guest(lab)


def boot_from_prom(lab):
    # Exercise exactly the command a hardware tester can use without saving NVRAM.
    lab.start(boot=False)
    menu = lab.wait(r'press <Esc>|Option\?', 120)
    if 'Esc' in menu.group():
        lab.send('\x1b', newline=False)
        lab.wait(r'Option\?', 40)
    native.enter(lab, '5')
    lab.wait('>> ', 30)
    native.enter(lab, PROM_BOOT)
    lab.wait(r'NetBSD/sgimips.*Bootstrap', 120)
    lab.wait(r'root on sd0a', 360)


def qualify(probe, work, disk, prom, serial_prom, cpu, logins, bundle):
    # First graphical login and any filesystem writes belong to this disposable copy.
    check_disk = work / 'qualification.hda'
    subprocess.run(['cp', '--reflink=auto', '--sparse=always', disk, check_disk], check=True)
    banks_mb = (128, 64) if cpu == 'r4400' else (64, 64)
    with indy(probe, work / 'prom', cpu, check_disk, serial_prom, banks_mb=banks_mb) as lab:
        boot_from_prom(lab)
        g = root_login(lab, logins['root'])
        g.command("grep -Eq '^constty[[:space:]].*on secure' /etc/ttys && "
                  "grep -Eq '^ttyZ0[[:space:]].*off secure' /etc/ttys")
        # Enable the auxiliary getty only on the QA copy for X window queries.
        g.command("sed -i '/^ttyZ0[[:space:]]/s/off secure/on secure/' /etc/ttys")
        desktop.poweroff(lab)

    with indy(probe, work / 'cold', cpu, check_disk, prom, banks_mb=banks_mb) as lab:
        lab.start(boot=False)
        g = root_login(lab, logins['root'])
        g.command('test "$(hostname)" = xiriindy && test -s /netbsd.boot && '
                  'mount | grep -q "^/dev/sd0a on / type ffs" && '
                  'modstat | grep -q "^compat_irix_o32 "')
        g.command('for loader in boot aoutboot; do '
                  '/usr/mdec/sgivol -q -r "$loader" "/tmp/$loader" /dev/rsd0c || exit 1; done; '
                  'cmp /tmp/boot /usr/mdec/ip2xboot && cmp /tmp/aoutboot /usr/mdec/aoutboot')

        def login(guest, user):
            for key in ('key type ' + user, 'key Return', 'key type ' + logins[user], 'key Return'):
                guest.monitor(key)

        desktop.saver.login_catalog(g, desktop.saver.desktop.greeter, login)
        tree = g.read_text('xwininfo -root -tree')
        windows = ['Toolchest', 'Icon Catalog:', 'winterm', 'xclock']
        if not all(name in tree for name in windows):
            raise RuntimeError('Missing desktop window: ' + tree)
        screen = g.read_text("xdpyinfo | awk '/dimensions:/ {print $2}'").strip()
        if screen != '1280x1024':
            raise RuntimeError('Unexpected desktop dimensions: ' + screen)
        layout = g.read_text('disklabel sd0; df -k /')
        memory = int(g.read_text('sysctl -n hw.physmem64').strip())
        expected_mb = sum(banks_mb)
        if not (expected_mb - 1) * 1024**2 < memory <= expected_mb * 1024**2:
            raise RuntimeError(f'Unexpected guest memory: {memory}')
        depth = g.read_text("xdpyinfo | awk '/depth of root window:/ {print $5}'").strip()
        if depth != '24':
            raise RuntimeError(f'Unexpected root window depth: {depth}')
        lab.ci('screenshot', str(bundle / 'desktop.png'))
        desktop.poweroff(lab)
        return dict(windows=windows, dimensions=screen, root_depth=int(depth), guest_memory_bytes=memory,
                    disklabel_and_free_space=layout,
                    loaders=['boot', 'aoutboot'], manual_prom_command=PROM_BOOT, clean_poweroff=True)


def finish(args, work, disk, prom, logins, probe, cpu):
    bundle = work / 'bundle'
    bundle.mkdir(mode=0o700)
    receipt = prepare(probe, work, disk, prom, cpu, args.donor, args.release, logins)
    with disk.open('rb') as f:
        words = struct.unpack('>128I', f.read(512))
    if disk.stat().st_size != DISK_BYTES or words[0] != 0x0be5a941 or sum(words) % 2**32:
        raise ValueError('Invalid raw disk length or SGI volume header')
    result = qualify(probe, work, disk, prom, args.serial_prom, cpu, logins, bundle)
    name = f'HD10_512-XiriBSD-{args.release}.hda'
    digest = desktop.sha256(disk)
    result.update(release=args.release, cpu=cpu, receipt=receipt, image_sha256=digest,
                  bytes=DISK_BYTES, sector_size=512, scsi_id=1, lun=0,
                  iso_sha256=desktop.sha256(args.iso), donor_sha256=desktop.sha256(args.donor),
                  iris_sha256=desktop.sha256(probe.IRIS))
    (bundle / 'qualification.json').write_text(json.dumps(result, indent=2) + '\n')
    (bundle / 'SHA256SUMS').write_text(f'{digest}  {name}\n')
    with (bundle / 'local-logins.txt').open('x') as out:
        for user, password in logins.items():
            out.write(f'{user} {password}\n')
    disk.rename(bundle / name)
    bundle.rename(args.output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--release', required=True, choices=('6.5.22f', '6.5.30f'))
    for option in ('iso', 'donor', 'emulator', 'serial-prom', 'output'):
        parser.add_argument('--' + option, required=True, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    if args.output.exists():
        parser.error('choose a new output directory')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    os.umask(0o077)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    probe = desktop.load_probe()
    probe.TOOLBOX = []
    probe.IRIS, probe.CI = (args.emulator / f for f in ('iris', 'iris-ci'))
    cpu = 'r4400' if args.release == '6.5.22f' else 'r5000'
    logins = {user: secrets.token_hex(6) for user in ('native', 'xiritest', 'root')}
    # Stage on the destination filesystem so both publication renames are atomic.
    with tempfile.TemporaryDirectory(prefix='bs-', dir=args.output.parent) as tmp:
        work = Path(tmp)
        os.environ.update(IRIS_NO_IDLE='1', IRIS_REX_JIT_PROFILE=str(work / 'rex'))
        disk = work / 'disk.hda'
        with disk.open('xb') as f:
            f.truncate(DISK_BYTES)
        with indy(probe, work / 'install', cpu, disk, args.serial_prom, args.iso) as install:
            native.installer(install, logins['native'], cd_id=6, disk_size='3.5G')
        finish(args, work, disk, work / 'install/nvram.bin', logins, probe, cpu)
    print(args.output)


if __name__ == '__main__':
    main()
