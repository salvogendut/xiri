#!/usr/bin/env python3
"""Install a blank Indy, import a pinned donor on target and check two xdm desktops."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import secrets
import shutil
import signal
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
from xiri_lab import Guest, load_probe, sha256
from xiri_lab.clock_fonts import FONT_DIR, FONT_HASHES, INDEX, INDEX_SHA
from xiri_lab.vino import FRAME_BYTES, verify_frames


def load(name, relative):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


native = load('native_iso_check', 'lab/native-iso/check-install.py')
saver = load('native_saver_check', 'lab/sgi-saver/check.py')


def donor_medium(donor, work, makefs, *, raw=False):
    if makefs:
        directory = work / 'donors'
        directory.mkdir()
        shutil.copyfile(donor, directory / ('IRIX donor.img' if raw else 'IRIX donor.chd'))
        output = work / 'donors.ffs'
        # One large image needs few inodes. The default bytes-per-inode
        # estimate for the 8 GiB donor exceeds makefs's signed 32-bit field.
        subprocess.run([makefs, '-t', 'ffs', '-B', 'be', '-o', 'version=2,density=1048576',
                        output, directory], check=True)
        return output
    output = work / 'donor.iso'
    mkiso = shutil.which('genisoimage') or 'mkisofs'
    subprocess.run([mkiso, '-quiet', '-R', '-V', 'OWNER_DONOR', '-o', output,
                    '-graft-points', 'IRIX donor.chd=' + str(donor)], check=True)
    return output


def cold_root(lab):
    lab.start(boot=False)
    lab.wait('login: ', 900)
    native.enter(lab, 'root')
    lab.wait(r'# ', 60)
    native.enter(lab, "PS1='xiri-indy# '; export PS1")
    lab.wait('xiri-indy# ', 30)
    lab.logged_in = True
    return Guest(lab)


def poweroff(lab):
    native.enter(lab, 'shutdown -p now')
    lab.wait('Done running shutdown hooks', 120)
    for _ in range(240):
        if 'Machine: soft power-off' in (lab.directory / 'emulator.log').read_text(errors='replace'):
            lab.logged_in = False
            return
        time.sleep(.5)
    raise RuntimeError('IRIS did not observe the guest powering off')


def shutdown_selection(guest, prep, check_wheel):
    """Test the sysinst wheel choice or the explicit grant on older installers."""
    if not check_wheel:
        return prep + ' --allow-shutdown'
    guest.command('usermod -G wheel xiritest && before=$(sha256 -q /etc/group)')
    notice = 'add xiritest to operator'
    if notice not in guest.command(prep + ' --check'):
        raise ValueError('Missing wheel shutdown preview')
    if notice in guest.command(prep + ' --no-shutdown --check'):
        raise ValueError('Shutdown opt-out ignored')
    guest.command('test "$before" = "$(sha256 -q /etc/group)"')
    return prep


def verify_wheel(guest):
    for group in ('wheel', 'operator'):
        guest.command(f'id -Gn xiritest | tr " " "\\n" | grep -qx {group}')


def prepare(guest, release, filesystem, *, raw=False, check_wheel=False):
    cmd = guest.command
    mount = 'ffs /dev/sd1c' if filesystem else 'cd9660 /dev/cd0a'
    cmd(f'mkdir -p /cdrom && mount -r -t {mount} /cdrom')
    cmd('test -x /usr/local/sbin/xiriprep && test ! -e /emul/irix && test ! -e /home/native/.xsession')
    cmd('test "$(hostname)" = xiriindy')
    cmd("/usr/local/libexec/xiri/setup-xiri-user.sh xiritest && usermod -p \"$(pwhash -b 5 xiritest)\" xiritest")
    prefs = '/usr/people/xiritest/.Xresources'
    cmd(f"su -f xiritest -c 'echo \"UXTerm*scrollBar: true\" > {prefs}; echo \"exec ctwm\" > ~/.xsession'")
    cmd(f'prefhash=$(sha256 -q {prefs}); prephome=/usr/people/xiritest')
    image = 'IRIX donor.img' if raw else 'IRIX donor.chd'
    prep = shutdown_selection(guest, f"/usr/local/sbin/xiriprep --source '/cdrom/{image}' --user xiritest",
                              check_wheel)
    denied = """su -f xiritest -c 'test ! -x /sbin/shutdown'"""
    checked = cmd(f'{prep} --check && test ! -e /var/db/xiri-install && {denied}')
    profile = next((line.split(': ', 1)[1] for line in checked.splitlines()
                    if line.startswith('Desktop profile: ')), release + '.plan')
    if (f'Identified IRIX {release} from ' not in checked or
            profile.split('-', 1)[0].removesuffix('.plan') != release):
        raise ValueError(f'Unexpected desktop profile: {profile}')
    # A release fingerprint can match even when a later resource has been damaged.
    cmd(f'plan=/usr/local/share/xiri/plans/{profile} && cp -p "$plan" /tmp/expected.plan && '
        f"sed '1s/[^|]*$/{'0' * 64}/'"
        ' /tmp/expected.plan > "$plan" && ! cmp -s "$plan" /tmp/expected.plan')
    cmd(f'! {prep} && {denied} && test ! -e /emul/irix && test ! -e /usr/local/share/xiri/fonts && '
        'test ! -e /var/db/xiri-install/installed && grep -qx "exec ctwm" "$prephome/.xsession"')
    cmd('mv /tmp/expected.plan "$plan"')
    cmd(prep, 1800)
    if check_wheel:
        verify_wheel(guest)
    cmd('groupsum=$(sha256 -q /etc/group)')
    cmd(prep, 240)
    if raw:
        # A matching release number alone cannot switch the shared installation
        # from a donor to the original CD profile, even for a different login.
        conflict = cmd(f'! /usr/local/sbin/xiriprep --check --cds {release} --user native')
        if 'existing desktop was prepared with a different profile' not in conflict:
            raise ValueError(f'Unexpected CD selection result: {conflict}')
    cmd("""test "$groupsum" = "$(sha256 -q /etc/group)" && su -f xiritest -c 'test -x /sbin/shutdown' && """
        """su -f native -c 'test ! -x /sbin/shutdown'""")
    cmd(f'test "$prefhash" = "$(sha256 -q {prefs})" && grep -qx "exec ctwm" "$prephome/.xsession.before-xiriprep" && '
        'test -x "$prephome/.xsession" && test ! -e /home/native/.xsession && '
        'cmp -s /var/db/xiri-install/installed /emul/irix/.xiri-install-inputs && '
        'cmp -s /var/db/xiri-install/installed /usr/local/share/xiri/fonts/.xiri-install-inputs && '
        'test -x /emul/irix/usr/bin/X11/xlock && umount /cdrom')
    receipt = guest.read_text('cat /var/db/xiri-install/installed').strip()
    if receipt.split()[0] != release or receipt.split()[-1] != guest.read_text('sha256 -q "$plan"').strip():
        raise ValueError(f'Installed receipt does not match {profile}: {receipt}')
    return receipt


def camera_icon(guest, connected):
    icons = '/usr/people/xiritest/.desktophost/$(hostname)/Icons'
    other = f'{icons}/camera-test-user-link'
    link = '1:ImdDeviceModel:C%3a12 T%3a3 S%3a16 ftr%3acamera!o='
    if connected:
        raster = guest.read_text('DISPLAY=:0 /usr/local/bin/mediarecorder '
                                 '--xiri-indy-raster && echo yes || echo no').strip()
        if raster == 'yes':
            link = '/usr/local/share/xiri/camera'
        guest.command(f'test "$(readlink {icons}/camera)" = "{link}"')
        guest.command(f"su -f xiritest -c 'ln -s / {other}'")
    else:
        guest.command(f'test ! -e {icons}/camera && test ! -L {icons}/camera && '
                      f'test "$(readlink {other})" = / && rm {other}')
    return link if connected else None


def camera_controls(guest):
    command = "su -f xiritest -c 'videoctl -d /dev/video0 "
    names = ('ctrl.autogain', 'ctrl.auto_white_balance', 'ctrl.gain')

    def read():
        lines = guest.read_text(command + ' '.join(names) + "'").splitlines()
        values = {key: int(value) for key, value in (line.split('=') for line in lines)}
        if set(values) != set(names):
            raise ValueError(f'IndyCam controls missing from videoctl output: {lines}')
        return values

    def write(values):
        settings = ' '.join(f'{key}={value}' for key, value in values.items())
        guest.command(command + '-w ' + settings + "'")

    initial = read()
    readbacks = []
    try:
        # 0x56 and 0x57 also encode the camera's I2C bus addresses.
        for gain in (0x56, 0x57, 0xff):
            expected = dict(zip(names, (0, 1, gain)))
            write(expected)
            actual = read()
            if actual != expected:
                raise ValueError(f'IndyCam control readback {actual}, expected {expected}')
            readbacks.append(actual)
    finally:
        write(initial)
    restored = read()
    if restored != initial:
        raise ValueError(f'Could not restore IndyCam controls: {restored}')
    return dict(initial=initial, readbacks=readbacks, restored=restored)


def video_panel(guest, output):
    """Query the local SGI server and open the control panel as the desktop user."""
    guest.command('vpid=$(cat /var/run/xiri_videod.pid) && /etc/rc.d/xiri_videod status && '
                  'owner=$(stat -f %Su /tmp/.vs-unix/vs0) && '
                  'case "$owner" in nobody|_xirivideo) true;; *) false;; esac && '
                  'test "$(ps -p "$vpid" -o user= | tr -d " ")" = "$owner" && '
                  'test -S /tmp/.vs-unix/vs0 && '
                  'netstat -an -f local | grep -q "/tmp/.vs-unix/vs0" && '
                  'netstat -an -f inet >/tmp/xiri-videod.inet && '
                  'netstat -an -f inet6 >>/tmp/xiri-videod.inet && '
                  '! grep -Eq "[.:]8000[[:space:]].*LISTEN" /tmp/xiri-videod.inet')
    info = guest.read_text("su -f xiritest -c 'env DISPLAY=:0 /emul/irix/usr/sbin/vlinfo'")
    if 'device: vino 0' not in info or 'Digital Video Input' not in info:
        raise ValueError(f'SGI Video Library did not enumerate the Indy: {info}')
    guest.command("""su -f xiritest -c "env DISPLAY='$DISPLAY' XAUTHORITY='$XAUTHORITY' """
                  """/emul/irix/usr/sbin/videopanel" >/tmp/xiri-videopanel.log 2>&1 </dev/null & panel_launcher=$!""")
    # The failing launcher also creates two 1x1 vcp windows and an information dialog.
    # Select a named control panel, then ask X for its actual map state.
    select = """xwininfo -root -tree | awk '/"Video Panel / && /"Video Panel" "Vcp"/ {print $1; exit}'"""
    guest.wait_for('win=$(' + select + ') && test -n "$win" && '
                   'xwininfo -id "$win" | grep -q "Map State: IsViewable"', 120)
    window = guest.read_text('win=$(' + select + '); xprop -id "$win" WM_NAME WM_CLASS').strip()
    guest.lab.ci('screenshot', str(output / 'video-panel.png'))
    guest.command('xkill -id $(' + select + ') && xdpyinfo >/dev/null')
    return dict(device='vino 0', uid=guest.read_text('stat -f %Su /tmp/.vs-unix/vs0').strip(),
                socket='/tmp/.vs-unix/vs0',
                panel=window, screenshot_sha256=sha256(output / 'video-panel.png'))


