"""Octane I/O qualification must distinguish a link, a lease and traffic."""
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import tomllib
import unittest
from unittest.mock import Mock, patch


path = Path(__file__).resolve().parents[1]/'lab/ip30-impact/check_io.py'
spec = importlib.util.spec_from_file_location('octane_io', path)
io = importlib.util.module_from_spec(spec)
spec.loader.exec_module(io)
package_spec = importlib.util.spec_from_file_location('octane_package', path.with_name('package-disk.py'))
package = importlib.util.module_from_spec(package_spec)
package_spec.loader.exec_module(package)
media_spec = importlib.util.spec_from_file_location('desktop_media', path.with_name('desktop_media.py'))
media = importlib.util.module_from_spec(media_spec)
media_spec.loader.exec_module(media)

LINK = '''iec0: flags=0x8843<UP,BROADCAST,RUNNING,SIMPLEX,MULTICAST> mtu 1500
        media: Ethernet autoselect (100baseTX full-duplex)
        status: active
        inet6 fe80::a00:69ff:fe12:3456%iec0/64 flags 0 scopeid 0x1
        inet 192.168.0.2/24 broadcast 192.168.0.255 flags 0
default            192.168.0.1        UG          -        -      -  iec0
'''
EMPTY = '''iec0: flags=0x8843<UP,BROADCAST,RUNNING,SIMPLEX,MULTICAST> mtu 1500
        media: Ethernet autoselect (none)
        status: no carrier
        inet6 fe80::a00:69ff:fe12:3456%iec0/64 flags 0 scopeid 0x1
'''


