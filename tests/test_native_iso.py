"""Workstation naming and native Indy set composition without release media."""
from datetime import date
import importlib.util
import io
import os
import subprocess
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from xiri_lab.native_iso import installer_filename

spec = importlib.util.spec_from_file_location('rev05', ROOT / 'lab/native-iso/compose-rev05.py')
rev05 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rev05)


class NativeIsoTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)

    def test_installer_name(self):
        script = self.work / 'sys/conf/osrelease.sh'
        script.parent.mkdir(parents=True)
        for release, version in (('11.99.11', '11.99.11'), ('11.0_STABLE', '11.00.00'),
                                 ('9.4.2', '09.04.02')):
            with self.subTest(release=release):
                script.write_text(f'echo {release}\n')
                self.assertEqual(installer_filename(self.work, 5, date(2026, 12, 16)),
                                 f'xiribsd-{version}-05-2026-12-16.iso')
        script.write_text('echo unrecognized\n')
        with self.assertRaises(ValueError):
            installer_filename(self.work, 5, date.today())

    def archive(self, driver='gallium_dri.so'):
        data = io.BytesIO()
        with tarfile.open(fileobj=data, mode='w:gz') as archive:
            binary = tarfile.TarInfo('./Xorg')
            binary.mode, binary.gid, binary.size = 0o4511, 7, 3
            archive.addfile(binary, io.BytesIO(b'old'))
            alias = tarfile.TarInfo('./X')
            alias.type, alias.linkname = tarfile.LNKTYPE, './Xorg'
            archive.addfile(alias)
            link = tarfile.TarInfo('./' + rev05.DRI + '/swrast_dri.so')
            link.type, link.linkname = tarfile.SYMTYPE, driver
            archive.addfile(link)
        data.seek(0)
        return data

    def test_newport_default_and_preserved_metadata(self):
        path = self.work / 'xserver.tgz'
        rev05.rewrite(self.archive(), path, {'Xorg': b'changed'},
                      {'wrapper': (0o555, b'exec Xorg')}, 123, newport=True)
        with tarfile.open(path) as archive:
            entry = archive.getmember('./Xorg')
            self.assertEqual((entry.mode, entry.gid, entry.mtime), (0o4511, 7, 123))
            self.assertTrue(archive.getmember('./X').islnk())
            self.assertEqual(archive.extractfile('./X').read(), b'changed')
            link = archive.getmember('./' + rev05.DRI + '/swrast_dri.so')
            self.assertTrue(link.issym())
            self.assertEqual(link.linkname, 'xiri-swrast.so.0')
            wrapper = archive.getmember('./wrapper')
            self.assertEqual((wrapper.mode, wrapper.uid, wrapper.gid), (0o555, 0, 0))

    def test_reject_unexpected_inputs(self):
        cases = [
            (self.archive('unknown.so'), {}, {}),
            (self.archive(), {'missing': b'file'}, {}),
            (self.archive(), {'Xorg': b''}, {}),
            (self.archive(), {'X': b'file'}, {}),
            (self.archive(), {}, {'Xorg': (0o555, b'file')}),
            (self.archive(), {}, {'wrapper': (0o555, b'')}),
        ]
        for number, (source, replacements, additions) in enumerate(cases):
            with self.subTest(number=number), self.assertRaises(ValueError):
                rev05.rewrite(source, self.work / str(number), replacements, additions,
                              123, newport=True)

    def test_driver_switch_requires_idle_xdm(self):
        # Substitute a private driver directory and emulate NetBSD pgrep's argv[0].
        script = (rev05.LAB / 'xiri-newport').read_text()
        script = script.replace('/usr/X11R7/lib/modules/dri', '"$MOCK_ROOT"')
        script = script.replace('/usr/local/lib/xiri-newport-glx', '"$MOCK_ROOT"')
        script = script.replace('PATH=/bin:', 'PATH="$MOCK_ROOT":/bin:')
        commands = {
            'id': 'echo 0',
            'pgrep': 'test "$1" = -x || exit 2\nprintf "%s\\n" "$SERVER" | grep -Ex "$2"',
        }
        for name, body in commands.items():
            cmd = self.work / name
            cmd.write_text('#!/bin/sh\n' + body + '\n')
            cmd.chmod(0o755)
        for name in ('gallium_dri.so', 'xiri-swrast.so.0', 'modules/drivers/newport_drv.so',
                     'modules/extensions/libglx.so'):
            path = self.work / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'driver')
        link = self.work / 'swrast_dri.so'
        link.symlink_to('xiri-swrast.so.0')

        def switch(mode, server=''):
            env = dict(os.environ, MOCK_ROOT=str(self.work), SERVER=server)
            return subprocess.run(['sh', '-s', '--', mode], env=env, input=script,
                                  text=True, capture_output=True)

        self.assertEqual(switch('status').stdout.strip(), 'accelerated')
        for server in ('/usr/X11R7/bin/Xorg', '/usr/X11R7/bin/X', 'Xorg', '/usr/X11R7/bin/xdm'):
            with self.subTest(server=server):
                self.assertEqual(switch('standard', server).returncode, 1)
                self.assertEqual(link.readlink(), Path('xiri-swrast.so.0'))
        self.assertEqual(switch('standard').returncode, 0)
        self.assertEqual(switch('status').stdout.strip(), 'standard')
        self.assertEqual(switch('accelerated').returncode, 0)
        self.assertEqual(link.readlink(), Path('xiri-swrast.so.0'))