def inactive_video_service(guest, *, donor_has_videod):
    guest.command('test -x /etc/rc.d/xiri_videod && '
                  '! /etc/rc.d/xiri_videod status && ! pgrep -x videod && '
                  'test ! -e /var/run/xiri_videod.pid && test ! -e /tmp/.vs-unix/vs0')
    donor_program = '/emul/irix/usr/etc/videod'
    guest.command(('test -x ' if donor_has_videod else 'test ! -e ') + donor_program)
    return dict(donor_executable=donor_has_videod, running=False, local_socket=False)


def early_login(guest, output):
    """Check that the first xdm attempt explains missing boot services."""
    q = saver.desktop
    q.greeter(guest)
    guest.command('test ! -f /var/run/xiri-pty-ready')
    q.login(guest, 'xiritest')
    guest.wait_for('grep -q "xiri_devices" /usr/people/xiritest/.xsession-errors && '
                   'xwininfo -root -tree | grep -q "IRIX desktop unavailable"', 45)
    guest.command('grep -q "reboot XiriBSD" /usr/people/xiritest/.xsession-errors')
    path = output / 'early-xdm.png'
    guest.lab.ci('screenshot', str(path))
    guest.monitor('key Return')
    q.greeter(guest)
    return sha256(path)


def catalog_clock(guest, output):
    """Double-click the SGI clock in DesktopTools, independent of the session xclock."""
    fonts = '/emul/irix/' + FONT_DIR
    for name, digest in {**FONT_HASHES, INDEX: INDEX_SHA}.items():
        guest.command(f'test "$(sha256 -q {fonts}{name})" = {digest}')
    x, y = saver.raise_catalog(guest)
    guest.monitor(f'ptr click {x+435} {y+461} left')
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: DesktopTools"', 60)
    # The title changes before the first row is drawn.
    time.sleep(3)
    guest.monitor(f'ptr click {x+370} {y+73} left 2')
    result = saver.desktop.check_clock_window(
        guest, output, lambda path: guest.lab.ci('screenshot', str(path)))
    guest.monitor(f'ptr click {x+65} {y+461} left')
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: Applications"', 60)
    return result