class OctaneIOTests(unittest.TestCase):
    def test_optional_raster_pair_does_not_change_default_pins(self):
        with TemporaryDirectory() as work, patch.object(io, 'load_probe'):
            root = Path(work)
            for name in ('iris.toml', 'flash.bin', 'nvram.bin', 'netbsd-xiri.chd',
                         'iris', 'iris-ci'):
                (root/name).write_text(name)
            pair = {name: io.sha256(root/name) for name in ('iris', 'iris-ci')}
            record = dict(chd_sha256=io.sha256(root/'netbsd-xiri.chd'),
                          components=pair, raster_emulator=dict(pair, iris='changed'))
            (root/'installation.json').write_text(json.dumps(record))
            io.verified_profile(root, root)
            with self.assertRaises(ValueError):
                io.verified_profile(root, root, raster=True)
            record.update(components={}, raster_emulator=pair)
            (root/'installation.json').write_text(json.dumps(record))
            io.verified_profile(root, root, raster=True)
            with self.assertRaises(ValueError):
                io.verified_profile(root, root)
            (root/'iris-ci').write_text('different CI')
            with self.assertRaises(ValueError):
                io.verified_profile(root, root, raster=True)

    def test_release_and_disk_must_match_the_receipt(self):
        with TemporaryDirectory() as work:
            disk = Path(work)/'disk.chd'
            disk.write_bytes(b'parent')
            digest = io.sha256(disk)
            for label in ('irix', 'release'):
                receipt = {label: '6.5.22', 'chd_sha256': digest}
                package.check_parent(receipt, '6.5.22', digest, disk)
                with self.assertRaises(ValueError):
                    package.check_parent(receipt, '6.5.30', digest, disk)
            with self.assertRaises(ValueError):
                package.check_parent(dict(receipt, irix='6.5.30'), '6.5.22', digest, disk)
            with self.assertRaises(ValueError):
                package.check_parent(receipt, '6.5.22', 'changed', disk)
            disk.write_bytes(b'changed')
            with self.assertRaises(ValueError):
                package.check_parent(receipt, '6.5.22', digest, disk)

    def test_independent_desktop_ports_and_overlay(self):
        for release, port, board in (('6.5.22', 20722, 'solidimpact'),
                                     ('6.5.30', 20730, 'highimpact')):
            with self.subTest(release=release), TemporaryDirectory() as work:
                root = Path(work)
                package.write_configuration(root, release, board)
                lines = (root/'iris.toml').read_text().splitlines()
                for setting in (f'monitor_port = {port}', f'serial_port_a = {port+1}',
                                f'board = "{board}"', 'overlay = true', 'headless = false'):
                    self.assertIn(setting, lines)
                self.assertEqual((root/'run-iris.sh').read_bytes(),
                                 path.with_name('run-disk.sh').read_bytes())
                config = tomllib.loads((root/'iris.toml').read_text())
                self.assertEqual(config['devices'], [
                    {'name': 'optical', 'type': 'cdrom', 'at': 'scsi1/t6'}])
                self.assertEqual(config['scsi']['1'], {'path': 'netbsd-xiri.chd', 'overlay': True})

    def test_graphics_upgrade_retains_desktop_checks_and_pins_emulator(self):
        baseline = dict(components={'session-guard': 'guard', 'iris': 'old', 'cdromd': 'cd'})
        graphics = {'iris': 'new', 'impact/xorg-impact': 'gl'}
        self.assertEqual(package.installed_components(baseline, dict(components=graphics)),
                         {'session-guard': 'guard', 'cdromd': 'cd', **graphics})
        self.assertEqual(package.installed_components(baseline, dict(components={'iris': 'new'})),
                         {'iris': 'new'})
        self.assertEqual(package.installed_components(baseline, {}), {})
        self.assertEqual(baseline['components']['iris'], 'old')
        with TemporaryDirectory() as work:
            root = Path(work)/'native/desktop'
            root.mkdir(parents=True)
            package.write_configuration(root, '6.5.30', 'highimpact')
            self.assertFalse((root/'iris.sha256').exists())
            config = (root/'iris.toml').read_bytes()
            emulator = Path(work)/'emulators/iris-xiri-test/accelerated/iris'
            emulator.parent.mkdir(parents=True)
            emulator.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
            emulator.chmod(0o755)
            digest = io.sha256(emulator)
            package.write_configuration(root, '6.5.30', 'highimpact', session=True,
                                        impact_iris=digest, maze=True)
            self.assertEqual(config, (root/'iris.toml').read_bytes())
            self.assertEqual((root/'iris.sha256').read_text(), digest + '\n')
            for item in ('disable-impact-glx', 'Demos -> maze', 'Shut Down System'):
                self.assertIn(item, (root/'README.txt').read_text())
            command = [root/'run-iris.sh', '--config-show']
            launch = subprocess.run(command, cwd=work, env={}, capture_output=True, text=True, check=True)
            self.assertEqual(launch.stdout.splitlines(), ['--config', 'iris.toml', '--config-show'])
            emulator.write_text('#!/bin/sh\nexit 0\n')
            refusal = subprocess.run(command, cwd=work, env={}, capture_output=True, text=True)
            self.assertNotEqual(refusal.returncode, 0)
            self.assertIn('Matching IMPACT build missing', refusal.stderr)

    def test_demo_launchers_forward_the_board_choice_for_one_boot(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            emulator = root/'iris'
            emulator.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
            emulator.chmod(0o755)
            for release, board in [('6.5.22', 'solidimpact'), ('6.5.30', 'highimpact')]:
                package.write_configuration(root, release, board, impact_iris=io.sha256(emulator),
                                            maze=True, demos=True, octane=True)
                config = (root/'iris.toml').read_text()
                self.assertIn(f'board = "{board}"', config)
                readme = (root/'README.txt').read_text()
                self.assertIn('Sphere', readme)
                for model in ('high', 'solid'):
                    device = 'impact@slot_a,model=' + model
                    self.assertIn('./run-iris.sh --device ' + device, readme)
                    args = subprocess.check_output([root/'run-iris.sh', '--device', device],
                                                   env={'XIRI_IRIS': str(emulator)}, text=True)
                    self.assertEqual(args.splitlines(), ['--config', 'iris.toml', '--device', device])
                    self.assertEqual((root/'iris.toml').read_text(), config)

    def test_two_raster_threads_are_specific_to_impact_and_overridable(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            emulator = root/'iris'
            emulator.write_text('#!/bin/sh\nprintf "%s" "${IRIS_MGRAS_ENGINES-unset}"\n')
            emulator.chmod(0o755)
            env = {'XIRI_IRIS': str(emulator)}

            def engines(**settings):
                return subprocess.check_output([root/'run-iris.sh'], env={**env, **settings},
                                               text=True)

            package.write_configuration(root, '6.5.22', 'solidimpact')
            self.assertEqual(engines(), 'unset')
            package.write_configuration(root, '6.5.22', 'solidimpact',
                                        impact_iris=io.sha256(emulator))
            self.assertEqual(engines(), '2')
            self.assertEqual(engines(IRIS_MGRAS_ENGINES='1'), '1')

    def test_session_is_opt_in_and_keeps_the_same_iris_configuration(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            package.write_configuration(root, '6.5.22', 'solidimpact')
            config = (root/'iris.toml').read_bytes()
            self.assertNotIn('operator', (root/'README.txt').read_text())
            package.write_configuration(root, '6.5.22', 'solidimpact', session=True)
            self.assertEqual(config, (root/'iris.toml').read_bytes())
            controls = (root/'README.txt').read_text()
            for item in ('Screen Saver', 'Shut Down System', 'operator', 'raw disks'):
                self.assertIn(item, controls)
            files = media.optical_files(root, legacy_session=False)
            self.assertNotIn('cd-icon.sh', files)
            self.assertIn('cdrom.ftr', files)
            self.assertIn('xiri_cdrom', files)

    def test_ip30_rules_only_add_the_optical_drive(self):
        with TemporaryDirectory() as work:
            files = media.optical_files(Path(work))
            link = files['cd-icon.sh'].read_text()
            self.assertIn('ln -s /var/run/xiri-cdrom/CDROM', link)
            self.assertNotIn('microphone', link)
            subprocess.run(['sh', '-n', files['cd-icon.sh']], check=True)
            rules = files['cdrom.ftr'].read_text()
            self.assertEqual(rules.count('TYPE '), 4)
            for name in ('cdrom.unloaded', 'cdrom.loaded', 'addon.iso9660', 'addon.music'):
                self.assertIn(name + '.fti', rules)
            self.assertIn('CMD OPEN /usr/sbin/fm /CDROM', rules)
            self.assertIn('cdromd --eject', rules)
            self.assertNotIn('cd-player.sh', rules)
            self.assertNotIn('/usr/sbin/cdman', rules)

    def test_ip30_desktop_rejects_mixed_inputs_before_extraction(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            disk = root/'parent.chd'
            disk.write_bytes(b'parent')
            receipt = dict(model='ip30', irix='6.5.22', passed=True, chd_sha256=io.sha256(disk))
            for change in (dict(release='6.5.30'), dict(passed=False), dict(model='ip22'),
                           dict(chd_sha256='wrong')):
                (root/'qualification.json').write_text(json.dumps({**receipt, **change}))
                with self.assertRaisesRegex(ValueError, 'qualified IP30'):
                    media.prepare_desktop(root, disk, root, root/'overlay1.iso')
            (root/'qualification.json').write_text(json.dumps(receipt))
            (root/'Xorg').write_bytes(b'wrong server')
            with self.assertRaisesRegex(ValueError, 'component: Xorg'):
                media.prepare_desktop(root, disk, root, root/'overlay1.iso')

    def test_ip30_clock_uses_its_own_original_disc(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            disk = root/'parent.chd'
            disk.write_bytes(b'parent')
            tools = root/'tools'
            tools.mkdir()
            for name in media.NATIVE:
                (tools/name).write_text(name)
            native = {name: io.sha256(tools/name) for name in media.NATIVE}
            for version in ('6.5.22', '6.5.30'):
                receipt = dict(model='ip30', irix=version, passed=True, chd_sha256=io.sha256(disk))
                (root/'qualification.json').write_text(json.dumps(receipt))
                with patch.object(media, 'NATIVE', native), patch.object(media, 'extract_release_fonts') as fonts:
                    overlay = root/(version + '.iso')
                    media.prepare_desktop(root, disk, tools, overlay)
                    fonts.assert_called_once_with(version + 'f', overlay, tools/'instigator', root)

    def test_ip30_rejects_mismatched_saver_cd_and_supervisor(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            (root/'session-guard').write_bytes(b'old guard')
            with patch.object(media.subprocess, 'check_output', return_value=b'6.5.30f\n'):
                with self.assertRaisesRegex(ValueError, 'savers-v2 CD for IRIX 6.5.22f'):
                    media.session_files(root, '6.5.22f', root, root/'cd.iso')
                with self.assertRaisesRegex(ValueError, 'session supervisor'):
                    media.session_files(root, '6.5.30f', root, root/'cd.iso')
            self.assertFalse((root/'libextmod.so.0').exists())

    def test_ip30_session_uses_only_verified_files_and_fixed_modes(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            profiles = root/'profiles'
            profiles.mkdir()
            guard = root/'session-guard'
            guard.write_bytes(b'guard')
            # Stand in for the owner's media. The file names come from the
            # checked-in profiles. Neither the inventory nor scripts on the CD
            # should ever reach the guest.
            module = 'netbsd-sgimips-indy-11.99.11-saver-v1.json'
            native = json.loads((media.ROOT/'profiles'/module).read_text())
            def digest(name):
                return hashlib.sha256(name.encode()).hexdigest()
            native['artifacts']['extmod']['sha256'] = digest('/libextmod.so.0')
            (profiles/module).write_text(json.dumps(native))
            for release in ('6.5.22f', '6.5.30f'):
                name = f'irix-{release}-xlock-savers-v1.json'
                profile = json.loads((media.ROOT/'profiles'/name).read_text())
                for path, spec in profile['paths'].items():
                    spec['sha256'] = digest('/files' + path)
                (profiles/name).write_text(json.dumps(profile))
                for bad in (None, '/libextmod.so.0', '/files/usr/bin/X11/xlock'):
                    out = root/(release + ('-good' if not bad else Path(bad).name))
                    out.mkdir()
                    def extract(argv, *, stdout, check):
                        self.assertTrue(check)
                        stdout.write(b'bad' if argv[-1] == bad else argv[-1].encode())
                    with (self.subTest(release=release, bad=bad),
                          patch.object(media, 'ROOT', root),
                          patch.object(media, 'GUARD_SHA256', io.sha256(guard)),
                          patch.object(media.subprocess, 'check_output', return_value=release.encode()),
                          patch.object(media.subprocess, 'run', side_effect=extract)):
                        if bad:
                            with self.assertRaisesRegex(ValueError, 'Unexpected saver component'):
                                media.session_files(out, release, root, root/'cd.iso')
                            continue
                        files = media.session_files(out, release, root, root/'cd.iso')
                        self.assertNotIn('install.sh', files)
                        self.assertEqual(files['xiri-poweroff'], root/'runtime/bin/xiri-poweroff')
                        self.assertEqual(files['desktop-clients.sh'], root/'runtime/libexec/desktop-clients.sh')
                        rows = files['savers.list'].read_text().splitlines()
                        self.assertEqual(len(rows), 16)
                        self.assertEqual(sum(r.startswith('444 usr/lib/X11/savers/defaults/') for r in rows), 11)
                        self.assertIn('555 usr/bin/X11/xlock', rows)
                        self.assertIn('555 usr/lib32/savers/modules/xlock.so', rows)
                        self.assertEqual({r.split()[1] for r in rows},
                                         {path[1:] for path in profile['paths']})

    def test_require_the_gateway_on_the_onboard_port(self):
        self.assertEqual(io.link_status(LINK, True)['gateway'], '192.168.0.1')
        for info in (EMPTY, LINK.replace('  iec0\n', '  lo0\n'),
                     LINK.replace('192.168.0.2/24', '169.254.1.1/16')):
            with self.subTest(info=info), self.assertRaises(ValueError):
                io.link_status(info, True)

    def test_disconnected_has_no_carrier_lease_or_route(self):
        self.assertIsNone(io.link_status(EMPTY, False)['ipv4'])
        for info in (LINK, '', EMPTY.replace('no carrier', 'active'),
                     EMPTY + '        inet 192.168.0.2/24\n',
                     EMPTY + 'default 192.168.0.1 UG - - - iec0\n'):
            with self.subTest(info=info), self.assertRaises(ValueError):
                io.link_status(info, False)

    def test_only_link_rows_and_heart_17_count(self):
        text = '''iec0  1500  <Link>        08:00:69:12:34:56       87     3       98     1     0
iec0  1500  192.168.0/24  192.168.0.2              7     0       18     0     0
iec0  1500  <Link>        08:00:69:12:34:56       1136       1844
heart 17        25    0
heart 18      1158    4
'''
        self.assertEqual(io.counters(text), dict(ipackets=87, ierrors=3, opackets=98,
                         oerrors=1, collisions=0, ibytes=1136, obytes=1844, heart17=25))
        with self.assertRaises(ValueError):
            io.counters(text.replace('heart 17', 'heart 170'))

    def test_clock_must_advance_from_the_requested_source(self):
        guest = Mock()
        rtc = 'iocrtc0 at mainbus0 addr 0x1f6a0000'
        guest.lab.serial_text.return_value = rtc
        guest.read_text.return_value = '2020\n2022\n'
        with patch.object(io.time, 'time', return_value=1000):
            self.assertEqual(io.check_clock(guest, 1020)['source'], 'iocrtc0')
            for log, dates in [(rtc, '1000\n1002\n'), (rtc, '2020\n2020\n'),
                               ('no TOD clock present', '2020\n2022\n'),
                               (rtc+'\nusing filesystem time', '2020\n2022\n')]:
                guest.lab.serial_text.return_value = log
                guest.read_text.return_value = dates
                with self.subTest(log=log, dates=dates), self.assertRaises(ValueError):
                    io.check_clock(guest, 1020)
