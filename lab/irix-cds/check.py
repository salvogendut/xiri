#!/usr/bin/env python3
"""Test CD or donor preparation and Software Manager on a disposable one-drive Indy."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import secrets
import signal
import tempfile
import time

from build_plan import RELEASES, ROOT, media, sha256
from manager_check import install_game, menu_poweroff
from xiri_lab import load_probe

spec = importlib.util.spec_from_file_location('desktop', ROOT / 'lab/native-iso/check-desktop.py')
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)
native = lab.native


def import_cds(guest, release, images, *, supplemental=False, check_wheel=False):
    cmd = guest.command
    machine = guest.lab
    cmd('mkdir -p /cdrom')
    if supplemental:
        cmd('mount -r -t cd9660 /dev/cd0a /cdrom && '
            '(cd / && tar -xzpf /cdrom/cd-tools.tgz) && umount /cdrom')
    else:
        cmd('test "$(/usr/local/sbin/xiri-newport status)" = accelerated && '
            'test -x /usr/local/libexec/xiri/xiri-donor-read && test -x /usr/local/libexec/xiri/xiri-cd-read')
        for version in RELEASES:
            plan = ROOT / 'packaging/xiriprep/plans' / (version + '.cds')
            cmd(f'test "$(sha256 -q /usr/local/share/xiri/plans/{plan.name})" = {sha256(plan)}')
    cmd('test ! -e /emul/irix && test "$(hostname)" = xiriindy && test -b /dev/cd0h')
    cmd('/usr/local/libexec/xiri/setup-xiri-user.sh xiritest && '
        'usermod -p "$(pwhash -b 5 xiritest)" xiritest')
    cmd("""su -f xiritest -c 'echo "UXTerm*scrollBar: true" > ~/.Xresources; echo "exec ctwm" > ~/.xsession'""")
    cmd('home=/usr/people/xiritest; prefhash=$(sha256 -q "$home/.Xresources")')
    prep = lab.shutdown_selection(guest, f'/usr/local/sbin/xiriprep --cds {release} --user xiritest',
                                  check_wheel)
    unchanged = """su -f xiritest -c 'test ! -x /sbin/shutdown' && test ! -e /emul/irix &&
        test ! -e /var/db/xiri-install/installed && grep -qx "exec ctwm" "$home/.xsession" """
    checked = cmd(f'plan=/usr/local/share/xiri/plans/{release}.cds; {prep} --check && {unchanged}')
    if any(image.stem not in checked for image in images.values()):
        raise RuntimeError('Missing disc in xiriprep --check output')
    cmd('cp -p "$plan" /root/expected.cds && echo bad >>"$plan" && '
        f'! {prep} && {unchanged} && mv /root/expected.cds "$plan"')

    def wait(pattern, timeout=600):
        match = machine.wait(pattern + r'|\nCD_RC=\d+\n|Could not mount|Wrong CD or edition', timeout)
        if not match[1]:
            raise RuntimeError(machine.serial_text()[-1200:])
        return match[1]

    def start():
        machine.offset = len(machine.serial_text())
        machine.send(prep + '; echo CD_RC=$?')

    def load(image):
        print('Insert', image.name, flush=True)
        machine.ci('cdrom-load', '6', str(image))
        time.sleep(.5)

    prompt = r'Insert (.*?) in /dev/cd0h and press Return \(q to cancel\) '
    start()
    wait(prompt)
    load(images['applications'])
    machine.send('')
    machine.wait('Wrong CD or edition', 60)
    wait(prompt)
    machine.send('q')
    machine.wait(r'\nCD_RC=1\n', 60)
    cmd(unchanged + ' && ! mount | grep /var/run/xiri-cds')

    # Exercise the native reader below the outer plan integrity check.
    # Change a single expected digest in a private one-row test plan.
    load(images['foundation1'])
    cmd('mount_efs -o ro,nodev,nosuid,noexec /dev/cd0h /cdrom && mkdir /root/stage')
    for kind, field in [('f', 8), ('part', 7)]:
        cmd(f"""awk -F'|' -v OFS='|' '$1 == "{kind}" {{ ${field}="bad"; print; exit }}' "$plan" >/root/bad.cds &&
            ! /usr/local/libexec/xiri/xiri-cd-read /root/bad.cds foundation1 /cdrom/dist /root/stage 2>/root/error &&
            grep -q 'CD digest mismatch' /root/error && test -z "$(find /root/stage -type f)" """)
    cmd('umount /cdrom')
    cmd(unchanged)
    print('Rejected changed plan, wrong CD, cancellation and incorrect record digest', flush=True)

    start()
    counts = {}
    for key, image in images.items():
        if wait(prompt) != image.stem:
            raise RuntimeError('Unexpected CD order')
        load(image)
        machine.send('')
        counts[key] = int(wait(r'Verified (\d+) entries for ' + key))
    counts['tree'] = int(wait(r'Verified (\d+) entries for tree'))
    if machine.wait(r'\nCD_RC=(\d+)\n', 360)[1] != '0':
        raise RuntimeError(machine.serial_text()[-1200:])
    if check_wheel:
        lab.verify_wheel(guest)
    cmd('groupsum=$(sha256 -q /etc/group) && test -s /emul/irix/usr/lib/filetype/desktop.otr.before-xiri')
    repeated = cmd(prep, 240)
    reboot = 'Reboot XiriBSD before logging in as xiritest at xdm.'
    if reboot not in repeated or 'Log out and back in' in repeated:
        raise ValueError(f'Missing first-boot guidance: {repeated[-500:]}')
    cmd("""test "$groupsum" = "$(sha256 -q /etc/group)" && su -f xiritest -c 'test -x /sbin/shutdown' &&
        su -f native -c 'test ! -x /sbin/shutdown' && test ! -e /home/native/.xsession &&
        test "$prefhash" = "$(sha256 -q "$home/.Xresources")" && test -x "$home/.xsession" &&
        grep -qx "exec ctwm" "$home/.xsession.before-xiriprep" &&
        cmp -s /var/db/xiri-install/installed /emul/irix/.xiri-install-inputs &&
        cmp -s /var/db/xiri-install/installed /usr/local/share/xiri/fonts/.xiri-install-inputs""")
    receipt = guest.read_text('cat /var/db/xiri-install/installed').strip()
    if receipt.split()[0] != release or receipt.split()[-1] != guest.read_text('sha256 -q "$plan"').strip():
        raise ValueError(f'Unexpected CD receipt {receipt}')
    table = guest.read_text('sha256 -q /emul/irix/usr/lib/filetype/desktop.otr.before-xiri').strip()
    profile = ROOT / 'packaging/xiriprep/plans' / (release + '.plan')
    if not any(row.split('|')[2:] == ['/usr/lib/filetype/desktop.otr', '', table]
               for row in profile.read_text().splitlines()):
        raise ValueError(f'Unexpected SGI icon table {table}')
    return dict(counts=counts, receipt=receipt, desktop_otr=table)


def add_manager(guest, images):
    machine = guest.lab
    prep = '/usr/local/sbin/xiriprep --software-cds'
    preview = guest.command(prep + ' --check')
    if any(img.stem not in preview for img in images.values()):
        raise ValueError('Missing Software Manager disc')
    guest.command('test ! -e /emul/irix/var/inst/hist && '
                  'sha256 /etc/group /var/db/xiri-install/installed /usr/people/xiritest/.xsession >/root/shared.sha')
    counts = {}
    machine.offset = len(machine.serial_text())
    machine.send(prep + '; echo SW_RC=$?')
    for key, image in images.items():
        match = machine.wait(r'Insert (.*?) in /dev/cd0h and press Return|\nSW_RC=\d+\n', 150)
        if match[1] != image.stem:
            raise RuntimeError(machine.serial_text()[-800:])
        print('Insert', image.name, flush=True)
        machine.ci('cdrom-load', '6', str(image))
        time.sleep(.5)
        machine.send('')
        counts[key] = int(machine.wait(r'Verified (\d+) entries for ' + key, 180)[1])
    if machine.wait(r'\nSW_RC=(\d+)\n', 400)[1] != '0':
        raise RuntimeError(machine.serial_text()[-1200:])
    guest.command('sha256 -c /root/shared.sha')
    return counts


def run(args, work):
    images = {}
    for key, (name, expected) in media(args.release).items():
        if args.donor and key not in ('foundation1', 'overlay1', 'overlay2'):
            continue
        image = args.media.resolve() / name
        if sha256(image) != expected:
            raise ValueError('Wrong CD image: ' + name)
        images[key] = image
    if args.donor:
        pin = json.loads((ROOT / 'lab/irix-donor' / (args.release + '.json')).read_text())
        if sha256(args.donor) != pin['chd_sha256']:
            raise ValueError('Unexpected donor disk')
    if args.freeware_cd:
        pins = json.loads((ROOT / 'docs/results/2026-11-25-swmgr.json').read_text())
        if sha256(args.freeware_cd) != pins['full_cd4_sha256']:
            raise ValueError('Unexpected Freeware CD')
    probe = load_probe()
    probe.TOOLBOX = []
    probe.IRIS, probe.CI = (args.emulator.resolve() / name for name in ('iris', 'iris-ci'))
    cpu = 'r4400' if args.release == '6.5.22f' else 'r5000'
    os.environ.update(IRIS_NO_IDLE='1', IRIS_REX_JIT_PROFILE=str(work / 'profile'))
    disk = work / 'blank.raw'
    with disk.open('xb') as stream:
        stream.truncate(6 * 1024**3)
    password = secrets.token_hex(6)
    print('Installing XiriBSD on a blank disk', cpu, flush=True)
    setup = native.open_lab(probe, work / 'install', cpu, disk, args.serial_prom.resolve(), args.iso.resolve(), cd_id=6)
    try:
        native.installer(setup, password, cd_id=6)
    finally:
        setup.close()
    prom = setup.directory / 'nvram.bin'
    print('Booting with a tools CD' if args.tools else 'Booting with the built-in readers', flush=True)
    if args.donor:
        medium = lab.donor_medium(args.donor.resolve(), work, None, raw=False)
    else:
        medium = args.tools.resolve() if args.tools else images['applications']
    prep = native.open_lab(probe, work / 'prepare', cpu, disk, prom, medium, cd_id=6)
    try:
        guest = lab.cold_root(prep)
        if args.donor:
            receipt = lab.prepare(guest, args.release, None, check_wheel=args.check_wheel)
            result = dict(donor=pin['chd_sha256'], receipt=receipt, counts=add_manager(guest, images))
        else:
            result = import_cds(guest, args.release, images, supplemental=bool(args.tools),
                                check_wheel=args.check_wheel)
        guest.command('test ! -e /var/db/xiri-install/cd-inst && test ! -e /sbin/stat && '
                      'test -s /emul/irix/var/inst/hist && test -x /usr/local/libexec/xiri-software/manage && '
                      'test /usr/sbin/SoftwareManager -ef /emul/irix/usr/sbin/SoftwareManager')
        if 'already installed' not in guest.command('/usr/local/sbin/xiriprep --software-cds'):
            raise RuntimeError('Software Manager initialization did not persist')
        if args.check_early_login:
            result['early_xdm_sha256'] = lab.early_login(guest, args.output.resolve())
        lab.poweroff(prep)
    finally:
        prep.close()
    print('Booting without media', flush=True)
    boot = native.open_lab(probe, work / 'desktop', cpu, disk, prom)
    try:
        guest = lab.cold_root(boot)
        if not args.donor:
            ready = guest.command(f'/usr/local/sbin/xiriprep --cds {args.release} --user xiritest')
            if 'Log in as xiritest at xdm' not in ready or 'Reboot XiriBSD' in ready:
                raise ValueError(f'Unexpected guidance after reboot: {ready[-500:]}')
        result['desktop'] = lab.desktop(guest, args.output.resolve(), password, check_clock=True,
                                        check_no_videod=args.release == '6.5.30f')
        lab.poweroff(boot)
    finally:
        boot.close()
    if args.freeware_cd:
        print('Installing xmahjongg from Toolchest', flush=True)
        game = native.open_lab(probe, work / 'manager', cpu, disk, prom, args.freeware_cd.resolve(), cd_id=6)
        try:
            guest = lab.cold_root(game)
            result['manager'] = install_game(lab, guest, args.output.resolve(), args.release, donor=bool(args.donor))
            result['manager']['media_sha256'] = pins['full_cd4_sha256']
            if args.donor:
                lab.poweroff(game)
            else:
                menu_poweroff(lab, guest, args.output.resolve())
                result['desktop_shutdown'] = dict(toolchest_cancel=True, desktop_confirm=True)
        finally:
            game.close()
    result.update(release=args.release, cpu=cpu, iso=sha256(args.iso),
                  wheel_shutdown_default=args.check_wheel,
                  tools=sha256(args.tools) if args.tools else None, clean_poweroff=True,
                  iris=sha256(probe.IRIS), media={k: media(args.release)[k] for k in images})
    (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(args.release, 'passed', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('iso', 'media', 'emulator', 'serial-prom', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--check-early-login', action='store_true',
                        help='try xdm before the required reboot and check its explanation')
    parser.add_argument('--check-wheel', action='store_true',
                        help='test the default shutdown grant for an existing wheel user')
    parser.add_argument('--tools', type=Path, help='optional tools CD for a revision 05 guest')
    parser.add_argument('--donor', type=Path, help='prepare a reference CHD first, then add Software Manager from CDs')
    parser.add_argument('--freeware-cd', type=Path, help='install and launch xmahjongg through the wheel user and Toolchest')
    parser.add_argument('--release', choices=RELEASES, required=True)
    args = parser.parse_args()
    if args.donor and args.tools:
        parser.error('use the integrated ISO with --donor')
    if args.freeware_cd and not args.check_wheel:
        parser.error('--freeware-cd requires --check-wheel')
    args.output.mkdir(parents=True, exist_ok=False)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    with tempfile.TemporaryDirectory(dir=args.output) as tmp:
        run(args, Path(tmp).resolve())