def desktop(guest, output, password, *, check_vino=False, check_camera_icon=False,
            check_no_videod=False, check_clock=False):
    q = saver.desktop
    q.greeter(guest)
    guest.command('test -f /var/run/xiri-pty-ready && /etc/rc.d/xiri_famd status && /etc/rc.d/rpcbind status')
    saver.login_catalog(guest, q.greeter, q.login)
    captured = {}
    if check_camera_icon:
        captured['camera_icon'] = camera_icon(guest, connected=True)
        captured['camera_controls'] = camera_controls(guest)
        captured['video_panel'] = video_panel(guest, output)
    if check_no_videod:
        captured['video_service'] = inactive_video_service(guest, donor_has_videod=False)
    if check_vino:
        guest.command("su -f xiritest -c 'umask 077; dir=$(mktemp -d) && cd \"$dir\" && "
                      f"dd if=/dev/video0 of=stream bs={FRAME_BYTES} count=4 && "
                      f"dd if=/dev/video0 of=reopened bs={FRAME_BYTES} count=1 && "
                      'cat stream reopened > sequence && pwd\' >/tmp/vino-capture-dir')
        guest.command('frames="$(cat /tmp/vino-capture-dir)/sequence"; '
                      f'test "$(stat -f %z "$frames")" = {5 * FRAME_BYTES} && '
                      # The optional scratch disk is the sole second disk in this boot.
                      'dd if="$frames" of=/dev/rsd1c bs=512 seek=2048 conv=notrunc && sync')
        captured['vino_sha256'] = guest.read_text('sha256 -q "$frames"').strip()
    tree = guest.read_text('xwininfo -root -tree')
    windows = ['Icon Catalog:', 'Toolchest', 'winterm', 'xclock']
    if not all(w in tree for w in windows):
        raise ValueError(tree)
    dimensions = guest.read_text("xdpyinfo | awk '/dimensions:/ {print $2}'").strip()
    if dimensions != '1280x1024':
        raise ValueError(dimensions)
    handoff = guest.read_text('cat "$job/handoff"').strip()
    guest.lab.ci('screenshot', str(output / 'desktop.png'))
    if check_clock:
        captured['sgi_clock'] = catalog_clock(guest, output)
    saver.logout(guest)
    animation = saver.check_session(guest, check_next_login=True)
    for key in ('key type native', 'key Return', 'key type ' + password, 'key Return'):
        guest.monitor(key)
        time.sleep(.4)
    guest.wait_for("pgrep -u native -f '^/usr/X11R7/bin/ctwm( |$)' >/dev/null", 150)
    return dict(windows=windows, dimensions=dimensions, winterm=handoff, saver=animation,
                native_ctwm=True, **captured)


