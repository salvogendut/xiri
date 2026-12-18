"""Octane I/O qualification must distinguish a link, a lease and traffic."""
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