def check_game(guest, output):
    from freeware_lifecycle import freeware_tab, game_window, history, logout, transaction
    q = saver.desktop
    q.greeter(guest)
    cmd = guest.command
    cmd('mkdir -p /cdrom /mnt/freeware && mount -rt cd9660 /dev/cd0a /cdrom && '
        'mount -rt cd9660 /dev/cd1a /mnt/freeware')
    cmd('sha256 /usr/people/xiritest/.Xresources /usr/people/xiritest/.xsession '
        '/var/db/xiri-install/installed >/root/before-game.sha')
    transaction(guest, 'sh /cdrom/prepare-live-base.sh /cdrom', 'bootstrap')
    cmd('sha256 /emul/irix/usr/lib/filetype/desktop.otr >>/root/before-game.sha')
    transaction(guest, 'sh /cdrom/xmahjongg.sh install /mnt/freeware', 'install-game')
    installed = history(guest)
    if 'fw_xmahjongg.sw.xmahjongg' not in installed:
        raise RuntimeError('SGI inst did not record xmahjongg')
    saver.login_catalog(guest, q.greeter, q.login)
    x, y = freeware_tab(guest)
    guest.monitor(f'ptr click {x + 215} {y + 80} left 2')
    guest.wait_for('xwininfo -root -tree | grep -q XMahjongg', 120)
    window = game_window(guest, output)
    logout(guest)
    q.greeter(guest)
    transaction(guest, 'sh /cdrom/xmahjongg.sh remove /mnt/freeware', 'remove-game')
    remaining = history(guest)
    if 'fw_xmahjongg.sw.xmahjongg' in remaining:
        raise RuntimeError('SGI inst still lists the removed game')
    cmd('test ! -e /emul/irix/usr/freeware/bin/xmahjongg && '
        'test ! -L /emul/irix/usr/lib/desktop/iconcatalog/pages/C/Freeware/xmahjongg && '
        'sha256 -c /root/before-game.sha')
    return dict(window=window, installed=installed, after_removal=remaining)


def run(args, work):
    probe = load_probe()
    probe.TOOLBOX = []
    probe.IRIS, probe.CI = (args.emulator.resolve() / name for name in ('iris', 'iris-ci'))
    cpu = 'r5000' if args.release == '6.5.30f' else 'r4400'
    os.environ.update(IRIS_NO_IDLE='1', IRIS_REX_JIT_PROFILE=str(work / 'profile'))
    expected_hash = args.donor_sha256
    if not expected_hash:
        pin = json.loads((ROOT / 'lab/irix-donor' / (args.release + '.json')).read_text())
        expected_hash = pin['raw_sha256' if args.raw else 'chd_sha256']
    if sha256(args.donor) != expected_hash:
        raise ValueError(f'Donor differs from the expected {args.release} disk')
    medium = donor_medium(args.donor.resolve(), work, args.makefs, raw=args.raw)
    disk = work / 'blank.raw'
    with disk.open('xb') as stream:
        stream.truncate(6 * 1024**3)
    password = secrets.token_hex(6)
    install = native.open_lab(probe, work / 'install', cpu, disk, args.serial_prom, args.iso.resolve(), cd_id=6)
    try:
        native.installer(install, password, cd_id=6)
    finally:
        install.close()
    prom = install.directory / 'nvram.bin'
    prep = native.open_lab(probe, work / 'prepare', cpu, disk, prom)
    slot = '[scsi.2]\noverlay = true' if args.makefs else '[scsi.6]\ncdrom = true'
    prep.config_text += f'{slot}\npath = {json.dumps(str(medium))}\n'
    try:
        guest = cold_root(prep)
        receipt = prepare(guest, args.release, args.makefs, raw=args.raw, check_wheel=args.check_wheel)
        if args.check_early_login:
            warning = early_login(guest, args.output.resolve())
        poweroff(prep)
    finally:
        prep.close()
    boot = native.open_lab(probe, work / 'desktop', cpu, disk, prom)
    if args.check_vino:
        scratch = work / 'vino-scratch.raw'
        boot.config_text += ('[vino]\nsource = "test_pattern"\nstandard = "ntsc"\n'
                             '[scsi.2]\nscratch = true\nsize_mb = 16\noverlay = false\n'
                             f'path = {json.dumps(str(scratch))}\n')
    try:
        guest = cold_root(boot)
        guest.command('test "$(hostname)" = xiriindy && getent hosts xiriindy >/dev/null')
        result = desktop(guest, args.output.resolve(), password,
                         check_vino=args.check_vino, check_camera_icon=args.check_camera_icon,
                         check_clock=args.check_clock,
                         check_no_videod=args.release == '6.5.30f')
        poweroff(boot)
    finally:
        boot.close()
    if args.check_vino:
        with scratch.open('rb') as stream:
            stream.seek(2048 * 512)
            frames = [stream.read(FRAME_BYTES) for _ in range(5)]
        if hashlib.sha256(b''.join(frames)).hexdigest() != result['vino_sha256']:
            raise ValueError('VINO scratch transfer differs from the guest capture')
        result['vino'] = verify_frames(frames)
        (args.output / 'indycam.uyvy').write_bytes(frames[0])
    if args.check_camera_icon:
        # Reuse the same home and SGI icon database across the unplugged boot.
        absent = native.open_lab(probe, work / 'camera-absent', cpu, disk, prom)
        absent.config_text += '[vino]\nsource = "off"\n'
        try:
            guest = cold_root(absent)
            saver.login_catalog(guest, saver.desktop.greeter, saver.desktop.login)
            result['camera_icon_disconnected'] = camera_icon(guest, connected=False)
            result['video_service_disconnected'] = inactive_video_service(guest, donor_has_videod=True)
            absent.ci('screenshot', str(args.output.resolve() / 'camera-absent.png'))
            poweroff(absent)
        finally:
            absent.close()
    if args.software_cd:
        games = native.open_lab(probe, work / 'software', cpu, disk, prom, args.software_cd.resolve())
        games.config_text += f'[scsi.5]\ncdrom = true\npath = {json.dumps(str(args.freeware_cd.resolve()))}\n'
        try:
            result['freeware'] = check_game(cold_root(games), args.output.resolve())
            poweroff(games)
        finally:
            games.close()
    if args.check_early_login:
        result['early_xdm_sha256'] = warning
    result.update(release=args.release, cpu=cpu, receipt=receipt, clean_poweroff=True,
                  wheel_shutdown_default=args.check_wheel,
                  installer_sha256=sha256(args.iso), donor_sha256=sha256(args.donor),
                  donor_format='raw' if args.raw else 'chd', medium='ffs' if args.makefs else 'cd9660',
                  iris_sha256=sha256(probe.IRIS))
    (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('iso', 'donor', 'emulator', 'serial-prom', 'output'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--release', choices=['6.5.22f', '6.5.22m', '6.5.30f'], required=True)
    parser.add_argument('--check-early-login', action='store_true',
                        help='try xdm before the required reboot and check its explanation')
    parser.add_argument('--check-clock', action='store_true',
                        help='verify the SGI font set and launch Clock from DesktopTools')
    parser.add_argument('--check-wheel', action='store_true',
                        help='test the default shutdown grant for an existing wheel user')
    parser.add_argument('--check-vino', action='store_true',
                        help='exercise native IndyCam capture in the installed desktop session')
    parser.add_argument('--check-camera-icon', action='store_true',
                        help='also cold-boot the 6.5.22f Indy with and without its digital camera')
    parser.add_argument('--makefs', type=Path, help='NetBSD nbmakefs for donors on a second FFS disk')
    parser.add_argument('--raw', action='store_true', help='use the raw donor digest and supply the image on FFS')
    parser.add_argument('--donor-sha256', help='expected disk image hash for an independently installed donor')
    parser.add_argument('--software-cd', type=Path, help='release-specific installer supplement')
    parser.add_argument('--freeware-cd', type=Path, help='May 2004 Freeware disc 4')
    args = parser.parse_args()
    if args.raw and not args.makefs:
        parser.error('the raw reference disks require --makefs for a second FFS disk')
    if args.check_camera_icon:
        if args.release != '6.5.22f':
            parser.error('the Indy VINO desktop test requires the 6.5.22f Indy donor')
        args.check_vino = True
    if args.release == '6.5.22m' and not args.donor_sha256:
        parser.error('supply the SHA256 of the independently sourced maintenance donor')
    if bool(args.software_cd) != bool(args.freeware_cd):
        parser.error('supply the installer supplement and Freeware disc together')
    args.output.mkdir(parents=True, exist_ok=False)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    with tempfile.TemporaryDirectory(dir=args.output) as tmp:
        run(args, Path(tmp).resolve())
